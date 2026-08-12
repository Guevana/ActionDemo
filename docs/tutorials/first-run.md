# 首次运行 ActionDemo

本教程从干净克隆开始，目标是完成 Editor 编译、打开验证地图并进入一次 PIE。

## 1. 准备环境

- Windows 开发环境与 UE 5.8 C++ 编译工具链。
- Unreal Engine 5.8；项目常用安装位置为 `E:\UE_5.8`。
- Git 与 Git LFS。
- Rider 或 Visual Studio；仓库包含可直接打开的解决方案文件。

引擎不在默认路径时先定位本机安装，后续命令中的路径全部替换为真实位置。

## 2. 获取资产

```powershell
git lfs install
git lfs pull
git lfs ls-files
```

确认 `Content/ActionDemo` 下的 `.uasset/.umap` 不是 LFS 指针文本。

## 3. 编译 Editor

在仓库根目录运行：

```powershell
& "E:\UE_5.8\Engine\Build\BatchFiles\Build.bat" ActionDemoEditor Win64 Development "$PWD\ActionDemo.uproject" -WaitMutex
```

通过标准是命令成功退出且没有编译错误。RiderLink 占用导致冲突时，按 [故障排查](../guides/troubleshooting.md) 处理。

## 4. 打开项目

启动 UE 5.8 并打开 `ActionDemo.uproject`。在内容浏览器中打开：

```text
/Game/ActionDemo/Maps/DevelopMap_1
```

首次加载需要构建派生数据，耗时较长属于正常现象。

## 5. PIE 冒烟

进入 PIE，至少确认：

1. Feixue 正常生成且能够移动、转向。
2. 轻攻击能够进入连段链路。
3. 锁敌能够选择目标并改变角色控制。
4. 敌人能够感知、追击和攻击。
5. 输出日志没有新增 Error 或 ensure。

更完整的战斗回归使用 `/Game/ActionDemo/Maps/CombatTestMap`，验收项见 [构建与验收](../guides/build-and-verify.md)。

## 6. 验证文档工具

```powershell
python -m pip install -r Tools/Docs/requirements.lock
npm ci
.\Scripts\Docs\Verify-Docs.ps1 -Mode Fast
```

命令应完成 Markdown、导航、链接和项目事实契约检查。若失败，先查 [故障排查](../guides/troubleshooting.md)。
