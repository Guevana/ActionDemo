"""文档检查器的隔离回归测试，不修改仓库文档或 UE 资产。"""

from subprocess import CompletedProcess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import verify_docs


class DocumentationChecksTests(unittest.TestCase):
    def test_file_server_config_cannot_reintroduce_a_token(self):
        section = "[/Script/AndroidFileServerEditor.AndroidFileServerRuntimeSettings]\n"
        flags = ("bEnablePlugin=False\nbAllowNetworkConnection=False\n"
                 "bIncludeInShipping=False\nbAllowExternalStartInShipping=False\n")
        with tempfile.TemporaryDirectory() as directory, patch.object(verify_docs, "ROOT", Path(directory)):
            config = Path(directory) / "Config"
            config.mkdir()
            for token, valid in [("SecurityToken=", True), ("", False),
                                 ("SecurityToken=[AUTO]", False), ("securitytoken=secret-test", False)]:
                (config / "DefaultEngine.ini").write_text(section + flags + token, encoding="utf-8")
                result = verify_docs.Validation()
                verify_docs.check_android_file_server(result)
                self.assertEqual(not result.errors, valid)
                self.assertNotIn("secret-test", str(result.errors))
            (config / "DefaultEngine.ini").write_text(section + flags + "SecurityToken=", encoding="utf-8")
            (config / "AndroidEngine.ini").write_text(section + "bEnablePlugin=True", encoding="utf-8")
            result = verify_docs.Validation()
            verify_docs.check_android_file_server(result)
            self.assertTrue(result.errors)

    def test_platform_and_ini_commands_cannot_override_file_server_settings(self):
        section = "[/Script/AndroidFileServerEditor.AndroidFileServerRuntimeSettings]\n"
        safe = (section + "bEnablePlugin=False\nbAllowNetworkConnection=False\nSecurityToken=\n"
                "bIncludeInShipping=False\nbAllowExternalStartInShipping=False\n")
        with tempfile.TemporaryDirectory() as directory, patch.object(verify_docs, "ROOT", Path(directory)):
            root = Path(directory)
            (root / "Config").mkdir()
            (root / "Config/DefaultEngine.ini").write_text(safe, encoding="utf-8")
            for name, override, valid in [
                ("Config/Android/AndroidEngine.ini", ";+SecurityToken=secret-test", True),
                ("Config/Android/AndroidEngine.ini", "+SecurityToken=secret-test", False),
                ("Config/Android/AndroidEngine.ini", "~.SecurityToken=secret-test", False),
                ("Config/Android/AndroidEngine.ini", "!SecurityToken=ClearArray", False),
                ("Config/Android/AndroidEngine.ini", "[incomplete\nbEnablePlugin=True", False),
                ("Platforms/Android/Config/AndroidEngine.ini", "bEnablePlugin=True", False),
                ("Platforms/Android/Config/androidengine.ini", "SecurityToken=secret-test", False),
                ("Platforms/Android/Config/AndroidEngine.ini", "bAllowNetworkConnection=False", True),
            ]:
                with self.subTest(file=name, key=override.split("=")[0]):
                    path = root / name
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_text(section + override, encoding="utf-8-sig")
                    result = verify_docs.Validation()
                    verify_docs.check_android_file_server(result)
                    path.unlink()
                    self.assertNotIn("secret-test", str(result.errors))
                    self.assertEqual(not result.errors, valid)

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

    def test_lfs_covers_project_and_vendor_packages(self):
        project = "Content/ActionDemo/Map.umap\n"
        vendor = "Content/Vendor/Asset.uasset\n"
        pipeline = "Build/Windows/PipelineCaches/ActionDemo_PCD3D_SM6.spc\n"
        for tracked, lfs, valid in [(project + vendor, project + vendor, True),
                                    (project + vendor, project, False), ("", "", False),
                                    (project + pipeline, project + pipeline, True),
                                    (project + pipeline, project, False), (pipeline, pipeline, False)]:
            attributes = "".join(f"{name}\0filter\0lfs\0" for name in sorted(tracked.splitlines()))
            responses = [CompletedProcess([], 0, stdout=content)
                         for content in (tracked.replace("\n", "\0"), "", lfs, attributes)]
            with self.subTest(lfs=lfs), patch.object(verify_docs, "run_git", side_effect=responses) as git:
                result = verify_docs.Validation()
                verify_docs.check_lfs(result)
                self.assertIn("Content", git.call_args_list[0].args)
                self.assertIn("Build/Windows/PipelineCaches", git.call_args_list[0].args)
                self.assertEqual(not result.errors, valid)

    def test_worktree_assets_require_lfs_attributes_before_staging(self):
        tracked = "Content/ActionDemo/Map.umap"
        new = ["Content/Vendor/刀 光.uasset", "Build/Windows/PipelineCaches/ActionDemo_PCD3D_SM6.spc"]
        assets = [tracked, *new]
        for missing in [None, *assets]:
            def git(*args, **kwargs):
                if "check-attr" in args:
                    self.assertEqual(set(kwargs["stdin"].rstrip("\0").split("\0")), set(assets))
                    text = "".join(f"{name}\0filter\0{'unset' if name == missing else 'lfs'}\0"
                                   for name in sorted(assets))
                elif "--others" in args:
                    self.assertIn("--exclude-standard", args)
                    text = "\0".join([*new, "Content/README.md", ""])
                elif "lfs" in args:
                    text = tracked + "\n"
                else:
                    text = tracked + ("\0" if "-z" in args else "\n")
                return CompletedProcess([], 0, stdout=text)

            with self.subTest(missing=missing), patch.object(verify_docs, "run_git", side_effect=git):
                result = verify_docs.Validation()
                verify_docs.check_lfs(result)
                self.assertEqual(not result.errors, missing is None)
                if missing:
                    self.assertIn(missing, str(result.errors))

    def test_project_load_warnings_ignore_localization_and_summary_order(self):
        summary = "LogInit: Display: Success - 0 error(s), 0 warning(s)\n"
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "review.log"
            for message, accepted in [
                ('LogUObjectGlobals: Warning: 未找到Object“Class /Game/ActionDemo/BP_Enemy.BP_Enemy_C”', False),
                ("LogStreaming: Warning: Couldn't find file for package /Game/ThirdParty/Effect", False),
                (r"LogLinker: Warning: [AssetLog] D:\Demo\Content\ActionDemo\GA_Hit.uasset: missing import", False),
                ("LogLinker: Warning: Unable to load /Script/ActionDemo.ADCharacterBase", False),
                ("LogLinker: Display: Loaded /Game/ActionDemo/Map", True),
                ("LogEnhancedInput: Warning: ActionBinding /Game/ActionDemo/IA_Move", True),
                ("LogStreaming: Warning: Optional host file\nLogTemp: Display: /Game/ActionDemo/Valid", True),
            ]:
                with self.subTest(message=message):
                    path.write_text(summary + message + "\n", encoding="utf-8")
                    result = verify_docs.Validation()
                    self.assertEqual(verify_docs.read_unreal_log(result, path) is not None, accepted)
                    self.assertEqual(not result.errors, accepted)

    def test_packaged_game_must_load_the_requested_map_without_ensures(self):
        level = "/Game/ActionDemo/Maps/DevlopMap_2"
        clean = ("LogPakFile: Display: Mounted Pak file 'ActionDemo-Windows.pak'\n"
                 "LogInit: Build Configuration: Development\n"
                 "LogRHI: RHI D3D11 with Feature Level SM5 is supported and will be used.\n"
                 f"LogWorld: Bringing World {level}.DevlopMap_2 up for play (max tick rate 0)\n"
                 "LogInit: Display: Engine is initialized. Leaving FEngineLoop::Init()\n"
                 "LogExit: Exiting.\n")
        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "game.log"
            for log, valid in (
                (clean, True),
                (clean.replace("DevlopMap_2", "EmptyMap"), False),
                (clean.replace("LogExit: Exiting.", ""), False),
                (clean.replace("Mounted Pak file", ""), False),
                (clean.replace("ActionDemo-Windows.pak", "OtherGame-Windows.pak"), False),
                (clean.replace("LogRHI:", "LogOther:"), False),
                (clean + "LogRHI:\tWarning: unrelated\n", False),
                ("LogExit: Exiting.\n" + clean.replace("LogExit: Exiting.", ""), False),
                ("LogOutputDevice: Error: Ensure condition failed: AssetBaseClassLoaded\n" + clean, False),
                (clean + "LogUObjectGlobals: Warning: Failed to find object\n", False),
            ):
                with self.subTest(log=log):
                    path.write_text(log, encoding="utf-8")
                    result = verify_docs.Validation()
                    verify_docs.check_packaged_log(result, path, level)
                    self.assertEqual(not result.errors, valid)

    def test_packaged_game_requires_the_process_result_even_if_the_log_closed_cleanly(self):
        level = "/Game/ActionDemo/Maps/CombatTestMap"
        clean = ("LogPakFile: Display: Mounted Pak file 'ActionDemo-Windows.pak'\n"
                 "LogInit: Build Configuration: Development\n"
                 "LogRHI: RHI D3D11 with Feature Level SM5 is supported and will be used.\n"
                 f"LogWorld: Bringing World {level}.CombatTestMap up for play\n"
                 "LogInit: Display: Engine is initialized.\n"
                 "LogExit: Exiting.\n")
        with tempfile.TemporaryDirectory() as directory, patch.object(verify_docs, "load_yaml", return_value={}):
            path = Path(directory) / "game.log"
            path.write_text(clean, encoding="utf-8")
            for code in (None, 777003, -1073741819, 0):
                with self.subTest(exit_code=code):
                    result = verify_docs.execute("packaged", game_log=path, expected_map=level, game_exit_code=code)
                    self.assertEqual(not result.errors, code == 0)
                    if code is not None and code != 0:
                        self.assertIn(str(code), str(result.errors))

    def test_only_matching_successful_pipeline_cache_completion_is_accepted(self):
        rhi = "LogRHI: RHI D3D12 with Feature Level SM6 is supported and will be used.\n"
        opened = ("LogRHI: Opened FPipelineCacheFile: ../../../ActionDemo/Content/PipelineCaches/Windows/"
                  "ActionDemo_PCD3D_SM6.stable.upipelinecache (GUID: 1234) with 307 entries.\n")
        started = ("LogRHI: Display: FShaderPipelineCache starting pipeline cache 'ActionDemo' and enqueued "
                   "307 tasks for precompile. (cache contains 307, 307 eligible, 0 had missing shaders. "
                   "0 already compiled). BatchSize 500 and BatchTime 16.000000.\n")
        completed = ("[2026.12.19-23.26.45:655][  0]LogRHI: Warning: FShaderPipelineCache ActionDemo "
                     "completed 307 tasks in 0.06s (0.03s wall time since intial open).\n")
        clean = rhi + opened + started + completed
        self.assertTrue(verify_docs.packaged_pipeline_log_is_clean(clean))
        dx11 = rhi.replace("D3D12", "D3D11").replace("SM6", "SM5")
        self.assertTrue(verify_docs.packaged_pipeline_log_is_clean(dx11))
        self.assertTrue(verify_docs.packaged_pipeline_log_is_clean(rhi + clean))
        self.assertTrue(verify_docs.packaged_pipeline_log_is_clean(dx11 + opened.replace("SM6", "SM5")
                                                                   + started + completed))
        for bad in ("", rhi, clean + dx11, opened + started, clean + started, clean + opened,
                    dx11 + started, dx11 + opened.replace("SM6", "SM5"), dx11 + opened + started + completed,
                    clean.replace(opened, ""), clean.replace(started, ""), clean.replace(completed, ""),
                    clean.replace("0 had missing", "1 had missing"), clean.replace("with 307", "with 306"),
                    clean.replace("307 eligible", "305 eligible"),
                    clean.replace("307 eligible", "310 eligible"),
                    clean.replace("with 307", "with 306").replace("contains 307", "contains 306"),
                    clean.replace("completed 307", "completed 306"), clean.replace("307", "0"),
                    rhi + opened + completed + started, clean + completed, clean + "LogRHI: Warning: unrelated\n",
                    clean.replace("open).", "open). Failed.\n"), completed):
            with self.subTest(log=bad):
                self.assertFalse(verify_docs.packaged_pipeline_log_is_clean(bad))

    def test_blueprint_log_requires_clean_summary_and_exit(self):
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "blueprints.log"
            compilation = "Compiling Completed with 0 errors and 0 warnings and 0 blueprints that failed to load.\n"
            summary = compilation + "LogInit: Display: Success - 0 error(s), 0 warning(s)\n"
            end = "LogExit: Exiting.\n"
            for content, valid in [
                (summary + end, True), (summary, False), (end, False),
                (summary.replace("0 warnings", "1 warnings") + end, False),
                (compilation + end, False), (end + summary, False),
                (summary.replace("0 warning(s)", "1 warning(s)") + end, False),
                (summary + "LogRHI: Warning: unexpected\n" + end, False),
                (summary + "LoadErrors: Warning: late load failure\n" + end, False),
                ("LogOutputDevice: Warning: Ensure condition failed\n" + summary + end, False),
                ("Invalid GameplayAttribute\n" + summary + end, False),
            ]:
                with self.subTest(content=content):
                    log.write_text(content, encoding="utf-8")
                    result = verify_docs.Validation()
                    verify_docs.check_blueprint_log(result, log)
                    self.assertEqual(not result.errors, valid)

    def test_automation_log_requires_complete_clean_results(self):
        with tempfile.TemporaryDirectory() as directory, patch.object(verify_docs, "ROOT", Path(directory)):
            tests = Path(directory) / "Source/Example/Tests"
            tests.mkdir(parents=True)
            (tests / "Sample.cpp").write_text(
                'IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTest, "ActionDemo.Sample", Flags)\n'
                'IMPLEMENT_SIMPLE_AUTOMATION_TEST(\nFTestPIE, "ActionDemo.PIE", Flags | EFlags::NonNullRHI)',
                encoding="utf-8",
            )
            log = Path(directory) / "automation.log"
            normal = "Test Completed. Result={Success} Name={Sample} Path={ActionDemo.Sample}\n"
            pie = normal.replace("Sample", "PIE")
            done = "**** TEST COMPLETE. EXIT CODE: 0 ****\n"
            for content, real_rhi, valid in [
                (normal + done, False, True), (normal + pie + done, True, True),
                (normal + done, True, False), (done, False, False), (normal, False, False),
                (normal + normal + done, False, False), (normal.replace("Success", "Fail") + done, False, False),
                ("LogAutomationTest: Error: failure\n" + normal + done, False, False),
                ("Hit sampling clamped.\n" + normal + done, False, False),
                (normal + done + "LoadErrors: Warning: invalid reference\n", False, False),
                (normal + done + done.replace("0", "-1"), False, False),
                (done + normal, False, False),
                (normal + done + "LogRHI: Warning: late failure\n", False, False),
                (normal + done + "LogAutomationTest:\tWarning: unrelated\n", False, False),
                ("LogEnhancedInput: Warning: ActionBinding IA_Move\n" + normal + done, False, True),
                ("LogEnhancedInput: Error: ActionBinding IA_Move\n" + normal + done, False, False),
                ("LogAutomationCommandLine: Shutting down. GIsCriticalError=1\n" + normal + done, False, False),
            ]:
                with self.subTest(content=content, real_rhi=real_rhi):
                    log.write_text(content, encoding="utf-8")
                    result = verify_docs.Validation()
                    verify_docs.check_automation_log(result, log, real_rhi)
                    self.assertEqual(not result.errors, valid)

    def test_warning_allowlist_is_an_upper_bound(self):
        contracts = {
            "data_validation_warning_allowlist": [
                {"asset": "Content/ActionDemo/Known.uasset", "contains": "未配置任何取消规则"}
            ]
        }
        cases = [
            ("", True),
            ("LoadErrors: Warning: 关卡 Actor 加载失败\n", False),
            ("LogBlueprint: Error: 蓝图编译失败\n", False),
            ("AssetCheck: Warning: Content/ActionDemo/Known.uasset 未配置任何取消规则\n", True),
            ("AssetCheck: Warning: Content/ActionDemo/Other.uasset 未配置任何取消规则\n", False),
            ("AssetCheck: Warning: Content/ActionDemo/Known.uasset 未知问题\n", False),
            ("AssetCheck: Error: 加载失败\n", False),
            ("LogTemp: Warning: Content/ActionDemo/Known.uasset 未配置任何取消规则\n", False),
            ("LogTemp: Warning: unexpected\n", False),
            ("LogEnhancedInput: Warning: ActionBinding IA_Move\n", False),
            ("LogInit: Display: AssetCheck: Warning: Content/ActionDemo/Known.uasset 未配置任何取消规则\n", True),
        ]
        with tempfile.TemporaryDirectory() as directory:
            log = Path(directory) / "validation.log"
            begin = "LogContentValidation: Display: Starting to validate 2 assets\n"
            summary = "LogInit: Display: Success - 0 error(s), 0 warning(s)\n"
            end = "LogExit: Exiting.\n"
            logs = [(begin + summary + content + end, valid) for content, valid in cases]
            known = "AssetCheck: Warning: Content/ActionDemo/Known.uasset 未配置任何取消规则\n"
            repeated = begin + known + "LogInit: Display: " + known
            logs += [(repeated + summary.replace("0 warning", "1 warning") + end, True),
                     (repeated + summary.replace("0 warning", "5 warning") + end, False),
                     (begin + summary.replace("0 warning", "1 warning") + end, False),
                     (end + begin + summary, False), (summary + begin + end, False),
                     ("", False), (summary + end, False), (begin + summary, False),
                     (begin.replace("2 assets", "0 assets") + summary + end, False)]
            for content, should_pass in logs:
                with self.subTest(content=content):
                    log.write_text(content, encoding="utf-8")
                    result = verify_docs.Validation()
                    verify_docs.check_data_validation_log(result, contracts, log)
                    self.assertEqual(not result.errors, should_pass)


if __name__ == "__main__":
    unittest.main()
