#!/usr/bin/env python3
"""Validate ActionDemo documentation contracts and repository facts."""

from __future__ import annotations

import argparse
import re
import subprocess
import sys
from pathlib import Path
from urllib.parse import unquote

import yaml


ROOT = Path(__file__).resolve().parents[2]
CONTRACTS_PATH = ROOT / "docs/_meta/contracts.yml"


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


def automation_tests(real_rhi: bool) -> set[str]:
    tests = set()
    for path in sorted((ROOT / "Source").glob("**/Tests/*.cpp")):
        source = path.read_text(encoding="utf-8")
        for name, flags in re.findall(
            r'IMPLEMENT_SIMPLE_AUTOMATION_TEST\s*\(\s*\w+\s*,\s*"(ActionDemo\.[\w.]+)"\s*,([^)]*)\)',
            source,
        ):
            if real_rhi or "NonNullRHI" not in flags:
                tests.add(name)
    return tests


def read_unreal_log(validation: Validation, log_path: Path) -> str | None:
    if not log_path.is_file():
        validation.fail(f"Missing Unreal log: {log_path}")
        return None
    # LoadErrors may be flushed only after the commandlet reports success.
    text = log_path.read_text(encoding="utf-8", errors="replace")
    failure = re.search(
        r"LoadErrors:\s*Warning:|:\s*(?:Error|Fatal):|Ensure condition failed|Invalid GameplayAttribute"
        # 加载器不一定产生 LoadErrors，按类别和同一行的项目路径识别，不依赖本地化文本。
        r"|(?:LogLinker|LogStreaming|LogUObjectGlobals):[ \t]*Warning:[^\r\n]*"
        r"(?:/Game/|/Script/ActionDemo(?:Editor)?\b|[\\/]Content[\\/]ActionDemo[\\/])",
        text,
    )
    if failure:
        line_number = text.count("\n", 0, failure.start()) + 1
        validation.fail(f"Unreal error or load failure at {log_path}:{line_number}")
        return None
    return text


UNREAL_WARNING = re.compile(r":[ \t]*Warning:")


def commandlet_completed(text: str, marker: str, allowed_warnings: int = 0) -> bool:
    """Verify the operation, process summary and normal shutdown in that order."""
    summaries = list(re.finditer(r"LogInit: Display: Success - 0 error\(s\), (\d+) warning\(s\)", text))
    return (len(summaries) == 1 and int(summaries[0].group(1)) <= allowed_warnings
            and text.count(marker) == 1 and text.count("LogExit: Exiting.") == 1
            and text.index(marker) < summaries[0].start() < text.index("LogExit: Exiting."))


def check_blueprint_log(validation: Validation, log_path: Path) -> None:
    text = read_unreal_log(validation, log_path)
    if text is None:
        return
    success = "Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load."
    if UNREAL_WARNING.search(text) or not commandlet_completed(text, success):
        validation.fail(f"CompileAllBlueprints did not finish cleanly: {log_path}")
    else:
        validation.ok("Blueprint compilation completed without errors, warnings or load failures")


def packaged_pipeline_log_is_clean(text: str) -> bool:
    """UE 5.8.3 logs successful FShaderPipelineCache completion at Warning level."""
    # The launcher can announce the selected RHI more than once. A missing or
    # conflicting selection must not turn an incomplete SM6 run into an SM5 pass.
    selected = set(re.findall(r"LogRHI: RHI (\w+) with Feature Level (\w+) is supported and will be used\.", text))
    sm6 = selected == {("D3D12", "SM6")}
    if not sm6 and selected != {("D3D11", "SM5")}:
        return False

    warning_count = len(UNREAL_WARNING.findall(text))
    cache_pattern = r"LogRHI: Opened FPipelineCacheFile: [^\r\n]*/ActionDemo_PCD3D_(\w+)\.stable\.upipelinecache "
    batch_prefix = "LogRHI: Display: FShaderPipelineCache starting pipeline cache 'ActionDemo'"
    cache_formats = re.findall(cache_pattern, text)
    batches = text.count(batch_prefix)
    if not sm6 and not cache_formats and not batches and not warning_count:
        return True
    if cache_formats != ["SM6" if sm6 else "SM5"] or batches != 1 or warning_count != 1:
        return False

    # Accept only the exact engine completion line, paired with a nonempty cache and matching work.
    opened = re.search(cache_pattern + r"\(GUID: [0-9A-Fa-f]+\) with ([1-9]\d*) entries\.", text)
    started = re.search(
        re.escape(batch_prefix) + r" and enqueued ([1-9]\d*) tasks for precompile\. \(cache contains (\d+), "
        r"(\d+) eligible, 0 had missing shaders\. \d+ already compiled\)\.", text
    )
    if not opened or not started:
        return False
    enqueued, total, eligible = started.groups()
    # UE filters by usage before counting eligible tasks, then removes tasks missing shaders.
    if opened.group(2) != total or enqueued != eligible or int(eligible) > int(total):
        return False
    completed = re.search(
        r"LogRHI: Warning: FShaderPipelineCache ActionDemo completed (\d+) tasks in \d+\.\d+s "
        r"\(\d+\.\d+s wall time since intial open\)\.$", text, re.MULTILINE
    )
    return bool(completed and opened.start() < started.start() < completed.start()
                and enqueued == completed.group(1))


def check_packaged_log(validation: Validation, log_path: Path, expected_map: str) -> None:
    """Win64 Development may exit with code 0 after a handled ensure or fallback map."""
    text = read_unreal_log(validation, log_path)
    if text is None:
        return
    worlds = re.findall(r"LogWorld: Bringing World (\S+) up for play", text)
    expected_world = f"{expected_map}.{expected_map.rsplit('/', 1)[-1]}"
    if not packaged_pipeline_log_is_clean(text):
        validation.fail(f"Unexpected RHI, warning or incomplete pipeline cache in packaged game: {log_path}")
        return
    mounted = re.search(r"LogPakFile: (?:Display: )?Mounted Pak file '(?:[^'\r\n]*[\\/])?ActionDemo-Windows\.pak'", text)
    world_start = text.find("LogWorld: Bringing World ")
    initialized = text.find("Engine is initialized.")
    if not (expected_map.startswith("/Game/") and worlds == [expected_world]
            and "LogInit: Build Configuration: Development" in text
            and mounted and text.count("LogExit: Exiting.") == 1
            and mounted.start() < world_start < initialized < text.index("LogExit: Exiting.")):
        validation.fail(f"Expected a clean packaged launch of {expected_map}, got worlds={worlds}: {log_path}")
    else:
        validation.ok(f"Packaged game loaded {expected_map} and exited cleanly")


def check_automation_log(validation: Validation, log_path: Path, real_rhi: bool) -> None:
    text = read_unreal_log(validation, log_path)
    if text is None:
        return
    expected = automation_tests(real_rhi)
    results = re.findall(r"Test Completed\. Result=\{([^}]+)\}.*?Path=\{(ActionDemo\.[^}]+)\}", text)
    actual = {name for _, name in results}
    if not expected or actual != expected or len(results) != len(expected):
        validation.fail(
            f"Automation coverage mismatch: missing={sorted(expected - actual)}, "
            f"extra={sorted(actual - expected)}, results={len(results)}, expected={len(expected)}"
        )
    failed = [name for result, name in results if result != "Success"]
    if failed:
        validation.fail(f"Failed automation tests: {failed}")
    # The automation runner requests process exit directly, without the commandlet LogExit marker.
    for number, line in enumerate(text.splitlines(), 1):
        warning = UNREAL_WARNING.search(line)
        if warning and not re.search(r"\bActionBinding\b", line[warning.end():]):
            validation.fail(f"Unexpected automation warning at {log_path}:{number}")
            break
    if (text.count("TEST COMPLETE. EXIT CODE:") != 1
            or text.find("TEST COMPLETE. EXIT CODE: 0 ****") <= text.rfind("Test Completed.")
            or "GIsCriticalError=1" in text or "Hit sampling clamped." in text):
        validation.fail(f"Automation did not exit cleanly or reported errors/sampling loss: {log_path}")
    if not validation.errors:
        validation.ok(f"All {len(results)} expected automation tests passed")


def check_automation_tests(validation: Validation) -> None:
    source_tests = automation_tests(real_rhi=True)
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


def run_git(*args: str, stdin: str | None = None) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        ["git", *args],
        cwd=ROOT,
        check=False,
        capture_output=True,
        input=stdin,
        text=True,
        encoding="utf-8",
    )


def check_lfs(validation: Validation) -> None:
    roots = ("Content", "Build/Windows/PipelineCaches")
    tracked = run_git("ls-files", "-z", "--", *roots)
    untracked = run_git("ls-files", "-z", "--others", "--exclude-standard", "--", *roots)
    lfs = run_git("lfs", "ls-files", "-n")
    if any(result.returncode != 0 for result in (tracked, untracked, lfs)):
        validation.fail("Git or Git LFS is unavailable; cannot verify asset tracking")
        return

    def assets(paths: str) -> set[str]:
        return {name for name in paths.split("\0") if Path(name).suffix.lower() in {".uasset", ".umap", ".spc"}}

    indexed = assets(tracked.stdout)
    added = assets(untracked.stdout)
    if not any(name.startswith("Content/") for name in indexed):
        validation.fail("Git reported no tracked UE assets under Content")
        return
    missing = sorted(indexed - set(lfs.stdout.splitlines()))
    if missing:
        validation.fail("Tracked UE assets missing from Git LFS: " + ", ".join(missing[:20]))
        return

    # LFS only lists indexed files. Check working-tree rules for new files and changed attributes too.
    names = sorted(indexed | added)
    attributes = run_git("check-attr", "-z", "--stdin", "filter", stdin="\0".join(names) + "\0")
    fields = attributes.stdout.split("\0")
    if attributes.returncode or len(fields) != 3 * len(names) + 1 or fields[-1]:
        validation.fail("Git could not report all asset filters")
        return
    missing = [name for i, name in enumerate(names) if fields[3 * i : 3 * i + 3] != [name, "filter", "lfs"]]
    if missing:
        validation.fail("UE assets missing the Git LFS filter: " + ", ".join(missing[:20]))
    else:
        validation.ok(f"Git LFS covers {len(indexed)} indexed assets and filters {len(added)} new assets")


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


def check_android_file_server(validation: Validation) -> None:
    # UE 在键缺失时用 [AUTO] 生成令牌并回写 DefaultEngine.ini，必须显式保留空键。
    section = "/script/androidfileservereditor.androidfileserverruntimesettings"
    expected = {"benableplugin": "false", "ballownetworkconnection": "false", "securitytoken": "",
                "bincludeinshipping": "false", "ballowexternalstartinshipping": "false"}
    found = set()
    roots = [ROOT / "Config", *(ROOT / "Platforms").glob("*/Config")]
    for path in (p for root in roots for p in root.rglob("*")):
        if not path.name.lower().endswith("engine.ini") or not path.is_file():
            continue
        active = False
        for line in path.read_text(encoding="utf-8-sig").splitlines():
            line = line.rstrip().lower()
            if line.startswith("[") and line.endswith("]"):
                active = line == f"[{section}]"
                continue
            if not active or "=" not in line:
                continue
            raw_key, value = (part.strip() for part in line.split("=", 1))
            # UE interprets ~ and symbolic commands before looking up the property.
            # These switches and the token require a plain scalar assignment.
            key = raw_key.lstrip("~+-.!@*^").strip()
            if key not in expected:
                continue
            if raw_key != key or value != expected[key]:
                # 不将敏感配置值写进日志。
                validation.fail(f"Unsafe Android File Server setting in {relative(path)}: {key}")
                return
            if path == ROOT / "Config/DefaultEngine.ini":
                found.add(key)
    if found != expected.keys():
        validation.fail("DefaultEngine.ini must disable Android File Server and explicitly clear SecurityToken")
    else:
        validation.ok("Android File Server disabled and SecurityToken cleared")


def check_data_validation_log(validation: Validation, contracts: dict, log_path: Path) -> None:
    text = read_unreal_log(validation, log_path)
    if text is None:
        return
    text = text.replace("\\", "/")
    start = re.search(r"LogContentValidation: Display: Starting to validate [1-9]\d* assets?\b", text)
    allowlist = contracts.get("data_validation_warning_allowlist", [])
    allowed = set()
    for number, line in enumerate(text.splitlines(), 1):
        if not UNREAL_WARNING.search(line):
            continue
        # UE may repeat the same AssetCheck warning in the final commandlet summary.
        asset = re.fullmatch(r"(?:\[[^\]]*\])*(?:LogInit: Display: )?AssetCheck:[ \t]*Warning:(.*)", line)
        if not asset or not any(rule["asset"] in asset[1] and rule["contains"] in asset[1] for rule in allowlist):
            validation.fail(f"DataValidation warning outside allowlist at {log_path}:{number}")
            return
        allowed.add(asset[1].strip())
    if not start or not commandlet_completed(text, start[0], len(allowed)):
        validation.fail(f"DataValidation log incomplete, no assets or unaccounted warnings: {log_path}")
    else:
        validation.ok(f"DataValidation completed with {len(allowed)} allowlisted warnings and no errors")


def execute(
    group: str,
    data_validation_log: Path | None = None,
    automation_log: Path | None = None,
    real_rhi: bool = False,
    blueprint_log: Path | None = None,
    game_log: Path | None = None,
    expected_map: str | None = None,
    game_exit_code: int | None = None,
) -> Validation:
    validation = Validation()
    contracts = load_yaml(CONTRACTS_PATH)

    if group in {"all", "contracts"}:
        check_contract_sources(validation, contracts)
        check_local_links(validation)

    if group in {"all", "references"}:
        check_gameplay_tags(validation)
        check_automation_tests(validation)
        check_adr_index(validation)
        check_critical_assets(validation, contracts)
        check_lfs(validation)
        check_android_file_server(validation)

    if group == "packaged":
        # The engine closes its log before static teardown. A late fault can follow "LogExit: Exiting.".
        if game_log is None or not expected_map or game_exit_code is None:
            validation.fail("--game-log, --game-exit-code and --expected-map are required for the packaged group")
        elif game_exit_code != 0:
            validation.fail(f"Packaged game exited with code {game_exit_code}: {game_log}")
        else:
            check_packaged_log(validation, game_log, expected_map)

    if group == "blueprints":
        if blueprint_log is None:
            validation.fail("--blueprint-log is required for the blueprints group")
        else:
            check_blueprint_log(validation, blueprint_log)

    if group == "automation":
        if automation_log is None:
            validation.fail("--automation-log is required for the automation group")
        else:
            check_automation_log(validation, automation_log, real_rhi)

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
        choices=["all", "contracts", "references", "blueprints", "data-validation", "automation", "packaged"],
        default="all",
    )
    parser.add_argument("--game-log", type=Path)
    parser.add_argument("--game-exit-code", type=int)
    parser.add_argument("--expected-map")
    parser.add_argument("--blueprint-log", type=Path)
    parser.add_argument("--data-validation-log", type=Path)
    parser.add_argument("--automation-log", type=Path)
    parser.add_argument("--real-rhi", action="store_true")
    args = parser.parse_args()

    try:
        validation = execute(**vars(args))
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
