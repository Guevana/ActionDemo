# 故障排查

## 找不到 UE 5.8

不要继续使用文档中的示例路径。先定位本机 `UE_5.8`，再把 `Build.bat` 与 `UnrealEditor-Cmd.exe` 路径传给命令；Full 验证支持 `-EngineRoot` 参数。

## RiderLink 或热重载冲突

关闭编辑器后重新编译，或给 Build 命令追加：

```text
-NoHotReloadFromIDE -DisablePlugin=RiderLink
```

## 蓝图编译失败

查看 `Saved/Logs/ActionDemo.log`，优先搜索：

```text
Error:
failed to load
ensure
Invalid GameplayAttribute
```

不要只看进程退出码；按 [构建与验收](build-and-verify.md) 的通过标准检查摘要。

## 自动化测试没有退出

确认命令包含：

```text
-TestExit="Automation Test Queue Empty"
```

结果在日志中搜索 `Test Completed. Result=`。

## 文档 Fast 检查缺少依赖

```powershell
python -m pip install -r Tools/Docs/requirements.lock
npm ci
```

随后重新运行 `Verify-Docs.ps1`。Network 模式还需要安装 Lychee；Vale 属于可选的编辑期术语建议，不是 Fast 的执行步骤。Fast 检查事实清单、链接等可判定问题，不按正文关键词限制文档内容。

## UE MCP 不可用

确认编辑器打开的是本仓库项目、MCP 服务已启动且 `.mcp.json` 指向 `http://localhost:8000/mcp`。交互查询无法恢复时，使用本地文件和无头 Commandlet；资产移动仍必须等待编辑器可用。
