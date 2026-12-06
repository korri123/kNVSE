#pragma once

#include <mutex>
#include <span>
#include <vector>

#include "anim_overrides.h"
#include "GameProcess.h"
#include "kf_loader.h"
#include "NiNodes.h"
#include "transition_anims.h"

// Per-Animation (one actor skeleton; the player has two) state for the override animations. It lives in the
// kAnimationExtraData of the node that the Animation's controller manager animates. Several threads ask about one
// actor's animations at the same time, so every member is used under mutex:
//  - AI linear task thread 1 picks the animations of actors other than the player, and runs combat
//    (CombatController::UpdateLookAtTarget asks for the actor's walk speed),
//  - AI linear task thread 2 moves the actors meanwhile (Actor::UpdateMovement asks for the walk speed too;
//    Creature::CalculateWalkSpeed looks up the movement group, which loads its override),
//  - the main thread picks the player's animations and runs scripts, also while the AI threads run
//    (Main::PostSwapProcess),
//  - the thread that loads an actor's 3D.
// The lock is never held while a condition script runs: a script may ask about another actor's animations.
struct ActorOverrides
{
	// An override KF as loaded for this Animation: its sequence (the KF's own, or a clone if another Animation already
	// uses that) and the AnimSequenceSingle that answers the engine's lookups. Destroying the AnimSequenceSingle
	// releases its references to the sequence and the KF model, as for the engine's own (~AnimSequenceSingle).
	struct Loaded
	{
		const char* path;
		NiPointer<BSAnimGroupSequence> sequence;
		AnimSequenceBase* base;
	};
	// The file of a multi-file set that plays next. Kept until it has played, so that the engine's questions about the
	// group between two plays (is it loaded, its speed, its keys) are answered for that file.
	struct Variant
	{
		SavedAnims* set;
		const AnimPath* next;
		UInt32 nextIndex;
		// How often the set has played (for ordered sets, the file's turn).
		UInt32 played;
	};
	// A group started in its section while a set with pollCondition was among its candidates (Overrides::OnGroupPlayed):
	// the set it was resolved to then (null: no override). Overrides::Poll plays the group again when a polled set's
	// condition changes which set that is.
	struct PolledPlay
	{
		SavedAnims* set;
		UInt16 groupId;
		UInt8 section;
		// Poll played triedGroup for triedSet. Not asked for again while that is still the answer, in case the engine
		// plays another variant.
		bool tried = false;
		UInt16 triedGroup = 0;
		SavedAnims* triedSet = nullptr;
	};
	struct Queued
	{
		UInt16 groupId;
		NiPointer<BSAnimGroupSequence> sequence;
	};
	struct Memo
	{
		UInt32 begin;
		UInt32 count;
		// A candidate has pollCondition.
		bool hasPolled;
	};

	// Recursive: loading an override calls into the engine, which can ask about the actor's animations again.
	std::recursive_mutex mutex;
	AnimData* animData = nullptr;
	// The actor's ID, recorded when the Animation was first seen. The actor of a deleted reference is freed before its
	// Animation, so it cannot be read from the Animation later.
	UInt32 actorId = 0;
	std::vector<Loaded> loaded;
	// KFs that did not load for this skeleton. Not tried again, and skipped when a set's file is chosen.
	std::vector<const char*> failed;
	// The sets that may apply to the actor, per group asked about (Overrides::CollectCandidates). Valid for one
	// generation of the registry and one identity of the actor (the weapon changes).
	UInt32 generation = 0;
	Overrides::Identity identity;
	std::vector<UInt16> memoGroups;
	std::vector<Memo> memos;
	std::vector<SavedAnims*> candidates;
	std::vector<Variant> variants;
	// The variant that the actor's aim (attack, throw) played last. Its up and down groups play the same one.
	UInt32 tripleIndex = 0;
	// The groups playing in their sections that Overrides::Poll watches, at most one per section.
	std::vector<PolledPlay> polledPlays;
	// Sequences queued by QueueNextAnim.
	std::vector<Queued> queued;
	// The KFs of the sets of the player's weapon, loaded ahead of their first play.
	KFLoader::Preload preload;

	~ActorOverrides() { Release(); }

	// A state with its mutex held, or no state.
	struct Locked
	{
		ActorOverrides* state = nullptr;
		std::unique_lock<std::recursive_mutex> lock;

		explicit operator bool() const { return state != nullptr; }
		ActorOverrides* operator->() const { return state; }
	};

	// The Animation's state, created on first use, locked. Empty if the Animation has no controller manager attached to
	// a node.
	static Locked Get(AnimData* animData);
	// Like Get, but empty if nothing has created the state yet.
	static Locked Peek(AnimData* animData);

	// Releases everything. Called when the Animation is deleted (Overrides::OnAnimDataDelete) or its node is.
	void Release();
	// Like Release, but first removes the loaded sequences from the controller manager (kNVSEReset).
	void Unload();

	// The members below are called with mutex held.
	Loaded* FindLoaded(const char* path);
	bool HasFailed(const char* path) const;
	// Drops what was resolved for another generation of the registry or another identity of the actor, and starts
	// reading the KFs of the player's weapon ahead of time.
	void Refresh(Actor* actor, bool firstPerson);
	std::span<SavedAnims* const> GetCandidates(Actor* actor, bool firstPerson, UInt16 groupId);
	// Whether a candidate set of the group has pollCondition.
	bool HasPolledCandidates(Actor* actor, bool firstPerson, UInt16 groupId);
};

namespace Overrides
{
	// Returns the override set that the group's animation comes from for the actor, or null: the first of the candidate
	// sets (Overrides::CollectCandidates) whose conditions pass. With a transition, the first set that has a start or
	// stop animation of that kind for the group (TransitionAnims). Sets with only start and stop animations are skipped
	// for the group's own animation, so they do not hide the walk of a set below them.
	// On the background 3D-loading threads, sets with a script condition are skipped, because scripts only run where the
	// engine itself runs conditions.
	SavedAnims* Find(UInt16 groupId, AnimData* animData, TransitionKind transition = TransitionKind{});
	// The set a play of the group takes its animation from: a set of the base group that applies to every variant of it
	// (matchBaseGroupId), else Find's for the full group.
	SavedAnims* FindForGroup(UInt16 groupId, AnimData* animData, TransitionKind transition = TransitionKind{});
	// Whether Find could return this set for the group now (its own conditions only, not the sets above it).
	bool Passes(SavedAnims& set, UInt16 groupId, AnimData* animData);
	// What Find decides about a candidate set.
	enum class Verdict : UInt8
	{
		Plays,
		Disabled, // by a script or by the user (SavedAnims::IsEnabled)
		FolderCondition, // the actor does not match the set's subfolder (male, female, mod1, hurt, ...)
		NoTransition, // no start or stop animation of the requested kind, or only start and stop animations
		OtherIdle, // a special idle is playing and the set has no file with that idle's file name
		LoaderThread, // has a script condition, which is not run on a loader thread
		ConditionFailed, // the condition did not compile
		ConditionFalse,
		NoFiles, // contains only an additive animation
	};

	struct LoadedAnim
	{
		BSAnimGroupSequence* sequence = nullptr;
		AnimSequenceBase* base = nullptr;

		explicit operator bool() const { return sequence != nullptr; }
	};
	// Loads the KF as a sequence of the Animation's controller manager on first use. path is pooled.
	LoadedAnim Load(std::string_view path, AnimData* animData);
	// Loads one file of the set, preparing it if it is a start or stop animation.
	LoadedAnim Load(SavedAnims& set, const AnimPath& animPath, AnimData* animData);
	// Returns the file of the set that the actor plays next for the group (random or ordered variants, the reload's
	// kind, the special idle that is playing), or null if none can play.
	const AnimPath* GetNextPath(SavedAnims& set, UInt16 groupId, AnimData* animData);
	// Loads that file. The engine's questions about the group are answered from it.
	LoadedAnim LoadNext(SavedAnims& set, UInt16 groupId, AnimData* animData);
	// Prepares that file for playing: starts its text key handling and its additive animation. The next play picks
	// a file again.
	BSAnimGroupSequence* Play(SavedAnims& set, UInt16 groupId, AnimData* animData);
	// Called for sequences started by kNVSE itself rather than through Play (BlendFixes' cross fades to another variant
	// of a group, which take it from LoadNext). If the sequence is an override it counts as played, so the next play
	// picks again and the up and down groups started after it follow its variant.
	void Played(AnimData* animData, const BSAnimGroupSequence* sequence);

	// Called from Animation::~Animation.
	void OnAnimDataDelete(AnimData* animData);
	// Called when HandleAnimationChange starts a group, with the set FindForGroup resolved it to. pollable is false when
	// a script chose the animation (QueueNextAnim, an InterceptPlayAnimGroup handler). Records the play for Poll if the
	// group loops (idles, walks, turns, aims, ...) and a candidate set has pollCondition, else forgets the section's.
	void OnGroupPlayed(AnimData* animData, UInt16 groupId, SavedAnims* set, bool pollable);
	// Plays the recorded groups of the actor's Animations again whose polled sets' conditions changed which set they
	// resolve to. Called after Actor::PickAnimations, on the thread that picks the actor's animations, so the conditions'
	// results of the frame are already there.
	void Poll(Actor* actor);
	// kNVSEReset: every Animation releases its override sequences and its references to sets. Main thread.
	void UnloadAll();
	// Checks the player's weapon every frame so that its KFs are read while it is still holstered (or the Pip-Boy is
	// open) rather than on the first frame of the draw. Main thread.
	void UpdatePlayerPreload();

	void WriteHooks();
}
