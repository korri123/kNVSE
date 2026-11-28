---
title: Installation
description: Installing kNVSE and finding its log.
---

## Requirements

- Fallout New Vegas (PC).
- [xNVSE](https://github.com/xNVSE/NVSE/releases) 6.2.7 or newer. With an older version kNVSE shows a message and
  does not load.

## Installing

Download kNVSE from [Nexus Mods](https://www.nexusmods.com/newvegas/mods/71336) and install the archive with your mod
manager. Development builds of the latest commit are on the
[continuous release](https://github.com/korri123/kNVSE/releases/tag/continuous) on GitHub.

The archive is laid out like the game's `Data` folder:

| File | What it is |
|---|---|
| `NVSE\Plugins\kNVSE.dll` | The plugin. |
| `menus\knvse\`, `menus\prefabs\knvse\` | The in-game menu, *Settings > Animation*. |

Install all of it. With only the DLL installed, opening *Settings > Animation* shows an error message instead of the
menu.

The first launch creates `Data\NVSE\Plugins\kNVSE.ini` with every setting at its default. See
[Settings](/kNVSE/reference/settings/) for what each one does.

## Animation mods

kNVSE on its own changes how the game's animations blend. Animation mods that need kNVSE put their KF files in
`Data\Meshes\AnimGroupOverride` or register them from scripts (see [Animation overrides](/kNVSE/reference/animation-overrides/)).
Install them with your mod manager like any other mod. To see which mods animate a weapon or actor, and to turn them
off or reorder them, open *Settings > Animation* in game.

## Logs and reporting problems

kNVSE writes `kNVSE.log` next to `FalloutNV.exe`. Report bugs on
[GitHub](https://github.com/korri123/kNVSE/issues). For a crash, include the log from
[Crash Logger](https://www.nexusmods.com/newvegas/mods/72317) (the `Crash Logs` folder in the game folder) and
`kNVSE.log`.
