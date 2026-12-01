---
title: Animation overrides
description: Give weapons, actors, races and mods their own animations with Data\Meshes\AnimGroupOverride folders and JSON files.
sidebar:
  order: 1
---

kNVSE replaces an anim group's animation with your own KF files when the actor or its weapon matches. You provide the
files in `Data\Meshes\AnimGroupOverride`, either in folders named after a plugin and form ID, or in folders listed by a
JSON file. Scripts can register files too.

## Folder layout

```
Data\Meshes\AnimGroupOverride\
  MyMod.esp\                    plugin folder
    _male\                      3rd person animations for actors of MyMod.esp
    _1stperson\                 1st person animations for actors of MyMod.esp
    0012AB\                     form ID folder: one form of MyMod.esp
      _male\2hrreloadp.kf
      _1stperson\2hrreloadp.kf
  my_folder\                    any folder, used through a JSON file
  MyMod.json                    JSON file
  MyAnims.bsa                   archive, used through JSON files
```

- **Plugin folder**: a folder named exactly like a loaded `.esp` or `.esm`. A plugin that isn't loaded is skipped.
- **Form ID folder**: a folder inside the plugin folder named by a form ID in hex. The first two digits (the load order
  index) are ignored and replaced by the plugin's, so `0012AB` and `FF0012AB` both mean form `12AB` of that plugin. A
  name that isn't hex, or a form the plugin doesn't have, is reported as a problem and skipped. Folders whose name starts
  with `_` are never read as form IDs.
- **Files directly under the plugin folder's `_male` / `_1stperson`** apply to actors whose reference, weapon, base form
  or race comes from that plugin.
- **`_male`** holds 3rd person animations, **`_1stperson`** 1st person ones. Other folders next to them are ignored.
  KFs in any subfolder of `_male` / `_1stperson` are read too.

A form ID folder (and a JSON `form`) can name any form an actor is matched by:

- an actor reference,
- a weapon,
- an actor base form (NPC or creature),
- a race,
- a form list of the above (lists inside lists too). The list is read once when the files are loaded; forms a script
  adds to it later are not covered.

### File names

A KF file's name is the anim group it replaces, as the game names its own KFs: `2hrreloadp.kf`, `1hpaim.kf`,
`sneak2haforward.kf`, `mtidle.kf`. Everything from the first `_` or space on is ignored when the group is worked out, so
`2hrreloadp_2.kf` and `2hrreloadp_partial.kf` are the same group. If the name doesn't resolve to a group, kNVSE reads
the KF and uses the anim group stored in it.

### Conditional subfolders

A subfolder with one of these names anywhere under `_male` / `_1stperson` makes its files play only when the condition
holds:

| Subfolder | Plays when |
|---|---|
| `male` | the actor is male |
| `female` | the actor is female |
| `human` | the actor is the player or an NPC (not a creature) |
| `hurt` | the actor has crippled legs |
| `mod1`, `mod2`, `mod3` | the actor's weapon has weapon mod 1, 2 or 3 attached |

Example: `_1stperson\2haaim.kf` plays normally, `_1stperson\mod2\2haaim.kf` replaces it while the scope mod (mod 2) is
attached. Files directly in `_male` / `_1stperson` are registered first, so the conditional subfolders are checked before
them.

## Variants

All files of one group in the same folder (and the same conditional subfolder) form one set; each play picks one of them.

- **Random**: by default a file is picked at random each time the group plays.
- **`_order_`**: if any file's name contains `_order_`, the files play in turn, sorted by path, starting again at the
  first after the last: `2haattack3_order_1.kf`, `2haattack3_order_2.kf`, ... The count is kept per actor.

With random variants, the up and down aim groups (`aimup`, `aimdown`, `aimisup`, ... and the attack and throw up/down
groups) play the same variant number as the aim or attack group they belong to.

## Special file names

| Name contains | Group | Meaning |
|---|---|---|
| `_start` | walk/run groups (`forward` to `fastright`), `aimis` | Start transition. See below. |
| `_stop` | walk/run groups, `aimis` | Stop transition. See below. |
| `_partial` | reloads | Played for a reload with rounds of the same ammo still in the clip. |
| `_ammo_swap` | reloads | Played for the reload after the player switches ammo type. |
| ends with `_additive` | any | Additive animation played on top of the set's animation. |
| `__<custom group>` | any | Custom anim group, not an override. See below. |

### `_start` and `_stop`

For the walk and run groups, a `_start` file plays when the actor starts moving in that direction and a `_stop` file when
it stops (`2haforward_stop.kf`). For `aimis`, `_start` plays when aiming down the sights begins and `_stop` when it ends
(`2haaimis_start.kf`, `2haaimis_stop.kf`). These files are never picked as the group's normal animation. A set that has
only start/stop files gives the transitions without replacing the group itself. They need the settings
[`bMovementTransitions`](/kNVSE/reference/settings/#bmovementtransitions) and
[`bAimTransitions`](/kNVSE/reference/settings/#baimtransitions).

### `_partial` and `_ammo_swap`

If a reload set has `_partial` files, they play for partial reloads (the clip still has rounds of the ammo being loaded)
and the other files only for the rest. If it has `_ammo_swap` files, they play for the reload that follows switching ammo
(next ammo key, or choosing an ammo in the Pip-Boy) and the other files only for the rest. A set without these files
plays the same files for every reload.

### `_additive`

A file whose name ends with `_additive` (`2haaim_additive.kf`) is not a variant. Whenever the set plays one of its
files, the additive file is played on top of it as an additive animation.

### Custom anim groups

Files named `<anything>__<custom group>.kf` (two underscores, for example `mtidle__Reload.kf` for the custom group
`Reload`) don't replace anything. While any animation from the same `_male` / `_1stperson` folder plays, the scripts
registered for that custom group with [`RegisterCustomAnimGroup`](/kNVSE/reference/commands/#registercustomanimgroup)
run with the custom group file's path.

### Idles

The special and dynamic idle groups are shared by many different idles (idle forms, hit reactions, Pip-Boy). An override
for them replaces only the idle whose KF has the same file name as the override file.

## Which set plays

Each set is registered for a form, a plugin, or everyone. When an actor plays a group, kNVSE tries the sets in this
order and plays the first whose conditions hold:

1. Sets for the actor's reference, then its weapon, its base form and its race.
2. Sets for the plugins these forms come from.
3. Sets for everyone.

Within one form, plugin or everyone, the last registered set is tried first:

- Folders and JSON files are read in alphabetical order. Plugin folders are registered first, then JSON entries in
  order of `priority` (lowest first, so the highest priority ends up on top); entries of equal priority keep the order
  they were read in.
- For a JSON entry, the files of BSAs in `AnimGroupOverride` are registered first, then those of the game's loaded
  archives, then loose files, so loose files win.
- Files registered by scripts are put on top of what was there.

A set that has a condition and whose condition fails, or whose conditional subfolder doesn't match, is passed over and
the next one is tried. If no set applies, the game's own animation plays.

The order and on/off state can be changed in the in-game menu (see below). Those choices come before the registration
order, and only ever decide between sources of the same form, plugin or everyone: a form's sets are always tried before
its plugin's and everyone's.

## JSON files

JSON files go directly in `Data\Meshes\AnimGroupOverride` (subfolders are not searched). A file is an array of entries:

```json
[
  {
    "mod": "FalloutNV.esm",
    "form": "0E9C3B",
    "folder": "MyAnims\\ServiceRifle"
  },
  {
    "mod": "FalloutNV.esm",
    "form": ["0E9C3B", "0E7E87"],
    "folder": "MyAnims/ServiceRifleSprint",
    "condition": "IsKeyPressed 42",
    "pollCondition": true,
    "priority": 10
  },
  {
    "folder": "MyAnims/Everyone",
    "condition": "GetAV Health < 50"
  }
]
```

| Field | Type | Meaning |
|---|---|---|
| `folder` | string | Required. Folder relative to `AnimGroupOverride`, with `_male` / `_1stperson` inside. `/` and `\` both work (in JSON, write `\` as `\\`). |
| `mod` | string | Plugin file name the form IDs belong to. If the plugin isn't loaded, the entry is skipped. |
| `form` | string or array of strings | Form ID(s) in hex. The load order index is replaced by `mod`'s. Without `mod`, or without `form`, the entry applies to everyone. |
| `condition` | string | Script condition; the set only plays while it is true. |
| `pollCondition` | bool | Re-check the condition while the group plays. Only used with `condition`. Default `false`. |
| `priority` | integer | Order of entries across all JSON files; higher wins. Default `0`. |
| `matchBaseAnimGroup` | bool | If this entry's set for a group's base version (no weapon-type, movement or power armor prefix) applies, it also plays for every weapon-type variant of that group. Default `false`. |

A form that isn't found skips only that form. A file that isn't valid JSON or isn't an array is reported and ignored.

Besides loose files, the folder's files are found in:

- BSA archives placed in `AnimGroupOverride` (only their `meshes\animgroupoverride\...` files),
- archives the game has loaded, for files in `_male`, `_1stperson` and their `mod1`, `mod2`, `mod3`, `hurt`, `human`,
  `male`, `female` subfolders.

Plugin and form ID folders only read loose files.

If several entries list the same folder for the same form, the first one decides the condition.

### Conditions

A condition is a script expression run with the actor as the calling reference; the set plays when it returns a
non-zero value. It is compiled as `SetFunctionValue (<condition>)`, so any expression a script could use works:

```json
"condition": "IsSneaking && GetCurrentAmmoRounds == 0"
```

For more than one line, write the whole body, use `SetFunctionValue` yourself and separate lines with `%r`:

```json
"condition": "int iRounds%rlet iRounds := GetCurrentAmmoRounds%rSetFunctionValue (iRounds == 0)"
```

Conditions are checked each time the group is about to play. A condition that fails to compile disables its set (it
never plays) and is reported in the log.

### pollCondition

Without `pollCondition`, a set is chosen when the group starts and kept until the group plays again. With
`pollCondition: true`, while a looping group plays kNVSE keeps re-checking: if the polled set's condition becomes true
and it now wins, or the condition of the playing polled set becomes false, the group is restarted with the new choice.

Only looping groups are re-checked: idles, walking/running and turning, jump loops, `blockidle`, hand grips, `aim`/`aimis`
and their up/down groups. Attack loops and dynamic idles are not. Every other group (attacks, reloads, equips, ...)
picks again the next time it plays. Groups started by a script (for example with
[`QueueNextAnim`](/kNVSE/reference/commands/#queuenextanim)) are not re-checked.

## Registering from scripts

Scripts can register files or folders at run time:

- [`SetWeaponAnimationPath`](/kNVSE/reference/commands/#setweaponanimationpath): for a weapon.
- [`SetActorAnimationPath`](/kNVSE/reference/commands/#setactoranimationpath): for the calling actor, or for everyone
  when called without one; with optional poll condition, condition script and match-base-group flags.
- [`SetFormAnimationPath`](/kNVSE/reference/commands/#setformanimationpath): for a reference, base form, race, weapon or
  form list, with the same options.
- [`CopyAnimationsToForm`](/kNVSE/reference/commands/#copyanimationstoform): gives one form's registered sets to another.

Files a script registers go on top of the existing sets. Registering a file again with a different condition replaces
the condition; with `enable` 0 the set holding the file is turned off.

## Reloading

The console command [`kNVSEReset`](/kNVSE/reference/commands/#knvsereset) clears all registered sets and reads
`AnimGroupOverride` again, so edited files and JSON take effect without restarting the game. Sets registered by scripts
and plugins are registered again after the files, in the order they had.

## In-game menu

*Settings > kNVSE* in the main or pause menu has an **Animations** page: on the left the forms that have overrides, by
category, with the number of sources where there is more than one; on the right the selected form's sources in the
order they are tried, each with its animations and, where an animation has variants, its files.

- A source's check box turns it off for that form only; its arrows move it up and down for that form.
- An animation's or file's check box turns its files off, for every form that uses them.
- What is greyed doesn't play: it is turned off, or a source above it has the same animation.
- **Defaults** puts the selected form back: the default order, every source and file on.

A source is a JSON entry's folder, a plugin folder (`MyMod.esp`) or form ID folder (`MyMod.esp\0012AB`), a script's
plugin, or another plugin. Because plugin folders are named by the folder under `AnimGroupOverride`, all mods that
install files to the same plugin folder (for example `FalloutNV.esm`) count as one source.

The choices are saved to `Data\NVSE\Plugins\kNVSE_overrides.json`, which can also be edited by hand:

| Key | Content |
|---|---|
| `disabled` | Sources turned off for every form. Not set by the menu; turning such a source on in the menu removes it from here. |
| `disabledFiles` | Files turned off, by path. |
| `order` | The default order of sources, the one tried first listed first. Not set by the menu. |
| `forms` | Per form: `{ "order": [...], "disabled": [...] }`. Forms are keyed `<plugin>:<form ID without load order index>` (`falloutnv.esm:0e9c3b`), by plugin name for plugin-wide sets, or `everyone`. |

Keys are stable across load order changes. Sources that aren't in a saved order (newly installed ones) are tried before
the ordered ones.
