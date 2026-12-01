---
title: Installation
description: Requirements, installation steps, and troubleshooting logs for kNVSE.
---

## Requirements

- Fallout: New Vegas (PC, version 1.4.0.525). The German NoGore edition is not supported.
- [xNVSE](https://github.com/xNVSE/NVSE/releases) 6.2.7 or newer. If an older version of xNVSE is installed, kNVSE displays an error message at startup and refuses to load.

## Installing kNVSE

Download kNVSE from [Nexus Mods](https://www.nexusmods.com/newvegas/mods/71336) and install the full archive using your mod manager. Development builds of the latest commit are also available on the GitHub [continuous release](https://github.com/korri123/kNVSE/releases/tag/continuous) page.

The archive mirrors the game's `Data` directory:

| Path | Contents |
| --- | --- |
| `NVSE\Plugins\kNVSE.dll` | The kNVSE plugin DLL. |
| `menus\knvse\` and `menus\prefabs\knvse\` | XML files for the in-game *Settings > kNVSE* menu. |

Install every file in the archive. If only `kNVSE.dll` is installed, or if the `menus` files are from a different version of kNVSE, opening *Settings > kNVSE* shows an error message instead of the menu.

On first launch, kNVSE automatically creates `Data\NVSE\Plugins\kNVSE.ini` with all settings at their defaults. See [Settings](/kNVSE/reference/settings/) for descriptions of each option.

## Installing animation mods

kNVSE's built-in animation fixes are active immediately after installation.

Animation packs that require kNVSE place their KF files and JSON configs in `Data\Meshes\AnimGroupOverride`, or register animations through NVSE scripts (see [Animation overrides](/kNVSE/reference/animation-overrides/)). Install animation packs with your mod manager like any other mod.

If multiple animation mods affect the same weapon or actor, open *Settings > kNVSE* in game and switch to the **Animations** tab to reorder them or disable specific files.

## Logs and reporting bugs

kNVSE writes its log to `kNVSE.log` in the main game directory (next to `FalloutNV.exe`).

Report bugs on [GitHub Issues](https://github.com/korri123/kNVSE/issues). If you are reporting a crash, attach both `kNVSE.log` and the crash log from [Crash Logger](https://www.nexusmods.com/newvegas/mods/72317) (found in the game's `Crash Logs` folder).
