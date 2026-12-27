#include "golem_pch.hpp"

namespace SP2
{
GUnitType::GUnitType()
{
    m_iId = 0;
    m_iHP = 0;
    m_fGunFireRate = 0.0f;
    m_fMissileFireRate = 0.0f;
    m_fMissileRearmingDelay = 0.0f;
    m_fDensity = 0.0f;

    memset(m_SpeedByLevel, 0, sizeof(m_SpeedByLevel));
    memset(m_MissileRangeByLevel, 0, sizeof(m_MissileRangeByLevel));
    memset(m_GunRangeByLevel, 0, sizeof(m_GunRangeByLevel));
    memset(m_MissilePayloadByLevel, 0, sizeof(m_MissilePayloadByLevel));
    memset(m_MissileDamageByLevel, 0, sizeof(m_MissileDamageByLevel));
    memset(m_GunDamageByLevel, 0, sizeof(m_GunDamageByLevel));
    memset(m_ArmorByLevel, 0, sizeof(m_ArmorByLevel));
    memset(m_SensorsByLevel, 0, sizeof(m_SensorsByLevel));
    memset(m_CounterMesuresByLevel, 0, sizeof(m_CounterMesuresByLevel));
    memset(m_GunPrecisionByLevel, 0, sizeof(m_GunPrecisionByLevel));
    memset(m_MissilePrecisionByLevel, 0, sizeof(m_MissilePrecisionByLevel));
    memset(m_StealthByLevel, 0, sizeof(m_StealthByLevel));
}

GUnitType::~GUnitType()
{
}

UINT32 GUnitType::Id() const
{
    return m_iId;
}

void GUnitType::Id(UINT32 in_iID)
{
    m_iId = in_iID;
}

const GString& GUnitType::Name() const
{
    return m_sName;
}

void GUnitType::Name(const GString& in_sName)
{
    m_sName = in_sName;
}

void GUnitType::Category(EUnitCategory::Enum in_Category)
{
    m_Category = in_Category;
}

void GUnitType::HP(INT32 in_iHP)
{
    m_iHP = in_iHP;
    m_fInverseDoubledHP = 2.0 * (1.0 / m_iHP);
}

INT32 GUnitType::HP() const
{
    return m_iHP;
}

void GUnitType::GunFireRate(REAL32 in_fFireRate)
{
    m_fGunFireRate = in_fFireRate;
}

REAL32 GUnitType::GunFireRate()
{
    return m_fGunFireRate;
}

void GUnitType::MissileFireRate(REAL32 in_fFireRate)
{
    m_fMissileFireRate = in_fFireRate;
}

REAL32 GUnitType::MissileFireRate()
{
    return m_fMissileFireRate;
}

void GUnitType::MissileRearmingDelay(REAL32 in_fDelay)
{
    m_fMissileRearmingDelay = in_fDelay;
}

REAL32 GUnitType::MissileRearmingDelay() const
{
    return m_fMissileRearmingDelay;
}

const REAL32* GUnitType::SpeedByLevel()
{
    return m_SpeedByLevel;
}

void GUnitType::SpeedByLevel(REAL32* in_SpeedLevel)
{
    memcpy(m_SpeedByLevel, in_SpeedLevel, sizeof(m_SpeedByLevel));
}

const REAL32* GUnitType::GunRangeByLevel()
{
    return m_GunRangeByLevel;
}

void GUnitType::GunRangeByLevel(REAL32* in_RangeLevel)
{
    memcpy(m_GunRangeByLevel, in_RangeLevel, sizeof(m_GunRangeByLevel));
}

const REAL32* GUnitType::MissileRangeByLevel()
{
    return m_MissileRangeByLevel;
}

void GUnitType::MissileRangeByLevel(REAL32* in_RangeLevel)
{
    memcpy(m_MissileRangeByLevel, in_RangeLevel, sizeof(m_MissileRangeByLevel));
}

const REAL32* GUnitType::MissilePayloadByLevel()
{
    return m_MissilePayloadByLevel;
}

void GUnitType::MissilePayloadByLevel(REAL32* in_PayloadLevel)
{
    memcpy(m_MissilePayloadByLevel, in_PayloadLevel, sizeof(m_MissilePayloadByLevel));
}

const REAL32* GUnitType::MissileDamageByLevel()
{
    return m_MissileDamageByLevel;
}

void GUnitType::MissileDamageByLevel(REAL32* in_DamageByLevel)
{
    memcpy(m_MissileDamageByLevel, in_DamageByLevel, sizeof(m_MissileDamageByLevel));
}

const REAL32* GUnitType::GunDamageByLevel()
{
    return m_GunDamageByLevel;
}

void GUnitType::GunDamageByLevel(REAL32* in_DamageByLevel)
{
    memcpy(m_GunDamageByLevel, in_DamageByLevel, sizeof(m_GunDamageByLevel));
}

const REAL32* GUnitType::ArmorByLevel()
{
    return m_ArmorByLevel;
}

void GUnitType::ArmorByLevel(REAL32* in_ArmorLevel)
{
    memcpy(m_ArmorByLevel, in_ArmorLevel, sizeof(m_ArmorByLevel));
}

const REAL32* GUnitType::SensorsByLevel()
{
    return m_SensorsByLevel;
}

void GUnitType::SensorsByLevel(REAL32* in_SensorsLevel)
{
    memcpy(m_SensorsByLevel, in_SensorsLevel, sizeof(m_SensorsByLevel));
}

const REAL32* GUnitType::CounterMesuresByLevel()
{
    return m_CounterMesuresByLevel;
}

void GUnitType::CounterMesuresByLevel(REAL32* in_CounterMesuresLevel)
{
    memcpy(m_CounterMesuresByLevel, in_CounterMesuresLevel, sizeof(m_CounterMesuresByLevel));
}

const REAL32* GUnitType::GunPrecisionByLevel()
{
    return m_GunPrecisionByLevel;
}

void GUnitType::GunPrecisionByLevel(REAL32* in_GunPrecisionLevel)
{
    memcpy(m_GunPrecisionByLevel, in_GunPrecisionLevel, sizeof(m_GunPrecisionByLevel));
}

const REAL32* GUnitType::MissilePrecisionByLevel()
{
    return m_MissilePrecisionByLevel;
}

void GUnitType::MissilePrecisionByLevel(REAL32* in_MissilePrecisionLevel)
{
    memcpy(m_MissilePrecisionByLevel, in_MissilePrecisionLevel, sizeof(m_MissilePrecisionByLevel));
}

const REAL32* GUnitType::StealthByLevel()
{
    return m_StealthByLevel;
}

void GUnitType::StealthByLevel(REAL32* in_StealthLevel)
{
    memcpy(m_StealthByLevel, in_StealthLevel, sizeof(m_StealthByLevel));
}

REAL32 GUnitType::Density()
{
    return m_fDensity;
}
}
