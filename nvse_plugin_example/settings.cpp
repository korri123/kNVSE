#include "settings.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <optional>

#include "SimpleINILibrary.h"
#include "string_view_util.h"
#include "utility.h"

PluginINISettings g_pluginSettings;

namespace Settings
{
	namespace
	{
		constexpr auto kIniPath = R"(Data\NVSE\Plugins\kNVSE.ini)";

		constexpr auto kLogging = "Logging";
		constexpr auto kBlending = "Blending";
		constexpr auto kTransitions = "Transitions";
		constexpr auto kAnimFixes = "Animation Fixes";
		constexpr auto kGameFixes = "Game Fixes";
		// In the menu's order: what players change first, logging last
		constexpr const char* kCategories[] = { kBlending, kTransitions, kAnimFixes, kGameFixes, kLogging };

		constexpr const char* kLogTargets[] = { "Off", "File", "Console" };

		auto& s = g_pluginSettings;

		// Keys of settings that were removed or renamed: left in the INI they would look like they do something
		constexpr std::pair<const char*, const char*> kRemovedKeys[] = {
			{ "Blend Fixes", "fBlendSmoothingRate" }, { "Blend Fixes", "fBlendEaseCurve" },
			{ "Anim Fixes", "bFixLoopingReloadStance" }, { "Anim Fixes", "bFixReloadStance" },
		};

		// In the order the keys are added to a new INI
		const Setting s_settings[] =
		{
			{ .section = "General", .key = "iConsoleLogLevel", .value = &g_logLevel, .defaultValue = 1, .min = 0, .max = 2, .valueNames = kLogTargets,
				.label = "Log Level", .category = kLogging, .apply = Apply::Live,
				.summary = "Controls whether kNVSE writes general logs to kNVSE.log and the console.",
				.description = "Controls general logging output: 0 disables logging, 1 writes to kNVSE.log, and 2 writes to both kNVSE.log and the in-game console." },
			{ .section = "General", .key = "iErrorLogLevel", .value = &g_errorLogLevel, .defaultValue = 1, .min = 0, .max = 2, .valueNames = kLogTargets,
				.label = "Error Log Level", .category = kLogging, .apply = Apply::Live,
				.summary = "Controls whether kNVSE writes error messages to kNVSE.log and the console.",
				.description = "Controls error logging output: 0 disables error logs, 1 writes to kNVSE.log, and 2 writes to both kNVSE.log and the in-game console." },
			{ .section = "Blend Fixes", .key = "bBlendSmoothing", .value = &s.blendSmoothing, .defaultValue = 1,
				.label = "Blend Smoothing", .category = kBlending, .apply = Apply::Restart,
				.summary = "Smooths out abrupt snaps when animations switch without blending.",
				.description = "Smooths abrupt snaps during animation switches by fading out the previous pose whenever blend weights jump suddenly. Normal smooth blends keep their original timing. Most other blending and transition features require this setting. Animators can opt individual KFs out with the noBlendSmoothing text key." },
			{ .section = "Blend Fixes", .key = "fBlendSmoothness", .value = &s.blendSmoothness, .defaultValue = 0, .min = 0, .max = 1, .step = 0.05,
				.label = "Blend Softness", .category = kBlending, .apply = Apply::Live, .requirements = { "bBlendSmoothing" },
				.summary = "Softens normal animation blends (0 keeps original timing; higher values ease more slowly).",
				.description = "Controls how softly normal blends settle into the new pose, from 0 (exact authored blend timing) to 1 (softer easing that settles roughly 0.25 seconds later). Visual only: gameplay timing such as firing after aiming and text keys is unchanged. Skips very short blends (2 frames or less), animations with noBlendSmoothing, and blends using a named blendCurve text key. Requires bBlendSmoothing." },
			{ .section = "Blend Fixes", .key = "bFixSpineBlendBug", .value = &s.fixSpineBlendBug, .defaultValue = 1,
				.label = "Fix Aim Spine Blend", .category = kBlending, .apply = Apply::RestartToEnable, .requirements = { "bBlendSmoothing" },
				.summary = "Fixes the 3rd-person spine snapping upright when aiming while looking up or down.",
				.description = "Cross-fades aim pitch animations cleanly when entering or leaving 3rd-person aim while looking up or down, preventing the spine from snapping upright. Requires bBlendSmoothing, and is also required for bAimTransitions." },
			{ .section = "Blend Fixes", .key = "bFixWeaponHandBlend", .value = &s.fixWeaponHandBlend, .defaultValue = 1,
				.label = "Keep Weapon In Hand", .category = kBlending, .apply = Apply::Live,
				.summary = "Keeps the weapon aligned with the holding hand during blends and low-FPS animations.",
				.description = "Detects which hand is holding the weapon and blends the weapon relative to that hand, preventing weapons from floating or detaching during hand-offs, blends, and low-framerate animations. Animators can override detection per KF with weaponSpace: right, left, body, auto, or off. Requires bBlendSmoothing." },
			{ .section = "Blend Fixes", .key = "bKeepLeftHandOnWeapon", .value = &s.keepLeftHandOnWeapon, .defaultValue = 1,
				.label = "Keep Left Hand On Weapon", .category = kBlending, .apply = Apply::Live, .requirements = { "bFixWeaponHandBlend" },
				.summary = "Keeps the left hand glued to two-handed weapons during blends.",
				.description = "Uses left-arm IK during blends between animations that hold a two-handed weapon (such as hip to iron sights) so the left hand does not slide off the foregrip mid-blend. Animations that intentionally lift the left hand off the weapon are preserved. Requires bBlendSmoothing and bFixWeaponHandBlend." },
#if _DEBUG
			{ .section = "Blend Fixes", .key = "bWeaponHandBlendDebugLog", .value = &s.weaponHandBlendDebugLog, .defaultValue = 0,
				.label = "Log Weapon Hands", .category = kLogging, .apply = Apply::Live, .requirements = { "bFixWeaponHandBlend" },
				.summary = "Logs which hand holds the weapon in each animation.",
				.description = "Logs how long each animation holds the weapon in each hand to kNVSE.log, as detected by bFixWeaponHandBlend." },
#endif
			{ .section = "Blend Fixes", .key = "bFixBlendFromPose", .value = &s.fixBlendFromPose, .defaultValue = 1,
				.label = "Smooth Weapon Draw", .category = kBlending, .apply = Apply::RestartToEnable, .requirements = { "bBlendSmoothing" },
				.summary = "Weapon draws ease in smoothly instead of blending from a frozen pose.",
				.description = "Replaces the game's frozen pose snapshot on weapon draws with a normal ease-in so underlying movement and idle animations keep playing during the draw instead of freezing. Knocked-down, ragdolled, and dead actors, Pip-Boy animations, and special/dynamic idles keep vanilla pose blending. Requires bBlendSmoothing." },
			{ .section = "Blend Fixes", .key = "bFixWeaponParentSwitch", .value = &s.fixWeaponParentSwitch, .defaultValue = 1,
				.label = "Fix Weapon Jump On Draw/Holster", .category = kBlending, .apply = Apply::Live, .requirements = { "bBlendSmoothing" },
				.summary = "Stops weapons from jumping or clipping when moving between hand and holster.",
				.description = "Fixes three equip/unequip glitches: weapons briefly flying away from the hand or holster at the Attach/Detach switch, rifles flashing in front of the body when the weapon track switches a frame late, and armed run animations pulling a holstered rifle out of its holster when switching to 3rd person. Requires bBlendSmoothing." },
			{ .section = "Blend Fixes", .key = "bEaseWeaponHolster", .value = &s.easeWeaponHolster, .defaultValue = 1,
				.label = "Ease Weapon Into Holster", .category = kBlending, .apply = Apply::Live, .requirements = { "bBlendSmoothing", "bFixWeaponParentSwitch" },
				.summary = "Moves the weapon smoothly into its holster instead of snapping on Detach.",
				.description = "Smoothly eases the weapon from where the hand releases it at the Detach key into its holster over 0.15 seconds of animation time, instead of snapping immediately into place. Drawing a weapon still snaps cleanly into the hand. Requires bBlendSmoothing and bFixWeaponParentSwitch." },
			{ .section = "Blend Fixes", .key = "bFixGaitSwitch", .value = &s.fixGaitSwitch, .defaultValue = 1,
				.label = "Keep Walk Cycles In Step", .category = kBlending, .apply = Apply::Live, .requirements = { "bBlendSmoothing" },
				.summary = "Matches foot position when switching between walk or run cycles.",
				.description = "Starts the incoming walk or run animation at the matching foot position instead of frame 0 when switching between same-direction movement cycles (such as drawing/holstering, sneaking, or power armor), preventing foot sliding and scissoring. Used when animations do not share m: text keys. Requires bBlendSmoothing." },
			{ .section = "Blend Fixes", .key = "bFixMovementMorphKeys", .value = &s.fixMovementMorphKeys, .defaultValue = 1,
				.label = "Sync Walk Cycles By Text Keys", .category = kBlending, .apply = Apply::Live, .requirements = { "bBlendSmoothing" },
				.summary = "Keeps walks and runs in step using their m: footstep text keys.",
				.description = "Synchronizes looping movement animations that share the same set of m: text keys (such as m:L and m:R), even when the two animations animate different bone counts or start on different m: keys. Takes priority over bFixGaitSwitch when both animations have matching m: keys. Requires bBlendSmoothing." },
			{ .section = "Blend Fixes", .key = "bFixOverlappingBlends", .value = &s.fixOverlappingBlends, .defaultValue = 1,
				.label = "Blend Overlapping Transitions", .category = kBlending, .apply = Apply::Live, .requirements = { "bBlendSmoothing" },
				.summary = "Smoothly blends overlapping transitions on the same bone, like holstering while running.",
				.description = "Blends simultaneous animation transitions affecting the same bone (such as holstering a weapon while a run transitions to unarmed, or aiming while changing strafe direction), preventing limbs from stalling or snapping when more than two priorities overlap. Requires bBlendSmoothing." },
			{ .section = "Blend Fixes", .key = "bMovementTransitions", .value = &s.movementTransitions, .defaultValue = 1,
				.label = "Movement Start/Stop Animations", .category = kTransitions, .apply = Apply::Live, .requirements = { "bBlendSmoothing" },
				.summary = "Plays custom _start and _stop animations when starting or stopping a walk or run.",
				.description = "Enables _start and _stop walk/run transition KFs in AnimGroupOverride folders (such as mtforward_start.kf or 2hafastforward_stop_a.kf). Start animations transition to the walk/run at their End key, and stop animations pick the variant closest to the current foot stride before blending to idle at End. NPCs start stopping early so root motion lands at their path destination. In 1st person, 3rd-person transition KFs only play if they contain allowFirstPerson. Requires bBlendSmoothing." },
			{ .section = "Blend Fixes", .key = "bAimTransitions", .value = &s.aimTransitions, .defaultValue = 1,
				.label = "Aim Start/Stop Animations", .category = kTransitions, .apply = Apply::Live, .requirements = { "bBlendSmoothing", "bFixSpineBlendBug" },
				.summary = "Plays custom _start and _stop animations when raising and lowering weapon sights.",
				.description = "Enables player aim transition KFs in AnimGroupOverride folders named after the aimIS group (such as 2haaimis_start.kf for hip-to-sights and 2haaimis_stop.kf for sights-to-hip). Transitions hand over to the target aim animation at End, and reverse smoothly if aim is toggled partway. Firing waits until the transition finishes. In 3rd person, aim transitions follow vertical pitch automatically. Requires bBlendSmoothing and bFixSpineBlendBug." },
			{ .section = "General", .key = "bFixAttackISTransition", .value = &s.fixAttackISTransition, .defaultValue = 1,
				.label = "Blend Aimed & Hip Attacks", .category = kBlending, .apply = Apply::Live,
				.summary = "Blends between iron-sight and hip-fire attack animations when toggling aim mid-attack.",
				.description = "Cross-fades between iron-sight and hip-fire attack animations when the player presses or releases the aim button after an attack passes its Hit key, preventing aimed attack animations from staying stuck on screen after releasing aim." },
			{ .section = "Blend Fixes", .key = "bFixBlendSamePriority", .value = &s.fixBlendSamePriority, .defaultValue = 1,
				.label = "Fix Same Priority Flicker", .category = kBlending, .apply = Apply::Live,
				.summary = "Fixes flickering when two weapon animations share the same bone priority.",
				.description = "Fixes weapon and arm flickering when two weapon animations with identical bone priorities blend while an idle is active, which otherwise caused the game to blend them against the idle. Skipped for animations with a noFix text key." },
			{ .section = "Anim Fixes", .key = "bFixEndKeyTimeShorterThanStopTime", .value = &s.fixEndKeyTimeShorterThanStopTime, .defaultValue = 1,
				.label = "Fix Stop Time Past Last Key", .category = kAnimFixes, .apply = Apply::NewAnimations,
				.summary = "Fixes KFs whose stop time extends past their last bone keyframe.",
				.description = "Repairs exported KFs whose stop time is later than the final bone transform keyframe by pulling the stop time back to the last keyframe, and extends shorter individual bone tracks to the stop time to avoid out-of-bounds reads. Skipped for animations with a noFix text key." },
			{ .section = "Anim Fixes", .key = "bFixWrongAKeyInRespectEndKeyAnim", .value = &s.fixWrongAKeyInRespectEndKeyAnim, .defaultValue = 1,
				.label = "Fix Wrong a: Keys", .category = kAnimFixes, .apply = Apply::NewAnimations,
				.summary = "Fixes mismatched a: attack-chain text keys in 1st-person respectEndKey animations.",
				.description = "Rewrites mismatched a: next-attack text keys in 1st-person attack animations using respectEndKey so attacks do not chain to the wrong group, unless the 3rd-person animation uses the same a: key. Skipped for animations with a noFix text key." },
			{ .section = "Anim Fixes", .key = "bFixWrongPrnKey", .value = &s.fixWrongPrnKey, .defaultValue = 1,
				.label = "Fix Wrong prn Keys", .category = kAnimFixes, .apply = Apply::NewAnimations,
				.summary = "Fixes invalid prn: parent-node text keys in 1st-person respectEndKey animations.",
				.description = "Replaces invalid prn: parent-node text keys in 1st-person equip and unequip animations using respectEndKey with the standard hand or holster bone. Skipped for animations with a noFix text key." },
			{ .section = "Anim Fixes", .key = "bFixWrongAnimName", .value = &s.fixWrongAnimName, .defaultValue = 1,
				.label = "Fix Wrong Animation Names", .category = kAnimFixes, .apply = Apply::NewAnimations,
				.summary = "Fixes KFs whose internal sequence name does not match their filename's anim group.",
				.description = "Fixes AnimGroupOverride KFs whose internal sequence name differs from the valid animation group named by the file. Skipped for animations with a noFix text key." },
			{ .section = "Anim Fixes", .key = "bFixMissingPrnKey", .value = &s.fixMissingPrnKey, .defaultValue = 1,
				.label = "Fix Missing prn Keys", .category = kAnimFixes, .apply = Apply::NewAnimations,
				.summary = "Adds missing prn: keys to 1st-person respectEndKey equip and unequip animations.",
				.description = "Adds a default prn: text key (Bip01 R Hand for equip, Bip01 Translate for unequip) to 1st-person equip/unequip animations using respectEndKey when the key is missing. Skipped for animations with a noFix text key." },
			{ .section = "Anim Fixes", .key = "bFixReloadStartAllowReloadTweak", .value = &s.fixReloadStartAllowReloadTweak, .defaultValue = 1,
				.label = "Allow Reload In Attack Fix", .category = kGameFixes, .apply = Apply::Live,
				.summary = "Fixes looping reloads stalling with Stewie's Allow Reload In Attack tweak.",
				.description = "Fixes looping reload start animations stalling when reloading right as an attack finishes while Stewie's Tweaks' Allow Reload In Attack option is enabled." },
			{ .section = "Anim Fixes", .key = "bFixWeaponStance", .value = &s.fixWeaponStance, .defaultValue = 1,
				.label = "Instant Stance Change", .category = kGameFixes, .apply = Apply::Live,
				.summary = "Immediately updates weapon animations when crouching, standing, or swimming.",
				.description = "Cross-fades the player's active weapon animation (attack, reload, equip, unequip) into the new stance immediately when sneaking, standing up, or entering water, instead of waiting for the current animation or reload shell to finish." },
			{ .section = "Anim Fixes", .key = "bFixShortGaitBlend", .value = &s.fixShortGaitBlend, .defaultValue = 1,
				.label = "Fix Short Walk Blends", .category = kAnimFixes, .apply = Apply::NewAnimations,
				.summary = "Raises walk and run blend times shorter than 0.2 seconds up to 0.2 seconds.",
				.description = "Raises Blend, BlendIn, and BlendOut text keys below 6 frames (0.2 seconds) up to 6 frames on walk and run animations so fast-blending walks (such as vanilla 1hpfastforward.kf and 2hlfastforward.kf) do not snap. Start/stop transitions and KFs with a noFix text key are left unchanged." },
			{ .section = "Anim Fixes", .key = "sLegacyAnimTimePaths", .value = &s.legacyAnimTimePathsText, .defaultText = "B42Inject,B42Interact,B42Loot",
				.label = "Legacy Anim Time Paths", .category = kAnimFixes, .apply = Apply::Live,
				.summary = "Path substrings that use legacy kNVSE animation timing for older mods.",
				.description = "Comma-separated list of path substrings (no spaces around commas) that use legacy kNVSE animation timing so older mods relying on earlier kNVSE behavior continue working. Configured in kNVSE.ini or via console (not shown in the in-game menu)." },
			{ .section = "Engine Fixes", .key = "bFixLoopingReloads", .value = &s.fixLoopingReloads, .defaultValue = 1,
				.label = "Fix Looping Reloads", .category = kGameFixes, .apply = Apply::Live,
				.summary = "Fixes vanilla looping reload bugs when sneaking or cancelling with a shot.",
				.description = "Fixes vanilla looping reload animation bugs where sneaking or cancelling a looping reload by firing could select the wrong animation group (such as playing a swimming animation while crouched). Reference video: https://www.youtube.com/watch?v=Vnh2PG-D15A" },
			{ .section = "Engine Fixes", .key = "bFixModReloadAnims", .value = &s.fixModReloadAnims, .defaultValue = 1,
				.label = "Fix Extended Magazine Reloads", .category = kGameFixes, .apply = Apply::Restart,
				.summary = "Fixes reloads on weapons whose magazine mod switches looping vs. standard reload.",
				.description = "Fixes weapons whose Increase Clip Capacity mod changes the reload animation between a looping reload (ReloadW-Z) and a non-looping reload, which otherwise failed to play or only looped once." },
			{ .section = "Engine Fixes", .key = "bFixNPCLoopingReloads", .value = &s.fixNPCLoopingReloads, .defaultValue = 1,
				.label = "Fix NPC Looping Reloads", .category = kGameFixes, .apply = Apply::Restart,
				.summary = "Makes NPCs load looping-reload weapons one round per loop, like the player.",
				.description = "Fixes NPCs refilling the entire magazine of a looping-reload weapon (such as the Cowboy Repeater or Lever-Action Shotgun) in a single cycle. With this enabled, NPCs load one round per loop just like the player." },
			{ .section = "Engine Fixes", .key = "bFixAccumRootBlend", .value = &s.fixAccumRootBlend, .defaultValue = 1,
				.label = "Fix Root Motion Blends", .category = kGameFixes, .apply = Apply::Live,
				.summary = "Fixes actors stalling for a frame when root-motion animations start or stop blending.",
				.description = "Fixes a Gamebryo bug that dropped a frame of root motion whenever a root-motion animation joined or left a blend, causing actors to briefly stutter. Most noticeable with bMovementTransitions start and stop animations." },
			{ .section = "Engine Fixes", .key = "bFixRootMotionAfterMovement", .value = &s.fixRootMotionAfterMovement, .defaultValue = 1,
				.label = "Keep Lunges After Running", .category = kGameFixes, .apply = Apply::Live,
				.summary = "Fixes actors losing the start of a lunging attack started from a run.",
				.description = "Fixes a vanilla bug that dropped all root motion while a walk or run faded out after the actor stopped, so an NPC that ran into a forward power attack stood in place for the first part of its lunge (most of it at a fast attack speed). Animations without root motion still stop the actor as before." },
			{ .section = "Engine Fixes", .key = "bFixAimUpDownVariants", .value = &s.fixAimUpDownVariants, .defaultValue = 1,
				.label = "Fix Aim Pitch Animations", .category = kGameFixes, .apply = Apply::Restart,
				.summary = "Fixes 3rd-person aim and attack animations failing to follow vertical aim pitch.",
				.description = "Matches 3rd-person Up/Down aim and attack variants by filename so vertical aiming works properly when an animation group has multiple KFs or duplicate archive entries (fixing weapons such as the Service Rifle and Assault Carbine)." },
			{ .section = "Engine Fixes", .key = "bFixIdleStrafing", .value = &s.fixIdleStrafing, .defaultValue = 1,
				.label = "Strafe During Idles", .category = kGameFixes, .apply = Apply::Restart,
				.summary = "Lets the player strafe and turn sideways while playing an idle animation.",
				.description = "Allows the player to strafe and turn sideways during idle animations." },
			{ .section = "Blend Fixes", .key = "bFixBlendAnimMultipliers", .value = &s.fixBlendAnimMultipliers, .defaultValue = 1,
				.label = "Scale Blends With Animation Speed", .category = kBlending, .apply = Apply::Live,
				.summary = "Shortens blend times when animations play faster than normal speed.",
				.description = "Divides blend times by the animation speed multiplier whenever an animation plays faster than 1x speed (such as from reload or attack speed buffs), preventing sped-up 1st-person animations from playing twice during a blend." },
			{ .section = "Engine Fixes", .key = "bJamAfterShot", .value = &s.jamAfterShot, .defaultValue = 0,
				.label = "Jam After Shot", .category = kGameFixes, .apply = Apply::Live,
				.summary = "A jamming weapon fires its shot and finishes the attack before playing the jam.",
				.description = "Changes weapon condition jams so the weapon fires its shot, finishes the current attack animation (or current cycle of an attack loop), and then plays the jam animation, instead of jamming before firing. Attacking again before the animation finishes triggers the jam immediately. Never jams on the final round of a magazine. Applies to the player and NPCs." },
		};

		constexpr size_t kNumSettings = std::size(s_settings);
		// Each setting's value as text as last read from or written to the INI
		std::string s_savedText[kNumSettings];
		// Changed in the menu this session: only those are saved (script commands change settings for the session)
		bool s_menuEdited[kNumSettings];
		// A value chosen this session that takes effect only after a restart (Apply::Restart, or RestartToEnable switched
		// on): the menu and the INI show it, the code keeps reading the value it was set up for
		std::optional<double> s_pending[kNumSettings];

		size_t IndexOf(const Setting& setting)
		{
			return &setting - s_settings;
		}

		std::string_view ShortName(std::string_view key)
		{
			key.remove_prefix(1);
			if (key.size() > 3 && sv::starts_with_ci(key, "fix"))
				key.remove_prefix(3);
			return key;
		}

		double Clamp(const Setting& setting, double number)
		{
			if (setting.IsBool())
				return number != 0.0 ? 1.0 : 0.0;
			if (setting.min < setting.max)
				return std::clamp(number, setting.min, setting.max);
			return number;
		}

		void OnChanged(const Setting& setting)
		{
			if (setting.value == decltype(setting.value)(&g_pluginSettings.legacyAnimTimePathsText))
			{
				const auto& text = g_pluginSettings.legacyAnimTimePathsText;
				g_pluginSettings.legacyAnimTimePaths = text.empty() ? std::vector<std::string>() : SplitString(text);
			}
		}

		// Writes the value the code reads
		void Assign(const Setting& setting, double number)
		{
			number = Clamp(setting, number);
			std::visit([&]<typename T>(T* value)
			{
				if constexpr (std::is_same_v<T, bool>)
					*value = number != 0.0;
				else if constexpr (std::is_same_v<T, int>)
					*value = static_cast<int>(std::lround(number));
				else if constexpr (std::is_same_v<T, float>)
					*value = static_cast<float>(number);
			}, setting.value);
			OnChanged(setting);
		}

		// The number in the setting's text format (floats as std::format writes them)
		std::string FormatNumber(const Setting& setting, double number)
		{
			return std::visit([&]<typename T>(T*) -> std::string
			{
				if constexpr (std::is_same_v<T, bool>)
					return number != 0.0 ? "1" : "0";
				else if constexpr (std::is_same_v<T, int>)
					return std::format("{}", static_cast<int>(std::lround(number)));
				else if constexpr (std::is_same_v<T, float>)
					return std::format("{}", static_cast<float>(number));
				else
					return {};
			}, setting.value);
		}

		// At load: every value takes effect, the hooks are written for it
		void SetDefault(const Setting& setting)
		{
			if (setting.IsString())
				*std::get<std::string*>(setting.value) = setting.defaultText;
			else
				Assign(setting, setting.defaultValue);
		}

		// Writes the value chosen (one that waits for a restart too) in the INI's text format: floats with six decimals.
		void Write(CSimpleIniA& ini, const Setting& setting, bool withComment)
		{
			const auto comment = withComment ? std::format("; {}", setting.description) : std::string();
			const char* commentText = withComment ? comment.c_str() : nullptr;
			std::visit([&]<typename T>(T* value)
			{
				if constexpr (std::is_same_v<T, std::string>)
					ini.SetValue(setting.section, setting.key, value->c_str(), commentText);
				else if constexpr (std::is_same_v<T, float>)
					ini.SetDoubleValue(setting.section, setting.key, GetNumber(setting), commentText);
				else
					ini.SetLongValue(setting.section, setting.key, std::lround(GetNumber(setting)), commentText);
			}, setting.value);
		}
	}

	std::span<const Setting> All()
	{
		return s_settings;
	}

	std::span<const char* const> Categories()
	{
		return kCategories;
	}

	const Setting* Find(std::string_view name)
	{
		for (const auto& setting : s_settings)
		{
			if (sv::equals_ci(name, setting.key) || sv::equals_ci(name, ShortName(setting.key)))
				return &setting;
		}
		return nullptr;
	}

	void Load()
	{
		CSimpleIniA ini;
		ini.SetUnicode();
		if (ini.LoadFile(kIniPath) < 0)
			ERROR_LOG("INI file missing, generating a new one.");
		for (const auto& setting : s_settings)
		{
			const auto index = IndexOf(setting);
			const char* text = ini.GetValue(setting.section, setting.key, nullptr);
			if (!text)
			{
				SetDefault(setting);
				Write(ini, setting, true);
			}
			else if (setting.IsString())
				*std::get<std::string*>(setting.value) = text;
			else if (std::holds_alternative<float*>(setting.value))
				Assign(setting, ini.GetDoubleValue(setting.section, setting.key, setting.defaultValue));
			else
				Assign(setting, ini.GetLongValue(setting.section, setting.key, static_cast<long>(setting.defaultValue)));
			OnChanged(setting);
			s_savedText[index] = GetText(setting);
		}
		for (const auto& [section, key] : kRemovedKeys)
			ini.Delete(section, key);
		if (ini.SaveFile(kIniPath, false) < 0)
			ERROR_LOG("Failed to save ini file");
	}

	bool Save()
	{
		CSimpleIniA ini;
		ini.SetUnicode();
		ini.LoadFile(kIniPath);
		bool changed = false;
		for (const auto& setting : s_settings)
		{
			const auto index = IndexOf(setting);
			auto text = GetText(setting);
			if (!s_menuEdited[index] || text == s_savedText[index])
				continue;
			Write(ini, setting, !ini.GetValue(setting.section, setting.key));
			s_savedText[index] = std::move(text);
			changed = true;
		}
		if (!changed)
			return true;
		if (ini.SaveFile(kIniPath, false) < 0)
		{
			ERROR_LOG("Failed to save ini file");
			return false;
		}
		return true;
	}

	void MarkEdited(const Setting& setting)
	{
		s_menuEdited[IndexOf(setting)] = true;
	}

	bool WasEdited(const Setting& setting)
	{
		return s_menuEdited[IndexOf(setting)];
	}

	double GetNumber(const Setting& setting)
	{
		if (const auto& pending = s_pending[IndexOf(setting)])
			return *pending;
		return GetActiveNumber(setting);
	}

	double GetActiveNumber(const Setting& setting)
	{
		return std::visit([]<typename T>(T* value) -> double
		{
			if constexpr (std::is_same_v<T, std::string>)
				return 0.0;
			else
				return static_cast<double>(*value);
		}, setting.value);
	}

	std::string GetText(const Setting& setting)
	{
		if (const auto& pending = s_pending[IndexOf(setting)])
			return FormatNumber(setting, *pending);
		return std::visit([]<typename T>(T* value) -> std::string
		{
			if constexpr (std::is_same_v<T, std::string>)
				return *value;
			else if constexpr (std::is_same_v<T, bool>)
				return *value ? "1" : "0";
			else
				return std::format("{}", *value);
		}, setting.value);
	}

	void SetNumber(const Setting& setting, double number)
	{
		number = Clamp(setting, number);
		auto& pending = s_pending[IndexOf(setting)];
		// Restart settings and switching a RestartToEnable one on need the hooks and state that are set up at load: the
		// code keeps the value it has until then. Switching it on again in the same session would run its code on state
		// it did not keep up while it was off.
		const bool bTakesEffect = setting.apply == Apply::Live || setting.apply == Apply::NewAnimations
			|| (setting.apply == Apply::RestartToEnable && number == 0.0);
		if (bTakesEffect)
		{
			pending.reset();
			Assign(setting, number);
		}
		else if (number == GetActiveNumber(setting))
			pending.reset();
		else
			pending = number;
	}

	bool SetText(const Setting& setting, std::string_view text)
	{
		if (setting.IsString())
		{
			*std::get<std::string*>(setting.value) = text;
			OnChanged(setting);
			return true;
		}
		text = sv::trim(text);
		double number = 0.0;
		const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), number);
		if (error != std::errc() || end != text.data() + text.size())
			return false;
		SetNumber(setting, number);
		return true;
	}

	void ResetToDefault(const Setting& setting)
	{
		if (setting.IsString())
		{
			*std::get<std::string*>(setting.value) = setting.defaultText;
			OnChanged(setting);
		}
		else
			SetNumber(setting, setting.defaultValue);
	}

	bool IsDefault(const Setting& setting)
	{
		if (setting.IsString())
			return *std::get<std::string*>(setting.value) == setting.defaultText;
		return GetNumber(setting) == Clamp(setting, setting.defaultValue)
			|| std::holds_alternative<float*>(setting.value) && static_cast<float>(GetNumber(setting)) == static_cast<float>(setting.defaultValue);
	}

	bool IsRequirementMet(const Setting& setting)
	{
		return std::ranges::all_of(setting.requirements, [](const char* key)
		{
			const auto* required = key ? Find(key) : nullptr;
			return !required || GetNumber(*required) != 0.0;
		});
	}

	bool NeedsRestart(const Setting& setting)
	{
		return s_pending[IndexOf(setting)].has_value();
	}
}
