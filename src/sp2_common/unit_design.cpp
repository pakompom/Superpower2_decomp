#include "golem_pch.hpp"

namespace SP2
{
GUnitDesign::GUnitDesign()
    : m_fCost(0.0f), m_iDesignerID(0),
      m_iSpeedAndManeuverability(0), m_iSensors(0),
      m_iGunRange(0), m_iGunPrecision(0), m_iGunDamage(0),
      m_iMissilePayload(0), m_iMissileRange(0), m_iMissilePrecision(0), m_iMissileDamage(0),
      m_iStealth(0), m_iCounterMesures(0), m_iArmor(0), m_pUnitType(NULL)
{
    m_iNameId = 0;
    memset(&m_DesignVariations, 0, sizeof(m_DesignVariations));
}

GUnitDesign::~GUnitDesign()
{
}

SDK::Combat::Design::GUnit* GUnitDesign::New()
{
    return new GUnitDesign;
}

UINT32 GUnitDesign::DesignerID() const
{
    return m_iDesignerID;
}

void GUnitDesign::DesignerID(UINT32 in_iDesignerID)
{
    m_iDesignerID = in_iDesignerID;
}

INT32 GUnitDesign::NameId() const
{
    return m_iNameId;
}

void GUnitDesign::NameId(INT32 in_iNameId)
{
    m_iNameId = in_iNameId;
}

UINT8 GUnitDesign::SpeedAndManeuverability() const
{
    return m_iSpeedAndManeuverability;
}

void GUnitDesign::SpeedAndManeuverability(UINT8 in_iLevel)
{
    m_iSpeedAndManeuverability = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::Sensors() const
{
    return m_iSensors;
}

void GUnitDesign::Sensors(UINT8 in_iLevel)
{
    m_iSensors = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::GunRange() const
{
    return m_iGunRange;
}

void GUnitDesign::GunRange(UINT8 in_iLevel)
{
    m_iGunRange = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::GunPrecision() const
{
    return m_iGunPrecision;
}

void GUnitDesign::GunPrecision(UINT8 in_iLevel)
{
    m_iGunPrecision = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::GunDamage() const
{
    return m_iGunDamage;
}

void GUnitDesign::GunDamage(UINT8 in_iLevel)
{
    m_iGunDamage = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::MissilePayload() const
{
    return m_iMissilePayload;
}

void GUnitDesign::MissilePayload(UINT8 in_iLevel)
{
    m_iMissilePayload = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::MissileRange() const
{
    return m_iMissileRange;
}

void GUnitDesign::MissileRange(UINT8 in_iLevel)
{
    m_iMissileRange = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::MissilePrecision() const
{
    return m_iMissilePrecision;
}

void GUnitDesign::MissilePrecision(UINT8 in_iLevel)
{
    m_iMissilePrecision = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::MissileDamage() const
{
    return m_iMissileDamage;
}

void GUnitDesign::MissileDamage(UINT8 in_iLevel)
{
    m_iMissileDamage = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::Stealth() const
{
    return m_iStealth;
}

void GUnitDesign::Stealth(UINT8 in_iLevel)
{
    m_iStealth = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::CounterMesures() const
{
    return m_iCounterMesures;
}

void GUnitDesign::CounterMesures(UINT8 in_iLevel)
{
    m_iCounterMesures = in_iLevel;
    UpdateDesignCost();
}

UINT8 GUnitDesign::Armor() const
{
    return m_iArmor;
}

void GUnitDesign::Armor(UINT8 in_iLevel)
{
    m_iArmor = in_iLevel;
    UpdateDesignCost();
}

REAL32 GUnitDesign::Cost() const
{
    return m_fCost;
}

void GUnitDesign::Type(GUnitType* in_pType)
{
    m_pUnitType = in_pType;
    UpdateDesignCost();
}

bool GUnitDesign::Serialize(GIBuffer& out_Buffer) const
{
    SDK::Combat::Design::GUnit::Serialize(out_Buffer);
    const UINT32 l_iUnitType = m_pUnitType->Id();
    out_Buffer << m_iArmor << m_iNameId << m_iCounterMesures << m_iDesignerID
               << m_iGunDamage << m_iGunPrecision << m_iGunRange
               << m_iMissileDamage << m_iMissilePayload << m_iMissilePrecision << m_iMissileRange
               << m_iSensors << m_iSpeedAndManeuverability << m_iStealth
               << m_DesignVariations << l_iUnitType;
    return true;
}

bool GUnitDesign::Unserialize(GOBuffer& in_Buffer)
{
    SDK::Combat::Design::GUnit::Unserialize(in_Buffer);
    UINT32 l_iUnitType;
    in_Buffer >> m_iArmor >> m_iNameId >> m_iCounterMesures >> m_iDesignerID
              >> m_iGunDamage >> m_iGunPrecision >> m_iGunRange
              >> m_iMissileDamage >> m_iMissilePayload >> m_iMissilePrecision >> m_iMissileRange
              >> m_iSensors >> m_iSpeedAndManeuverability >> m_iStealth
              >> m_DesignVariations >> l_iUnitType;
    Type(GDALInterface::Instance->UnitTypes()[l_iUnitType - 1]);
    UpdateDesignCost();
    return true;
}

void GUnitDesign::UpdateDesignCost()
{
    m_fCost = GDCLInterface::CalculateUnitCost(
        (EUnitType::Enum)m_pUnitType->Id(),
        m_iSpeedAndManeuverability, m_iSensors,
        m_iGunRange, m_iGunPrecision, m_iGunDamage,
        m_iMissilePayload, m_iMissileRange, m_iMissilePrecision, m_iMissileDamage,
        m_iStealth, m_iCounterMesures, m_iArmor);
}
}
