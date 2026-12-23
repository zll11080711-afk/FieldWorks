# 货物电磁弹射系统 / Electromagnetic Cargo Launcher

[在 FICSIT 安装 · Install on FICSIT](https://ficsit.app/mod/FieldWorks) · [v0.3.1 发布记录 · Release notes](https://ficsit.app/mod/FieldWorks/version/Q6dwjbWQKkH2H) · [MIT](LICENSE)

把固体、液体或气体送进打包站，封好的货箱由传送带送到双管电磁炮，再由接收站捕获、自动解包并输出。物流模式可以按库存补货。抛射模式会永久丢弃已点火的货箱。

Pack solids, liquids or gases, belt the sealed crates to a twin-barrel launcher and let the receiver catch, unpack and sort the cargo. Logistics mode can replenish stock targets. Ejection mode permanently discards fired crates.

## 版本 / Release

| 项目 / Item | 值 / Value |
| --- | --- |
| Mod Reference | `FieldWorks` |
| 发布版本 / Version | 0.3.1 |
| 发布包平台 / Shipped targets | Steam · Epic |
| 实机验证 / Playtested | Steam Windows · CL 588266 · SML 3.12.1 · 单人 / Single-player |

## 源码导览 / Code map

- [`FWPackage.cpp`](Source/FieldWorks/Private/FWPackage.cpp) — 打包与货箱 / Packing and crates
- [`FWRequests.cpp`](Source/FieldWorks/Private/FWRequests.cpp) — 库存缺口和预约 / Demand and reservations
- [`FWNetwork.cpp`](Source/FieldWorks/Private/FWNetwork.cpp) — 调度与运输 / Dispatch and transport
- [`FWTerminal.cpp`](Source/FieldWorks/Private/FWTerminal.cpp) — 建筑运行逻辑 / Station behavior
- [`FieldWorks.Build.cs`](Source/FieldWorks/FieldWorks.Build.cs) — 编译依赖 / Module dependencies

## 资源范围 / Assets

仓库只含原生代码和插件清单。完整运行时需要单独的模型、材质、图标或音频。参见[资源路径清单](ASSETS.md)。游玩请通过上方的 FICSIT 链接安装对应版本。

The native module can be compiled separately. The [asset inventory](ASSETS.md) lists the content omitted from this repository. Use the FICSIT release to play with the complete assets.

## 编译原生模块 / Build the native module

按照[开发环境指南](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html)准备与目标游戏版本匹配的 CSS Unreal Engine 和 SML 工程。本次使用 SML 3.12.1。将仓库放在 SML 工程之外，避免重复加载同名插件。

Use the [modding setup guide](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html) to prepare a matching CSS Unreal Engine and SML starter project. Keep this checkout outside the starter project and avoid duplicate copies of the plugin.

在仓库根目录运行 PowerShell。将前两行改为本机安装路径。  
In PowerShell, set the first two paths for your machine and run from the repository root.

```powershell
$Engine = 'C:/dev/UnrealEngine-CSS/Engine'
$Project = 'C:/dev/SatisfactoryModLoader/FactoryGame.uproject'
$Plugin = (Resolve-Path './FieldWorks.uplugin').Path
$Target = 'FactoryGameSteam'
& "$Engine/Build/BatchFiles/Build.bat" $Target Win64 Shipping "-Project=$Project" "-Plugin=$Plugin" "-Module=FieldWorks" -BuildPluginAsLocal -NoUBTMakefiles -NoHotReloadFromIDE -WaitMutex -NoUBA
if ($LASTEXITCODE) { throw "Build failed ($LASTEXITCODE)" }
```

Epic 的编译目标为 `FactoryGameEGS`。生成的模块在 `Binaries/Win64/` 下。编译结果与上表的发行及实机验证范围分开记录。

Set `$Target` to `FactoryGameEGS` to compile the Epic module. Look for build output under `Binaries/Win64/`. The table above records the original distribution and playtest coverage.

## 许可 / License

本仓库的原创代码使用 [MIT 许可证](LICENSE)。游戏、引擎和外部依赖各自遵循原有许可。

Original source code in this repository is available under the [MIT License](LICENSE). Satisfactory, the engine and external dependencies retain their respective licenses.
