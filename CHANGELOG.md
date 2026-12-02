# Changelog

One section per release, newest first. `scripts\release-notes.ps1` takes a version's section for the GitHub release
(as Markdown) and the Nexus Mods changelog (one entry per bullet, as plain text: backticks and link syntax are
dropped), so write each entry as one bullet that reads well without formatting. A bullet may continue on lines
indented by two spaces.

## 45

- Fixed thrown weapons (e.g. Dead Money's throwing spears and knives) never leaving the hand in VATS: the throw
  replayed over and over with the camera on the player, and the weapon was given back on leaving VATS
- Fixed NPCs that run into a power attack standing in place for the first part of its lunge (a vanilla bug, worst
  with fast melee weapons)

## 44

- Fixed the left hand turning against the wrist with Realtime Pip-Boy Map on some two-handed weapons

## 43

- Redesigned the in-game menu (Settings > kNVSE)
- Fixed settings that need a restart (e.g. Blend Smoothing) not being saved when changed in the menu
- Fixed the left hand turning against the wrist when an animation raises the left arm while holding a two-handed
  weapon (e.g. Realtime Pip-Boy Map's Pip-Boy check with the Assault Carbine)
- Fixed a crash entering Vault 101's birthday party in Tale of Two Wastelands, from animated objects whose model has an
  editor marker the animation also binds (TTW's birthday cake)

## 42

- Fixed first person reloads with their own timing (e.g. New Vegas Animation Overhaul's Caravan Shotgun) ending early
  when sneaking or standing up during them, which could cut the reload short and leave the gun stuck half open
- Fixed animations played as idles (e.g. B42 Quickthrow's throw, hit reactions) starting early and skipping their
  first moments, which threw B42 Quickthrow's grenades out of sync with the arm
- Fixed a crash with B42 Quickthrow when its hidden thrower creature turned
- Fixed the Settings menu cutting off its last option (Controls) when Stewie's Tweaks also adds one

## 41

- Fixed a crash when NPCs put away or swap weapons whose animations move parts of the weapon model (e.g. Titans of
  the New West's minigun)
- Fixed a crash when reloading animation files (Reload files in the kNVSE menu, or `kNVSEReset`) while NPCs use
  override animations
- Fixed weapons sitting in the wrong place in the hands after drawing them with mods that hold the weapon by a node of
  their own in the hand (Titans of the New West)
- Blend smoothing now needs a restart to turn off or on: switching it during play could break blending

## 40

- Added an in-game menu (Settings > kNVSE) for changing settings and choosing which animation mods apply to each
  weapon and actor
- Improved animation blending: no more snapping between animations, the left hand stays on two-handed weapons, and
  weapons no longer jump when drawn or holstered
- Improved walking and running: feet stay in sync when the gait changes, and drawing or holstering while moving no
  longer freezes the legs
- Sneaking or standing up during a reload, attack or draw now changes stance immediately
- Fixed third-person aim up/down animations for the Service Rifle and other two-handed automatic weapons, and for Old
  World Blues and Dead Money weapons
- NPCs now reload looping-reload weapons (e.g. lever-action rifles) one round at a time
- Faster startup and lower memory use with animation mods installed
- Fixed many crashes and bugs
- Improved compatibility with NVAC, Stewie's Tweaks, JIP LN, B42 Interact and Prevent Reload Cancelling
- Mod authors: added documentation for all settings, text keys and script commands: https://korri123.github.io/kNVSE/
- Mod authors: added start and stop animations for walking, running and aiming down sights (`_start` / `_stop` files)
- Mod authors: added text keys for blend curves, ammo loading (`loadAmmo` / `unloadAmmo`), aim pitch, attaching meshes
  (`spawn` / `despawn`), arm anchoring and open-bolt automatic fire
- Mod authors: added script commands `SetFormAnimationPath`, `CanFireWeapon`, `GetkNVSESetting` and `SetkNVSESetting`
- Mod authors: fixed `pollCondition` restarting animations every frame and replaying attacks and reloads
- Mod authors: files directly in an AnimGroupOverride folder now take precedence over its subfolders

## 37

- Add missing nullchecks to prevent crashes
- Fix more possible crashes
- Add move flag change event handlers

## 36

- Fix deadlock (freeze) which could happen in some instances

## 35

- Crash fix for PlayAnimationPath command

## 34

- Improve additive animations
- Bug fixes
- New commands related to additive animations

## 33

- Fix crashes
- Add exports for requested internal kNVSE functions
- Add B42 Loot to list of paths that use old broken anim time function

## 32

- Fix hook conflict with NVAC that would break partial reloads
- Fix B42 Inject and Interact issues that relied on old broken behavior (these mods will still use the old buggy
  behavior but will work correctly in their own functionality)

## 31

- Fix bug where ants and other creatures would get a massive speedboost (and other issues related to actors)

## 30

- Fix crashes and memory leaks
- Fixes a lot of animation bugs and kNVSE bugs (partial reloads, script keys, blending and more)
- Add over 40 new script functions
- Add new text keys
- Optimized file loading on startup
- Add support for loading from .BSA archives
- Implemented additive animations

## 20

- Fix crash issue from last version

## 19

- Various bug fixes

## 18

- Fix vats, holster, invisible weapon issue for hitman's first person anims which use the respectEndKey text key for
  1st person anims
- Fix issues with pollCondition relating to non existing vanilla animations
- Other stuff I'm forgetting

## 17

- Attempt to fix bug where moving while doing a long unequip anim in 1st person would mess up the holster position
  in 3rd person
- Fix soundPath breaking after loading a game
- Fix SetActorAnimationPath lambdas not capturing variables

## 16

- Fix crash issue on load for some people
- Fix respectTextKeys not working
- Fix polling in SetActorAnimationPath/JSON condition

## 15

- Fix issues with custom text keys on non-AnimGroupOverride anims

## 14

- Bug fixes

## 13

- Fix crash from vers. 12

## 12

- Fix kNVSE sets conflicting (JSON and file based sets) where instead of overriding JSON anims would get placed as
  variants
- Fix JSON conditions not applying as a stack (previously it would only try to evaluate the first condition)
- Boost startup AnimGroupOverride performance
- Fix crash issues
- Add scriptLine text key support
- Allow kNVSE to override animations that were not shipped with the vanilla game (various handgrips, and specific
  hand type animations for example)

## 11

- Fix possible crash
- Add new text key: blendToReloadLoop which fixes Reload Loop blending

## 10

- Fix crash in SetActorAnimationPath
- Fix respectTextKeys issues

## 8.0

- Fix freezing/load time when a lot of anims were stored in AnimGroupOverride
- Add a big number of new text keys for animators to utilize
- Add engine fix for the looping reload issue: https://www.youtube.com/watch?v=Vnh2PG-D15A
- Add engine fixes for other animation related bugs
- More info can be found on mod page or on the GECK wiki

## 5.0

- Fix GECK crash
- Fix animations for refs inside form lists

## 4.0

- Fix race specific animations

## 3.0

- Fix animation issues when two actors were playing the same animations.

## 2.0

- Fix SetActorAnimationPath
- Fix movement stutter on locomotion
- Allow JSON to handle all the other form types
- Add support for Race specific animations
- Add parameter to SetActorAnimationPath that switches the animation instantly if it's already playing
- Fix sneak, swimming, power armor etc specific actor animations
- Fix animation variants
- Add support for sequential animation variants instead of random
