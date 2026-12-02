#include "nihooks.h"

#include "blend_fixes.h"
#include "commands_animation.h"
#include "hooks.h"
#include "NiNodes.h"
#include "SafeWrite.h"
#include "NiObjects.h"
#include "NiTypes.h"

#include <array>
#include <cmath>
#include <functional>
#include <ranges>
#include <mutex>

#include "additive_anims.h"
#include "aim_pitch.h"
#include "anchor.h"
#include "blend_curves.h"
#include "blend_smoothing.h"
#include "blend_transitions.h"
#include "bone_evaluation.h"
#include "fire_direction.h"
#include "sequence_extradata.h"
#include "weapon_hand_blend.h"

#define BETHESDA_MODIFICATIONS 1
#define NI_OVERRIDE 0

void NiOutputDebugString(const char* text)
{
    ERROR_LOG(text);
}

bool NiBlendAccumTransformInterpolator::BlendValues(float fTime, NiObjectNET* pkInterpTarget, NiQuatTransform& kValue)
{
    float fTotalTransWeight = 1.0f;
    float fTotalScaleWeight = 1.0f;

    NiPoint3 kFinalTranslate = NiPoint3::ZERO;
    NiQuaternion kFinalRotate = NiQuaternion(0.0f, 0.0f, 0.0f, 0.0f);
    float fFinalScale = 0.0f;

    bool bTransChanged = false;
    bool bRotChanged = false;
    bool bScaleChanged = false;

    bool bAccumTransformInvalid = m_kAccumulatedTransformValue
        .IsTransformInvalid();
    if (bAccumTransformInvalid)
    {
        m_kAccumulatedTransformValue.SetTranslate(NiPoint3::ZERO);
        m_kAccumulatedTransformValue.SetRotate(NiQuaternion::IDENTITY);
        m_kAccumulatedTransformValue.SetScale(1.0f);
    }

    bool bFirstRotation = true;
    for (unsigned char uc = 0; uc < m_ucArraySize; uc++)
    {
        NiBlendInterpolator::InterpArrayItem& kItem = m_pkInterpArray[uc];
        NiBlendAccumTransformInterpolator::AccumArrayItem& kAccumItem = m_pkAccumArray[uc];
        if (kItem.m_spInterpolator && kItem.m_fNormalizedWeight > 0.0f)
        {
            NiQuatTransform kTransform;
            if (bAccumTransformInvalid)
            {
                kTransform = kAccumItem.m_kLastValue;
            }
            else
            {
                kTransform = kAccumItem.m_kDeltaValue;
            }

            // Add in the current interpolator's weighted
            // translation to the accumulated translation thus far.
            if (kTransform.IsTranslateValid())
            {
                kFinalTranslate += kTransform.GetTranslate() *
                    kItem.m_fNormalizedWeight;
                bTransChanged = true;
            }
            else
            {
                // This translate is invalid, so we need to
                // remove it's overall weight from the result
                // at the end
                fTotalTransWeight -= kItem.m_fNormalizedWeight;
            }

            // Add in the current interpolator's weighted
            // rotation to the accumulated rotation thus far.
            // Since quaternion SLERP is not commutative, we can
            // get away with accumulating weighted sums of the quaternions
            // as long as we re-normalize at the end.
            if (kTransform.IsRotateValid())
            {
                NiQuaternion kRotValue = kTransform.GetRotate();

                // Dot only represents the angle between quats when they
                // are unitized. However, we don't care about the 
                // specific angle. We only care about the sign of the angle
                // between the two quats. This is preserved when
                // quaternions are non-unit.
                if (!bFirstRotation)
                {
                    float fCos = NiQuaternion::Dot(kFinalRotate, kRotValue);

                    // If the angle is negative, we need to invert the
                    // quat to get the best path.
                    if (fCos < 0.0f)
                    {
                        kRotValue = -kRotValue;
                    }
                }
                else
                {
                    bFirstRotation = false;
                }

                // Multiply in the weights to the quaternions.
                // Note that this makes them non-rotations.
                kRotValue = kRotValue * kItem.m_fNormalizedWeight;

                // Accumulate the total weighted values into the 
                // rotation
                kFinalRotate.SetValues(
                    kRotValue.GetW() + kFinalRotate.GetW(),
                    kRotValue.GetX() + kFinalRotate.GetX(),
                    kRotValue.GetY() + kFinalRotate.GetY(),
                    kRotValue.GetZ() + kFinalRotate.GetZ());

                // Need to re-normalize quaternion.
                bRotChanged = true;
            }
            // we don't need to remove the weight of invalid rotations
            // since we are re-normalizing at the end. It's just extra work.

            // Add in the current interpolator's weighted
            // scale to the accumulated scale thus far.
            if (kTransform.IsScaleValid())
            {
                fFinalScale += kTransform.GetScale() *
                    kItem.m_fNormalizedWeight;
                bScaleChanged = true;
                NIASSERT(fFinalScale < 1000.0f && fFinalScale > -1000.0f);
            }
            else
            {
                // This scale is invalid, so we need to
                // remove it's overall weight from the result
                // at the end
                fTotalScaleWeight -= kItem.m_fNormalizedWeight;
            }
        }
    }

    // If any of the channels were animated, the final
    // transform needs to be updated
    if (bTransChanged || bRotChanged || bScaleChanged)
    {
        // Since channels may or may not actually have been
        // active during the blend, we can remove the weights for
        // channels that weren't active.
        float fTotalTransWeightInv = 1.0f / fTotalTransWeight;
        float fTotalScaleWeightInv = 1.0f / fTotalScaleWeight;

        NiQuatTransform kFinalTransform;
        if (bTransChanged)
        {
            // Remove the effect of invalid translations from the
            // weighted sum
            kFinalTranslate *= fTotalTransWeightInv;
            kFinalTransform.SetTranslate(kFinalTranslate);
        }
        if (bRotChanged)
        {
            // Since we summed quaternions earlier, we have
            // non-unit quaternions, which are not rotations.
            // To make the accumulated quaternion a rotation, we 
            // need to normalize.
            kFinalRotate.Normalize();
            kFinalTransform.SetRotate(kFinalRotate);
        }
        if (bScaleChanged)
        {
            // Remove the effect of invalid scales from the
            // weighted sum
            fFinalScale *= fTotalScaleWeightInv;
            kFinalTransform.SetScale(fFinalScale);
            NIASSERT(fFinalScale < 1000.0f && fFinalScale > -1000.0f);
        }

        m_kAccumulatedTransformValue = m_kAccumulatedTransformValue *
            kFinalTransform;
        if (m_kAccumulatedTransformValue.IsTransformInvalid())
        {
            return false;
        }

        kValue = m_kAccumulatedTransformValue;
        return true;
    }

    return false;
}

void NiMultiTargetTransformController::UpdateTarget(unsigned short usIndex, float fTime)
{
    auto* pkTarget = m_ppkTargets[usIndex];
    NiQuatTransform kTransform;
    if (m_pkBlendInterps[usIndex].Update(fTime, pkTarget, kTransform))
    {
        if (kTransform.IsTranslateValid())
        {
            pkTarget->SetTranslate(kTransform.GetTranslate());
        }
        if (kTransform.IsRotateValid())
        {
            pkTarget->SetRotate(kTransform.GetRotate());
        }
        if (kTransform.IsScaleValid())
        {
            pkTarget->SetScale(kTransform.GetScale());
        }
    }
}

// BSTransCon::UpdateAllButTarget (0x4F0380), the engine's bone update
void NiMultiTargetTransformController::_Update(float fTime, bool bSelective)
{
    if (!GetActive() || !m_usNumInterps)
        return;
    using Rule = BoneEvaluation::Pass::Rule;
    BoneEvaluation::Pass(*this, fTime, bSelective ? Rule::AllButTargetSelective : Rule::AllButTarget).Run();
}

// NiMultiTargetTransformController::Update (0xA2FBE0), called from NiAVObject::UpdateObjectControllers
void NiMultiTargetTransformController::UpdateHooked(NiUpdateData* pkUpdateData)
{
    if (!GetActive() || !m_usNumInterps)
        return;
    BoneEvaluation::Pass(*this, pkUpdateData->fTime, BoneEvaluation::Pass::Rule::Selected).Run();
}

bool NiBlendTransformInterpolator::BlendValues(float fTime, NiObjectNET* pkInterpTarget,
                                               NiQuatTransform& kValue)
{
    float fTotalTransWeight = 1.0f;
    float fTotalScaleWeight = 1.0f;

    NiPoint3 kFinalTranslate = NiPoint3::ZERO;
    NiQuaternion kFinalRotate = NiQuaternion(0.0f, 0.0f, 0.0f, 0.0f);
    float fFinalScale = 0.0f;

    bool bTransChanged = false;
    bool bRotChanged = false;
    bool bScaleChanged = false;

    bool bFirstRotation = true;
    
    for (unsigned char uc = 0; uc < this->m_ucArraySize; uc++)
    {
        InterpArrayItem& kItem = this->m_pkInterpArray[uc];
        float fNormalizedWeight = kItem.m_fNormalizedWeight;
        if (kItem.m_spInterpolator && (fNormalizedWeight > 0.0f))
        {
            float fUpdateTime = fTime;
            if (!this->GetUpdateTimeForItem(fUpdateTime, kItem))
            {
                fTotalTransWeight -= fNormalizedWeight;
                fTotalScaleWeight -= fNormalizedWeight;
                continue;
            }
            NiQuatTransform kTransform;
           
            bool bSuccess = kItem.m_spInterpolator.data->Update(fUpdateTime, pkInterpTarget, kTransform);

            if (bSuccess)
            {
                // Add in the current interpolator's weighted
                // translation to the accumulated translation thus far.
                if (kTransform.IsTranslateValid())
                {
                    kFinalTranslate += kTransform.GetTranslate() *
                        fNormalizedWeight;
                    bTransChanged = true;
                }
                else
                {
                    // This translate is invalid, so we need to
                    // remove it's overall weight from the result
                    // at the end
                    fTotalTransWeight -= kItem.m_fNormalizedWeight;
                }

                // Add in the current interpolator's weighted
                // rotation to the accumulated rotation thus far.
                // Since quaternion SLERP is not commutative, we can
                // get away with accumulating weighted sums of the quaternions
                // as long as we re-normalize at the end.
                if (kTransform.IsRotateValid())
                {
                    NiQuaternion kRotValue = kTransform.GetRotate();

                    // Dot only represents the angle between quats when they
                    // are unitized. However, we don't care about the 
                    // specific angle. We only care about the sign of the
                    // angle between the two quats. This is preserved when
                    // quaternions are non-unit.
                    if (!bFirstRotation)
                    {
                        float fCos = NiQuaternion::Dot(kFinalRotate,
                                                       kRotValue);

                        // If the angle is negative, we need to invert the
                        // quat to get the best path.
                        if (fCos < 0.0f)
                        {
                            kRotValue = -kRotValue;
                        }
                    }
                    else
                    {
                        bFirstRotation = false;
                    }

                    // Multiply in the weights to the quaternions.
                    // Note that this makes them non-rotations.
                    kRotValue = kRotValue * fNormalizedWeight;

                    // Accumulate the total weighted values into the 
                    // rotation
                    kFinalRotate.SetValues(
                        kRotValue.GetW() + kFinalRotate.GetW(),
                        kRotValue.GetX() + kFinalRotate.GetX(),
                        kRotValue.GetY() + kFinalRotate.GetY(),
                        kRotValue.GetZ() + kFinalRotate.GetZ());
                    
                    // Need to re-normalize quaternion.
                    bRotChanged = true;
                }
                // we don't need to remove the weight of invalid rotations
                // since we are re-normalizing at the end. It's just extra
                // work.

                // Add in the current interpolator's weighted
                // scale to the accumulated scale thus far.
                if (kTransform.IsScaleValid())
                {
                    fFinalScale += kTransform.GetScale() *
                        fNormalizedWeight;
                    bScaleChanged = true;
                    NIASSERT(fFinalScale < 1000.0f && fFinalScale > -1000.0f);
                }
                else
                {
                    // This scale is invalid, so we need to
                    // remove it's overall weight from the result
                    // at the end
                    fTotalScaleWeight -= kItem.m_fNormalizedWeight;
                }
            }
            else
            {
                // If the update failed, we should 
                // remove the weights of the interpolator
                fTotalTransWeight -= fNormalizedWeight;
                fTotalScaleWeight -= fNormalizedWeight;
            }
        }
    }

    // If any of the channels were animated, the final
    // transform needs to be updated
    kValue.MakeInvalid();
    if (bTransChanged || bRotChanged || bScaleChanged)
    {
        // Since channels may or may not actually have been
        // active during the blend, we can remove the weights for
        // channels that weren't active.

        if (bTransChanged && fTotalTransWeight != 0.0f)
        {
            // Remove the effect of invalid translations from the
            // weighted sum
            NIASSERT(fTotalTransWeight != 0.0f);
            kFinalTranslate /= fTotalTransWeight;
            
            kValue.SetTranslate(kFinalTranslate);
        }
        if (bRotChanged)
        {
            // Since we summed quaternions earlier, we have
            // non-unit quaternions, which are not rotations.
            // To make the accumulated quaternion a rotation, we 
            // need to normalize.
            kFinalRotate.Normalize();
            kValue.SetRotate(kFinalRotate);
        }
        if (bScaleChanged && fTotalScaleWeight >= 0.0001)
        {
            // Remove the effect of invalid scales from the
            // weighted sum
            NIASSERT(fTotalScaleWeight != 0.0f);
            fFinalScale /= fTotalScaleWeight;
            kValue.SetScale(fFinalScale);
        }
    }

    if (kValue.IsTransformInvalid())
    {
        return false;
    }

    return true;
}

bool NiBlendTransformInterpolator::BlendValuesFixFloatingPointError(float fTime, NiObjectNET* pkInterpTarget,
    NiQuatTransform& kValue, NiQuaternion& kComputedRotate)
{
    double dTotalTransWeight = 0.0;
    double dTotalScaleWeight = 0.0;
    double dTotalRotWeight = 0.0;

    NiPoint3 kFinalTranslate = NiPoint3::ZERO;
    NiQuaternion kFinalRotate = NiQuaternion(0.0f, 0.0f, 0.0f, 0.0f);
    float fFinalScale = 0.0f;

    bool bTransChanged = false;
    bool bRotChanged = false;
    bool bScaleChanged = false;

    bool bFirstRotation = true;
    auto interpItems = GetItems();
    auto* kExtraData = kBlendInterpolatorExtraData::GetExtraData(pkInterpTarget);
    WeaponHandBlend::Context weaponHandBlend(pkInterpTarget, kExtraData);
    
    struct ValidTranslate
    {
        NiPoint3 translate;
        InterpArrayItem* item;
        kBlendInterpItem* extraItem;
    };
    thread_local std::vector<ValidTranslate> validTranslates;
    validTranslates.clear();
    
    struct ValidRotation
    {
        NiQuaternion rotation;
        InterpArrayItem* item;
        kBlendInterpItem* extraItem;
        // The item's weight as computed, before blend smoothing absorbed part of it (FireDirection)
        float computedWeight = 0.0f;
    };
    thread_local std::vector<ValidRotation> validRotations;
    validRotations.clear();

    struct ValidScale
    {
        float scale;
        InterpArrayItem* item;
        kBlendInterpItem* extraItem;
    };
    thread_local std::vector<ValidScale> validScales;
    validScales.clear();

    // m_fLastTime still holds this blend's previous evaluation (UpdateHooked sets it afterwards)
    BlendSmoothing::Step smoothingStep(BlendSmoothing::GetElapsedTime(m_fLastTime, fTime));
    for (auto& item : interpItems)
    {
        // GetUpdateTimeForItem replaces fUpdateTime with the item's own time (its sequence's); fTime stays the blend's
        float fUpdateTime = fTime;
        if (!item.m_spInterpolator || !GetUpdateTimeForItem(fUpdateTime, item))
            continue;
        auto* extraItem = kExtraData ? kExtraData->GetItem(item.m_spInterpolator) : nullptr;
        if (extraItem)
        {
            if (extraItem->isAdditive)
                continue;
            if (extraItem->detached)
                item.m_fNormalizedWeight = 0.0f;
            if (!WeaponParentSwitch::Counts(extraItem, pkInterpTarget))
            {
                // The weapon is held in its holster: give it no weight, so that it is removed once detached
                // (DetachZeroWeightItems) and fades in from nothing if the weapon is drawn again while it plays
                item.m_fNormalizedWeight = 0.0f;
                extraItem->translateWeight.lastSmoothedWeight = 0.0f;
                extraItem->rotateWeight.lastSmoothedWeight = 0.0f;
                extraItem->scaleWeight.lastSmoothedWeight = 0.0f;
                continue;
            }
        }
        fUpdateTime = WeaponParentSwitch::GetUpdateTime(extraItem, pkInterpTarget, fUpdateTime);
        
        NiQuatTransform kTransform;
        if (!item.m_spInterpolator->Update(fUpdateTime, pkInterpTarget, kTransform))
            continue;
        Anchors::Apply(kExtraData, extraItem, kTransform);
        AimPitch::Apply(kExtraData, extraItem, pkInterpTarget, kTransform);
        if (weaponHandBlend)
            weaponHandBlend.AddItem(&item, extraItem, fUpdateTime, kTransform);
        smoothingStep.AddItem(item, extraItem, kTransform);
        if (kTransform.IsTranslateValid())
            validTranslates.emplace_back(kTransform.GetTranslate(), &item, extraItem);
        if (kTransform.IsRotateValid())
            validRotations.emplace_back(kTransform.GetRotate(), &item, extraItem);
        if (kTransform.IsScaleValid())
            validScales.emplace_back(kTransform.GetScale(), &item, extraItem);
    }
    smoothingStep.End(kExtraData);

    thread_local std::vector<std::pair<InterpArrayItem*, kBlendInterpItem*>> items;
    items.clear();
    
    for (auto& item : validTranslates)
        items.emplace_back(item.item, item.extraItem);
    ComputeNormalizedWeights(items);
    BlendSmoothing::ApplyForItems(kExtraData, items, kWeightType::Translate, smoothingStep);

    for (auto& translation : validTranslates)
    {
        kFinalTranslate += translation.translate *
                       translation.item->m_fNormalizedWeight;
        dTotalTransWeight += translation.item->m_fNormalizedWeight;
        bTransChanged = true;
        if (weaponHandBlend)
            weaponHandBlend.SetTranslateWeight(translation.item, translation.item->m_fNormalizedWeight);
    }
    
    items.clear();
    for (auto& item : validScales)
        items.emplace_back(item.item, item.extraItem);

    ComputeNormalizedWeights(items);
    BlendSmoothing::ApplyForItems(kExtraData, items, kWeightType::Scale, smoothingStep);

    for (auto& scale : validScales)
    {
        fFinalScale += scale.scale *
                       scale.item->m_fNormalizedWeight;
        dTotalScaleWeight += scale.item->m_fNormalizedWeight;
        bScaleChanged = true;
    }

    items.clear();
    for (auto& item : validRotations)
        items.emplace_back(item.item, item.extraItem);
    ComputeNormalizedWeights(items);
    for (auto& rotation : validRotations)
        rotation.computedWeight = rotation.item->m_fNormalizedWeight;
    BlendSmoothing::ApplyForItems(kExtraData, items, kWeightType::Rotate, smoothingStep);
    
    for (auto& rotation : validRotations)
    {
        NiQuaternion kRotValue = rotation.rotation;

        if (!bFirstRotation)
        {
            float fCos = NiQuaternion::Dot(kFinalRotate, kRotValue);
            if (fCos < 0.0f)
                kRotValue = -kRotValue;
        }
        else
        {
            bFirstRotation = false;
        }

        float weight = rotation.item->m_fNormalizedWeight;
        
        kRotValue = kRotValue * weight;
        dTotalRotWeight += weight;

        kFinalRotate.SetValues(
            kRotValue.GetW() + kFinalRotate.GetW(),
            kRotValue.GetX() + kFinalRotate.GetX(),
            kRotValue.GetY() + kFinalRotate.GetY(),
            kRotValue.GetZ() + kFinalRotate.GetZ());
        bRotChanged = true;
        if (weaponHandBlend)
            weaponHandBlend.SetRotateWeight(rotation.item, weight);
    }

    BlendSmoothing::DetachZeroWeightItems(kExtraData, this);

    constexpr double EPSILON = 1e-10;
    kValue.MakeInvalid();
    if (bTransChanged || bRotChanged || bScaleChanged)
    {
        if (bTransChanged && dTotalTransWeight > EPSILON)
        {
            float fInverseWeight = static_cast<float>(1.0 / dTotalTransWeight);
            kFinalTranslate *= fInverseWeight;
            kValue.SetTranslate(kFinalTranslate);
        }
        
        if (bRotChanged && dTotalRotWeight > EPSILON)
        {
            kFinalRotate.Normalize();
            kValue.SetRotate(kFinalRotate);
        }
        
        if (bScaleChanged && dTotalScaleWeight > EPSILON)
        {
            float fInverseWeight = static_cast<float>(1.0 / dTotalScaleWeight);
            fFinalScale *= fInverseWeight;
            kValue.SetScale(fFinalScale);
        }
    }

    kComputedRotate = kValue.IsRotateValid() ? kValue.GetRotate() : NiQuatTransform::INVALID_ROTATE;
    // If smoothing changed the weights, blend the rotation as computed in the same way
    bool bRotateSmoothed = false;
    for (const auto& rotation : validRotations)
        bRotateSmoothed |= rotation.item->m_fNormalizedWeight != rotation.computedWeight;
    if (bRotateSmoothed)
    {
        NiQuaternion kComputedSum(0.0f, 0.0f, 0.0f, 0.0f);
        double dComputedWeight = 0.0;
        bool bFirstComputed = true;
        for (const auto& rotation : validRotations)
        {
            NiQuaternion kRotValue = rotation.rotation;
            if (!bFirstComputed && NiQuaternion::Dot(kComputedSum, kRotValue) < 0.0f)
                kRotValue = -kRotValue;
            bFirstComputed = false;
            kComputedSum = kComputedSum + kRotValue * rotation.computedWeight;
            dComputedWeight += rotation.computedWeight;
        }
        kComputedRotate = NiQuatTransform::INVALID_ROTATE;
        if (dComputedWeight > EPSILON)
        {
            kComputedSum.Normalize();
            kComputedRotate = kComputedSum;
        }
    }

    if (weaponHandBlend)
        weaponHandBlend.Blend(kValue);
    if (kValue.IsTransformInvalid())
    {
        return false;
    }
    return true;
}

bool NiBlendTransformInterpolator::_Update(float fTime, NiObjectNET* pkInterpTarget, NiQuatTransform& kValue)
{
    bool bReturnValue = false;
    if (m_ucInterpCount == 1)
    {
        bReturnValue = StoreSingleValue(fTime, pkInterpTarget, kValue);
    }
    else if (m_ucInterpCount > 0)
    {
        ComputeNormalizedWeights();
        bReturnValue = BlendValues(fTime, pkInterpTarget, kValue);
    }
    
    m_fLastTime = fTime;
    return bReturnValue;
}

bool NiBlendTransformInterpolator::UpdateHooked(float fTime, NiObjectNET* pkInterpTarget, NiQuatTransform& kValue)
{
    bool bReturnValue = false;
    auto* kExtraData = kBlendInterpolatorExtraData::GetExtraData(pkInterpTarget);
    // Bones this blend reads, evaluated first in the pass (BoneEvaluation)
    WeaponHandBlend::Context(pkInterpTarget, kExtraData).RequireChains();
    Anchors::Prepare(kExtraData, pkInterpTarget);
    // Rotation from the bone's computed weights, without what kNVSE adds after them (FireDirection)
    NiQuaternion kComputedRotate = NiQuatTransform::INVALID_ROTATE;
    if (m_ucInterpCount == 1)
    {
        kBlendInterpItem* extraItem = kExtraData ? kExtraData->GetItem(this->m_pkSingleInterpolator) : nullptr;
        if (extraItem && extraItem->isAdditive)
            ApplyAdditiveTransforms(fTime, pkInterpTarget, kValue);
        else
        {
            float fUpdateTime = fTime;
            if (GetSingleUpdateTime(fUpdateTime) && WeaponParentSwitch::Counts(extraItem, pkInterpTarget))
            {
                fUpdateTime = WeaponParentSwitch::GetUpdateTime(extraItem, pkInterpTarget, fUpdateTime);
                bReturnValue = m_pkSingleInterpolator->Update(fUpdateTime, pkInterpTarget, kValue);
                if (bReturnValue)
                {
                    Anchors::Apply(kExtraData, extraItem, kValue);
                    AimPitch::Apply(kExtraData, extraItem, pkInterpTarget, kValue);
                    kComputedRotate = kValue.GetRotate();
                }
            }
            if (!bReturnValue)
                kValue.MakeInvalid();
            else if (WeaponHandBlend::Context weaponHandBlend(pkInterpTarget, kExtraData); weaponHandBlend)
                weaponHandBlend.BlendSingle(extraItem, fUpdateTime, kValue);
        }
        // remove last interp
        if (g_pluginSettings.blendSmoothing && extraItem && extraItem->detached)
        {
            this->RemoveInterpInfo(this->m_ucSingleIdx);
            extraItem->ClearValues();
            extraItem->debugState = kInterpDebugState::RemovedInStoreSingle;
        }
    }
    else if (m_ucInterpCount > 0)
    {
        bReturnValue = BlendValuesFixFloatingPointError(fTime, pkInterpTarget, kValue, kComputedRotate);
        if (GetHasAdditiveTransforms())
            ApplyAdditiveTransforms(fTime, pkInterpTarget, kValue);
    }
    bool bEased = false;
    if (kExtraData)
    {
        bEased = WeaponParentSwitch::EaseHolster(*kExtraData, pkInterpTarget, BlendSmoothing::GetElapsedTime(m_fLastTime, fTime), kValue);
        FireDirection::Record(*kExtraData, kComputedRotate, kValue);
    }
    m_fLastTime = fTime;
    return !kValue.IsTransformInvalid() && (bReturnValue || bEased);
}

// underscore needed since vtable
bool NiTransformInterpolator::_Update(float fTime, NiObjectNET* pkInterpTarget, NiQuatTransform& kValue)
{
    if (bPose)
    {
        m_fLastTime = fTime;
        kValue = m_kTransformValue;
        return true;
    }

    if (!TimeHasChanged(fTime))
    {
        kValue = m_kTransformValue;

        if (m_kTransformValue.IsTransformInvalid())
            return false;
        return true;
    }

    // Compute translation value.
    unsigned int uiNumKeys;
    NiAnimationKey::KeyType eTransType;
    unsigned char ucSize;
    NiPosKey* pkTransKeys = GetPosData(uiNumKeys, eTransType, ucSize);
    if (uiNumKeys > 0)
    {
        m_kTransformValue.SetTranslate(NiPosKey::GenInterp(fTime, pkTransKeys,
                                                           eTransType, uiNumKeys, m_usLastTransIdx,
                                                           ucSize));
    }

    // Compute rotation value.
    NiAnimationKey::KeyType eRotType;
    NiRotKey* pkRotKeys = GetRotData(uiNumKeys, eRotType, ucSize);
    if (uiNumKeys > 0)
    {
        //NiQuaternion quat;
        //UInt32 uiLastRotIdx = m_usLastRotIdx;
        //CdeclCall(0xA28740, &quat, fTime, pkRotKeys, eRotType, uiNumKeys, &uiLastRotIdx, ucSize);
        //m_kTransformValue.SetRotate(quat);
        //m_usLastRotIdx = uiLastRotIdx;
        // Thanks Bethesda
        m_kTransformValue.SetRotate(NiRotKey::GenInterp(fTime, pkRotKeys,
                                                        eRotType, uiNumKeys, m_usLastRotIdx, ucSize));
    }

    // Compute scale value.
    NiFloatKey::KeyType eScaleType;
    NiFloatKey* pkScaleKeys = GetScaleData(uiNumKeys, eScaleType, ucSize);
    if (uiNumKeys > 0)
    {
        m_kTransformValue.SetScale(NiFloatKey::GenInterp(fTime, pkScaleKeys,
                                                         eScaleType, uiNumKeys, m_usLastScaleIdx,
                                                         ucSize));
    }

    kValue = m_kTransformValue;
    if (m_kTransformValue.IsTransformInvalid())
    {
        return false;
    }

    m_fLastTime = fTime;
    return true;
}

void NiBlendInterpolator::ComputeNormalizedWeights()
{
    if (!GetComputeNormalizedWeights())
    {
        return;
    }

    SetComputeNormalizedWeights(false);

    if (m_ucInterpCount == 1)
    {
        m_pkInterpArray[m_ucSingleIdx].m_fNormalizedWeight = 1.0f;
        return;
    }

    if (m_ucInterpCount == 2)
    {
        ThisStdCall(0xA36BD0, this); // NiBlendInterpolator::ComputeNormalizedWeightsFor2
        return;
    }

    unsigned char uc;

    if (m_fHighSumOfWeights == -NI_INFINITY)
    {
        // Compute sum of weights for highest and next highest priorities,
        // along with highest ease spinner for the highest priority.
        m_fHighSumOfWeights = 0.0f;
        m_fNextHighSumOfWeights = 0.0f;
        m_fHighEaseSpinner = 0.0f;
        for (uc = 0; uc < m_ucArraySize; uc++)
        {
            auto& kItem = m_pkInterpArray[uc];
            if (kItem.m_spInterpolator != NULL)
            {
                float fRealWeight = kItem.m_fWeight * kItem.m_fEaseSpinner;
                if (kItem.m_cPriority == m_cHighPriority)
                {
                    m_fHighSumOfWeights += fRealWeight;
                    if (kItem.m_fEaseSpinner > m_fHighEaseSpinner)
                    {
                        m_fHighEaseSpinner = kItem.m_fEaseSpinner;
                    }
                }
                else if (kItem.m_cPriority == m_cNextHighPriority)
                {
                    m_fNextHighSumOfWeights += fRealWeight;
                }
            }
        }
    }


    float fOneMinusHighEaseSpinner = 1.0f - m_fHighEaseSpinner;
    float fTotalSumOfWeights = m_fHighEaseSpinner * m_fHighSumOfWeights +
        fOneMinusHighEaseSpinner * m_fNextHighSumOfWeights;
    float fOneOverTotalSumOfWeights =
        (fTotalSumOfWeights > 0.0f) ? (1.0f / fTotalSumOfWeights) : 0.0f;


    // Compute normalized weights.
    for (uc = 0; uc < m_ucArraySize; uc++)
    {
        auto& kItem = m_pkInterpArray[uc];
        if (kItem.m_spInterpolator != NULL)
        {
            if (kItem.m_cPriority == m_cHighPriority)
            {
                kItem.m_fNormalizedWeight = m_fHighEaseSpinner *
                    kItem.m_fWeight * kItem.m_fEaseSpinner *
                    fOneOverTotalSumOfWeights;
            }
            else if (kItem.m_cPriority == m_cNextHighPriority)
            {
                kItem.m_fNormalizedWeight = fOneMinusHighEaseSpinner *
                    kItem.m_fWeight * kItem.m_fEaseSpinner *
                    fOneOverTotalSumOfWeights;
            }
            else
            {
                kItem.m_fNormalizedWeight = 0.0f;
            }
        }
    }

    // Exclude weights below threshold, computing new sum in the process.
    float fSumOfNormalizedWeights = 1.0f;
    if (m_fWeightThreshold > 0.0f)
    {
        fSumOfNormalizedWeights = 0.0f;
        for (uc = 0; uc < m_ucArraySize; uc++)
        {
            auto& kItem = m_pkInterpArray[uc];
            if (kItem.m_spInterpolator != NULL &&
                kItem.m_fNormalizedWeight != 0.0f)
            {
                if (kItem.m_fNormalizedWeight < m_fWeightThreshold)
                {
                    kItem.m_fNormalizedWeight = 0.0f;
                }
                fSumOfNormalizedWeights += kItem.m_fNormalizedWeight;
            }
        }
    }

    // Renormalize weights if any were excluded earlier.
    if (fSumOfNormalizedWeights != 1.0f)
    {
        // Renormalize weights.
        float fOneOverSumOfNormalizedWeights =
            (fSumOfNormalizedWeights > 0.0f) ? (1.0f / fSumOfNormalizedWeights) : 0.0f;

        for (uc = 0; uc < m_ucArraySize; uc++)
        {
            auto& kItem = m_pkInterpArray[uc];
            if (kItem.m_fNormalizedWeight != 0.0f)
            {
                kItem.m_fNormalizedWeight = kItem.m_fNormalizedWeight *
                    fOneOverSumOfNormalizedWeights;
            }
        }
    }

    // Only use the highest weight, if so directed.
    if (GetOnlyUseHighestWeight())
    {
        float fHighest = -1.0f;
        unsigned char ucHighIndex = INVALID_INDEX;
        for (uc = 0; uc < m_ucArraySize; uc++)
        {
            if (m_pkInterpArray[uc].m_fNormalizedWeight > fHighest)
            {
                ucHighIndex = uc;
                fHighest = m_pkInterpArray[uc].m_fNormalizedWeight;
            }
            m_pkInterpArray[uc].m_fNormalizedWeight = 0.0f;
        }

        // Set the highest index to 1.0
        m_pkInterpArray[ucHighIndex].m_fNormalizedWeight = 1.0f;
    }
}

// Gamebryo's blend of the two highest priorities, with kNVSE's cross fade rule for the ease spinner of the highest one.
// Below a next priority that is fading out, the priorities down to the one easing in are included.
static void ComputeNormalizedWeightsOfHighestPriorities(
    const std::vector<std::pair<NiBlendInterpolator::InterpArrayItem*, kBlendInterpItem*>>& items)
{
    const auto isDetached = [](auto& item)
    {
        return item.second && item.second->detached;
    };
    // Items at weight 0 contribute nothing: they take no priority, and neither their ease spinner nor their blend curve
    // counts (as in BlendTransitions). Gamebryo ranks them too. For example, in third person the aimIS up/down
    // variants (weight 0 at level pitch) key Weapon at priority 45, between aimIS (50) and aim (35), so an aimIS -> aim
    // blend would keep the weapon at the aimIS pose until aimIS was gone while the arms blended to aim.
    const auto isWeighted = [&](auto& item)
    {
        return item.first->m_spInterpolator != nullptr && !isDetached(item) && item.first->m_fWeight > 0.0f;
    };
    const auto stateOf = [](auto& item)
    {
        const auto* sequence = item.second ? item.second->sequence : nullptr;
        return sequence ? sequence->m_eState : NiControllerSequence::INACTIVE;
    };
    char cHighPriority = INVALID_INDEX;
    char cNextHighPriority = INVALID_INDEX;
    for (auto& item : items)
    {
        if (!isWeighted(item))
            continue;
        if (item.first->m_cPriority > cHighPriority)
        {
            cNextHighPriority = cHighPriority;
            cHighPriority = item.first->m_cPriority;
        }
        else if (item.first->m_cPriority > cNextHighPriority && item.first->m_cPriority < cHighPriority)
        {
            cNextHighPriority = item.first->m_cPriority;
        }
    }

    // Whether a weighted item at the priority is in the state, and whether all of them are
    const auto anyInState = [&](char cPriority, NiControllerSequence::AnimState eState)
    {
        return std::ranges::any_of(items, [&](auto& item)
        {
            return isWeighted(item) && item.first->m_cPriority == cPriority && stateOf(item) == eState;
        });
    };
    const auto allInState = [&](char cPriority, NiControllerSequence::AnimState eState)
    {
        return std::ranges::none_of(items, [&](auto& item)
        {
            return isWeighted(item) && item.first->m_cPriority == cPriority && stateOf(item) != eState;
        });
    };
    // Gamebryo gives the next priority everything the highest leaves, normalized by its own weights, however far it
    // has faded. When it is easing out and something below eases in, that hides the incoming animation. For example, a
    // switch that took over an earlier one (AnimSwitch) eases out sequences of several priorities until its last ease
    // in ends (1st person: attack 57 and attackIS 55 easing out, aimIS 54 or aim 45 easing in), and the weapon would
    // stay at the attackIS pose for the whole blend and then jump. So:
    // - While the lowest priority taken is all easing out and a lower priority has a sequence easing in, that lower
    //   priority is taken too. Each priority below the highest takes its own ease spinner's share of what is left
    //   (Gamebryo's rule against everything below it), and the lowest takes the rest.
    // - If nothing eases in below an easing out next priority (aim -> attack, mtidle below), the next priority keeps
    //   everything as in Gamebryo, which a cross fade over two priorities needs.
    // - Nothing changes while the highest priority has a sequence easing in. The next priority fading out under it is
    //   the other side of such a cross fade (1st person aim 45 -> aimIS 54), and the two keep the bone between them
    //   whatever starts below in the same update (a stance change, a gait).
    constexpr int kMaxLevels = 8;
    char levels[kMaxLevels];
    int levelCount = 0;
    if (cHighPriority != static_cast<char>(INVALID_INDEX))
        levels[levelCount++] = cHighPriority;
    if (cNextHighPriority != static_cast<char>(INVALID_INDEX))
        levels[levelCount++] = cNextHighPriority;
    const auto isLowestFading = [&]
    {
        return levelCount < kMaxLevels && allInState(levels[levelCount - 1], NiControllerSequence::EASEOUT);
    };
    if (levelCount == 2 && isLowestFading() && !anyInState(cHighPriority, NiControllerSequence::EASEIN))
    {
        do
        {
            const char cLowest = levels[levelCount - 1];
            bool bEaseInBelow = false;
            char cBelow = static_cast<char>(INVALID_INDEX);
            for (auto& item : items)
            {
                const char cPriority = item.first->m_cPriority;
                if (!isWeighted(item) || cPriority >= cLowest)
                    continue;
                bEaseInBelow |= stateOf(item) == NiControllerSequence::EASEIN;
                if (cPriority > cBelow)
                    cBelow = cPriority;
            }
            if (!bEaseInBelow)
                break;
            levels[levelCount++] = cBelow;
        }
        while (isLowestFading());
    }
    const auto levelOf = [&](char cPriority)
    {
        for (int i = 0; i < levelCount; ++i)
            if (levels[i] == cPriority)
                return i;
        return -1;
    };

    // Sum of real weights and the largest ease spinner of each level
    float afSumOfWeights[kMaxLevels] = {};
    float afEaseSpinner[kMaxLevels] = {};
    // The ease spinner of the highest priority is the share of the bone it takes from the next priority. Gamebryo uses
    // the largest spinner among its items, so two sequences cross fading at one priority (NiControllerManager::CrossFade
    // and the movement blends ease one out while the other eases in) would hand half of the bone to the next priority
    // halfway through. Here the largest spinner among the easing out items and the largest among the others are added
    // instead, so a cross fade does not hand the bone down.
    float fHighEaseSpinner = 0.0f;
    float fHighEaseOutSpinner = 0.0f;
    for (auto& item : items)
    {
        auto& kItem = *item.first;
        if (!isWeighted(item))
            continue;
        const int level = levelOf(kItem.m_cPriority);
        if (level == -1)
            continue;
        afSumOfWeights[level] += kItem.m_fWeight * kItem.m_fEaseSpinner;
        if (level == 0)
        {
            auto& fEaseSpinner = stateOf(item) == NiControllerSequence::EASEOUT ? fHighEaseOutSpinner : fHighEaseSpinner;
            if (kItem.m_fEaseSpinner > fEaseSpinner)
                fEaseSpinner = kItem.m_fEaseSpinner;
        }
        else if (kItem.m_fEaseSpinner > afEaseSpinner[level])
            afEaseSpinner[level] = kItem.m_fEaseSpinner;
    }
    fHighEaseSpinner = min(fHighEaseSpinner + fHighEaseOutSpinner, 1.0f);
    const float fHighSumOfWeights = afSumOfWeights[0];
    float fBelowSumOfWeights = 0.0f;
    for (int i = 1; i < levelCount; ++i)
        fBelowSumOfWeights += afSumOfWeights[i];

    float fOneMinusHighEaseSpinner = 1.0f - fHighEaseSpinner;
    float fTotalSumOfWeights = fHighEaseSpinner * fHighSumOfWeights +
        fOneMinusHighEaseSpinner * fBelowSumOfWeights;
    float fOneOverTotalSumOfWeights =
        (fTotalSumOfWeights > 0.0f) ? (1.0f / fTotalSumOfWeights) : 0.0f;

    // When an animation names a blend curve (BlendCurves), the highest priority takes exactly its ease spinner, the next
    // one takes the rest, and each share is split by real weight. The single normalization above weighs the spinner in
    // twice, so a higher priority easing in over a lower one would get about s^2 / (s^2 + 1 - s) instead of s.
    float fOneOverHighSumOfWeights = fOneOverTotalSumOfWeights;
    // Share of the bone that the levels below the highest priority get
    float fBelowShare = fOneMinusHighEaseSpinner * fBelowSumOfWeights * fOneOverTotalSumOfWeights;
    if (fHighEaseSpinner < 1.0f && fHighSumOfWeights > 0.0f && fBelowSumOfWeights > 0.0f)
    {
        const bool bNamedCurve = std::ranges::any_of(items, [&](auto& item)
        {
            const auto& kItem = *item.first;
            return isWeighted(item) && kItem.m_cPriority == cHighPriority &&
                kItem.m_fEaseSpinner < 1.0f && item.second && item.second->sequence &&
                BlendCurves::HasNamedCurve(*item.second->sequence);
        });
        if (bNamedCurve)
        {
            fOneOverHighSumOfWeights = 1.0f / fHighSumOfWeights;
            fBelowShare = fOneMinusHighEaseSpinner;
        }
    }

    // Each level below the highest takes its ease spinner's share of what is left against the levels under it, and the
    // lowest takes the rest. Within a level the share is split by real weight.
    float afPerRealWeight[kMaxLevels] = {};
    float fLeft = fBelowShare;
    for (int i = 1; i < levelCount; ++i)
    {
        float fShare = fLeft;
        if (i < levelCount - 1)
        {
            float fUnder = 0.0f;
            for (int j = i + 1; j < levelCount; ++j)
                fUnder += afSumOfWeights[j];
            const float fOwn = afEaseSpinner[i] * afSumOfWeights[i];
            const float fSum = fOwn + (1.0f - afEaseSpinner[i]) * fUnder;
            fShare = fSum > 0.0f ? fLeft * fOwn / fSum : 0.0f;
        }
        fLeft -= fShare;
        afPerRealWeight[i] = afSumOfWeights[i] > 0.0f ? fShare / afSumOfWeights[i] : 0.0f;
    }

    // Compute normalized weights.
    for (auto& item : items)
    {
        auto& kItem = *item.first;
        if (kItem.m_spInterpolator != nullptr)
        {
            if (isDetached(item))
            {
                kItem.m_fNormalizedWeight = 0.0f;
                continue;
            }
            const int level = levelOf(kItem.m_cPriority);
            if (level == 0)
            {
                kItem.m_fNormalizedWeight = fHighEaseSpinner *
                    kItem.m_fWeight * kItem.m_fEaseSpinner *
                    fOneOverHighSumOfWeights;
                continue;
            }
            if (level > 0)
            {
                kItem.m_fNormalizedWeight = kItem.m_fWeight * kItem.m_fEaseSpinner * afPerRealWeight[level];
                continue;
            }
            kItem.m_fNormalizedWeight = 0.0f;
        }
    }
}

void NiBlendInterpolator::ComputeNormalizedWeights(const std::vector<std::pair<InterpArrayItem*, kBlendInterpItem*>>& items)
{
    const auto isDetached = [](auto& item)
    {
        return item.second && item.second->detached;
    };
    if (items.size() == 1)
    {
        items.front().first->m_fNormalizedWeight = isDetached(items.front()) ? 0.0f : 1.0f;
        return;
    }

    if (!BlendTransitions::ComputeNormalizedWeights(items))
        ComputeNormalizedWeightsOfHighestPriorities(items);
    
    // Exclude weights below threshold, computing new sum in the process.
    float fSumOfNormalizedWeights = 1.0f;
    if (m_fWeightThreshold > 0.0f)
    {
        fSumOfNormalizedWeights = 0.0f;
        for (const auto item : items | std::views::keys)
        {
            InterpArrayItem& kItem = *item;
            if (kItem.m_spInterpolator != NULL &&
                kItem.m_fNormalizedWeight != 0.0f)
            {
                if (kItem.m_fNormalizedWeight < m_fWeightThreshold)
                {
                    kItem.m_fNormalizedWeight = 0.0f;
                }
                fSumOfNormalizedWeights += kItem.m_fNormalizedWeight;
            }
        }
    }

    // Renormalize weights if any were excluded earlier.
    if (fSumOfNormalizedWeights != 1.0f)
    {
        // Renormalize weights.
        float fOneOverSumOfNormalizedWeights = 
            (fSumOfNormalizedWeights > 0.0f) ?
            (1.0f / fSumOfNormalizedWeights) : 0.0f;

        for (const auto item : items | std::views::keys)
        {
            InterpArrayItem& kItem = *item;
            if (kItem.m_fNormalizedWeight != 0.0f)
            {
                kItem.m_fNormalizedWeight = kItem.m_fNormalizedWeight *
                    fOneOverSumOfNormalizedWeights;
            }
        }
    }

    // Only use the highest weight, if so directed.
    if (GetOnlyUseHighestWeight())
    {
        float fHighest = -1.0f;
        unsigned char ucHighIndex = INVALID_INDEX;
        unsigned char uc;
        for (uc = 0; uc < items.size(); uc++)
        {
            if (items[uc].first->m_fNormalizedWeight > fHighest)
            {
                ucHighIndex = uc;
                fHighest = items[uc].first->m_fNormalizedWeight;
            }
            items[uc].first->m_fNormalizedWeight = 0.0f;
        }

        NIASSERT(ucHighIndex != INVALID_INDEX);
        // Set the highest index to 1.0
        items[ucHighIndex].first->m_fNormalizedWeight = 1.0f;
    }
}

void NiControllerSequence::RemoveInterpolator(const NiFixedString& name) const
{
    const auto idTags = GetIDTags();
    const auto it = ra::find_if(idTags, [&](const auto& idTag)
    {
        return idTag.m_kAVObjectName == name;
    });
    if (it != idTags.end())
    {
        RemoveInterpolator(it - idTags.begin());
    }
}

void NiControllerSequence::RemoveInterpolator(unsigned int index) const
{
    m_pkInterpArray[index].ClearValues();
    m_pkIDTagArray[index].ClearValues();
}

float NiControllerSequence::GetEaseSpinner() const
{
    if (m_uiArraySize == 0)
        return 0.0f;
    auto interpArrayItems = GetControlledBlocks();
    const auto itemIter = std::ranges::find_if(interpArrayItems, [](const InterpArrayItem& item)
    {
        return item.m_spInterpolator && item.m_pkBlendInterp;
    });
    if (itemIter == interpArrayItems.end())
        return 0.0f;
    auto blendInterpItems = itemIter->m_pkBlendInterp->GetItems();
    const auto blendItemIter = std::ranges::find_if(blendInterpItems, [&](const NiBlendInterpolator::InterpArrayItem& blendItem)
    {
        return blendItem.m_spInterpolator == itemIter->m_spInterpolator;
    });
    if (blendItemIter == blendInterpItems.end())
        return 0.0f;
    return blendItemIter->m_fEaseSpinner;
}

bool NiControllerSequence::DisabledBlendSmoothing() const
{
    const static NiFixedString key1 = "noBlendSmoothing";
    const static NiFixedString key2 = "noBlend";
    return m_spTextKeys && (m_spTextKeys->FindFirstByName(key1) || m_spTextKeys->FindFirstByName(key2));
}

void NiControllerSequence::AttachInterpolators(char cPriority)
{
#if (!_DEBUG || !NI_OVERRIDE) && 0
    ThisStdCall(0xA30900, this, cPriority);
#else
    for (unsigned int ui = 0; ui < m_uiArraySize; ui++)
    {
        InterpArrayItem &kItem = m_pkInterpArray[ui];
        if (kItem.m_spInterpolator != NULL)
        {
            // kItem.m_pkBlendInterp may be NULL if the interpolator was
            // not successfully attached.
            if (kItem.m_pkBlendInterp != NULL)
            {
                const unsigned int cInterpPriority = kItem.m_ucPriority != 0xFF ? kItem.m_ucPriority : cPriority;
                kItem.m_ucBlendIdx = kItem.m_pkBlendInterp->AddInterpInfo(
                    kItem.m_spInterpolator, 0.0f, cInterpPriority);
                assert(kItem.m_ucBlendIdx != INVALID_INDEX);
            }
        }
    }
#endif
}

void NiControllerSequence::AttachInterpolatorsHooked(char cPriority)
{
    auto* sequenceExtraData = SequenceExtraDatas::Get(this);
    // Activating the sequence (Activate, StartBlend, StartMorph) ends whatever ease it was last in
    if (sequenceExtraData)
        sequenceExtraData->ease = Ease();

    if (SequenceExtraDatas::TakeStoreTargets(this))
    {
        auto* target = NI_DYNAMIC_CAST(NiAVObject, this->m_pkOwner->m_pkTarget);
        DebugAssert(target);
        if (target)
            StoreTargets(target);
    }

    if (sequenceExtraData && sequenceExtraData->additiveMetadata)
    {
        AdditiveManager::MarkInterpolatorsAsAdditive(this);
        AttachInterpolatorsAdditive(cPriority, sequenceExtraData);
        return;
    }

    if (!g_pluginSettings.blendSmoothing)
    {
        AttachInterpolators(cPriority);
        return;
    }
    const auto disabledBlendSmoothing = DisabledBlendSmoothing();
    const AimPitch::Shares aimPitchShares(*this);
    const Anchors::Keys anchorKeys(*this);
    for (unsigned int ui = 0; ui < m_uiArraySize; ui++)
    {
        InterpArrayItem &kItem = m_pkInterpArray[ui];
        auto* pkBlendInterp = kItem.m_pkBlendInterp;
        if (!kItem.m_spInterpolator || !pkBlendInterp)
            continue;
        const auto cInterpPriority = static_cast<unsigned char>(kItem.m_ucPriority) != 0xFFui8 ? kItem.m_ucPriority : cPriority;
        auto& idTag = kItem.GetIDTag(this);
        auto* target = m_pkOwner->GetTarget(kItem, idTag);
        if (!target) 
        {
            // hello "Ripper" from 1hmidle.kf
            kItem.m_ucBlendIdx = pkBlendInterp->AddInterpInfo(kItem.m_spInterpolator, 0.0f, cInterpPriority);
            continue;
        }
        DebugAssert(target && target->m_pcName == idTag.m_kAVObjectName);

        auto* extraData = kBlendInterpolatorExtraData::GetOrCreate(target);
        DebugAssert(extraData);
        extraData->target = target;
        extraData->owner = m_pkOwner;
        extraData->accumRootChild = target->m_pkParent && target->m_pkParent == m_pkAccumRoot;
        auto& extraInterpItem = extraData->GetOrCreateItem(kItem.m_spInterpolator);
        if (extraInterpItem.blendInterp)
            DebugAssert(extraInterpItem.blendInterp == pkBlendInterp);
        if (extraInterpItem.blendInterp != pkBlendInterp)
            extraInterpItem.blendInterp = pkBlendInterp;
        // this should ALWAYS BE TRUE, we CANNOT RELY ON POINTERS BEING THE SAME IF DELETED AS THEY MAY GET REALLOCATED TO SAME ADDRESS TO CLEAR THE VALUES
        if (pkBlendInterp->m_ucArraySize == 0 && extraInterpItem.blendIndex != INVALID_INDEX)
        {
            extraInterpItem.ClearValues();
            extraInterpItem.interpolator = kItem.m_spInterpolator;
            extraInterpItem.blendInterp = pkBlendInterp;
        }
        
        extraInterpItem.sequence = this;
        extraInterpItem.noSmoothing = disabledBlendSmoothing;
        extraInterpItem.aimPitchShare = aimPitchShares.Get(idTag.m_kAVObjectName);
        Anchors::Attach(*extraData, extraInterpItem, anchorKeys.GetReference(*target));
        if (WeaponHandBlend::IsWeaponNode(target))
            WeaponParentSwitch::Init(extraInterpItem, *this);

        if (extraInterpItem.detached)
        {
            extraInterpItem.detached = false;
            DebugAssert(extraInterpItem.blendIndex < pkBlendInterp->m_ucArraySize
                && kItem.m_ucBlendIdx == INVALID_INDEX);

            kItem.m_ucBlendIdx = extraInterpItem.blendIndex;
            extraInterpItem.blendIndex = INVALID_INDEX;

            DebugAssert(kItem.m_ucBlendIdx < pkBlendInterp->m_ucArraySize);
            pkBlendInterp->SetPriority(cInterpPriority, kItem.m_ucBlendIdx);
            extraInterpItem.debugState = kInterpDebugState::ReattachedWhileSmoothing;
        }
        else
        {
            DebugAssert(extraInterpItem.blendIndex == INVALID_INDEX);
            kItem.m_ucBlendIdx = pkBlendInterp->AddInterpInfo(kItem.m_spInterpolator, 0.0f, cInterpPriority);
            extraInterpItem.debugState = kInterpDebugState::AttachedNormally;
        }
        DebugAssert(pkBlendInterp->m_pkInterpArray[kItem.m_ucBlendIdx].m_spInterpolator == kItem.m_spInterpolator &&
            extraInterpItem.interpolator == kItem.m_spInterpolator &&
            kItem.m_spInterpolator != nullptr &&
            kItem.m_ucBlendIdx != INVALID_INDEX);
    }
}

bool NiControllerSequence::Activate(char cPriority, bool bStartOver, float fWeight, float fEaseInTime,
                                    NiControllerSequence* pkTimeSyncSeq, bool bTransition)
{
#if !_DEBUG || !NI_OVERRIDE
    return ThisStdCall<bool>(0xA34F20, this, cPriority, bStartOver, fWeight, fEaseInTime, pkTimeSyncSeq, bTransition);
#else
    assert(m_pkOwner);

    if (m_eState != INACTIVE)
    {
        NiOutputDebugString("Attempting to activate a sequence that is "
                            "already animating!\n");
        return false;
    }

#if BETHESDA_MODIFICATIONS
    auto* pkActiveSequences = &m_pkOwner->m_kActiveSequences;
    auto* thisPtr = this;
    ThisStdCall(0xE7EC00, pkActiveSequences, &thisPtr); // NiTPool::ReleaseObject
#endif

    m_pkPartnerSequence = NULL;
    if (pkTimeSyncSeq)
    {
#if BETHESDA_MODIFICATIONS
        auto* pkMutualPartner = pkTimeSyncSeq->m_pkPartnerSequence;
        if (pkMutualPartner && (pkMutualPartner == this || !VerifyDependencies(pkMutualPartner)))
        {
            return false;
        }
        m_pkPartnerSequence = pkTimeSyncSeq;
#else
        if (!VerifyDependencies(pkTimeSyncSeq) ||
            !VerifyMatchingMorphKeys(pkTimeSyncSeq))
        {
            return false;
        }
        m_pkPartnerSequence = pkTimeSyncSeq;
#endif
    }

    // Set parameters.
    m_fSeqWeight = fWeight;
    
    // Attach the interpolators to their blend interpolators.
    AttachInterpolatorsHooked(cPriority);

    if (fEaseInTime > 0.0f)
    {
        if (bTransition)
        {
            m_eState = TRANSDEST;
        }
        else
        {
            m_eState = EASEIN;
        }
        m_fStartTime = -NI_INFINITY;
        m_fEndTime = fEaseInTime;
    }
    else
    {
#if BETHESDA_MODIFICATIONS
        m_eState = ANIMATING;
        m_fStartTime = 0.0f;
#else
        m_eState = ANIMATING;
#endif
    }

    if (bStartOver)
    {
        ResetSequence();
    }

    m_fLastTime = -NI_INFINITY;
    return true;
#endif
}

bool NiControllerSequence::Activate(float fEaseInTime, bool bTransition)
{
    return Activate(0, false, this->m_fSeqWeight, fEaseInTime, nullptr, bTransition);
}

bool NiControllerSequence::ActivateNoReset(float fEaseInTime, bool bTransition, float fTime)
{
    if ((m_eState != EASEOUT && m_eState != TRANSSOURCE) || fEaseInTime == 0.0f)
    {
#if _DEBUG
        DebugBreak();
#endif
        return false;
    }

    // Easing back in: the sequence follows its own cycle again, not that of the sequence it followed while easing out
    StopFollowingPartner(fTime);

    // fTime is the owner's animation time. m_fLastTime - m_fOffset is not usable here: Update clamps the stored time to
    // a start time that is still ahead, which would push every later NoReset window further into the future.
    const auto fCurrentEaseTime = m_fEndTime - m_fStartTime;

    // m_fStartTime unset: deactivated but not yet updated, so nothing has eased out
    auto fAnimTime = m_fStartTime == -NI_INFINITY ? 0.0f : fTime - m_fStartTime;
    fAnimTime = min(max(fAnimTime, 0.0f), fCurrentEaseTime); // floating point inaccuracy fix
    const auto fEaseOutProgress = fAnimTime / fCurrentEaseTime;
            
    // Calculate current animation level (1.0 at start of EASEOUT, 0.0 at end)
    const float fCurrentAnimLevel = 1.0f - fEaseOutProgress;
            
    // Only apply special handling if we're partially through the ease-out
    if (fCurrentAnimLevel >= 0.0f && fCurrentAnimLevel <= 1.0f)
    {
        // Set timing for EASEIN to start from the current animation level
        // Using fEaseInTime instead of fCurrentEaseTime
        m_fEndTime = fTime + fEaseInTime * (1.0f - fCurrentAnimLevel);
        m_fStartTime = fTime - fEaseInTime * fCurrentAnimLevel;
    }
    else
    {
#if _DEBUG
        DebugBreak();
#endif
        return false;
    }
        
    const auto eNewState = bTransition ? TRANSDEST : EASEIN;
    Eases::Reverse(*this, eNewState, fCurrentAnimLevel);
    m_eState = eNewState;
    m_fLastTime = -NI_INFINITY;
    return true;
}

bool NiControllerSequence::StartBlend(NiControllerSequence* pkDestSequence, float fDuration, float fDestFrame,
                                      int iPriority, float fSourceWeight, float fDestWeight, NiControllerSequence* pkTimeSyncSeq)
{
#if 0
    // thanks stewie
    return ThisStdCall<bool>(0xA350D0, this, pkDestSequence, fDuration, fDestFrame, iPriority, fSourceWeight, fDestWeight, pkTimeSyncSeq);
#else
    // Deactivate source sequence first.
    Deactivate(0.0f, true);

    if (fDuration <= 0.0f)
    {
        fDuration = 0.0001f;
    }

    // The following "Frame" variables must be divided by frequency
    // because they are eventually passed into ComputeScaledTime.
    // Must set them here because they are the only way to figure out if
    // we are in a blend transition, and the activation callbacks might
    // need that info.
    m_fDestFrame = m_fLastScaledTime;
    m_fDestFrame /= m_fFrequency;

    fDestFrame /= m_fFrequency;
    pkDestSequence->m_fDestFrame = fDestFrame;

    // Activate source and destination sequences.
    if (!Activate(iPriority, false, fSourceWeight, 0.0f, NULL, true) ||
        !pkDestSequence->Activate(iPriority, false, fDestWeight, fDuration,
        pkTimeSyncSeq, true))
    {
        return false;
    }

    // Ease out source sequence.
    Deactivate(fDuration, true);

    return true;
#endif
}

bool NiControllerSequence::StartMorph(NiControllerSequence* pkDestSequence, float fDuration, int iPriority,
    float fSourceWeight, float fDestWeight)
{
    return ThisStdCall<bool>(0xA351D0, this, pkDestSequence, fDuration, iPriority, fSourceWeight, fDestWeight);
}

bool NiControllerSequence::VerifyDependencies(NiControllerSequence* pkSequence) const
{
    return ThisStdCall<bool>(0xA30580, this, pkSequence);
}

bool NiControllerSequence::VerifyMatchingMorphKeys(NiControllerSequence* pkTimeSyncSeq) const
{
    return ThisStdCall<bool>(0xA30AB0, this, pkTimeSyncSeq);
}

bool NiControllerSequence::CanSyncTo(NiControllerSequence* pkTargetSequence) const
{
    if (!pkTargetSequence)
        return false;

#if BETHESDA_MODIFICATIONS
    // Bethesda
    auto* pkPartnerSequence = pkTargetSequence->m_pkPartnerSequence;
    if ((!pkPartnerSequence || pkPartnerSequence != this && VerifyDependencies(pkTargetSequence))
        && VerifyMatchingMorphKeys(pkTargetSequence))
    {
        return true;
    }
    return false;
#else
    // Gamebryo
    if (!VerifyDependencies(pkTargetSequence) ||
        !VerifyMatchingMorphKeys(pkTargetSequence))
    {
        return false;
    }
    return true;
#endif
}

void NiControllerSequence::SetTimePassed(float fTime, bool bUpdateInterpolators)
{
    ThisStdCall(0xA328B0, this, fTime, bUpdateInterpolators);
}

void NiControllerSequence::Update(float fTime, bool bUpdateInterpolators)
{
#if !_DEBUG
    ThisStdCall(0xA34BA0, this, fTime, bUpdateInterpolators);
#else
    if (m_eState == INACTIVE)
    {
        return;
    }

    if (m_fOffset == -NI_INFINITY)
    {
        m_fOffset = -fTime;
    }

    if (m_fStartTime == -NI_INFINITY)
    {
        m_fStartTime = fTime;
        m_fEndTime = fTime + m_fEndTime;
    }

    float fEaseSpinner = 1.0f;
    float fTransSpinner = 1.0f;
    switch (m_eState)
    {
    case EASEIN:
        if (fTime < m_fEndTime)
        {
            assert(fTime >= m_fStartTime && m_fEndTime != m_fStartTime);
            fEaseSpinner = (fTime - m_fStartTime) / (m_fEndTime -
                                                     m_fStartTime);
        }
        else
        {
            m_eState = ANIMATING;
        }
        break;
    case TRANSDEST:
        if (fTime < m_fEndTime)
        {
            assert(fTime >= m_fStartTime && m_fEndTime != m_fStartTime);
            fTransSpinner = (fTime - m_fStartTime) / (m_fEndTime -
                                                      m_fStartTime);
        }
        else
        {
            if (m_fDestFrame != -NI_INFINITY)
            {
                // This case is hit when we were blending in this
                // sequence. In this case, we need to reset the sequence
                // offset and clear the destination frame.
                m_fOffset = -fTime + m_fDestFrame;
                m_fDestFrame = -NI_INFINITY;
            }
            m_eState = ANIMATING;
        }
        break;
    case EASEOUT:
        if (fTime < m_fEndTime)
        {
            assert(fTime >= m_fStartTime && m_fEndTime != m_fStartTime);
            fEaseSpinner = (m_fEndTime - fTime) / (m_fEndTime -
                                                   m_fStartTime);
        }
        else
        {
            Deactivate(0.0f, false);
            return;
        }
        break;
    case MORPHSOURCE:
    {
        assert(m_pkPartnerSequence);

        // Compute initial offset for partner sequence, undoing phase
        // and frequency adjustments. This assumes the phase and
        // frequency will not change between now and the end time of
        // the morph.
        float fStartFrame = m_pkPartnerSequence->FindCorrespondingMorphFrame(this, m_fOffset + fTime);
        fStartFrame /= m_pkPartnerSequence->m_fFrequency;
        m_pkPartnerSequence->m_fOffset = fStartFrame - fTime;

        // Change sequence state appropriately.
        m_eState = TRANSSOURCE;

        // This case statement intentionally does not break. The code
        // for the TRANSSOURCE case should be subsequently run.
    }
    case TRANSSOURCE:
        if (fTime < m_fEndTime)
        {
            assert(fTime >= m_fStartTime && m_fEndTime != m_fStartTime);
            fTransSpinner = (m_fEndTime - fTime) / (m_fEndTime -
                                                    m_fStartTime);
        }
        else
        {
            Deactivate(0.0f, true);
            return;
        }
        break;
    default:
        // Is there something better we can do here?
        // possible cases are INACTIVE and ANIMATING
        break;
    }

    if (bUpdateInterpolators)
    {
        float fUpdateTime;
        if (m_fDestFrame != -NI_INFINITY)
        {
            fUpdateTime = m_fDestFrame;
        }
        else if (m_pkPartnerSequence)
        {
            if (m_pkPartnerSequence->GetLastTime() !=
                m_pkPartnerSequence->m_fOffset + fTime)
            {
                m_pkPartnerSequence->Update(fTime, false);
            }

            fUpdateTime = FindCorrespondingMorphFrame(m_pkPartnerSequence,
                                                      m_pkPartnerSequence->m_fOffset + fTime);
            fUpdateTime /= m_fFrequency;
        }
        else
        {
            fUpdateTime = m_fOffset + fTime;
        }
        
        float fTimeBefore = m_fLastScaledTime;

        SetInterpsWeightAndTime(m_fSeqWeight * fTransSpinner, fEaseSpinner,
                                ComputeScaledTime(fUpdateTime, true));
        
        if (spAnimNotes)
        {
            if (m_fLastScaledTime < fTimeBefore)
                usCurAnimNIdx = -1;

            for (UInt16 i = usCurAnimNIdx + 1; i < usNumNotes; ++i)
            {
                auto* note = &spAnimNotes[i];
                if (fUpdateTime <= note->fTime)
                    break;

                usCurAnimNIdx = i;
                m_pkOwner->pListener->Update(note);
            }
        }
    }
#endif
}

void NiControllerSequence::RemoveSingleInterps() const
{
    int i = 0;
    for (auto& interp : GetControlledBlocks())
    {
        if (interp.m_spInterpolator && interp.m_pkBlendInterp && interp.m_pkBlendInterp->m_ucInterpCount != 0)
        {
            RemoveInterpolator(i);
        }
        ++i;
    }
}

bool NiControllerSequence::StoreTargets(NiAVObject* pkRoot)
{
    return ThisStdCall<bool>(0xA32C70, this, pkRoot);
}

float NiControllerSequence::FindCorrespondingMorphFrame(NiControllerSequence* pkSourceSequence, float fSourceTime) const
{
    return ThisStdCall<float>(0xA32010, this, pkSourceSequence, fSourceTime);
}

void NiControllerSequence::StopFollowingPartner(float fTime)
{
    if (!m_pkPartnerSequence)
        return;
    m_pkPartnerSequence = nullptr;
    if (m_fLastTime == -NI_INFINITY || std::isnan(fTime))
        return;
    // ComputeScaledTime adds the time since m_fLastTime to m_fWeightedLastTime, which the partner set. Restart the
    // accumulation from an offset that continues from there (as Deactivate rebases its offset).
    m_fOffset = m_fWeightedLastTime / m_fFrequency - fTime;
    m_fLastTime = -NI_INFINITY;
}

void NiControllerSequence::ReleaseFollowers(float fTime) const
{
    if (!m_pkOwner)
        return;
    // Only active sequences follow a partner: Deactivate drops it
    for (auto* sequence : m_pkOwner->m_kActiveSequences)
    {
        if (sequence && sequence->m_pkPartnerSequence == this)
            sequence->StopFollowingPartner(fTime);
    }
}

// The call in NiControllerSequence::Update (0xA34E7B), the engine's only one. Every blend item's ease spinner comes
// from here, shaped by its blend curve (BlendCurves).
void NiControllerSequence::SetInterpsWeightAndTime(float fWeight, float fEaseSpinner, float fTime)
{
    // A transition's spinner arrives multiplied into the weight and an ease's arrives as the ease spinner. The other is 1.
    if (m_eState == TRANSSOURCE || m_eState == TRANSDEST)
    {
        if (m_fSeqWeight > 0.0f)
            fWeight = m_fSeqWeight * BlendCurves::Shape(*this, fWeight / m_fSeqWeight, fTime);
    }
    else
        fEaseSpinner = BlendCurves::Shape(*this, fEaseSpinner, fTime);
    for (unsigned int ui = 0; ui < m_uiArraySize; ui++)
    {
        InterpArrayItem &kItem = m_pkInterpArray[ui];
        if (kItem.m_pkBlendInterp)
        {
            kItem.m_pkBlendInterp->SetWeight(fWeight, kItem.m_ucBlendIdx);
            kItem.m_pkBlendInterp->SetEaseSpinner(fEaseSpinner,
                                                  kItem.m_ucBlendIdx);
            kItem.m_pkBlendInterp->SetTime(fTime, kItem.m_ucBlendIdx);
        }
    }
}

float BSAnimGroupSequence::GetEaseInTime() const
{
    return GetDefaultBlendTime(this, nullptr);
}

float BSAnimGroupSequence::GetEaseOutTime() const
{
    return GetDefaultBlendOutTime(this);
}

NiAVObject* NiInterpController::GetTargetNode(const NiControllerSequence::IDTag& idTag) const
{
    const auto index = GetInterpolatorIndexByIDTag(&idTag);
    if (IS_TYPE(this, NiMultiTargetTransformController))
    {
        auto* multiTargetTransformController = static_cast<const NiMultiTargetTransformController*>(this);
        if (index == 0xFFFF)
            return nullptr;
        return multiTargetTransformController->GetTargets()[index];
    }
    if (index != 0 && index != 0xFFFF)
    {
#ifdef _DEBUG
        if (IsDebuggerPresent())
            DebugBreak();
        ERROR_LOG("GetTargetNode: index is not 0");
#endif
        return nullptr;
    }
    return NI_DYNAMIC_CAST(NiAVObject, this->m_pkTarget);
}

bool NiControllerManager::BlendFromPose(NiControllerSequence* pkSequence, float fDestFrame, float fDuration,
                                        int iPriority, NiControllerSequence* pkSequenceToSynchronize)
{
#if !_DEBUG || !NI_OVERRIDE
    return GameFuncs::BlendFromPose(this, pkSequence, fDestFrame, fDuration, iPriority, pkSequenceToSynchronize);
#else
    NIASSERT(pkSequence && pkSequence->GetOwner() == this &&
        (!pkSequenceToSynchronize || pkSequenceToSynchronize->GetOwner() ==
            this));

    NiControllerSequence* pkTempSequence = CreateTempBlendSequence(pkSequence,
        pkSequenceToSynchronize);
    return pkTempSequence->StartBlend(pkSequence, fDuration, fDestFrame,
        iPriority, 1.0f, 1.0f, nullptr);
#endif
}

bool NiControllerManager::CrossFade(NiControllerSequence* pkSourceSequence, NiControllerSequence* pkDestSequence,
    float fDuration, int iPriority, bool bStartOver, float fWeight, NiControllerSequence* pkTimeSyncSeq)
{
#if !_DEBUG || !NI_OVERRIDE
    return GameFuncs::CrossFade(this, pkSourceSequence, pkDestSequence, fDuration, iPriority, bStartOver, fWeight, pkTimeSyncSeq);
#else
    NIASSERT(pkSourceSequence && pkSourceSequence->GetOwner() == this);
    NIASSERT(pkDestSequence && pkDestSequence->GetOwner() == this);

    if (pkSourceSequence->GetState() == NiControllerSequence::INACTIVE ||
        pkDestSequence->GetState() != NiControllerSequence::INACTIVE)
    {
        return false;
    }

    pkSourceSequence->Deactivate(fDuration, false);
    return pkDestSequence->Activate(iPriority, bStartOver, fWeight, fDuration,
        pkTimeSyncSeq, false);
#endif
}

NiControllerSequence* NiControllerManager::CreateTempBlendSequence(NiControllerSequence* pkSequence,
    NiControllerSequence* pkSequenceToSynchronize)
{
    return ThisStdCall<NiControllerSequence*>(0xA2F170, this, pkSequence, pkSequenceToSynchronize);
}

bool NiControllerManager::Morph(NiControllerSequence* pkSourceSequence, NiControllerSequence* pkDestSequence,
    float fDuration, int iPriority, float fSourceWeight, float fDestWeight)
{
#if !_DEBUG || !NI_OVERRIDE
    return ThisStdCall<bool>(0xA2E1B0, this, pkSourceSequence, pkDestSequence, fDuration, iPriority, fSourceWeight, fDestWeight);
#else
    NIASSERT(pkSourceSequence && pkSourceSequence->GetOwner() == this &&
        pkDestSequence && pkDestSequence->GetOwner() == this);

    return pkSourceSequence->StartMorph(pkDestSequence, fDuration, iPriority,
        fSourceWeight, fDestWeight);
#endif
}

bool NiControllerManager::ActivateSequence(NiControllerSequence* pkSequence, int iPriority, bool bStartOver,
    float fWeight, float fEaseInTime, NiControllerSequence* pkTimeSyncSeq)
{
#if !_DEBUG || !NI_OVERRIDE
    return GameFuncs::ActivateSequence(this, pkSequence, iPriority, bStartOver, fWeight, fEaseInTime, pkTimeSyncSeq);
#else
    return pkSequence->Activate(iPriority, bStartOver, fWeight, fEaseInTime, pkTimeSyncSeq, false);
#endif
}

bool NiControllerManager::DeactivateSequence(NiControllerSequence* pkSequence, float fEaseOutTime)
{
#if !_DEBUG || !NI_OVERRIDE
    return GameFuncs::DeactivateSequence(this, pkSequence, fEaseOutTime);
#else
    return pkSequence->Deactivate(fEaseOutTime, false);
#endif
}

NiAVObject* NiControllerManager::GetTarget(const NiControllerSequence::InterpArrayItem& kItem,
    const NiControllerSequence::IDTag& idTag)
{
    NiInterpController* controller = kItem.m_spInterpCtlr;
    auto* multiTarget = NI_DYNAMIC_CAST(NiMultiTargetTransformController, controller);
    // Animation::ReloadTargets takes the controller off the scene root before it deactivates every sequence and binds
    // them to a new one. Its targets are raw pointers, so nodes freed since it was made (a model JIP's AttachModel
    // removed) dangle there. Only the scene root's controllers write their targets.
    if (multiTarget && !IsSceneController(multiTarget))
        multiTarget = nullptr;
    if (multiTarget && kItem.m_pkBlendInterp)
    {
        // The controller writes blend interpolator i into target i. The palette only maps names: it can hold another
        // node of the same name or, after a biped part was removed, a freed one.
        const auto blendInterps = multiTarget->GetBlendInterps();
        const auto offset = reinterpret_cast<UInt32>(kItem.m_pkBlendInterp) - reinterpret_cast<UInt32>(blendInterps.data());
        if (offset < blendInterps.size_bytes() && offset % sizeof(NiBlendTransformInterpolator) == 0)
            return multiTarget->m_ppkTargets[offset / sizeof(NiBlendTransformInterpolator)]; // null once the node left the scene graph
    }
    if (!GetObjectPalette())
        return nullptr;
    if (auto* target = m_spObjectPalette->m_kHash.Lookup(idTag.m_kAVObjectName))
        return target;
    if (auto* target = m_spObjectPalette->m_pkScene->GetObjectByName(idTag.m_kAVObjectName))
        return target;
    if (multiTarget)
    {
        auto targets = multiTarget->GetTargets();
        auto iter = std::ranges::find_if(targets, [&](const auto* target)
        {
            if (!target)
                return false;
            return target->m_pcName == idTag.m_kAVObjectName;
        });
        if (iter != targets.end())
        {
            return *iter;
        }
    }
    return nullptr;
}

NiDefaultAVObjectPalette* NiControllerManager::GetObjectPalette() const
{
    if (!m_spObjectPalette || !m_spObjectPalette->m_pkScene)
        return nullptr;
    auto* scene = NI_DYNAMIC_CAST(NiNode, m_spObjectPalette->m_pkScene);
    if (!scene || scene->m_children.m_usESize == 0)
        return nullptr;
    return m_spObjectPalette;
}

NiMultiTargetTransformController* NiControllerManager::GetMultiTargetTransformController() const
{
    if (!m_spObjectPalette || !m_spObjectPalette->m_pkScene)
        return nullptr;
    for (auto* controller = m_spObjectPalette->m_pkScene->m_controller; controller; controller = controller->m_spNext)
    {
        if (NI_DYNAMIC_CAST(NiMultiTargetTransformController, controller))
        {
            return static_cast<NiMultiTargetTransformController*>(controller);
        }
    }
    return nullptr;
}

bool NiControllerManager::IsSceneController(const NiTimeController* controller) const
{
    if (!m_spObjectPalette || !m_spObjectPalette->m_pkScene)
        return false;
    for (auto* sceneController = m_spObjectPalette->m_pkScene->m_controller; sceneController; sceneController = sceneController->m_spNext)
    {
        if (sceneController == controller)
            return true;
    }
    return false;
}

NiControllerManager* NiControllerManager::FindForObject(const NiAVObject* object)
{
    // Starts above the object, since a biped part can carry a controller manager of its own
    for (auto* node = object->m_pkParent; node; node = node->m_pkParent)
    {
        auto* manager = static_cast<NiControllerManager*>(node->GetController(NiControllerManager::ms_RTTI));
        if (manager && manager->m_spObjectPalette && manager->m_spObjectPalette->m_pkScene == node)
            return manager;
    }
    return nullptr;
}

void NiControllerManager::ForgetObjectRecurse(NiAVObject* object) const
{
    auto* palette = m_spObjectPalette;
    auto* multiTarget = GetMultiTargetTransformController();
    const auto forget = [&](NiAVObject* node)
    {
        // Only entries pointing at this very node: a skeleton node of the same name stays
        NiAVObject* entry;
        if (palette && node->m_pcName.data && palette->m_kHash.GetAt(node->m_pcName, entry) && entry == node)
            palette->m_kHash.RemoveAt(node->m_pcName);
        if (multiTarget)
        {
            // Clears the slot like NiMultiTargetTransformController::RemoveNodeRecurse. The slot indices stay valid.
            for (auto*& target : multiTarget->GetTargets())
            {
                if (target == node)
                    target = nullptr;
            }
        }
    };
    if (auto* node = object->GetAsNiNode())
        node->RecurseTree(forget);
    else
        forget(object);
}

void NiControllerSequence::DetachInterpolators() const
{
    for (unsigned int ui = 0; ui < m_uiArraySize; ui++)
    {
        InterpArrayItem &kItem = m_pkInterpArray[ui];
        if (kItem.m_pkBlendInterp)
        {
            kItem.m_pkBlendInterp->RemoveInterpInfo(kItem.m_ucBlendIdx);
        }
    }
}

void NiControllerSequence::DetachInterpolatorsHooked()
{
    if (!g_pluginSettings.blendSmoothing)
    {
        DetachInterpolators();
        return;
    }
    // BlendFixes::DetachSecondaryTempInterpolators(this);
    for (unsigned int ui = 0; ui < m_uiArraySize; ui++)
    {
        InterpArrayItem &kItem = m_pkInterpArray[ui];
        if (auto* blendInterp = kItem.m_pkBlendInterp; blendInterp && kItem.m_spInterpolator)
        {
            const auto& idTag = kItem.GetIDTag(this);
            DebugAssert(m_pkOwner && m_pkOwner->m_spObjectPalette);
            auto* target = m_pkOwner ? m_pkOwner->GetTarget(kItem, idTag) : nullptr;
            const auto blendIndex = kItem.m_ucBlendIdx;
            if (!target)
            {
                // this case happens in the destructor of NiControllerSequence or when you have blocks that don't exist in nif ("Ripper" in 1hmidle.kf for example)
                if (blendIndex != INVALID_INDEX)
                    blendInterp->RemoveInterpInfo(blendIndex);
                kItem.m_ucBlendIdx = INVALID_INDEX;
                continue;
            }
            DebugAssert(target->m_pcName == idTag.m_kAVObjectName);
            
            auto* extraData = kBlendInterpolatorExtraData::GetExtraData(target);
            if (!extraData)
            {
                if (blendIndex != INVALID_INDEX)
                    blendInterp->RemoveInterpInfo(blendIndex);
                kItem.m_ucBlendIdx = INVALID_INDEX;
                continue;
            }

            auto& extraInterpItem = extraData->GetOrCreateItem(kItem.m_spInterpolator);

            DebugAssert(blendInterp->m_pkInterpArray[blendIndex].m_spInterpolator == kItem.m_spInterpolator
                && extraInterpItem.interpolator == kItem.m_spInterpolator && kItem.m_spInterpolator != nullptr);

            // Also done for an item that is removed at once (no weight on the Weapon node), since the arms may still fade its sequence out
            if (blendIndex != INVALID_INDEX)
                if (WeaponHandBlend::Context weaponHandBlend(target, extraData); weaponHandBlend)
                    weaponHandBlend.CacheDetachedPose(extraInterpItem, *this, blendInterp->m_pkInterpArray[blendIndex].m_fUpdateTime);
            if (extraInterpItem.IsSmoothedWeightZero() || extraInterpItem.isAdditive)
            {
                DebugAssert(!extraInterpItem.detached && blendIndex != INVALID_INDEX);
                if (blendIndex != INVALID_INDEX)
                    blendInterp->RemoveInterpInfo(blendIndex);
                const bool wasAdditive = extraInterpItem.isAdditive;
                extraInterpItem.ClearValues();
                extraInterpItem.debugState = kInterpDebugState::RemovedInDetachInterpolators;
                // Other additive sequences can still be attached to the bone (the flag is the blend interpolator's)
                if (wasAdditive && std::ranges::none_of(extraData->items, &kBlendInterpItem::isAdditive))
                    blendInterp->SetHasAdditiveTransforms(false);
            }
            else
            {
                DebugAssert(!extraInterpItem.detached && extraInterpItem.blendIndex == INVALID_INDEX
                    && blendIndex != INVALID_INDEX);
                extraInterpItem.detached = true;
                extraInterpItem.blendIndex = blendIndex;
                blendInterp->SetPriority(0, blendIndex);
                DebugAssert(kItem.m_spInterpolator == extraInterpItem.interpolator &&
                    blendInterp->m_pkInterpArray[blendIndex].m_spInterpolator == kItem.m_spInterpolator &&
                    kItem.m_spInterpolator != nullptr);
                extraInterpItem.debugState = kInterpDebugState::DetachedButSmoothing;
                // The sequence can be removed and destroyed while this item fades out
                extraInterpItem.sequence = nullptr;
            }
            kItem.m_ucBlendIdx = INVALID_INDEX;
        }
    }
}

NiControllerSequence::InterpArrayItem* NiControllerSequence::GetControlledBlock(
    const NiInterpolator* interpolator) const
{
    for (unsigned int ui = 0; ui < m_uiArraySize; ui++)
    {
        InterpArrayItem &kItem = m_pkInterpArray[ui];
        if (kItem.m_spInterpolator == interpolator)
        {
            return &kItem;
        }
    }
    return nullptr;
}

NiControllerSequence::InterpArrayItem* NiControllerSequence::GetControlledBlock(
    const NiBlendInterpolator* interpolator) const
{
    for (auto& item : GetControlledBlocks())
    {
        if (item.m_pkBlendInterp == interpolator)
            return &item;
    }
    return nullptr;
}

bool NiControllerSequence::Deactivate_(float fEaseOutTime, bool bTransition)
{
    if (m_eState == INACTIVE)
    {
        return false;
    }

    if (fEaseOutTime > 0.0f)
    {
        if (bTransition)
        {
            m_eState = TRANSSOURCE;
        }
        else
        {
            m_eState = EASEOUT;
        }
        m_fStartTime = -NI_INFINITY;
        m_fEndTime = fEaseOutTime;
    }
    else
    {
        // Store the new offset.
        if (m_fLastTime != -NI_INFINITY)
        {
            m_fOffset += (m_fWeightedLastTime / m_fFrequency) - m_fLastTime;
        }

        m_eState = INACTIVE;
        m_pkPartnerSequence = NULL;
        m_fDestFrame = -NI_INFINITY;

        DetachInterpolators();
    }
    return true;
}

bool NiControllerSequence::DeactivateNoReset(float fEaseOutTime, bool bTransition, float fTime)
{
    if ((m_eState != EASEIN && m_eState != TRANSDEST) || fEaseOutTime == 0.0f)
    {
#if _DEBUG
        DebugBreak();
#endif
        return false;
    }
    
    // Store the current animation state for a smooth transition
    // fTime is the owner's animation time (see ActivateNoReset)
    const float fCurrentTime = fTime;

    // m_fStartTime unset: activated but not yet updated, so nothing has eased in
    float fAnimTime = m_fStartTime == -NI_INFINITY ? 0.0f : fCurrentTime - m_fStartTime;
    fAnimTime = min(max(fAnimTime, 0.0f), m_fEndTime - m_fStartTime);
    // Calculate current ease level if we were easing in
    const float fCurrentEaseLevel = fAnimTime / (m_fEndTime - m_fStartTime);
    // Adjust timing to create a smooth transition from EASEIN to EASEOUT
    if (fCurrentEaseLevel >= 0.0f && fCurrentEaseLevel <= 1.0f)
    {
        // Set timing so that EASEOUT starts from the correct partially-eased level
        // This creates a virtual start time that produces the correct ease spinner value
        m_fEndTime = fCurrentTime + (fEaseOutTime * fCurrentEaseLevel);
        m_fStartTime = fCurrentTime - (fEaseOutTime * (1.0f - fCurrentEaseLevel));
        m_fLastTime = -NI_INFINITY;
    }
    else
    {
#if _DEBUG
        DebugBreak();
#endif
        return false;
    }
    
    const auto eNewState = bTransition ? TRANSSOURCE : EASEOUT;
    Eases::Reverse(*this, eNewState, fCurrentEaseLevel);
    m_eState = eNewState;
    return true;
}

unsigned int __fastcall AddInterpHook(NiControllerSequence* poseSequence, UInt32 offset, NiControllerSequence* pkSequence,
    NiInterpolator* interpolator, NiControllerSequence::IDTag*, unsigned char priority)
{
    auto idx = offset / 0x10;
    const auto& newIdTag = pkSequence->m_pkIDTagArray[idx];
    const auto result = poseSequence->AddInterpolator(interpolator, newIdTag, priority);
    return result;
}

__declspec(naked) void PoseSequenceIDTagHook()
{
    __asm
    {
        mov edx, [esp + ((0x38-0x2c) + 0x3c)] // offset ((ida stack offset of hook spot - ida initial var decl stack offset) + ida var hover info)
        push ebp // pkSequence
        call AddInterpHook
        mov ecx, 0xA330B0
        jmp ecx
    }
}

// BipedAnim::RemovePart (0x4AB020) calls this first, before it detaches the part now or queues the detach. Armor,
// gloves, the Pip-Boy and the weapon enter the palette (and the multi-target controller once a KF names one of their
// nodes) when Animation::ReloadTargets runs while they are attached, but the engine frees the part without telling
// either of them.
void __fastcall RemoveBipedPartHook(void* biped, void*, NiAVObject* part)
{
    if (auto* manager = NiControllerManager::FindForObject(part))
        manager->ForgetObjectRecurse(part);
    ThisStdCall(0x4AB130, biped, part); // BipedAnim::RemoveDecalPlacementVectors
}

namespace
{
    // Biped parts whose detach RemovePart queued (on an AI thread while the main thread renders), with the manager they
    // were found under (compared only), until TaskQueueInterface::TaskUnpackFunc runs the detach after the AI threads
    struct QueuedPart
    {
        NiPointer<NiAVObject> part;
        const NiControllerManager* manager;
    };
    std::mutex g_queuedPartsLock;
    std::vector<QueuedPart> g_queuedParts;

    // BipedAnim::RemovePart's call of TaskQueueInterface::QueueBiped3DDetach
    void __fastcall QueueBiped3DDetachHook(void* taskQueue, void*, NiAVObject* part)
    {
        if (auto* manager = NiControllerManager::FindForObject(part))
        {
            std::scoped_lock lock(g_queuedPartsLock);
            g_queuedParts.emplace_back(QueuedPart{ part, manager });
        }
        ThisStdCall(0x87ACB0, taskQueue, part);
    }

    // TaskQueueInterface::TaskUnpackFunc's call of BipedAnim::RunBiped3DDetach, which detaches and frees the part
    void __cdecl RunQueuedBiped3DDetachHook(NiAVObject* part)
    {
        {
            std::scoped_lock lock(g_queuedPartsLock);
            std::erase_if(g_queuedParts, [&](const QueuedPart& queued) { return queued.part.data == part; });
        }
        CdeclCall(0x4AB0C0, part);
    }
}

// A part stays attached until the queue runs, but BipedAnim::RemoveBipedWeapon calls ReloadTargets right after RemovePart
// (and TESObjectREFR::RemoveWeapon then detaches the weapon from its bone, so FindForObject no longer finds it when the
// queue frees it): the palette just refilled from the scene graph has the part's nodes again, and the new multi-target
// controller would point at them once they are freed (NPCs whose KFs key weapon model nodes, e.g. ##MinigunGun).
void NiControllerManager::ForgetQueuedBipedParts() const
{
    std::scoped_lock lock(g_queuedPartsLock);
    for (const auto& queued : g_queuedParts)
    {
        if (queued.manager == this)
            ForgetObjectRecurse(queued.part);
    }
}

// BipedAnim::RemoveBipedWeapon's lookup of the weapon's "Backpack" node (BSUtilities::GetObjectByName), which the engine
// moved from the weapon model to the skeleton and now detaches, freeing it, right after the ReloadTargets that bound the
// new multi-target controller to it (or with the current one still bound, when ReloadTargets is skipped). Not at the
// GetParent call that follows (0x4AB707): NVAC inlines it.
NiAVObject* __cdecl FindBackpackToRemoveHook(NiNode* root, const char* name)
{
    auto* backpack = CdeclCall<NiAVObject*>(0x4AAE30, root, name);
    if (backpack)
        if (auto* manager = NiControllerManager::FindForObject(backpack))
            manager->ForgetObjectRecurse(backpack);
    return backpack;
}

// RemoveEditorMarkers (0x4B5D10) detaches a model's "EditorMarker" node right after ModelLoader loaded the file, and
// clears only the palette names "EditorMarker" and "EditorMarker:0" to ":2". A multi-target controller slot on the
// marker or a node below it keeps pointing at the freed node (TTW's BirthdayCake01FX binds every node of the model,
// the marker included). Clones drop such targets, but TESBoundObject::Clone3D gives a reference the loaded model
// itself when nothing else holds it, and each update then reads the freed node.
void __fastcall DetachEditorMarkerHook(NiNode* parent, void*, NiAVObject* marker)
{
    if (auto* manager = NiControllerManager::FindForObject(marker))
        manager->ForgetObjectRecurse(marker);
    parent->DetachChild(marker);
}

// NiNode::~NiNode (0xA5E930) releases the children before ~NiObjectNET releases the extra data and then the
// controllers. A NiControllerManager on the node therefore dies last (for example one owned by its scene alone, like
// the gore effect FXGorePopHead01), and ~NiControllerSequence would deactivate its active sequences when the palette
// and the multi-target controller already point at freed nodes. This hook deactivates them first, before anything is
// released, which also covers a whole scene.
void __fastcall DeactivateSequencesOfDyingNode(NiNode* node)
{
    auto* manager = static_cast<NiControllerManager*>(node->GetController(NiControllerManager::ms_RTTI));
    if (!manager)
        return;
    // Deactivate leaves the set unchanged (NiControllerManager::Update drops inactive sequences later)
    for (auto* sequence : manager->m_kActiveSequences.ToSpan())
    {
        if (sequence && sequence->m_eState != NiControllerSequence::INACTIVE)
            sequence->Deactivate(0.0f, false);
    }
}

__declspec(naked) void NiNodeDestructorHook()
{
    __asm
    {
        push ecx
        call DeactivateSequencesOfDyingNode
        pop ecx
        // overwritten: push ecx; push esi; mov esi, ecx; push edi
        push ecx
        push esi
        mov esi, ecx
        push edi
        mov eax, 0xA5E935
        jmp eax
    }
}

// BSAnimGroupSequence::Deactivate (0x4EFDC0): when a holster, equip or unequip ends on an actor whose bone LOD has
// switched bones off (actors the camera can't see), the engine updates just those bones once, at the sequence's last
// time, so they take its final pose (the Weapon bone its holster). They were not evaluated while the sequence played,
// so their smoothed weights still favour the earlier animations. Smoothing this update would leave the holstered
// weapon partway to the hand, so it is disabled for it.
void __fastcall UpdateLODBonesHook(NiMultiTargetTransformController* controller, void*, float fTime, bool bSelective)
{
    const auto setUnsmoothed = [controller](bool unsmoothed)
    {
        for (unsigned short us = 0; us < controller->m_usNumInterps; us++)
        {
            if (auto* target = controller->m_ppkTargets[us])
                if (auto* extraData = kBlendInterpolatorExtraData::GetExtraData(target))
                    extraData->unsmoothedUpdate = unsmoothed;
        }
    };
    setUnsmoothed(true);
    controller->_Update(fTime, bSelective);
    setUnsmoothed(false);
}

namespace NiHooks
{
    void WriteHooks()
    {
        // Spider hands fix
        // WriteRelCall(0xA41160, &NiBlendTransformInterpolator::BlendValuesFixFloatingPointError); // hook conflict
        WriteRelJump(0xA330AB, &PoseSequenceIDTagHook);
        WriteRelJump(0xA30900, &NiControllerSequence::AttachInterpolatorsHooked);
        WriteRelJump(0xA30540, &NiControllerSequence::DetachInterpolatorsHooked);
        ReplaceVTableEntry(0x1097598, &NiBlendTransformInterpolator::UpdateHooked);
        ReplaceVTableEntry(0x10964D8, &NiMultiTargetTransformController::UpdateHooked); // a BoneEvaluation pass
        WriteRelCall(0xA34E7B, &NiControllerSequence::SetInterpsWeightAndTime); // make it also update values even if single interpolator
        WriteRelCall(0x4AB03A, &RemoveBipedPartHook);
        WriteRelCall(0x4AB06A, &QueueBiped3DDetachHook); // BipedAnim::RemovePart
        WriteRelCall(0x87C02C, &RunQueuedBiped3DDetachHook); // TaskQueueInterface::TaskUnpackFunc
        WriteRelCall(0x4AB6F3, &FindBackpackToRemoveHook); // BipedAnim::RemoveBipedWeapon
        SafeWriteBuf(0x4B5E7B, "\x8B\xCA", 2); // mov ecx, edx: the parent (RemoveEditorMarkers)
        WriteRelCall(0x4B5E7D, &DetachEditorMarkerHook);
        PatchMemoryNop(0x4B5E82, 6);
        WriteRelJump(0xA5E930, &NiNodeDestructorHook);
        //WriteRelJump(0xA41110, &NiBlendTransformInterpolator::_Update);
        //WriteRelJump(0xA3FDB0, &NiTransformInterpolator::_Update);
        //WriteRelJump(0xA39960, &NiBlendAccumTransformInterpolator::BlendValues); // modified and enhanced movement bugs out when sprinting
        //WriteRelJump(0x4F0380, &NiMultiTargetTransformController::_Update);
        //WriteRelJump(0xA2F800, &NiControllerManager::BlendFromPose);
        //WriteRelJump(0xA2E280, &NiControllerManager::CrossFade);
        //WriteRelJump(0xA2E1B0, &NiControllerManager::Morph);
        //WriteRelJump(0xA30C80, &NiControllerSequence::CanSyncTo);
        //WriteRelJump(0xA34F20, &NiControllerSequence::Activate);
        
#if _DEBUG && 0
        WriteRelJump(0xA35030, &NiControllerSequence::Deactivate_);
        // WriteRelJump(0xA34BA0, &NiControllerSequence::Update);
#endif
    }

    // override stewie's tweaks
    void WriteDelayedHooks()
    {
        // The engine's bone update (BSTransCon::UpdateAllButTarget) as a BoneEvaluation pass. Written after Stewie's
        // Tweaks, which replaces both calls with its own copy of it.
        WriteRelCall(0x4EFE53, &UpdateLODBonesHook);
        WriteRelCall(0x4F0087, &NiMultiTargetTransformController::_Update);
        WriteRelJump(0x4F0380, &NiMultiTargetTransformController::_Update);
    }
}

void ApplyNiHooks()
{
    NiHooks::WriteHooks();
}