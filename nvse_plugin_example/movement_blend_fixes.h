#pragma once
#include <algorithm>
#include <cmath>

#include "GameProcess.h"
#include "NiNodes.h"

namespace MovementBlendFixes
{
    // Cross fades the movement section to pkSequence over fDuration (the sequence's ease-in time when NAN)
    BSAnimGroupSequence* PlayMovementAnim(AnimData* animData, BSAnimGroupSequence* pkSequence, float fDuration = NAN);
    void TrackLastEaseOut(AnimData* animData);
    // Returns how far the feet of the sequence at fTime are from those of the skeleton's last evaluated pose: the
    // squared distance between the two strides (left foot relative to the right one, in the thighs' parent space).
    // Returns NAN if the skeleton or the sequence has no leg bones.
    float GetStrideMismatch(AnimData* animData, const NiControllerSequence* sequence, float fTime);
    void WriteDelayedHooks();

    // Returns the scale of the actor's movement: its root's (the accum root's parent)
    inline float GetRootScale(const AnimData* animData)
    {
        const auto* root = animData->nBip01;
        return root && root->m_pkParent ? root->m_pkParent->m_kWorld.m_fScale : 1.0f;
    }

    // The accum root's (Bip01's) track of a sequence, i.e. where the sequence moves the actor
    class RootTrack
    {
    public:
        RootTrack(AnimData* animData, const NiControllerSequence* sequence) : sequence(sequence)
        {
            root = animData->nBip01;
            if (!root)
                return;
            if (const auto* block = sequence->GetControlledBlock(root->m_pcName))
                interpolator = block->m_spInterpolator;
            fScale = GetRootScale(animData);
            if (interpolator)
                end = At(sequence->m_fEndKeyTime);
        }

        // Interpolators are shared by every clone of a KF and cache their last evaluation time
        ~RootTrack()
        {
            if (interpolator)
                interpolator->m_fLastTime = -NI_INFINITY;
        }

        RootTrack(const RootTrack&) = delete;
        RootTrack& operator=(const RootTrack&) = delete;

        explicit operator bool() const { return interpolator != nullptr; }

        // Returns how far the root moves on the ground from fTime to the sequence's end
        float DistanceToEnd(float fTime) const
        {
            if (!interpolator)
                return 0.0f;
            const NiPoint3 move = end - At(fTime);
            return std::hypot(move.x, move.y) * fScale;
        }

        // Returns the time from which the root moves fDistance to the end, or the beginning if it moves less in total
        float TimeAtDistanceToEnd(float fDistance) const
        {
            float fLow = sequence->m_fBeginKeyTime;
            float fHigh = sequence->m_fEndKeyTime;
            if (!interpolator || DistanceToEnd(fLow) <= fDistance)
                return fLow;
            for (int i = 0; i < 16; ++i)
            {
                const float fMid = (fLow + fHigh) * 0.5f;
                (DistanceToEnd(fMid) > fDistance ? fLow : fHigh) = fMid;
            }
            return fHigh;
        }

        // Returns the farthest the root gets on the ground from where it starts, sampled at iSamples times. Unlike the
        // distance to the end, it counts a lunge that steps back.
        float MaxDistanceFromStart(int iSamples) const
        {
            if (!interpolator)
                return 0.0f;
            const NiPoint3 start = At(sequence->m_fBeginKeyTime);
            float fMax = 0.0f;
            for (int i = 1; i <= iSamples; ++i)
            {
                const float fTime = sequence->m_fBeginKeyTime + (sequence->m_fEndKeyTime - sequence->m_fBeginKeyTime) * i / iSamples;
                const NiPoint3 move = At(fTime) - start;
                fMax = (std::max)(fMax, std::hypot(move.x, move.y));
            }
            return fMax * fScale;
        }

    private:
        NiPoint3 At(float fTime) const
        {
            NiQuatTransform value;
            if (interpolator->Update(fTime, root, value) && value.IsTranslateValid())
                return value.GetTranslate();
            return root->m_kLocal.m_Translate;
        }

        const NiControllerSequence* sequence;
        NiAVObject* root = nullptr;
        NiInterpolator* interpolator = nullptr;
        float fScale = 1.0f;
        NiPoint3 end{};
    };
}
