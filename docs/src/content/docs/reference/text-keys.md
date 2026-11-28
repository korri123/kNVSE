---
title: Text keys
description: Every text key kNVSE reads in KF files, with syntax and examples.
sidebar:
  order: 2
---

Text keys are the named, timed markers stored in a KF's `NiTextKeyExtraData` block. Each key is a time (in seconds from the start of the animation) and a text. The game already uses some of them (`Start`, `End`, `Hit`, `Eject`, `Attach`, `Detach`, `Enum:`, `m:`, `Blend:` and others); kNVSE reads the additional keys on this page.

In NifSkope a key is an entry of the `Text Keys` array: a `Time` and a `Value`. On this page keys are written as `time: text`, for example `0.5: loadAmmo`.

Some rules that apply to every key:

- Write key names as shown. kNVSE's own parsing ignores case for most keys, but some checks compare the name exactly, so the spelling on this page is the safe one.
- A key longer than 259 characters crashes the game when the KF loads. This is an engine limit.
- Keys that act at a time (scripts, sounds, ammo, burst shots) act when the animation reaches that time, and act again each time the animation loops or starts over. Keys before the time an animation starts at do not act.
- You can also change text keys from scripts with [`SetAnimTextKeys`](/kNVSE/reference/commands/#setanimtextkeys), [`AddAnimTextKey`](/kNVSE/reference/commands/#addanimtextkey) and [`RemoveAnimTextKey`](/kNVSE/reference/commands/#removeanimtextkey). The changed keys apply to the KF's next play; plays already running keep the keys they started with.

## Keys with arguments

Keys that take arguments (`aimPitch`, `weaponSpace`, `spawn`, `despawn`, `blendCurve`, `blendInCurve`, `blendOutCurve`, `loadAmmo`, `unloadAmmo`, `anchor`, `anchorTo`) share one form:

```
name
name: argument, argument, ...
```

- The name is matched in any case and must be followed by the end of the text, a colon, a space or a tab: `aimPitchFoo` is not an `aimPitch` key.
- The colon can be left out (`loadAmmo 2` is the same as `loadAmmo: 2`). Spaces and tabs around it are ignored.
- Arguments are separated by commas, and spaces around each argument are trimmed.

## Timing and blending

### respectEndKey

`respectEndKey` (or the same key under the name `respectTextKeys`) in a player's first person animation makes that animation decide when the player's action happens and ends in first person.

The game runs the player's actions (firing, reloading, drawing and holstering the weapon) from the third person animation, even in first person. Without this key, a first person KF whose `Hit`, `Eject`, `Attach`, `Detach` or `End` keys differ from the third person KF's is out of step with what actually happens. With the key, while the player is in first person the third person animation takes the first person KF's key times and blend times. NPCs and the player in third person are not affected.

```
0.0: Start
0.0: respectEndKey
0.4: Hit
0.9: End
```

kNVSE repairs some common mistakes in KFs with this key; see [`bFixWrongAKeyInRespectEndKeyAnim`](/kNVSE/reference/settings/#bfixwrongakeyinrespectendkeyanim), [`bFixWrongPrnKey`](/kNVSE/reference/settings/#bfixwrongprnkey) and [`bFixMissingPrnKey`](/kNVSE/reference/settings/#bfixmissingprnkey).

### respectTextKeys

Same as [`respectEndKey`](#respectendkey).

### noBlend

`noBlend` makes the animation start with no blend: it replaces the previous animation at once. It also turns off [blend smoothing](/kNVSE/reference/settings/#bblendsmoothing) for the animation, like [`noBlendSmoothing`](#noblendsmoothing). Works for any actor.

```
0.0: noBlend
```

### noBlendSmoothing

`noBlendSmoothing` makes the animation blend as it does in the game without [`bBlendSmoothing`](/kNVSE/reference/settings/#bblendsmoothing). Use it on animations that rely on the game's original blending.

kNVSE adds this key itself (unless the KF has [`noFix`](#nofix)) to the Pip-Boy animations `pipboy.kf` and `pipboyfemale.kf` in `meshes\characters\_1stperson\locomotion\male\` and `female\`, and to KFs whose path contains `B42Inject`, `B42Interact` or `pipboyholopanel_animations`.

### blendCurve

Sets the shape of the blends into and out of this animation. By default the game blends at a constant rate.

```
blendCurve: <curve>
```

`<curve>` is one of (names in any case):

| Curve | Shape |
| --- | --- |
| `default` | the game's own blend |
| `linear` | constant rate |
| `smooth` | slow at both ends (smoothstep) |
| `inSine`, `inQuad`, `inCubic`, `inQuart`, `inExpo`, `inCirc` | slow at the start, fast at the end |
| `outSine`, `outQuad`, `outCubic`, `outQuart`, `outExpo`, `outCirc` | fast at the start, slow at the end |
| `inOutSine`, `inOutQuad`, `inOutCubic`, `inOutQuart`, `inOutExpo`, `inOutCirc` | slow at both ends |
| `bezier x1 y1 x2 y2` | a cubic Bézier like CSS `cubic-bezier()`; each value between 0 and 1, commas allowed between them |

Curves that overshoot (back, elastic, bounce) are not offered. A key with a curve kNVSE can't read is ignored and logged.

A curve key applies from its time until the next curve key for the same direction. A blend uses the key in effect at the animation's time when the blend starts: a `blendOutCurve` late in a reload applies when the reload ends, not when it is cut short.

The curve belongs to the whole switch between animations, so the animations blending in and out stay in step. A switch uses the `blendInCurve` (or `blendCurve`) of an animation blending in, else the `blendOutCurve` (or `blendCurve`) of one blending out, else the default.

```
0.0: blendCurve: inOutSine
0.0: blendInCurve: bezier 0.25, 0.1, 0.25, 1
```

### blendInCurve

Like [`blendCurve`](#blendcurve), for blends into this animation only. At the same time as a `blendCurve` key, it wins over it.

### blendOutCurve

Like [`blendCurve`](#blendcurve), for blends out of this animation only. At the same time as a `blendCurve` key, it wins over it.

```
0.0: blendOutCurve: outQuad
```

### blendToReloadLoop

`blendToReloadLoop` in a reload start animation (the `ReloadWStart` to `ReloadZStart` groups of looping reloads) keeps the game from cutting to the aim animation between the reload start and the reload loop, so the start blends into the loop. For the player, a first person reload start with the key also covers the third person animation.

```
0.0: blendToReloadLoop
```

## Weapons and ammo

### allowAttack

`allowAttack` lets the player attack before the animation has ended: once the animation passes the key's time, the player can fire even though it is still playing. Player only; the key applies to the animation of the current view. With several keys, the first one counts.

```
0.0: Start
0.6: allowAttack
1.2: End
```

### interruptLoop

`interruptLoop` in a player's attack loop animation (`AttackLoop`, `AttackLoopIS`) of an automatic weapon lets the loop be cut short by the next shot instead of having to finish: the loop's shot timer follows the animation's end key time, and once the animation has played for the weapon's shot time the player can fire again or reload. When the clip runs empty, the player goes back to aiming. Player only.

```
0.0: interruptLoop
```

### burstFire

`burstFire` in an attack animation fires a shot at every `Hit` key and ejects a casing at every `Eject` key, instead of only at the first of each as the game does. A shot after the last `Eject` key ejects its own casing. No shot is fired once the clip is empty or a reload has started. For the player, only the animation of the current view fires; NPCs fire from their own.

```
0.0: burstFire
0.1: Hit
0.15: Eject
0.2: Hit
0.25: Eject
0.3: Hit
0.35: Eject
```

### loadAmmo

Sets the rounds in the actor's clip at the key's time.

```
loadAmmo
loadAmmo: <rounds>
```

- `loadAmmo` fills the clip: to its size, or to the ammo carried if that is less.
- `loadAmmo: <n>` loads `n` rounds (a whole number above 0), up to that limit.

Rounds in the clip are part of the ammo carried, so the inventory count does not change. Works for the player and NPCs; for the player, only the keys of the view the animation started in act (both views' KFs can have them).

A reload with a `loadAmmo` key keeps the game from filling the clip at the start of the reload: the clip keeps its rounds until the keys change them. A reload cut short before its `loadAmmo` key leaves the clip as it was.

In a looping reload (shotguns, lever-action rifles), a round animation that loads rounds by key takes the place of the game's own one-round load. `loadAmmo: 3` makes each shell 3 rounds, for a weapon that uses 3 rounds per shot. NPCs play looping reloads with [`bFixNPCLoopingReloads`](/kNVSE/reference/settings/#bfixnpcloopingreloads).

```
0.0: Start
1.1: loadAmmo
1.6: End
```

### unloadAmmo

Takes rounds out of the actor's clip at the key's time. The rounds stay in the inventory.

```
unloadAmmo
unloadAmmo: <rounds>
```

- `unloadAmmo` empties the clip.
- `unloadAmmo: <n>` takes out `n` rounds.

An empty magazine being dropped before the new one goes in:

```
0.3: unloadAmmo
1.1: loadAmmo
```

### weaponSpace

Tells kNVSE which hand holds the weapon from the key's time until the next `weaponSpace` key, for [`bFixWeaponHandBlend`](/kNVSE/reference/settings/#bfixweaponhandblend). That fix keeps the weapon in the hand that holds it during blends and between sparse keys; normally it measures which hand holds it, and the key overrides the measurement.

```
weaponSpace: right|left|body|auto|off
```

| Value | Meaning |
| --- | --- |
| `right` | held by the right hand |
| `left` | held by the left hand |
| `body` | held by neither hand: blend it relative to the body |
| `auto` | measure it (the default, and before the first key) |
| `off` | this animation's share of the blend uses the game's regular blend |

```
0.0: weaponSpace: left
0.8: weaponSpace: auto
```

## Scripts and sounds

### Script

`Script: <EditorID>` calls a script (a user-defined function) on the actor playing the animation, at the key's time. The script is found by editor ID; an unknown ID or a form that is not a script is logged and ignored.

```
0.5: Script: MyReloadFunction
```

### scriptLine

`scriptLine: <code>` compiles the text after the colon as a script and runs it on the actor playing the animation, at the key's time. A line that fails to compile is logged.

In the code, `%r` starts a new line and `%q` is a double quote, so one key can hold several lines and string arguments. Script variables (`ref r` and the like) don't compile in a `scriptLine` key. Keep the whole key under 260 characters.

```
0.5: scriptLine: ModAV Variable01 1
0.9: scriptLine: if GetAV Variable01 > 5%r  SetAV Variable01 0%rendif
1.0: scriptLine: Print %qreloaded%q
```

For the player, both skeletons (first and third person) play each animation from their own KF. A `Script:` or `scriptLine:` key of the view not shown acts only when the shown view's animation has no keys of that kind, so KFs made for one view still work in the other.

### SoundPath

`SoundPath: <path>` plays a sound at the key's time.

- `<path>` is relative to `Data\Sound\`, and must be a `.wav` or `.ogg` file: `SoundPath: fx\wpn\pistol\reload.wav`.
- A path without an extension is a folder: a random file from it plays each time.
- The sound plays at the actor's position, except in the player's first person animations, where it plays without position. For the player, only the shown view's animation plays sounds.

```
0.3: SoundPath: fx\wpn\mymod\magout.wav
1.0: SoundPath: fx\wpn\mymod\magin
```

## Movement and aim transitions

### End

kNVSE plays start and stop animations of walks and runs with [`bMovementTransitions`](/kNVSE/reference/settings/#bmovementtransitions), and raise and lower animations of aiming down the sights with [`bAimTransitions`](/kNVSE/reference/settings/#baimtransitions). In these, the game's `End` key decides where the animation hands over:

- a walk or run start animation goes on to the walk or run at its `End` key;
- a stop animation blends to the idle at its `End` key;
- an aim start or stop animation goes on to the aim animation it leads to at its `End` key.

While an aim transition plays backwards (aim released or pressed again partway), its sound and script keys are skipped.

### allowFirstPerson

A third person walk or run start or stop animation plays on the player's third person skeleton while in first person only with an `allowFirstPerson` key. Without it, the camera would move by the root motion of an animation the first person arms don't show. Start and stop animations in `_1stperson` folders don't need it. The key is checked when the animation starts.

```
0.0: allowFirstPerson
```

### allowClampInLocomotion

A movement animation (walk, run, strafe, turn) with the Clamp cycle type normally fails to load as an override. `allowClampInLocomotion` allows it, and the animation is played as a looping one. Start and stop animations (with `_start` or `_stop` in the file name) don't need it.

```
0.0: allowClampInLocomotion
```

### aimPitch

`aimPitch` makes a third person animation aim up and down with the actor's pitch without aim up and aim down variants: the animation's pose of the spine bones is rotated by the pitch, so whatever the animation points forward points where the actor looks. Requires [`bBlendSmoothing`](/kNVSE/reference/settings/#bblendsmoothing). Third person skeletons only; in first person the camera turns.

```
aimPitch
aimPitch: <bone> <share>, <bone> <share>, ...
```

- Without arguments the pitch is split evenly over `Bip01 Spine`, `Bip01 Spine1` and `Bip01 Spine2`.
- With arguments, each entry is a bone name and its share of the pitch, separated by a space (the share is the last word, so bone names can contain spaces). Up to 16 bones. Shares adding up to less than 1 turn the upper body less than the pitch.

Aim transitions (see [`End`](#end)) behave like `aimPitch` without arguments unless they have their own key.

```
0.0: aimPitch: Bip01 Spine1 0.5, Bip01 Spine2 0.5
```

### m

The game's `m:` keys (`m:L`, `m:R` where a foot is planted) keep two movement animations in step when the game switches between them, if both have the same set of `m:` keys. With [`bBlendSmoothing`](/kNVSE/reference/settings/#bblendsmoothing) this needs [`bFixMovementMorphKeys`](/kNVSE/reference/settings/#bfixmovementmorphkeys), which makes them work as they do in the game.

## Skeleton nodes

### spawn

Shows a mesh for part of an animation without editing any mesh or skeleton: a second magazine during a reload, a tool in the hand.

```
spawn: <bone>, <mesh>[, <parent>]
```

- `<mesh>` is a NIF path under `Data\Meshes` (`Weapons\2HandAutomatic\ServiceRifle.nif`), or the name of a node in the actor's 3D to copy, such as `##Clip` (a weapon's magazine).
- `<bone>` is a node that kNVSE adds to the skeleton as a child of `<parent>` (default `Weapon`). The KF animates it by name like any other bone, relative to `<parent>`, and the mesh sits at the bone's origin. Without a track for the bone, the mesh sits at the parent's origin. `<bone>` can also be a node the skeleton already has (`Bip01 L Hand`); then nothing is added and the mesh is attached to that node.

What is shown follows the animation's time: the latest `spawn` or `despawn` key of the bone at or before it, nothing before the first. Loops and restarts show it again, and it disappears when the animation stops or is interrupted. Player only (first and third person); other actors play the animation without the mesh.

A bone added by a key changed with [`SetAnimTextKeys`](/kNVSE/reference/commands/#setanimtextkeys) follows its track in the KF only after the next weapon equip; until then it sits at its parent.

```
0.4: spawn: NewMag, ##Clip, Bip01 L Hand
1.2: despawn: NewMag
```

### despawn

`despawn: <bone>` hides the mesh that [`spawn`](#spawn) showed at that bone, from the key's time on.

### anchor

For an animation that keys only part of the skeleton and plays beside others (for example a left arm KF played with [`ActivateAnim`](/kNVSE/reference/commands/#activateanim) over the weapon's animations). Such an arm hangs from bones it does not key, and each weapon's stance bends the spine and neck differently, so the same arm keys put the hand somewhere else with every weapon. `anchor` keeps the listed bones' pose in its place relative to a reference bone instead.

```
anchor: <bone>, <bone>, ...
```

List the top bone of each keyed part (for example `Bip01 L Clavicle`); the bones below it follow. Up to 16 bones. The animation is taken to be authored on the skeleton at rest. Requires [`bBlendSmoothing`](/kNVSE/reference/settings/#bblendsmoothing).

```
0.0: anchor: Bip01 L Clavicle
0.0: anchorTo: Bip01 Spine2
```

### anchorTo

`anchorTo: <bone>` sets the reference bone for [`anchor`](#anchor): an ancestor of the anchored bones. Default `Bip01 Rotate`, so in first person the camera and the walk and run bob still move the anchored bones, while the stance's spine and neck do not.

## Fixes

### noFix

`noFix` turns off kNVSE's automatic repairs of the KF: the fixes of [`bFixEndKeyTimeShorterThanStopTime`](/kNVSE/reference/settings/#bfixendkeytimeshorterthanstoptime), [`bFixWrongAKeyInRespectEndKeyAnim`](/kNVSE/reference/settings/#bfixwrongakeyinrespectendkeyanim), [`bFixWrongPrnKey`](/kNVSE/reference/settings/#bfixwrongprnkey), [`bFixMissingPrnKey`](/kNVSE/reference/settings/#bfixmissingprnkey), [`bFixWrongAnimName`](/kNVSE/reference/settings/#bfixwronganimname), [`bFixShortGaitBlend`](/kNVSE/reference/settings/#bfixshortgaitblend) and [`bFixBlendSamePriority`](/kNVSE/reference/settings/#bfixblendsamepriority), and the [`noBlendSmoothing`](#noblendsmoothing) key kNVSE adds to some KFs. Use it on a KF that is already the way you want it.

```
0.0: noFix
```
