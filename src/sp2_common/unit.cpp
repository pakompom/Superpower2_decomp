#include "golem_pch.hpp"

namespace SP2
{
GFightingInformation::GFightingInformation()
{
    m_bWillNeverHitAnyActualUnit = true;
    m_fLastActionClock = 0.0;
    m_iMissileCount = 0;
    m_fNoMoreMissilesClock = -1.0;
}

GFightingInformation::~GFightingInformation()
{
}

GUnit::GUnit()
    : m_pFightInfo(NULL), m_eTraining(ETrainingLevel::Recruit)
{
}

GUnit::~GUnit()
{
    gassert(!m_pFightInfo, "Combat information should be deleted before destroying the unit");
    delete m_pFightInfo;
}

SDK::Combat::GUnit* GUnit::New()
{
    return new GUnit;
}

bool GUnit::IsNaval() const
{
    if(static_cast<const GUnitDesign*>(Design())->Type()->Category() == EUnitCategory::Naval)
        return true;
    return false;
}

GFightingInformation* GUnit::FightInfo() const
{
    return m_pFightInfo;
}

UINT32 GUnit::Qty() const
{
    static REAL64 roundoffset = 0.5 - FLT_EPSILON;
    return (RoundToInt(HP() * ((GUnitDesign*)Design())->Type()->InverseTwiceHPByType() + roundoffset) + 1) >> 1;
}

bool GUnit::Serialize(GIBuffer& out_Buffer) const
{
    SDK::Combat::GUnit::Serialize(out_Buffer);
    out_Buffer << m_eTraining;
    return true;
}

bool GUnit::Unserialize(GOBuffer& in_Buffer)
{
    SDK::Combat::GUnit::Unserialize(in_Buffer);
    in_Buffer >> m_eTraining;
    return true;
}

bool GUnit::SerializeFightInfo(GIBuffer& out_Buffer) const
{
    if(m_pFightInfo)
        out_Buffer << *m_pFightInfo;
    return true;
}

bool GUnit::UnserializeFightInfo(GOBuffer& in_Buffer)
{
    if(!m_pFightInfo)
        m_pFightInfo = new GFightingInformation;
    in_Buffer >> *m_pFightInfo;
    return true;
}

ETrainingLevel::Enum GUnit::Training() const
{
    return m_eTraining;
}

void GUnit::Training(ETrainingLevel::Enum in_eTraining)
{
    m_eTraining = in_eTraining;
}

REAL32 GUnit::FiringDelay() const
{
    GUnitType* l_pType = ((GUnitDesign*)Design())->Type();
    REAL32 l_fFiringSpeedConstant = l_pType->GunFireRate();
    REAL32 l_fFiringDelay;
    if(l_fFiringSpeedConstant > 0.0f)
    {
        l_fFiringDelay = 0.1f / (atan(l_fFiringSpeedConstant * 0.02f) * 15.0f + 0.1f);
    }
    else
    {
        l_fFiringSpeedConstant = l_pType->MissileFireRate();
        if(!(l_fFiringSpeedConstant > 0.0f))
            return -1.0f;
        l_fFiringDelay = 0.1f / (atan(l_fFiringSpeedConstant * 0.02f) * 15.0f + 0.1f);
    }
    if(l_fFiringDelay < 0.0f)
        return -1.0f;
    return l_fFiringDelay;
}

void GUnit::MaximizeHP()
{
    HP(Qty() * static_cast<const GUnitDesign*>(Design())->Type()->HP());
}

bool GUnit::CanMergeWith(const GUnit* in_pUnit) const
{
    if(in_pUnit->Design()->Id() == Design()->Id()
       && in_pUnit->Training() == Training() && in_pUnit != this)
        return true;
    return false;
}

void GUnit::MergeWithUnit(const GUnit* in_pUnit)
{
    gassert(in_pUnit, "Trying to merge with a non-existing unit");
    gassert(CanMergeWith(in_pUnit), "Merging two units that do not share their characteristics");
    UINT32 l_iUnitHP = HP();
    UINT32 l_iOtherUnitHP = in_pUnit->HP();
    UINT32 l_iQuantity = Qty();
    UINT32 l_iOtherQuantity = in_pUnit->Qty();
    HP(l_iUnitHP + l_iOtherUnitHP);
    if(Qty() != l_iQuantity + l_iOtherQuantity)
        HP((l_iQuantity + l_iOtherQuantity - 1) * static_cast<const GUnitDesign*>(Design())->Type()->HP() + 1);
    g_Joshua.UnitManager().ModifyUnit(this);
}

bool GUnit::HitCheck(const SDK::Combat::GUnit*)
{
    return true;
}

void GUnit::EnterCombat(const SDK::Combat::GArena*)
{
    gassert(!m_pFightInfo, "should not have a combat information");
    m_pFightInfo = new GFightingInformation;
    m_pFightInfo->m_fLastActionClock = -1.0;

    GUnitType* l_pType = ((GUnitDesign*)Design())->Type();
    if(((GUnitDesign*)Design())->MissilePayload())
    {
        m_pFightInfo->m_iMissileCount =
            (INT32)l_pType->MissilePayloadByLevel()[((GUnitDesign*)Design())->MissilePayload() - 1];
        m_pFightInfo->m_bMustReloadMissilesWhenEmpty = true;
        m_pFightInfo->m_fNoMoreMissilesClock = -1.0;
    }
    else
    {
        m_pFightInfo->m_iMissileCount = 0;
        m_pFightInfo->m_bMustReloadMissilesWhenEmpty = false;
    }
}

void GUnit::LeaveCombat()
{
    SAFE_DELETE(m_pFightInfo);
}

UINT32 GUnit::CounterAttack(const SDK::Combat::GUnit* in_pTarget, UINT32 in_iDamage)
{
    gassert(m_pFightInfo, "Fighting information should not be NULL");
    gassert(in_pTarget, "Target cannot be NULL");
    if(!m_pFightInfo || !in_pTarget)
        return 0;

    REAL32 l_fFiringDelay = FiringDelay();
    if(l_fFiringDelay <= 0.0f)
        return 0;

    REAL64 l_fDelaySinceLastAttack = g_CombatManager.Clock() - m_pFightInfo->m_fLastActionClock;
    REAL32 l_fForceModifier = min(1.0f, (REAL32)in_iDamage / (REAL32)HP());
    l_fForceModifier = l_fForceModifier * (REAL32)l_fDelaySinceLastAttack / l_fFiringDelay;
    l_fForceModifier = min(l_fForceModifier, 30000.0f);

    if(HitCheck(in_pTarget))
        return (UINT32)(Damage(in_pTarget) * l_fForceModifier);
    return 0;
}

EUnitWeapon::Enum GUnit::SelectWeapon(GUnit* in_pTarget, REAL32 in_fDistance) const
{
    bool l_bCanUseMissiles = true;
    bool l_bCanUseGuns = true;

    GUnitDesign* l_pDesign = (GUnitDesign*)Design();
    const GUnitDesign* l_pTargetDesign = static_cast<const GUnitDesign*>(in_pTarget->Design());
    const REAL32 l_fMissileEfficiency = GDALInterface::Instance->MissileCombatEfficiencyTable()
        [l_pDesign->Type()->Id() - 1][l_pTargetDesign->Type()->Id() - 1];
    const REAL32 l_fGunEfficiency = GDALInterface::Instance->GunCombatEfficiencyTable()
        [l_pDesign->Type()->Id() - 1][l_pTargetDesign->Type()->Id() - 1];
    const REAL32 l_fMissileRange = l_pDesign->Type()->MissileRangeByLevel()[l_pDesign->MissileRange() - 1];
    const REAL32 l_fGunRange = l_pDesign->Type()->GunRangeByLevel()[l_pDesign->GunRange() - 1];

    gassert(m_pFightInfo->m_iMissileCount >= 0, "Missile count should be >= 0");
    if(!m_pFightInfo->m_iMissileCount)
        l_bCanUseMissiles = false;
    else if(l_fMissileEfficiency == 0.0f)
        l_bCanUseMissiles = false;
    if(l_fMissileRange < in_fDistance)
        l_bCanUseMissiles = false;
    if(l_fGunEfficiency == 0.0f)
        l_bCanUseGuns = false;
    else if(l_fGunRange < in_fDistance)
        l_bCanUseGuns = false;

    if(l_bCanUseMissiles && !l_bCanUseGuns)
        return EUnitWeapon::Missiles;
    if(l_bCanUseGuns && !l_bCanUseMissiles)
        return EUnitWeapon::Guns;
    if(l_bCanUseMissiles && l_bCanUseGuns)
    {
        if(l_fMissileEfficiency >= 0.5f)
            return EUnitWeapon::Missiles;
        return l_fGunEfficiency <= l_fMissileEfficiency ? EUnitWeapon::Missiles : EUnitWeapon::Guns;
    }
    return EUnitWeapon::Undefined;
}

REAL32 GUnit::DamageReductionRatio(REAL32 in_fArmor)
{
    return atan(in_fArmor * 0.02f) * 5.0f + 1.0f;
}

UINT32 GUnit::Damage(const SDK::Combat::GUnit* in_pTarget)
{
    GUnit* l_pTarget = (GUnit*)in_pTarget;
    GUnitDesign* l_pDesign = (GUnitDesign*)Design();
    GUnitDesign* l_pTargetDesign = (GUnitDesign*)in_pTarget->Design();
    GArenaInfo* l_pArenaInfo = (GArenaInfo*)static_cast<GUnitGroup*>(Group())->ArenaInfo();
    GActorInfo* l_pAttackerActor = l_pArenaInfo->Actor(Group()->OwnerId());
    GActorInfo* l_pTargetActor = l_pArenaInfo->Actor(in_pTarget->Group()->OwnerId());
    REAL32 l_fDistanceBetweenUnits = abs(
        l_pAttackerActor->m_vUnitTypeInfo[l_pDesign->Type()->Id() - 1].m_fPosition -
        l_pTargetActor->m_vUnitTypeInfo[l_pTargetDesign->Type()->Id() - 1].m_fPosition);

    gassert(l_pTarget->Training() <= ETrainingLevel::Elite, "Invalid unit training");
    gassert(Training() <= ETrainingLevel::Elite, "Invalid unit training");
    REAL32 l_fTargetModifier = c_TrainingModifiers[l_pTarget->Training()];
    REAL32 l_fAttackerModifier = c_TrainingModifiers[Training()];
    const EMilitaryStatus::Enum l_eAttackerGroupStatus = static_cast<GUnitGroup*>(Group())->CombatStatus();
    gassert(l_eAttackerGroupStatus == EMilitaryStatus::Parked || l_eAttackerGroupStatus == EMilitaryStatus::Ready ||
            l_eAttackerGroupStatus == EMilitaryStatus::Fortified || l_eAttackerGroupStatus == EMilitaryStatus::Moving,
            "SP2::GUnit::Damage Invalid military group status");
    const EMilitaryStatus::Enum l_eTargetGroupStatus = static_cast<GUnitGroup*>(in_pTarget->Group())->CombatStatus();
    gassert(l_eTargetGroupStatus == EMilitaryStatus::Parked || l_eTargetGroupStatus == EMilitaryStatus::Ready ||
            l_eTargetGroupStatus == EMilitaryStatus::Fortified || l_eTargetGroupStatus == EMilitaryStatus::Moving,
            "SP2::GUnit::Damage Invalid military group status");
    l_fTargetModifier *= c_GroupMilitaryStatusModifiers[l_eTargetGroupStatus];
    l_fAttackerModifier *= c_GroupMilitaryStatusModifiers[l_eAttackerGroupStatus];

    REAL32 l_fHitPercentage = 0.0f;
    REAL32 l_fEfficiency = 0.0f;
    REAL32 l_fBaseDamage = 0.0f;
    switch(SelectWeapon(l_pTarget, l_fDistanceBetweenUnits))
    {
        case EUnitWeapon::Guns:
        {
            const UINT8 l_iPrecision = l_pDesign->GunPrecision();
            REAL32 l_fAttackerGunPrecision = 0.0f;
            if(l_iPrecision)
                l_fAttackerGunPrecision = l_pDesign->Type()->GunPrecisionByLevel()[l_iPrecision - 1] * l_fAttackerModifier;
            const INT8 l_iTargetSpeed = (INT8)(l_pTargetDesign->SpeedAndManeuverability() * l_fTargetModifier);
            l_fHitPercentage = l_fAttackerGunPrecision - (l_iTargetSpeed - (INT8)l_iPrecision) * 5;
            l_fEfficiency = GDALInterface::Instance->GunCombatEfficiencyTable()
                [l_pDesign->Type()->Id() - 1][l_pTargetDesign->Type()->Id() - 1];
            if(l_pDesign->GunDamage())
                l_fBaseDamage = l_pDesign->Type()->GunDamageByLevel()[l_pDesign->GunDamage() - 1];
            break;
        }
        case EUnitWeapon::Missiles:
        {
            --m_pFightInfo->m_iMissileCount;
            gassert(m_pFightInfo->m_iMissileCount >= 0, "Missile count should be >= 0");
            if(!m_pFightInfo->m_iMissileCount)
                m_pFightInfo->m_fNoMoreMissilesClock = g_CombatManager.Clock();

            const UINT8 l_iPrecision = l_pDesign->MissilePrecision();
            REAL32 l_fAttackerMissilePrecision = 0.0f;
            if(l_iPrecision)
                l_fAttackerMissilePrecision = l_pDesign->Type()->MissilePrecisionByLevel()[l_iPrecision - 1] * l_fAttackerModifier;
            REAL32 l_fDefenderCounterMesures = 0.0f;
            if(l_pTargetDesign->CounterMesures())
                l_fDefenderCounterMesures = l_pTargetDesign->Type()->CounterMesuresByLevel()
                    [l_pTargetDesign->CounterMesures() - 1] * l_fTargetModifier;
            const INT8 l_iTargetSpeed = (INT8)(l_pTargetDesign->SpeedAndManeuverability() * l_fTargetModifier);
            l_fHitPercentage = l_fAttackerMissilePrecision - l_fDefenderCounterMesures - (l_iTargetSpeed - (INT8)l_iPrecision) * 5;
            l_fEfficiency = GDALInterface::Instance->MissileCombatEfficiencyTable()
                [l_pDesign->Type()->Id() - 1][l_pTargetDesign->Type()->Id() - 1];
            if(l_pDesign->MissileDamage())
                l_fBaseDamage = l_pDesign->Type()->MissileDamageByLevel()[l_pDesign->MissileDamage() - 1];
            break;
        }
        case EUnitWeapon::Undefined:
            return 0;
        default:
            gassert(false, "SP2::GUnit::Damage-> Unhandled case when selecting which weapon to use");
            break;
    }

    l_fHitPercentage = max(0.0f, l_fHitPercentage);
    gassert(l_fHitPercentage >= 0.f && l_fEfficiency >= 0.f && l_fBaseDamage >= 0.f,
            L"SP2::GUnit::Damage invalid efficiency, base damage or hitdamage");
    const REAL32 l_fBonus = g_CombatManager.RandomReal() >= 0.95f ? 20.0f : 0.0f;
    const REAL32 l_fPercentageThatHits = (REAL32)min(100.0, (REAL64)l_fBonus + l_fHitPercentage);
    const UINT32 l_iQty = Qty();
    UINT32 l_iHits = (UINT32)(l_fPercentageThatHits / 100.0f * l_iQty);
    if(l_iQty && l_iHits < 1)
        l_iHits = 1;
    gassert(l_fPercentageThatHits >= 0.f, "SP2::GUnit::Damage invalid percentage that hits, invalid qty that hits");

    const REAL32 l_fModifier = (REAL32)(g_CombatManager.RandomReal() / 3.0 + 0.5);
    REAL32 l_fDamage = l_fModifier * l_fEfficiency * l_fBaseDamage * l_iHits;
    gassert(l_fDamage >= 0.f, L"SP2::GUnit::Damage Invalid damage");
    if(l_fDamage == 0.0f)
        return 0;

    const REAL32 l_fDamageReductionRatio = l_pTargetDesign->Armor()
        ? DamageReductionRatio(l_pTargetDesign->Type()->ArmorByLevel()[l_pTargetDesign->Armor() - 1])
        : DamageReductionRatio(0.0f);
    l_fDamage /= l_fDamageReductionRatio;
    return (UINT32)l_fDamage;
}
}
