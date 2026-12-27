# 货物电磁弹射系统 / Electromagnetic Cargo Launcher

[`v0.5.0-preview.1`](https://github.com/zll11080711-afk/FieldWorks/tree/v0.5.0-preview.1) · [与 v0.3.1 比较 / Compare](https://github.com/zll11080711-afk/FieldWorks/compare/v0.3.1...v0.5.0-preview.1) · [插件清单 / Descriptor](FieldWorks.uplugin) · [MIT](LICENSE) · [FICSIT](https://ficsit.app/mod/FieldWorks)

打包站把 50 件同类固体或 25 m³ 液体、气体封成一箱。传送带把货箱送到双管电磁炮，接收站在空中捕获货箱、自动解包并分路输出。

Pack 50 identical items or 25 m³ of liquid or gas into a crate. Belt it to a twin-barrel launcher. A receiver catches the crate in flight, unpacks it and routes the contents to its outputs.

## 自 v0.3.1 以来 / Since v0.3.1

从设备面板打开「全图调度」，搜索或点选炮台和接收站，远程调整路线、频道和目标库存。装卸货物仍需到设备旁操作。  
Open global dispatch from a station panel. Search for a launcher or receiver or select it on the map to adjust routes, channels and stock targets. Handle inventory at the station itself.

队友可以在现场装卸和配置设备。主机同步设置与库存。新版还更新了装填、蓄能、发射和排汽等八种音效。  
Guests can load, unload and configure stations. The host synchronizes settings and inventories. Eight sound cues were revised, including loading, charging, launch and venting.

普通货包可拖到背包垃圾桶整包销毁。垃圾桶沿用内容物的丢弃规则，铀废料、钚废料等仍受保护。抛射模式点火后会永久丢弃货包，包括核废料。  
Drag an ordinary crate to the inventory trash slot to discard it. The slot respects the contents’ discard rules and protects uranium and plutonium waste. Firing in ejection mode permanently discards the crate, including nuclear waste.

## 版本与测试 / Version and testing

| 项目 / Item | 范围 / Scope |
| --- | --- |
| 源码 / Source | `FieldWorks` · `v0.5.0-preview.1` |
| 清单声明 / Manifest | GameVersion `523335 \|\| 588266` · SML `>=3.12.1` |
| 原生编译 / Native builds | Windows x64 · Steam + Epic · Shipping |
| 实机范围 / Playtests | 预览版。Steam 单机及本机双人联机测试。使用预览版前请备份存档。<br>Preview build. Tested on Steam in single-player and local two-player sessions. Back up saves before using a preview. |

上述游戏测试使用 Steam CL 588266 和 SML 3.12.1。本次源码核对只编译 Windows 客户端，未在 Epic 客户端或专用服务器上实测。  
Gameplay checks used Steam CL 588266 and SML 3.12.1. Source verification covered Windows client builds. Epic gameplay and dedicated servers were outside that check.

FICSIT 页面与源码标签的版本可能不同。选用安装包时请核对版本号。  
The FICSIT listing may carry a different release. Check the version before installing.

## 源码导览 / Code map

- [`FWAtlas.cpp`](Source/FieldWorks/Private/FWAtlas.cpp) — 全图调度 / Dispatch map
- [`FWPackage.cpp`](Source/FieldWorks/Private/FWPackage.cpp) — 封装与丢弃规则 / Crates and discard rules
- [`FWRequests.cpp`](Source/FieldWorks/Private/FWRequests.cpp) — 设备操作请求 / Station requests
- [`FWStock.cpp`](Source/FieldWorks/Private/FWStock.cpp) — 库存与补货 / Stock and replenishment

编译规则 / Build rules  
[`FieldWorks.Build.cs`](Source/FieldWorks/FieldWorks.Build.cs)

## 编译 / Build

按[开发环境指南](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html)准备匹配游戏版本的 CSS Unreal Engine 和 SML 工程。将仓库放在 SML 工程之外，确保工程中没有同名插件。将 `CSS_ENGINE` 指向引擎的 `Engine` 目录，`SML_PROJECT` 指向 `FactoryGame.uproject` 文件。在仓库根目录运行以下 PowerShell 命令。

Follow the [setup guide](https://docs.ficsit.app/satisfactory-modding/latest/Development/BeginnersGuide/project_setup.html) for the matching CSS Unreal Engine and SML starter project. Keep this checkout outside the project and remove duplicate references to the same plugin from the build. Set `CSS_ENGINE` to the engine’s `Engine` directory and `SML_PROJECT` to the full path of `FactoryGame.uproject`. Run PowerShell in the repository root.

```powershell
$Engine = $env:CSS_ENGINE
$Project = $env:SML_PROJECT
$Plugin = (Resolve-Path -LiteralPath './FieldWorks.uplugin').Path
$Spec = Get-Content -LiteralPath $Plugin -Encoding UTF8 -Raw | ConvertFrom-Json
$Modules = @($Spec.Modules | ForEach-Object { "-Module=$($_.Name)" })
foreach ($Target in 'FactoryGameSteam', 'FactoryGameEGS') {
    & "$Engine/Build/BatchFiles/Build.bat" $Target Win64 Shipping "-Project=$Project" "-Plugin=$Plugin" @Modules -BuildPluginAsLocal -NoUBTMakefiles -NoHotReloadFromIDE -WaitMutex -NoUBA -MaxParallelActions=4
    if ($LASTEXITCODE) { throw "$Target failed ($LASTEXITCODE)" }
}
```

原生模块输出到 `Binaries/Win64/`。上述命令只编译代码。游玩请使用对应版本的完整安装包。  
Compiled modules appear in `Binaries/Win64/`. These commands build native code only. Use a complete, matching distribution to play.

## 许可与资源 / License and assets

Ritian Zhao 的原创源码采用 [MIT 许可](LICENSE)。游戏、引擎、外部依赖和美术、音频资源各自遵循原有许可。  
Original code by Ritian Zhao is available under the [MIT License](LICENSE). The game, engine, external dependencies, artwork and recordings retain their respective licenses.

资源文件单独分发，参见[资源路径清单](ASSETS.md)。  
Assets are distributed separately. See the [asset inventory](ASSETS.md).
