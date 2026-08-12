#!/usr/bin/env python3
"""Validate ActionDemo documentation contracts and repository facts."""

from __future__ import annotations

import argparse
import fnmatch
import re
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote

import yaml


ROOT = Path(__file__).resolve().parents[2]
CONTRACTS_PATH = ROOT / "docs/_meta/contracts.yml"
TERMINOLOGY_PATH = ROOT / "docs/_meta/terminology.yml"


class Validation:
    def __init__(self) -> None:
        self.errors: list[str] = []
        self.passed: list[str] = []

    def ok(self, message: str) -> None:
        self.passed.append(message)

    def fail(self, message: str) -> None:
        self.errors.append(message)


def load_yaml(path: Path) -> dict:
    with path.open("r", encoding="utf-8") as handle:
        value = yaml.safe_load(handle)
    if not isinstance(value, dict):
        raise ValueError(f"{path.relative_to(ROOT)} must contain a YAML mapping")
    return value


def relative(path: Path) -> str:
    return path.relative_to(ROOT).as_posix()


def markdown_files() -> list[Path]:
    files = [ROOT / "README.md", ROOT / "AGENTS.md", ROOT / "CLAUDE.md"]
    files.extend(sorted((ROOT / "docs").rglob("*.md")))
    return [path for path in files if path.is_file()]


def extract_contract_block(path: Path, name: str) -> str:
    text = path.read_text(encoding="utf-8")
    pattern = re.compile(
        rf"<!--\s*contract:{re.escape(name)}:start\s*-->(.*?)"
        rf"<!--\s*contract:{re.escape(name)}:end\s*-->",
        re.DOTALL,
    )
    match = pattern.search(text)
    if match is None:
        raise ValueError(f"{relative(path)} is missing contract block {name}")
    return match.group(1)


def check_contract_sources(validation: Validation, contracts: dict) -> None:
    missing: list[str] = []
    for doc_name, spec in contracts.get("documents", {}).items():
        doc_path = ROOT / doc_name
        if not doc_path.is_file():
            missing.append(doc_name)
            continue
        for source in spec.get("sources", []):
            source_path = ROOT / source
            if not source_path.exists():
                missing.append(f"{doc_name} -> {source}")
    if missing:
        validation.fail("Missing contract documents or sources: " + ", ".join(missing))
    else:
        validation.ok("Contract documents and truth sources exist")


def check_gameplay_tags(validation: Validation) -> None:
    source = (ROOT / "Source/ActionDemo/Core/Tags/ADGameplayTags.cpp").read_text(encoding="utf-8")
    source_tags = set(
        re.findall(r'UE_DEFINE_GAMEPLAY_TAG\s*\([^,]+,\s*"([A-Za-z0-9.]+)"\s*\)', source)
    )
    block = extract_contract_block(ROOT / "docs/reference/gameplay-tags.md", "gameplay-tags")
    documented_tags = set(re.findall(r"`([A-Za-z][A-Za-z0-9]*(?:\.[A-Za-z0-9]+)+)`", block))
    missing = sorted(source_tags - documented_tags)
    extra = sorted(documented_tags - source_tags)
    if missing or extra:
        validation.fail(f"GameplayTag mismatch; missing={missing}, extra={extra}")
    else:
        validation.ok(f"GameplayTag reference matches {len(source_tags)} native tags")


def check_automation_tests(validation: Validation) -> None:
    test_sources = sorted((ROOT / "Source").glob("**/Tests/*.cpp"))
    source = "\n".join(path.read_text(encoding="utf-8") for path in test_sources)
    source_tests = set(re.findall(r'"(ActionDemo\.[A-Za-z0-9_.]+)"', source))
    block = extract_contract_block(ROOT / "docs/reference/testing.md", "automation-tests")
    documented_tests = set(re.findall(r"`(ActionDemo\.[A-Za-z0-9_.]+)`", block))
    missing = sorted(source_tests - documented_tests)
    extra = sorted(documented_tests - source_tests)
    if missing or extra:
        validation.fail(f"Automation test mismatch; missing={missing}, extra={extra}")
    else:
        validation.ok(f"Testing reference matches {len(source_tests)} automation tests")


def check_adr_index(validation: Validation) -> None:
    decision_dir = ROOT / "docs/decisions"
    adr_files = {path.name for path in decision_dir.glob("[0-9][0-9][0-9][0-9]-*.md")}
    index = (decision_dir / "README.md").read_text(encoding="utf-8")
    indexed_files = set(re.findall(r"\((\d{4}-[^)]+\.md)\)", index))
    missing = sorted(adr_files - indexed_files)
    extra = sorted(indexed_files - adr_files)
    if missing or extra:
        validation.fail(f"ADR index mismatch; missing={missing}, extra={extra}")
    else:
        validation.ok(f"ADR index matches {len(adr_files)} records")


def check_critical_assets(validation: Validation, contracts: dict) -> None:
    missing = [path for path in contracts.get("critical_asset_paths", []) if not (ROOT / path).is_file()]
    if missing:
        validation.fail("Missing critical asset paths: " + ", ".join(missing))
    else:
        validation.ok(f"All {len(contracts.get('critical_asset_paths', []))} critical asset paths exist")


def run_git(*args: str) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", *args],
        cwd=ROOT,
        check=False,
        capture_output=True,
        text=True,
        encoding="utf-8",
    )


def check_lfs(validation: Validation) -> None:
    tracked_result = run_git("ls-files", "Content/ActionDemo")
    lfs_result = run_git("lfs", "ls-files", "-n")
    if tracked_result.returncode != 0 or lfs_result.returncode != 0:
        validation.fail("Git or Git LFS is unavailable; cannot verify asset tracking")
        return
    tracked_assets = {
        line.strip().replace("\\", "/")
        for line in tracked_result.stdout.splitlines()
        if Path(line.strip()).suffix.lower() in {".uasset", ".umap"}
    }
    lfs_assets = {line.strip().replace("\\", "/") for line in lfs_result.stdout.splitlines()}
    missing = sorted(tracked_assets - lfs_assets)
    if missing:
        validation.fail("Tracked UE assets missing from Git LFS: " + ", ".join(missing[:20]))
    else:
        validation.ok(f"All {len(tracked_assets)} tracked ActionDemo assets use Git LFS")


LINK_PATTERN = re.compile(r"(?<!!)\[[^\]]*\]\(([^)]+)\)")


def check_local_links(validation: Validation) -> None:
    broken: list[str] = []
    for doc in markdown_files():
        text = doc.read_text(encoding="utf-8")
        for target in LINK_PATTERN.findall(text):
            target = target.strip()
            if target.startswith("<") and target.endswith(">"):
                target = target[1:-1]
            if re.match(r"^(?:https?://|mailto:|#)", target):
                continue
            path_part = unquote(target.split("#", 1)[0])
            if not path_part:
                continue
            candidate = (doc.parent / path_part).resolve()
            if not candidate.exists():
                broken.append(f"{relative(doc)} -> {target}")
    if broken:
        validation.fail("Broken local Markdown links: " + "; ".join(broken))
    else:
        validation.ok(f"Local links resolve across {len(markdown_files())} Markdown files")


def matches_any(path: str, patterns: list[str]) -> bool:
    return any(fnmatch.fnmatch(path, pattern) for pattern in patterns)


def check_status_scope(validation: Validation, terminology: dict) -> None:
    terms = terminology.get("status_terms", [])
    locations = terminology.get("status_locations", [])
    violations: list[str] = []
    for doc in markdown_files():
        doc_name = relative(doc)
        for line_number, line in enumerate(doc.read_text(encoding="utf-8").splitlines(), start=1):
            found = [term for term in terms if term in line]
            if not found:
                continue
            if not matches_any(doc_name, locations):
                violations.append(f"{doc_name}:{line_number} ({', '.join(found)})")
            elif doc_name.startswith("docs/reference/") and not line.lstrip().startswith("|"):
                violations.append(f"{doc_name}:{line_number} status outside reference table")
    if violations:
        validation.fail("Status terms outside allowed locations: " + "; ".join(violations))
    else:
        validation.ok("Status vocabulary is scoped to roadmap and reference tables")


def check_legacy_names(validation: Validation, terminology: dict) -> None:
    names = terminology.get("legacy_doc_names", [])
    locations = terminology.get("legacy_name_locations", [])
    violations: list[str] = []
    for doc in markdown_files():
        doc_name = relative(doc)
        if matches_any(doc_name, locations):
            continue
        text = doc.read_text(encoding="utf-8")
        for name in names:
            if name in text:
                violations.append(f"{doc_name} -> {name}")
    if violations:
        validation.fail("Legacy documentation names escaped historical ADR: " + "; ".join(violations))
    else:
        validation.ok("Legacy documentation names are confined to their historical ADR")


def check_data_validation_log(validation: Validation, contracts: dict, log_path: Path) -> None:
    if not log_path.is_file():
        validation.fail(f"DataValidation log does not exist: {log_path}")
        return

    text = log_path.read_text(encoding="utf-8", errors="replace").replace("\\", "/")
    if re.search(r"AssetCheck:\s*Error:", text):
        validation.fail(f"DataValidation contains AssetCheck errors: {log_path}")
        return

    warning_lines = {
        line[line.find("AssetCheck: Warning:") :].strip()
        for line in text.splitlines()
        if "AssetCheck: Warning:" in line
    }
    allowlist = contracts.get("data_validation_warning_allowlist", [])
    unknown = [
        line
        for line in sorted(warning_lines)
        if not any(rule["asset"] in line and rule["contains"] in line for rule in allowlist)
    ]
    missing = [
        rule["asset"]
        for rule in allowlist
        if not any(rule["asset"] in line and rule["contains"] in line for line in warning_lines)
    ]
    if unknown or missing:
        validation.fail(f"DataValidation warning allowlist mismatch; unknown={unknown}, missing={missing}")
    else:
        validation.ok(f"DataValidation completed with {len(warning_lines)} allowlisted warnings and no errors")


def execute(group: str, data_validation_log: Path | None = None) -> Validation:
    validation = Validation()
    contracts = load_yaml(CONTRACTS_PATH)
    terminology = load_yaml(TERMINOLOGY_PATH)

    if group in {"all", "contracts"}:
        check_contract_sources(validation, contracts)
        check_local_links(validation)
        check_status_scope(validation, terminology)
        check_legacy_names(validation, terminology)

    if group in {"all", "references"}:
        check_gameplay_tags(validation)
        check_automation_tests(validation)
        check_adr_index(validation)
        check_critical_assets(validation, contracts)
        check_lfs(validation)

    if group == "data-validation":
        if data_validation_log is None:
            validation.fail("--data-validation-log is required for the data-validation group")
        else:
            check_data_validation_log(validation, contracts, data_validation_log)

    return validation


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--group",
        choices=["all", "contracts", "references", "data-validation"],
        default="all",
    )
    parser.add_argument("--data-validation-log", type=Path)
    args = parser.parse_args()

    try:
        validation = execute(args.group, args.data_validation_log)
    except Exception as exc:  # Report configuration failures as validation failures.
        print(f"[FAIL] Documentation verifier crashed: {exc}", file=sys.stderr)
        return 1

    for message in validation.passed:
        print(f"[PASS] {message}")
    for message in validation.errors:
        print(f"[FAIL] {message}", file=sys.stderr)
    print(f"Documentation checks: {len(validation.passed)} passed, {len(validation.errors)} failed")
    return 1 if validation.errors else 0


if __name__ == "__main__":
    raise SystemExit(main())
