# DCT Technician Shift

Keeps hired technicians working during Time Stop and raises the maximum blade spare target from 8 to 100.

Technicians continue inspecting and repairing equipment and replacing blades while Time Stop is active. Set the desired number of spare blades through the normal in-game settings. No additional keybinds are required.

## Compatibility

- DataCenter Tycoon Steam build **27475435** (Windows)
- UE4SS **4.0.0**
- DCT ModKit **0.8.4**
- Single-player only; co-op is not supported.

The native hook is build-specific and refuses to activate on unsupported game binaries. The increased spare-blade limit is applied separately by a ModKit data tweak.

## Installation

Install UE4SS and DCT ModKit first. Close the game, then extract the release ZIP into the game's `DCTMods` directory so that `DCTMods/DCTTechnicianShift/mod.json` exists.

Check the startup log for `Technician hook active` and `Blade spare limit active (100)`. When technician work first runs during Time Stop, `Technician work ran during Time Stop` is logged.

To disable the mod, close the game and add `-DCTTechnicianShift` to `DCTMods/load_order.txt`.

## Build from source

Install the Visual Studio C++ x64 build tools and extract DCT ModKit 0.8.4 (including its `native/dctmk_hooks.h`). Run from this directory using PowerShell 7:

```powershell
pwsh -File ./build-release.ps1 -ModKitPath 'C:\path\to\DCTModKit-v0.8.4'
```

The script builds the native library from `native/technicians.cpp` and creates `dist/DCTTechnicianShift-v1.0.0.zip` without installing anything into the game. The ModKit header is not redistributed in the mod ZIP.

## 日本語

時間停止中も雇用した技術者が設備の点検・修理と予備ブレードの交換を続けます。予備ブレードの設定上限を標準の8枚から100枚に拡張します。追加キー操作は不要です。シングルプレイヤー専用です。
