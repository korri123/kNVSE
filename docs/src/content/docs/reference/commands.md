---
title: Script commands
description: Every script command kNVSE adds, with parameters, return values and examples.
sidebar:
  order: 3
---

kNVSE adds these commands to the GECK and NVSE scripting. Parameters in `[brackets]` are optional. A command shown as
`ref.Name` must be called on a reference; `[ref.]Name` means the reference is optional and changes what the command
works on.

Animation paths are KF paths relative to `Data\Meshes`, such as `characters\_male\idleanims\myidle.kf`. Commands that
take a path lowercase it before use.

## Index

| Command | Alias | Purpose |
| --- | --- | --- |
| [ActivateAnim](/kNVSE/reference/commands/#activateanim) | | Start a KF on an actor |
| [AddAnimTextKey](/kNVSE/reference/commands/#addanimtextkey) | | Add a text key to a KF |
| [BlendToAnim](/kNVSE/reference/commands/#blendtoanim) | | Blend from one playing KF to another |
| [BlendToAnimFromPose](/kNVSE/reference/commands/#blendtoanimfrompose) | | Blend from the current pose to a KF |
| [CanFireWeapon](/kNVSE/reference/commands/#canfireweapon) | | Whether the actor can fire now |
| [CloneAnimation](/kNVSE/reference/commands/#cloneanimation) | | Has no effect |
| [CopyAnimationsToForm](/kNVSE/reference/commands/#copyanimationstoform) | | Copy a form's overrides to another form |
| [CopyAnimPriorities](/kNVSE/reference/commands/#copyanimpriorities) | | Copy bone priorities between KFs |
| [CreateIdleAnimForm](/kNVSE/reference/commands/#createidleanimform) | | Create an idle form for a KF |
| [CrossFadeAnims](/kNVSE/reference/commands/#crossfadeanims) | | Cross-fade two KFs |
| [DeactivateAnim](/kNVSE/reference/commands/#deactivateanim) | | Stop a playing KF |
| [EjectWeapon](/kNVSE/reference/commands/#ejectweapon) | | Eject a shell casing from the actor's weapon |
| [EraseCurrentAnimAction](/kNVSE/reference/commands/#erasecurrentanimaction) | | Clear the actor's current action |
| [ForceFireWeapon](/kNVSE/reference/commands/#forcefireweapon) | | Fire the actor's weapon |
| [ForcePlayIdle](/kNVSE/reference/commands/#forceplayidle) | | Play an idle form |
| [ForceStopIdle](/kNVSE/reference/commands/#forcestopidle) | | Stop the playing idle |
| [GetActiveAnims](/kNVSE/reference/commands/#getactiveanims) | | Paths of every playing KF |
| [GetAnimationAttributes](/kNVSE/reference/commands/#getanimationattributes) | GetAnimAttrs | Details of a KF |
| [GetAnimationsByAnimGroup](/kNVSE/reference/commands/#getanimationsbyanimgroup) | GetAnimsByGroup | KFs an anim group can play |
| [GetAnimCurrentTime](/kNVSE/reference/commands/#getanimcurrenttime) | | Current time of a playing KF |
| [GetAnimHandType](/kNVSE/reference/commands/#getanimhandtype) | | Weapon type part of a KF's group |
| [GetAnimInterpPriority](/kNVSE/reference/commands/#getaniminterppriority) | | Priority of one bone in a KF |
| [GetAnimMovementSpeedMult](/kNVSE/reference/commands/#getanimmovementspeedmult) | | Movement animation speed |
| [GetAnimPathBySequenceType](/kNVSE/reference/commands/#getanimpathbysequencetype) | GetAnimPathByType | Path of the KF playing in a slot |
| [GetAnimTextKeyTime](/kNVSE/reference/commands/#getanimtextkeytime) | | Time of a text key |
| [GetAnimWeight](/kNVSE/reference/commands/#getanimweight) | | Weight of a playing KF |
| [GetDirectoryFiles](/kNVSE/reference/commands/#getdirectoryfiles) | | List files, loose and in archives |
| [GetGlobalAnimTime](/kNVSE/reference/commands/#getglobalanimtime) | | Actor's animation clock |
| [GetkNVSESetting](/kNVSE/reference/commands/#getknvsesetting) | | Read a kNVSE.ini setting |
| [GetPlayingAnimBySequenceType](/kNVSE/reference/commands/#getplayinganimbysequencetype) | GetAnimByType | Details of the KF in a slot |
| [GetPlayingAnimSequencePaths](/kNVSE/reference/commands/#getplayinganimsequencepaths) | GetAnimsByType | Paths of the KFs in every slot |
| [IsAnimAdditive](/kNVSE/reference/commands/#isanimadditive) | | Whether a KF plays additively |
| [IsAnimPlayingAlt](/kNVSE/reference/commands/#isanimplayingalt) | | Whether an anim group is playing |
| [IsAnimQueued](/kNVSE/reference/commands/#isanimqueued) | | Whether a KF is queued |
| [IsAnimSequencePlaying](/kNVSE/reference/commands/#isanimsequenceplaying) | | Whether a KF is playing |
| [kNVSEReset](/kNVSE/reference/commands/#knvsereset) | | Reload override files |
| [kNVSEToggleSetting](/kNVSE/reference/commands/#knvsetogglesetting) | | Toggle an on/off setting |
| [LoadAnimation](/kNVSE/reference/commands/#loadanimation) | LoadAnim | Load a KF without playing it |
| [PlayAnimationPath](/kNVSE/reference/commands/#playanimationpath) | | Play a KF on an actor |
| [PlayAnimSequenceEx](/kNVSE/reference/commands/#playanimsequenceex) | | Play a sequence on any object |
| [PlayGroupAlt](/kNVSE/reference/commands/#playgroupalt) | | Play an anim group |
| [QueueNextAnim](/kNVSE/reference/commands/#queuenextanim) | | Use a KF for the next play of its group |
| [RegisterCustomAnimGroup](/kNVSE/reference/commands/#registercustomanimgroup) | | Run a script with custom group KFs |
| [RemoveAnimTextKey](/kNVSE/reference/commands/#removeanimtextkey) | | Remove a text key from a KF |
| [SetActorAnimationPath](/kNVSE/reference/commands/#setactoranimationpath) | | Override animations for an actor or everyone |
| [SetAnimAdditive](/kNVSE/reference/commands/#setanimadditive) | | Make a KF play additively |
| [SetAnimAdditiveInterpsWeightMult](/kNVSE/reference/commands/#setanimadditiveinterpsweightmult) | | Scale an additive KF per bone |
| [SetAnimCurrentTime](/kNVSE/reference/commands/#setanimcurrenttime) | | Jump a playing KF to a time |
| [SetAnimCycleType](/kNVSE/reference/commands/#setanimcycletype) | | Change a KF's cycle type |
| [SetAnimDestFrame](/kNVSE/reference/commands/#setanimdestframe) | | Set a KF's `fDestFrame` key |
| [SetAnimInterpPriority](/kNVSE/reference/commands/#setaniminterppriority) | | Set the priority of one bone |
| [SetAnimSequenceFrequencyAlt](/kNVSE/reference/commands/#setanimsequencefrequencyalt) | | Set a sequence's speed on any object |
| [SetAnimTextKeys](/kNVSE/reference/commands/#setanimtextkeys) | | Replace a KF's text keys |
| [SetAnimWeight](/kNVSE/reference/commands/#setanimweight) | | Set a KF's weight |
| [SetFormAnimationPath](/kNVSE/reference/commands/#setformanimationpath) | | Override animations for a form or list |
| [SetGlobalAnimTime](/kNVSE/reference/commands/#setglobalanimtime) | | Set the actor's animation clock |
| [SetkNVSESetting](/kNVSE/reference/commands/#setknvsesetting) | | Change a kNVSE.ini setting |
| [SetWeaponAnimationPath](/kNVSE/reference/commands/#setweaponanimationpath) | | Override animations for a weapon |
| [ThisAnim](/kNVSE/reference/commands/#thisanim) | | KF whose script is running |
| [ThisAnimDir](/kNVSE/reference/commands/#thisanimdir) | | Folder of that KF |

Aliases can be used in place of the command name.

## Common parameters

- **First person** (`bFirstPerson`, `bIsFirstPerson`, `first person`): matters only for the player, who has a
  separate first person skeleton. `1` works on the first person animations, `0` on the third person ones. Where the
  parameter is optional it defaults to `-1`, which means the view the player is in now. NPCs always use their own
  animations.
- **Sequence type** (`sequence id`): the slot an animation plays in. `0` idle, `1` movement, `2` left arm, `3` left
  hand, `4` weapon, `5` weapon up, `6` weapon down, `7` special idle.
- **Return values**: commands return `0` when the reference is not an actor (where one is needed), the KF is not found,
  or the action fails, and `1` on success unless stated otherwise.
- **Deferred actions**: [PlayAnimationPath](/kNVSE/reference/commands/#playanimationpath),
  [ActivateAnim](/kNVSE/reference/commands/#activateanim), [DeactivateAnim](/kNVSE/reference/commands/#deactivateanim),
  [CrossFadeAnims](/kNVSE/reference/commands/#crossfadeanims),
  [BlendToAnimFromPose](/kNVSE/reference/commands/#blendtoanimfrompose),
  [QueueNextAnim](/kNVSE/reference/commands/#queuenextanim), [SetAnimAdditive](/kNVSE/reference/commands/#setanimadditive)
  and [SetAnimAdditiveInterpsWeightMult](/kNVSE/reference/commands/#setanimadditiveinterpsweightmult) may run later in
  the frame when called for an NPC while the game is updating actors on other threads. They then return `1` at once,
  before the action has run.

## Registering overrides

These commands register animation overrides from a script, the same way as files in `AnimGroupOverride` folders. See
[Animation overrides](/kNVSE/reference/animation-overrides/) for how overrides are picked, variants, and conditions.

The `animation path` is either a single KF or a folder; a folder registers every `.kf` in it (loose or in a BSA) as
one set. Paths are relative to `Data\Meshes`. `enable` `1` adds the files, `0` removes them again. Each call is logged
to `kNVSE.log` with the script and mod that made it. The return value is `1` if at least one file was registered.

### SetWeaponAnimationPath

```
SetWeaponAnimationPath weapon:form firstPerson:int enable:int animationPath:string
```

Registers overrides used when an actor has `weapon` equipped. `firstPerson` `1` registers them for the player's first
person animations, `0` for third person.

```
SetWeaponAnimationPath WeapNV9mmPistol 1 1 "characters\_1stperson\mypistol"
```

### SetActorAnimationPath

```
[ref.]SetActorAnimationPath firstPerson:int enable:int animationPath:string [pollCondition:int] [condition:form] [matchBaseAnimGroupId:int]
```

Registers overrides for the calling actor. Without a calling reference the overrides apply to every actor, except
with `firstPerson` `1`, where they apply to the player (only the player has first person animations).

- `condition`: a script or lambda that decides whether the override is used; it should return `1` to use it.
- `pollCondition`: `1` checks the condition again while the animation plays instead of only when it starts.
- `matchBaseAnimGroupId`: `1` matches the anim group regardless of weapon type and hand variant.

```
playerRef.SetActorAnimationPath 0 1 "characters\_male\mymod\walk" 1 (begin function {} SetFunctionValue (playerRef.IsSneaking == 0) end)
```

### SetFormAnimationPath

```
SetFormAnimationPath form:form firstPerson:int enable:int animationPath:string [pollCondition:int] [condition:form] [matchBaseAnimGroupId:int]
```

Like [SetActorAnimationPath](/kNVSE/reference/commands/#setactoranimationpath), but for any `form`: a reference, an
NPC or creature base form, a race, a weapon, or a form list of those. A form list is read when the command runs, so
forms added to it later are not included.

```
SetFormAnimationPath MyRaceList 0 1 "characters\_male\mymod\idles"
```

### CopyAnimationsToForm

```
CopyAnimationsToForm fromForm:form toForm:form
```

Registers every override that is registered for `fromForm` (first and third person) for `toForm` as well. Returns `1`
if anything was copied.

```
CopyAnimationsToForm WeapNV9mmPistol MyNewPistol
```

### kNVSEReset

```
kNVSEReset
```

Console command for animators. Registers every override file again and reloads every KF from disk when it next plays,
so edited KFs can be tested without restarting the game. The player's animations restart if one of them was an
override. Calling it from a script prints a warning to the console: it is meant for the console only.

### RegisterCustomAnimGroup

```
RegisterCustomAnimGroup name:string script:form [cleanUpScript:form]
```

Registers a script for a custom anim group. A custom anim group is a KF in an override folder whose file name ends in
`__Name`, for example `mtidle__Reload.kf` for the group `Reload`. While an animation from the same folder plays,
`script` is called on the actor every frame with two arguments: the path of the custom group KF (string) and whether
it plays in first person (integer). `cleanUpScript` is called with the same arguments once that animation stops.
Names are not case sensitive. Returns `1` if the script was added, `0` if the same pair was already registered.

```
RegisterCustomAnimGroup "Reload" (begin function {string_var sPath, int iFirstPerson}
    ; ...
end)
```

## Playing animations

### PlayAnimationPath

```
ref.PlayAnimationPath path:string [firstPerson:int]
```

Plays the KF on the actor. If it is already playing it restarts. The KF does not need to be an override or part of the
actor's animations; it is loaded when needed. A KF that doesn't loop plays to its end; a looping one plays until
something stops it, such as [DeactivateAnim](/kNVSE/reference/commands/#deactivateanim).

```
playerRef.PlayAnimationPath "characters\_male\idleanims\myidle.kf"
```

### ActivateAnim

```
ref.ActivateAnim animSequencePath:string [bIsFirstPerson:int] [iPriority:int] [bStartOver:int] [fWeight:float] [fEaseInTime:float] [timeSyncSequencePath:string]
```

Starts the KF directly, with control over how it plays. A KF that is already playing is stopped first.

- `iPriority`: sequence priority, default `0`.
- `bStartOver`: `1` (default) starts from the beginning.
- `fWeight`: defaults to the KF's own weight.
- `fEaseInTime`: blend-in time in seconds; defaults to the KF's group blend-in, or `0` if it has none.
- `timeSyncSequencePath`: a KF to keep this one in time with. Fails if that KF isn't found.

```
playerRef.ActivateAnim "characters\_male\mymod\overlay.kf" 0 10 1 1.0 0.2
```

### DeactivateAnim

```
ref.DeactivateAnim animSequencePath:string [fEaseOutTime:float]
```

Stops a playing KF. `fEaseOutTime` is the blend-out time in seconds; it defaults to the KF's group blend-out, or `0`
if it has none. Additive KFs (see [SetAnimAdditive](/kNVSE/reference/commands/#setanimadditive)) are reset as they
stop.

```
playerRef.DeactivateAnim "characters\_male\mymod\overlay.kf" 0.3
```

### CrossFadeAnims

```
ref.CrossFadeAnims sourceSequencePath:string destSequencePath:string [bFirstPerson:int] [fEaseInTime:float] [iPriority:int] [bStartOver:int] [fWeight:float] [timeSyncSequencePath:string]
```

Fades the source KF out while the destination KF fades in. The defaults are those of
[ActivateAnim](/kNVSE/reference/commands/#activateanim), except `fEaseInTime`, which defaults to the blend time the
game would use between the two KFs.

```
playerRef.CrossFadeAnims "characters\_male\mtidle.kf" "characters\_male\mymod\pose.kf"
```

### BlendToAnim

```
ref.BlendToAnim sourceSequencePath:string destSequencePath:string [bFirstPerson:int] [fDuration:float] [fDestFrame:float] [fSourceWeight:float] [fDestWeight:float] [iPriority:int] [timeSyncSequencePath:string]
```

Blends from the source KF to the destination KF over `fDuration` seconds (default: the blend time the game would use
between them), starting the destination at time `fDestFrame` (default `0`). The weights default to each KF's own
weight; `iPriority` defaults to `0`.

```
playerRef.BlendToAnim "characters\_male\mtidle.kf" "characters\_male\mymod\pose.kf" 0 0.5
```

### BlendToAnimFromPose

```
ref.BlendToAnimFromPose sequencePath:string [bFirstPerson:int] [fDuration:float] [fDestFrame:float] [iPriority:int] [timeSyncSequencePath:string]
```

Blends from whatever pose the actor is in to the KF over `fDuration` seconds (default: the KF's blend time), starting it
at `fDestFrame` (default `0`).

```
playerRef.BlendToAnimFromPose "characters\_male\mymod\pose.kf" 0 0.4
```

### QueueNextAnim

```
ref.QueueNextAnim sAnimPath:string [bFirstPerson:int]
```

Makes the KF the one used the next time its anim group plays on the actor, in place of the normal choice. The KF must
have an anim group. Check it with [IsAnimQueued](/kNVSE/reference/commands/#isanimqueued).

```
playerRef.QueueNextAnim "characters\_male\mymod\reload_variant.kf"
```

### LoadAnimation

```
ref.LoadAnimation sequenceName:string bFirstPerson:int
```

Loads a KF for the reference without playing it, so a later play doesn't load it from disk. On a non-actor reference
it only finds sequences the object already has. In this version the `bFirstPerson` value is not applied: the third
person animations of the actor are used. Returns `1` if the KF was found or loaded.

```
playerRef.LoadAnimation "characters\_male\mymod\pose.kf" 0
```

### ForcePlayIdle

```
ref.ForcePlayIdle idle:form [pov:int]
```

Plays an idle form on the actor immediately, without checking its conditions. For the player, `pov` `1` plays it on the
third person animations and `2` on the first person ones; `0` (default) uses the animations the actor has now.

```
playerRef.ForcePlayIdle MyIdle 2
```

### ForceStopIdle

```
ref.ForceStopIdle [pov:int]
```

Stops the idle playing on the actor. `pov` works as in [ForcePlayIdle](/kNVSE/reference/commands/#forceplayidle).

### PlayGroupAlt

```
ref.PlayGroupAlt animGroup:animgroup [flags:int]
```

Plays an anim group on the actor, with the weapon type of the actor's current weapon applied to the group the same way
the game does. `flags` defaults to `1`. Returns `1` if the group played.

```
playerRef.PlayGroupAlt Equip
```

### CreateIdleAnimForm

```
CreateIdleAnimForm path:string [type:int]
```

Creates a new idle form that plays the KF at `path`, and returns it (store it in a reference variable to use with
[ForcePlayIdle](/kNVSE/reference/commands/#forceplayidle)). `type` is the sequence type the idle plays in (see
[Common parameters](/kNVSE/reference/commands/#common-parameters)); it defaults to `7`, special idle.

```
ref rIdle
set rIdle to CreateIdleAnimForm "characters\_male\idleanims\myidle.kf"
playerRef.ForcePlayIdle rIdle
```

### PlayAnimSequenceEx

```
ref.PlayAnimSequenceEx sequenceName:string [nodeName:string] [priority:int] [easeInTime:float]
```

Plays a sequence an object's model already has (embedded animations of activators, doors and the like). It looks for
the sequence on the model's root, or on the node named `nodeName`. `priority` defaults to `0`, `easeInTime` to `0`.

```
MyDoorRef.PlayAnimSequenceEx "Open"
```

## Controlling playing animations

### SetAnimCurrentTime

```
ref.SetAnimCurrentTime path:string time:float
```

Moves a playing KF to `time` seconds.

```
playerRef.SetAnimCurrentTime "characters\_male\mymod\pose.kf" 1.5
```

### SetAnimWeight

```
ref.SetAnimWeight animSequencePath:string weight:float
```

Sets the weight of a playing KF. Needs a calling reference.

### SetGlobalAnimTime

```
ref.SetGlobalAnimTime timePassed:float [bFirstPerson:int]
```

Sets the clock the actor's animations run on, in seconds. Playing KFs follow it, so this moves all of them at once.

### SetAnimCycleType

```
ref.SetAnimCycleType animSequencePath:string cycleType:int [firstPerson:int]
```

Sets how the KF behaves at its end: `0` loop, `1` reverse, `2` clamp (stop on the last frame). The KF is loaded if it
isn't already.

### SetAnimDestFrame

```
ref.SetAnimDestFrame animPath:string destFrame:float [firstPerson:int]
```

Sets the time of the KF's `fDestFrame` text key, adding the key if it doesn't have one. The KF is loaded if needed.
`firstPerson` defaults to `0`. See [Text keys](/kNVSE/reference/text-keys/).

### SetAnimAdditive

```
ref.SetAnimAdditive additiveAnimPath:string [firstPerson:int] [referencePoseAnimPath:string] [referencePoseTimePoint:float] [ignorePriorities:int]
```

Makes a KF play additively: it adds its difference from a reference pose on top of the animations playing under it
instead of replacing them. The reference pose is the KF `referencePoseAnimPath` at `referencePoseTimePoint` seconds
(default `0`); without one it is the actor's idle animation. `ignorePriorities` `1` applies it on top regardless of bone
priorities. Call it before playing the KF, then play it with [ActivateAnim](/kNVSE/reference/commands/#activateanim).

```
playerRef.SetAnimAdditive "characters\_male\mymod\breathing.kf"
playerRef.ActivateAnim "characters\_male\mymod\breathing.kf"
```

### SetAnimAdditiveInterpsWeightMult

```
ref.SetAnimAdditiveInterpsWeightMult animSequencePath:string rootNodeName:string weight:float recursive:int [firstPerson:int]
```

Scales how strongly an additive KF moves the bone `rootNodeName`. With `recursive` `1` it applies to every bone under
it as well. The KF must already be additive. Returns `0` if the bone isn't found.

```
playerRef.SetAnimAdditiveInterpsWeightMult "characters\_male\mymod\breathing.kf" "Bip01 L UpperArm" 0.5 1
```

### SetAnimInterpPriority

```
[ref.]SetAnimInterpPriority sAnimPath:string sInterpName:string iPriority:int
```

Sets the priority (`0` to `255`) of one bone (`sInterpName`, such as `Bip01 Spine`) in the KF. With a reference, it
changes the KF playing on it; without one, the KF as loaded, which affects every actor using it.

### CopyAnimPriorities

```
ref.CopyAnimPriorities sSourceAnimPath:string sDestAnimPath:string
```

Gives each bone of the destination KF the priority it has in the source KF. Both must be playing on the reference.
Returns the number of bones changed.

### SetAnimSequenceFrequencyAlt

```
ref.SetAnimSequenceFrequencyAlt sequenceName:string frequency:float [nodeName:string]
```

Sets the playback speed of a sequence on an object's model, found as in
[PlayAnimSequenceEx](/kNVSE/reference/commands/#playanimsequenceex). `1` is normal speed.

## Querying animations

### IsAnimSequencePlaying

```
ref.IsAnimSequencePlaying path:string
```

Returns `1` if the KF is playing on the actor and not fading out. For the player it looks in the current view first,
then the other.

### IsAnimPlayingAlt

```
ref.IsAnimPlayingAlt animGroup:animgroup
```

Returns `1` if the actor is playing the anim group, whatever its weapon type and hand variant.

```
if playerRef.IsAnimPlayingAlt ReloadA
```

### IsAnimQueued

```
ref.IsAnimQueued sAnimPath:string
```

Returns `1` if the KF is waiting in the actor's queue from [QueueNextAnim](/kNVSE/reference/commands/#queuenextanim).

### IsAnimAdditive

```
ref.IsAnimAdditive animSequencePath:string
```

Returns `1` if the playing KF is additive.

### GetActiveAnims

```
ref.GetActiveAnims [bIsFirstPerson:int]
```

Returns an array of the paths of every KF playing on the actor.

```
array_var aAnims
let aAnims := playerRef.GetActiveAnims
```

### GetPlayingAnimSequencePaths

```
ref.GetPlayingAnimSequencePaths [bIsFirstPerson:int]
```

Alias: `GetAnimsByType`. Returns an array with one path for each sequence type (index `0` idle to `7` special idle);
an empty string where nothing plays.

### GetPlayingAnimBySequenceType

```
ref.GetPlayingAnimBySequenceType sequenceId:int [bIsFirstPerson:int]
```

Alias: `GetAnimByType`. Returns a string map with the details of the KF playing in the sequence type slot (`0` to `7`),
with the same keys as [GetAnimationAttributes](/kNVSE/reference/commands/#getanimationattributes).

### GetAnimPathBySequenceType

```
ref.GetAnimPathBySequenceType sequenceId:int [bIsFirstPerson:int]
```

Alias: `GetAnimPathByType`. Returns the path (string) of the KF playing in the sequence type slot, or an empty string.

```
string_var sWeaponAnim
let sWeaponAnim := playerRef.GetAnimPathBySequenceType 4
```

### GetAnimationAttributes

```
[ref.]GetAnimationAttributes path:string
```

Alias: `GetAnimAttrs`. Returns a string map describing the KF. With a reference it looks at the KF playing on it;
without one, at the KF as loaded.

| Key | Meaning |
| --- | --- |
| `sequenceName` | path of the KF |
| `seqWeight` | weight |
| `cycleType` | `0` loop, `1` reverse, `2` clamp |
| `frequency` | playback speed |
| `beginKeyTime`, `endKeyTime` | first and last key time |
| `accumRootName` | the node that carries root motion |
| `animGroupId`, `animGroupName` | anim group |
| `sequenceType` | sequence type slot |
| `keyType` | the group's action type |
| `textKeyTimes`, `textKeyValues` | arrays of text key times and texts |

With a reference it also has the play state: `lastTime`, `weightedLastTime`, `lastScaledTime`, `state`, `offset`,
`startTime`, `endTime`, `calculatedTime` (the current time in the KF), and `multiplier` (the speed multiplier for the
group, such as the rate of fire for attacks).

### GetAnimationsByAnimGroup

```
ref.GetAnimationsByAnimGroup animGroup:animgroup [bIsFirstPerson:int]
```

Alias: `GetAnimsByGroup`. Returns an array of the KFs the actor can play for the anim group, with its current weapon
applied. If overrides are registered for the group these are the enabled override files; otherwise the game's own KFs
for the group.

### GetAnimCurrentTime

```
ref.GetAnimCurrentTime path:string
```

Returns the current time, in seconds, of a playing KF.

### GetGlobalAnimTime

```
ref.GetGlobalAnimTime [bFirstPerson:int]
```

Returns the clock the actor's animations run on, in seconds. See
[SetGlobalAnimTime](/kNVSE/reference/commands/#setglobalanimtime).

### GetAnimWeight

```
ref.GetAnimWeight animSequencePath:string
```

Returns the weight of a playing KF.

### GetAnimInterpPriority

```
[ref.]GetAnimInterpPriority sAnimPath:string sInterpName:string
```

Returns the priority of one bone in the KF, or `-1` if the KF or bone isn't found. The reference works as in
[SetAnimInterpPriority](/kNVSE/reference/commands/#setaniminterppriority).

### GetAnimHandType

```
ref.GetAnimHandType sAnimPath:string
```

Returns the weapon type number from the anim group of a playing KF (the part of the group that changes with the
weapon, such as one-handed pistol or two-handed rifle), or `-1` if it isn't found.

### GetAnimMovementSpeedMult

```
ref.GetAnimMovementSpeedMult
```

Returns the speed multiplier the actor's movement animations play at.

## Text keys

These change the text keys of a KF as loaded, which affects every actor that uses it. See
[Text keys](/kNVSE/reference/text-keys/) for the keys kNVSE understands.

### SetAnimTextKeys

```
[ref.]SetAnimTextKeys animPath:string textKeyTimes:array textKeyValues:array [pointOfView:int]
```

Replaces every text key of the KF: `textKeyTimes` holds the times in seconds, `textKeyValues` the texts, in the same
order and of the same size. With an actor reference the KF is loaded if needed; `pointOfView` `1` uses the third person
animations and `2` the first person ones. The KF must not be playing. If the game fails to parse the new keys for the
KF's anim group, the old ones are kept and the command returns `0`. The command uses NVSE expression syntax.

```
playerRef.SetAnimTextKeys "characters\_male\mymod\attack.kf" (ar_List 0, 0.4, 1.2) (ar_List "Start", "Hit", "End")
```

### AddAnimTextKey

```
[ref.]AddAnimTextKey sAnimPath:string fTime:float sTextKey:string
```

Adds a text key at `fTime` seconds. With a reference the KF must be playing on it; without one it is the KF as
loaded.

```
AddAnimTextKey "characters\_male\mymod\attack.kf" 0.5 "SoundPlay: WPNPistolFire"
```

### RemoveAnimTextKey

```
[ref.]RemoveAnimTextKey sAnimPath:string iIndex:int
```

Removes the text key at position `iIndex` (`0` is the first). The KF is found as in
[AddAnimTextKey](/kNVSE/reference/commands/#addanimtextkey). Returns `1` if a key was removed.

### GetAnimTextKeyTime

```
ref.GetAnimTextKeyTime sAnimPath:string sTextKey:string
```

Returns the time of the first text key with the text `sTextKey` in a KF playing on the actor, or `-1` if there is
none.

```
float fHitTime
set fHitTime to playerRef.GetAnimTextKeyTime "characters\_male\mymod\attack.kf" "Hit"
```

### ThisAnim

```
ThisAnim
```

Returns the path (string) of the KF whose script kNVSE is running, for scripts started by text keys or by
[RegisterCustomAnimGroup](/kNVSE/reference/commands/#registercustomanimgroup). Empty elsewhere.

### ThisAnimDir

```
ThisAnimDir
```

Returns the folder (string) of the KF from [ThisAnim](/kNVSE/reference/commands/#thisanim). Use it to refer to files
next to the KF.

## Settings

These read and change the settings of `kNVSE.ini` while the game runs. A setting is named by its INI key, such as
`bBlendSmoothing`, or by that key without its type letter and without a `Fix` prefix (`BlendSmoothing`,
`SpineBlendBug` for `bFixSpineBlendBug`); names are not case sensitive. Changes are not saved to the INI. See
[Settings](/kNVSE/reference/settings/) for every setting.

### GetkNVSESetting

```
GetkNVSESetting sName:string
```

Returns the number value of the setting (`1`/`0` for on/off settings), or `0` if there is no such setting or it is a
text setting.

```
if GetkNVSESetting "bBlendSmoothing"
```

### SetkNVSESetting

```
SetkNVSESetting sName:string sValue:string
```

Sets the setting to `sValue`, given as text: a number for number and on/off settings. Returns `1` if it was set, `0` if
the setting doesn't exist or the value isn't a number.

```
SetkNVSESetting "bBlendSmoothing" "0"
```

### kNVSEToggleSetting

```
kNVSEToggleSetting sFeatureName:string
```

Switches an on/off setting and returns its new value (`1` or `0`). Returns `0` for other settings.

```
kNVSEToggleSetting "BlendSmoothing"
```

## Miscellaneous

### ForceFireWeapon

```
ref.ForceFireWeapon
```

Makes the actor fire its weapon once.

### CanFireWeapon

```
ref.CanFireWeapon
```

Returns `1` if the actor could fire its weapon now: not in a menu (player), not knocked out, paralyzed, staggered,
sitting or dead, among the game's other checks.

### EjectWeapon

```
ref.EjectWeapon
```

Ejects a shell casing from the actor's equipped weapon, as the weapon's `Eject` text key does. Does nothing for melee
weapons.

### EraseCurrentAnimAction

```
ref.EraseCurrentAnimAction
```

Sets the actor's current animation action (attack, reload and so on) to none.

### GetDirectoryFiles

```
GetDirectoryFiles sPath:string [archiveType:int]
```

Returns an array of the files that match `sPath`, loose and in BSAs. `sPath` is relative to the game folder; `Data\` is
added when missing. Use a wildcard to match files: `meshes\characters\_male\mymod\*.kf`. `archiveType` limits the
archive types searched; by default all are.

```
array_var aFiles
let aFiles := GetDirectoryFiles "meshes\characters\_male\mymod\*.kf"
```

### CloneAnimation

```
ref.CloneAnimation
```

Has no effect.
