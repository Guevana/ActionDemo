"""文档检查器的隔离回归测试，不修改仓库文档或 UE 资产。"""

import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import verify_docs


class DocumentationChecksTests(unittest.TestCase):
    def test_prose_is_allowed_but_broken_links_are_rejected(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "docs/guides").mkdir(parents=True)
            doc = root / "docs/guides/example.md"
            doc.write_text("待验证的行为不能标为已验收。旧 ProjectWiki.md 已废弃。\n", encoding="utf-8")
            with patch.object(verify_docs, "ROOT", root), patch.object(
                verify_docs, "load_yaml", return_value={}
            ):
                self.assertEqual(verify_docs.execute("contracts").errors, [])
                doc.write_text("[不存在的来源](missing.md)\n", encoding="utf-8")
                result = verify_docs.execute("contracts")
                self.assertTrue(any("Broken local Markdown links" in error for error in result.errors))

    def test_warning_allowlist_is_an_upper_bound(self):
        contracts = {
            "data_validation_warning_allowlist": [
                {"asset": "Content/ActionDemo/Known.uasset", "contains": "未配置任何取消规则"}
            ]
        }
        cases = [
            ("Log: Validation completed\n", True),
            ("AssetCheck: Warning: Content/ActionDemo/Known.uasset 未配置任何取消规则\n", True),
            ("AssetCheck: Warning: Content/ActionDemo/Other.uasset 未配置任何取消规则\n", False),
            ("AssetCheck: Warning: Content/ActionDemo/Known.uasset 未知问题\n", False),
            ("AssetCheck: Error: 加载失败\n", False),
        ]
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "validation.log"
            for content, should_pass in cases:
                with self.subTest(content=content):
                    log.write_text(content, encoding="utf-8")
                    result = verify_docs.Validation()
                    verify_docs.check_data_validation_log(result, contracts, log)
                    self.assertEqual(not result.errors, should_pass)


if __name__ == "__main__":
    unittest.main()
