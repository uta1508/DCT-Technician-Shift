# DCT Technician Shift

Keeps hired technicians working during Time Stop and lets you configure the maximum blade spare target from 8 to 100.

Technicians continue inspecting and repairing equipment and replacing blades while Time Stop is active. No additional keybinds are required.

## Settings

In ModRack Launcher, open DCT Technician Shift's settings and set **Maximum blade spares** to any integer from 8 (the vanilla limit) to 100 (default). Restart the game to apply the change. Then set the actual spare target through the normal in-game blade settings.

You can also edit `config.json` in the installed mod folder:

```json
{ "max_blade_spares": 100 }
```

The mod uses 100 by default if no configuration file exists. The limit is validated in Lua as well as in the launcher. Before reducing the maximum, lower any existing in-game spare target to the new limit.

## Compatibility

- DataCenter Tycoon Steam build **27475435** (Windows)
- UE4SS **4.0.0**
- DCT ModKit **0.8.4**
- Single-player only; co-op is not supported.

The native hook is build-specific and refuses to activate on unsupported game binaries. The configurable spare-blade limit is applied separately through the ModKit tweak API.

## Installation

Install UE4SS and DCT ModKit first. Close the game, then extract the release ZIP into the game's `DCTMods` directory so that `DCTMods/DCTTechnicianShift/mod.json` exists.

Check the startup log for `Technician hook active` and `Blade spare limit active (N)`, where N is the configured maximum (100 by default). When technician work first runs during Time Stop, `Technician work ran during Time Stop` is logged.

To disable the mod, close the game and add `-DCTTechnicianShift` to `DCTMods/load_order.txt`.

## Build from source

Install the Visual Studio C++ x64 build tools and extract DCT ModKit 0.8.4 (including its `native/dctmk_hooks.h`). Run from this directory using PowerShell 7:

```powershell
pwsh -File ./build-release.ps1 -ModKitPath 'C:\path\to\DCTModKit-v0.8.4'
```

The script builds the native library from `native/technicians.cpp` and creates `dist/DCTTechnicianShift-v1.1.0.zip` without installing anything into the game. The ModKit header is not redistributed in the mod ZIP.

## 日本語

時間停止中も雇用した技術者が設備の点検・修理と予備ブレードの交換を続けます。ModRack Launcherの設定から予備ブレードの上限を8〜100枚（初期値100枚）で変更できます。ゲームを再起動して反映し、実際の目標数はゲーム内で設定してください。追加キー操作は不要です。シングルプレイヤー専用です。
