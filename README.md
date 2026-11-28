# kNVSE Animation Plugin

An [xNVSE](https://github.com/xNVSE/NVSE) plugin for Fallout New Vegas that lets mods give weapons and actors their own
animations, and fixes many of the game's animation bugs.

- **Documentation:** <https://korri123.github.io/kNVSE/>
- **Download:** [Nexus Mods](https://www.nexusmods.com/newvegas/mods/71336), or the latest commit's build on the
  [continuous release](https://github.com/korri123/kNVSE/releases/tag/continuous)
- **Bugs:** [GitHub issues](https://github.com/korri123/kNVSE/issues). For crashes, include the
  [Crash Logger](https://www.nexusmods.com/newvegas/mods/72317) log and `kNVSE.log`.

## Features

- **Custom animations:** KF files in `Data\Meshes\AnimGroupOverride`, or registered from scripts, replace an anim
  group's animation for a weapon, an actor, a race, a mod's forms or every actor. Optional conditions and random or
  ordered variants are supported.
- **Animation fixes:** smoother blends, the left hand staying on two-handed weapons, walks that stay in step, looping
  reload fixes, and more. Most can be switched off in `kNVSE.ini`; see the
  [settings reference](https://korri123.github.io/kNVSE/reference/settings/).
- **For animators and script authors:** text keys (blend curves, start/stop animations, ammo loading, burst fire,
  script calls) and script commands to play and control animations.
- **In-game menu:** *Settings > Animation* in the main or pause menu, for settings and for choosing which animation
  mods animate each weapon and actor.

## Requirements

- Fallout New Vegas (PC)
- xNVSE 6.2.7 or newer

## Building

Requires Visual Studio 2026 with the v145 C++ toolset.

1. Set the environment variable `FalloutNVPath` to the game folder (the one containing `FalloutNV.exe`).
2. Open `nvse_plugin_example\nvse_plugin_example.sln` and build `Release|Win32` or `Debug|Win32`.

After each build, kNVSE copies `kNVSE.dll` to `%FalloutNVPath%\Data\NVSE\Plugins` and `data\menus` to
`%FalloutNVPath%\Data\menus`. The game must be closed while it builds.

To make an archive for a mod manager, run `package.cmd` (or `scripts\package.ps1`; `-Build` builds first,
`-Configuration Debug` packages a Debug build). It writes `artifacts\kNVSE-<version>-<configuration>.7z` and needs
7-Zip.

## Documentation site

The site lives in `docs/` ([Astro Starlight](https://starlight.astro.build)). The
[Docs workflow](.github/workflows/docs.yml) deploys it to GitHub Pages when `master` changes. The settings page is
generated from the settings table in `nvse_plugin_example/settings.cpp`, so a setting's text is edited there.

```sh
cd docs
npm ci
npm run dev     # local preview at http://localhost:4321/kNVSE/
npm run build   # what CI runs: generates the settings page, builds, checks links
```

## Credits

Created and maintained by korri123 (Kormákur), with contributions from Jef, carxt and others. Built on
[xNVSE](https://github.com/xNVSE/NVSE).
