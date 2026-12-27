#include "golem_pch.hpp"

namespace SP2
{
REAL32 GCountryDataItf::m_fHumanDevelopmentAvg = 0.0f;

GPoliticalParty::GPoliticalParty()
{
}

GPoliticalParty::~GPoliticalParty()
{
}

INT32 GPoliticalParty::Id() const
{
    return m_iPartyID;
}

void GPoliticalParty::Id(INT32 in_iPoliticalPartyID)
{
    m_iPartyID = in_iPoliticalPartyID;
}

INT32 GPoliticalParty::Status() const
{
    return m_iStatus;
}

void GPoliticalParty::Status(INT32 in_iPoliticalPartyStatus)
{
    m_iStatus = in_iPoliticalPartyStatus;
}

SP2::EGovernmentType::Enum GPoliticalParty::GvtType() const
{
    return m_iGvtType;
}

void GPoliticalParty::GvtType(EGovernmentType::Enum in_iGvtType)
{
    m_iGvtType = in_iGvtType;
}

void GPoliticalParty::CountryId(ENTITY_ID in_iCountryID)
{
    m_iCountryID = in_iCountryID;
}

ENTITY_ID GPoliticalParty::CountryId() const
{
    return m_iCountryID;
}

void GPoliticalParty::NameId(INT32 in_iNameID)
{
    m_iNameId = in_iNameID;
}

INT32 GPoliticalParty::NameId() const
{
    return m_iNameId;
}

void GPoliticalParty::PercentageValue(REAL32 in_fPercentageValue)
{
    m_fPercentageValue = in_fPercentageValue;
}

REAL32 GPoliticalParty::PercentageValue() const
{
    return m_fPercentageValue;
}

void GPoliticalParty::PoliticalIdeology(REAL32 in_fPoliticalIdeology)
{
    if(in_fPoliticalIdeology < 0.f)
        in_fPoliticalIdeology = 0.f;
    else if(in_fPoliticalIdeology > 1.f)
        in_fPoliticalIdeology = 1.f;

    m_fPoliticalIdeology = in_fPoliticalIdeology;
}

REAL32 GPoliticalParty::PoliticalIdeology() const
{
    return m_fPoliticalIdeology;
}

bool GPoliticalParty::InPower() const
{
    return m_bInPower;
}

void GPoliticalParty::InPower(bool in_bInPower)
{
    m_bInPower = in_bInPower;
}

bool GPoliticalParty::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_iPartyID << m_iCountryID << m_iNameId << m_iStatus
               << m_fPercentageValue << m_fPoliticalIdeology << m_iGvtType << m_bInPower;
    return true;
}

bool GPoliticalParty::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_iPartyID >> m_iCountryID >> m_iNameId >> m_iStatus
              >> m_fPercentageValue >> m_fPoliticalIdeology >> m_iGvtType >> m_bInPower;
    return true;
}

GResearchInformationItf::GResearchInformationItf()
{
    memset(m_fBudget, -1, sizeof(m_fBudget));
    memset(m_fMaxValues, -1, sizeof(m_fMaxValues));
}

GResearchInformationItf::~GResearchInformationItf()
{
}

GResearchInformationItf& GResearchInformationItf::operator=(const GResearchInformationItf& in_Original)
{
    m_fBudgetGround = in_Original.m_fBudgetGround;
    m_fBudgetAir = in_Original.m_fBudgetAir;
    m_fBudgetNaval = in_Original.m_fBudgetNaval;
    m_fBudgetNuclear = in_Original.m_fBudgetNuclear;
    memcpy(m_fBudget, in_Original.m_fBudget, sizeof(m_fBudget));
    memcpy(m_fMaxValues, in_Original.m_fMaxValues, sizeof(m_fMaxValues));
    return *this;
}

bool GResearchInformationItf::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_fBudgetGround << m_fBudgetAir << m_fBudgetNaval << m_fBudgetNuclear;
    out_Buffer.push(reinterpret_cast<const INT8*>(m_fBudget), sizeof(m_fBudget));
    out_Buffer.push(reinterpret_cast<const INT8*>(m_fMaxValues), sizeof(m_fMaxValues));
    return true;
}

bool GResearchInformationItf::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_fBudgetGround >> m_fBudgetAir >> m_fBudgetNaval >> m_fBudgetNuclear;
    in_Buffer.pop(reinterpret_cast<INT8*>(m_fBudget), sizeof(m_fBudget));
    in_Buffer.pop(reinterpret_cast<INT8*>(m_fMaxValues), sizeof(m_fMaxValues));
    return true;
}

REAL64 GResearchInformationItf::Total() const
{
    REAL32 l_fTotal = 0.f;
    for(UINT32 i = EUnitCategory::Ground; i < EUnitCategory::ItemCount; ++i)
        for(UINT32 j = 0; j < EUnitDesignCharacteristics::ItemCount; ++j)
            l_fTotal += m_fMaxValues[i][j];

    return l_fTotal;
}

REAL64 GResearchInformationItf::TimeToCompletion(REAL64 in_fActualValue, REAL64 in_fBudget)
{
    if(in_fBudget == 0.0)
        return -1.0;

    if(in_fActualValue >= c_iMaxResearchLevel)
        return -1.0;

    gassert(in_fActualValue < c_iMaxResearchLevel, "Invalid level");

    const UINT32 l_iLevel = static_cast<UINT32>(in_fActualValue);
    const REAL32 l_fStandardDays = static_cast<REAL32>(
        GDALInterface::Instance->MilitaryResearchTimeInDays()[l_iLevel]);
    const REAL32 l_fBudgetRatio = static_cast<REAL32>(
        in_fBudget / GDALInterface::Instance->MilitaryResearchStdBudget());
    REAL32 l_fSpeedRatio = static_cast<REAL32>(log10((l_fBudgetRatio + 0.1f) * 0.08f)) + 2.12f;
    const UINT32 l_iDays = static_cast<UINT32>(l_fStandardDays / l_fSpeedRatio);
    REAL64 l_fActualProgressionIntoLvl = in_fActualValue - l_iLevel;
    gassert(l_fActualProgressionIntoLvl < 1.0, "Invalid progression level");
    return l_iDays * (1.0 - l_fActualProgressionIntoLvl) * 2.0;
}

void GResearchInformationItf::UpdateGroundBudget(REAL64 in_fNewValue)
{
    using namespace EUnitDesignCharacteristics;
    REAL64* l_pBudget = m_fBudget[EUnitCategory::Ground];
    if(in_fNewValue != 0.0 && m_fBudgetGround != 0.0)
    {
        l_pBudget[Speed] = l_pBudget[Speed] / m_fBudgetGround * in_fNewValue;
        l_pBudget[Sensors] = l_pBudget[Sensors] / m_fBudgetGround * in_fNewValue;
        l_pBudget[GunRange] = l_pBudget[GunRange] / m_fBudgetGround * in_fNewValue;
        l_pBudget[GunPrecision] = l_pBudget[GunPrecision] / m_fBudgetGround * in_fNewValue;
        l_pBudget[GunDamage] = l_pBudget[GunDamage] / m_fBudgetGround * in_fNewValue;
        l_pBudget[MissilePayload] = l_pBudget[MissilePayload] / m_fBudgetGround * in_fNewValue;
        l_pBudget[MissileRange] = l_pBudget[MissileRange] / m_fBudgetGround * in_fNewValue;
        l_pBudget[MissilePrecision] = l_pBudget[MissilePrecision] / m_fBudgetGround * in_fNewValue;
        l_pBudget[MissileDamage] = l_pBudget[MissileDamage] / m_fBudgetGround * in_fNewValue;
        l_pBudget[Armor] = l_pBudget[Armor] / m_fBudgetGround * in_fNewValue;
    }
    else
    {
        const REAL64 l_fShare = in_fNewValue == 0.0 ? 0.0 : in_fNewValue / 10.0;
        l_pBudget[Speed] = l_fShare;
        l_pBudget[Sensors] = l_fShare;
        l_pBudget[GunRange] = l_fShare;
        l_pBudget[GunPrecision] = l_fShare;
        l_pBudget[GunDamage] = l_fShare;
        l_pBudget[MissilePayload] = l_fShare;
        l_pBudget[MissileRange] = l_fShare;
        l_pBudget[MissilePrecision] = l_fShare;
        l_pBudget[MissileDamage] = l_fShare;
        l_pBudget[Armor] = l_fShare;
    }
    m_fBudgetGround = in_fNewValue;
}

void GResearchInformationItf::UpdateAirBudget(REAL64 in_fNewValue)
{
    using namespace EUnitDesignCharacteristics;
    REAL64* l_pBudget = m_fBudget[EUnitCategory::Air];
    if(in_fNewValue != 0.0 && m_fBudgetAir != 0.0)
    {
        l_pBudget[Speed] = l_pBudget[Speed] / m_fBudgetAir * in_fNewValue;
        l_pBudget[Sensors] = l_pBudget[Sensors] / m_fBudgetAir * in_fNewValue;
        l_pBudget[GunRange] = l_pBudget[GunRange] / m_fBudgetAir * in_fNewValue;
        l_pBudget[GunPrecision] = l_pBudget[GunPrecision] / m_fBudgetAir * in_fNewValue;
        l_pBudget[GunDamage] = l_pBudget[GunDamage] / m_fBudgetAir * in_fNewValue;
        l_pBudget[MissilePayload] = l_pBudget[MissilePayload] / m_fBudgetAir * in_fNewValue;
        l_pBudget[MissileRange] = l_pBudget[MissileRange] / m_fBudgetAir * in_fNewValue;
        l_pBudget[MissilePrecision] = l_pBudget[MissilePrecision] / m_fBudgetAir * in_fNewValue;
        l_pBudget[MissileDamage] = l_pBudget[MissileDamage] / m_fBudgetAir * in_fNewValue;
        l_pBudget[Armor] = l_pBudget[Armor] / m_fBudgetAir * in_fNewValue;
        l_pBudget[CounterMesures] = l_pBudget[CounterMesures] / m_fBudgetAir * in_fNewValue;
        l_pBudget[Stealth] = l_pBudget[Stealth] / m_fBudgetAir * in_fNewValue;
    }
    else
    {
        const REAL64 l_fShare = in_fNewValue == 0.0 ? 0.0 : in_fNewValue / 12.0;
        l_pBudget[Speed] = l_fShare;
        l_pBudget[Sensors] = l_fShare;
        l_pBudget[GunRange] = l_fShare;
        l_pBudget[GunPrecision] = l_fShare;
        l_pBudget[GunDamage] = l_fShare;
        l_pBudget[MissilePayload] = l_fShare;
        l_pBudget[MissileRange] = l_fShare;
        l_pBudget[MissilePrecision] = l_fShare;
        l_pBudget[MissileDamage] = l_fShare;
        l_pBudget[Armor] = l_fShare;
        l_pBudget[CounterMesures] = l_fShare;
        l_pBudget[Stealth] = l_fShare;
    }
    m_fBudgetAir = in_fNewValue;
}

void GResearchInformationItf::UpdateNavalBudget(REAL64 in_fNewValue)
{
    using namespace EUnitDesignCharacteristics;
    REAL64* l_pBudget = m_fBudget[EUnitCategory::Naval];
    if(in_fNewValue != 0.0 && m_fBudgetNaval != 0.0)
    {
        l_pBudget[Speed] = l_pBudget[Speed] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[Sensors] = l_pBudget[Sensors] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[GunRange] = l_pBudget[GunRange] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[GunPrecision] = l_pBudget[GunPrecision] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[GunDamage] = l_pBudget[GunDamage] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[MissilePayload] = l_pBudget[MissilePayload] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[MissileRange] = l_pBudget[MissileRange] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[MissilePrecision] = l_pBudget[MissilePrecision] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[MissileDamage] = l_pBudget[MissileDamage] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[Armor] = l_pBudget[Armor] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[CounterMesures] = l_pBudget[CounterMesures] / m_fBudgetNaval * in_fNewValue;
        l_pBudget[Stealth] = l_pBudget[Stealth] / m_fBudgetNaval * in_fNewValue;
    }
    else
    {
        const REAL64 l_fShare = in_fNewValue == 0.0 ? 0.0 : in_fNewValue / 12.0;
        l_pBudget[Speed] = l_fShare;
        l_pBudget[Sensors] = l_fShare;
        l_pBudget[GunRange] = l_fShare;
        l_pBudget[GunPrecision] = l_fShare;
        l_pBudget[GunDamage] = l_fShare;
        l_pBudget[MissilePayload] = l_fShare;
        l_pBudget[MissileRange] = l_fShare;
        l_pBudget[MissilePrecision] = l_fShare;
        l_pBudget[MissileDamage] = l_fShare;
        l_pBudget[Armor] = l_fShare;
        l_pBudget[CounterMesures] = l_fShare;
        l_pBudget[Stealth] = l_fShare;
    }
    m_fBudgetNaval = in_fNewValue;
}

void GResearchInformationItf::UpdateNuclearBudget(REAL64 in_fNewValue)
{
    using namespace EUnitDesignCharacteristics;
    REAL64* l_pBudget = m_fBudget[EUnitCategory::Nuclear];
    if(in_fNewValue != 0.0 && m_fBudgetNuclear != 0.0)
    {
        l_pBudget[MissileRange] = l_pBudget[MissileRange] / m_fBudgetNuclear * in_fNewValue;
        l_pBudget[MissilePrecision] = l_pBudget[MissilePrecision] / m_fBudgetNuclear * in_fNewValue;
        l_pBudget[MissileDamage] = l_pBudget[MissileDamage] / m_fBudgetNuclear * in_fNewValue;
    }
    else
    {
        const REAL64 l_fShare = in_fNewValue == 0.0 ? 0.0 : in_fNewValue / 3.0;
        l_pBudget[MissileRange] = l_fShare;
        l_pBudget[MissilePrecision] = l_fShare;
        l_pBudget[MissileDamage] = l_fShare;
    }
    m_fBudgetNuclear = in_fNewValue;
}

REAL32 GCountryDataItf::ConvertionalForces() const
{
    return GDALInterface::Instance->TotalUnitsValue(CountryID());
}

REAL32 GCountryDataItf::StrategicForces() const
{
    REAL32 l_fValue = 0.f;
    for(UINT32 i = 0; i < m_vGroundBasedNuclearMissiles.size(); ++i)
        l_fValue += g_Joshua.UnitManager().UnitDesign(m_vGroundBasedNuclearMissiles[i].m_iDesignID)->Cost();
    for(UINT32 i = 0; i < m_vSubmarineBasedNuclearMissiles.size(); ++i)
        l_fValue += g_Joshua.UnitManager().UnitDesign(m_vSubmarineBasedNuclearMissiles[i].m_iDesignID)->Cost();
    return l_fValue;
}

GCountryDataItf::GCountryDataItf()
{
    m_fAMDSLevel = 0.f;
    m_iPoliticRank = 0;
    m_iEconomicRank = 0;
    m_iMilitaryRank = 0;
    m_pResearchInformation = NULL;
    m_bResourceDataDirty = false;
    m_bNuclearMissilesDataDirty = false;
    m_bOtherDataDirty = false;
    m_bEconomicDataDirty = false;
    m_bBudgetDataDirty = false;
}

GCountryDataItf::~GCountryDataItf()
{
}

void GCountryDataItf::Clear()
{
    m_vGroundBasedNuclearMissiles.clear();
    m_vSubmarineBasedNuclearMissiles.clear();
    m_vPoliticalParty.clear();
    m_ReligionOfficialStatus.clear();
    m_ReligionIllegalStatus.clear();
    m_LanguageOfficialStatus.clear();
    m_LanguageIllegalStatus.clear();
    m_vCovertActionCells.clear();
    m_Religions.clear();
    m_AccuracyOfInformation.clear();
    m_Languages.clear();

    m_bBudgetDataDirty = true;
    m_bResourceDataDirty = true;
    m_bNuclearMissilesDataDirty = true;
    m_bOtherDataDirty = true;
    m_bEconomicDataDirty = true;
}

bool GCountryDataItf::Serialize(GIBuffer& out_Buffer) const
{
    if(!m_bCovertActionCellsDirty)
    {
        for(UINT32 i = 0; i < m_vCovertActionCells.size(); ++i)
        {
            if(m_vCovertActionCells[i].Dirty())
            {
                m_bCovertActionCellsDirty = true;
                break;
            }
        }
    }

    m_fWhenSent = g_Joshua.GameTime();
    out_Buffer << m_fWhenSent
               << m_bNuclearMissilesDataDirty
               << m_bEconomicDataDirty
               << m_bBudgetDataDirty
               << m_bOtherDataDirty
               << m_bResourceDataDirty
               << m_bCovertActionCellsDirty;
    out_Buffer << m_fResourceProductionModifier
               << m_fResourceDemandModifier;

    if(m_bEconomicDataDirty)
        SerializeEconomicData(out_Buffer);
    if(m_bBudgetDataDirty)
        SerializeBudgetData(out_Buffer);
    if(m_bOtherDataDirty)
        SerializeOtherData(out_Buffer);
    if(m_bResourceDataDirty)
        SerializeResourceData(out_Buffer);
    if(m_bNuclearMissilesDataDirty)
        SerializeNuclearData(out_Buffer);
    if(m_bCovertActionCellsDirty)
        SerializeCovertActionCells(out_Buffer);

    return true;
}

bool GCountryDataItf::SerializeEconomicData(GIBuffer& out_Buffer) const
{
    gassert(m_fGDPValue >= 0.0, "GCountryDataItf::SerializeEconomicData Invalid gdp value ");
    out_Buffer << m_iEconomicRank
               << m_fEconomicStrength
               << m_fInterestLevel
               << m_fPersonalIncomeTax
               << m_fInflationLevel
               << m_fInflationLevelExpected
               << m_fGDPValue
               << m_fGDPGrowth
               << m_fEconomicActivity
               << m_fPopEconomicModel
               << m_fCountryEconomicModel
               << m_fGlobalTaxMod
               << m_fGDPValueBase
               << m_fDemandTotal;
    return true;
}

bool GCountryDataItf::SerializeBudgetData(GIBuffer& out_Buffer) const
{
    out_Buffer << m_fBudgetExpenseSecurity
               << m_fBudgetExpenseDiplomacy
               << m_fBudgetExpenseImports
               << m_fBudgetExpenseUnitUpkeep
               << m_fBudgetExpenseRatioTelecom
               << m_fBudgetExpenseRatioResearch
               << m_fBudgetExpenseRatioInfrastructure
               << m_fBudgetExpenseRatioIMF
               << m_fBudgetExpenseRatioGovernment
               << m_fBudgetExpenseRatioHealthcare
               << m_fBudgetExpenseRatioEducation
               << m_fBudgetExpenseRatioEnvironment
               << m_fBudgetExpenseRatioPropaganda
               << m_fBudgetExpenseRatioTourism
               << m_fBudgetRevenueTax
               << m_fBudgetRevenueTrade
               << m_fBudgetRevenueIMF
               << m_fBudgetRevenueTourism
               << m_fBudgetExpenseCorruption
               << m_fMonetarySupplyAmount;
    return true;
}

bool GCountryDataItf::SerializeResourceData(GIBuffer& out_Buffer) const
{
    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
    {
        out_Buffer << m_pResourceProduction[i]
                   << m_pResourceDemand[i]
                   << m_pResourceExport[i]
                   << m_pResourceExportDesired[i]
                   << m_pResourceImport[i]
                   << m_pResourceImportDesired[i]
                   << m_pResourceTaxes[i]
                   << m_pResourceGDP[i]
                   << m_pResourceMarketShare[i]
                   << m_pResourceMarketAvailability[i];
    }

    gassert(EResources::ItemCount < 32, "For this compression method to work,item count should be smaller than 32");
    UINT32 l_iResourceLegal = 0;
    UINT32 l_iResourceGvtControl = 0;
    UINT32 l_iResourceMeetDomesticConsumption = 0;
    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
    {
        l_iResourceLegal |= static_cast<UINT32>(m_pResourceLegal[i]) << i;
        l_iResourceGvtControl |= static_cast<UINT32>(m_pResourceGvtControl[i]) << i;
        l_iResourceMeetDomesticConsumption |= static_cast<UINT32>(m_pResourceMeetDomesticConsumption[i]) << i;
    }
    out_Buffer << l_iResourceLegal << l_iResourceGvtControl << l_iResourceMeetDomesticConsumption;

    return true;
}

bool GCountryDataItf::SerializeNuclearData(GIBuffer& out_Buffer) const
{
    out_Buffer << static_cast<UINT32>(m_vGroundBasedNuclearMissiles.size());
    for(UINT32 i = 0; i < m_vGroundBasedNuclearMissiles.size(); ++i)
        m_vGroundBasedNuclearMissiles[i].Serialize(out_Buffer);

    out_Buffer << static_cast<UINT32>(m_vSubmarineBasedNuclearMissiles.size());
    for(UINT32 i = 0; i < m_vSubmarineBasedNuclearMissiles.size(); ++i)
        m_vSubmarineBasedNuclearMissiles[i].Serialize(out_Buffer);

    return true;
}

bool GCountryDataItf::SerializeCovertActionCells(GIBuffer& out_Buffer) const
{
    out_Buffer << static_cast<UINT32>(m_vCovertActionCells.size());
    for(UINT32 i = 0; i < m_vCovertActionCells.size(); ++i)
        m_vCovertActionCells[i].Serialize(out_Buffer);

    return true;
}

bool GCountryDataItf::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_fWhenSent
              >> m_bNuclearMissilesDataDirty
              >> m_bEconomicDataDirty
              >> m_bBudgetDataDirty
              >> m_bOtherDataDirty
              >> m_bResourceDataDirty
              >> m_bCovertActionCellsDirty;
    in_Buffer >> m_fResourceProductionModifier
              >> m_fResourceDemandModifier;

    if(m_bEconomicDataDirty)
        UnserializeEconomicData(in_Buffer);
    if(m_bBudgetDataDirty)
        UnserializeBudgetData(in_Buffer);
    if(m_bOtherDataDirty)
        UnserializeOtherData(in_Buffer);
    if(m_bResourceDataDirty)
        UnserializeResourceData(in_Buffer);
    if(m_bNuclearMissilesDataDirty)
        UnserializeNuclearData(in_Buffer);
    if(m_bCovertActionCellsDirty)
        UnserializeCovertActionCells(in_Buffer);

    return true;
}

bool GCountryDataItf::UnserializeEconomicData(GOBuffer& in_Buffer)
{
    in_Buffer >> m_iEconomicRank
              >> m_fEconomicStrength
              >> m_fInterestLevel
              >> m_fPersonalIncomeTax
              >> m_fInflationLevel
              >> m_fInflationLevelExpected
              >> m_fGDPValue
              >> m_fGDPGrowth
              >> m_fEconomicActivity
              >> m_fPopEconomicModel
              >> m_fCountryEconomicModel
              >> m_fGlobalTaxMod
              >> m_fGDPValueBase
              >> m_fDemandTotal;
    return true;
}

bool GCountryDataItf::UnserializeBudgetData(GOBuffer& in_Buffer)
{
    in_Buffer >> m_fBudgetExpenseSecurity
              >> m_fBudgetExpenseDiplomacy
              >> m_fBudgetExpenseImports
              >> m_fBudgetExpenseUnitUpkeep
              >> m_fBudgetExpenseRatioTelecom
              >> m_fBudgetExpenseRatioResearch
              >> m_fBudgetExpenseRatioInfrastructure
              >> m_fBudgetExpenseRatioIMF
              >> m_fBudgetExpenseRatioGovernment
              >> m_fBudgetExpenseRatioHealthcare
              >> m_fBudgetExpenseRatioEducation
              >> m_fBudgetExpenseRatioEnvironment
              >> m_fBudgetExpenseRatioPropaganda
              >> m_fBudgetExpenseRatioTourism
              >> m_fBudgetRevenueTax
              >> m_fBudgetRevenueTrade
              >> m_fBudgetRevenueIMF
              >> m_fBudgetRevenueTourism
              >> m_fBudgetExpenseCorruption
              >> m_fMonetarySupplyAmount;
    return true;
}

bool GCountryDataItf::UnserializeResourceData(GOBuffer& in_Buffer)
{
    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
    {
        in_Buffer >> m_pResourceProduction[i]
                  >> m_pResourceDemand[i]
                  >> m_pResourceExport[i]
                  >> m_pResourceExportDesired[i]
                  >> m_pResourceImport[i]
                  >> m_pResourceImportDesired[i]
                  >> m_pResourceTaxes[i]
                  >> m_pResourceGDP[i]
                  >> m_pResourceMarketShare[i]
                  >> m_pResourceMarketAvailability[i];
    }

    UINT32 l_iResourceLegal = 0;
    UINT32 l_iResourceGvtControl = 0;
    UINT32 l_iResourceMeetDomesticConsumption = 0;
    in_Buffer >> l_iResourceLegal >> l_iResourceGvtControl >> l_iResourceMeetDomesticConsumption;

    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
    {
        const UINT32 l_iBit = 1u << i;
        m_pResourceLegal[i] = (l_iResourceLegal & l_iBit) != 0;
        m_pResourceGvtControl[i] = (l_iResourceGvtControl & l_iBit) != 0;
        m_pResourceMeetDomesticConsumption[i] = (l_iResourceMeetDomesticConsumption & l_iBit) != 0;
    }

    return true;
}

bool GCountryDataItf::UnserializeNuclearData(GOBuffer& in_Buffer)
{
    UINT32 l_iSize;
    in_Buffer >> l_iSize;
    m_vGroundBasedNuclearMissiles.resize(l_iSize);
    for(UINT32 i = 0; i < m_vGroundBasedNuclearMissiles.size(); ++i)
        m_vGroundBasedNuclearMissiles[i].Unserialize(in_Buffer);

    in_Buffer >> l_iSize;
    m_vSubmarineBasedNuclearMissiles.resize(l_iSize);
    for(UINT32 i = 0; i < m_vSubmarineBasedNuclearMissiles.size(); ++i)
        m_vSubmarineBasedNuclearMissiles[i].Unserialize(in_Buffer);

    return true;
}

bool GCountryDataItf::UnserializeCovertActionCells(GOBuffer& in_Buffer)
{
    UINT32 l_iSize;
    in_Buffer >> l_iSize;
    m_vCovertActionCells.resize(l_iSize);
    for(UINT32 i = 0; i < l_iSize; ++i)
        m_vCovertActionCells[i].Unserialize(in_Buffer);

    return true;
}

bool GCountryDataItf::SerializeOtherData(GIBuffer& out_Buffer) const
{
    gassert(!_isnan(m_fEmigrationLevel), "GCountryDataItf::SerializeOtherData(): NAN in emigration");
    gassert(m_fEmigrationLevel >= 0.f, "GCountryDataItf::SerializeOtherData(): emigration is negative");
    out_Buffer << m_iCountryID
               << m_iNameID
               << m_iPoliticRank
               << m_iMilitaryRank
               << m_fPoliticStrength
               << m_fMilitaryStrength
               << m_iPop15
               << m_iPop1565
               << m_iPop65
               << m_fTelecomLevel
               << m_fGvtApproval
               << m_fGvtApprovalExpected
               << m_fInfrastructure
               << m_fBirthRate
               << m_fBirthRateExpected
               << m_fDeathRate
               << m_fDeathRateExpected
               << m_fHumanDevelopment
               << m_fHumanDevelopmentAvg
               << m_fOverallDiplomaticRelations
               << m_fPressure
               << m_fNationalSecurity
               << m_iClimateNameID
               << m_iMiliManpowerAvailable
               << m_fPop1565Unemployed
               << m_fPopInPoverty
               << m_fGvtStability
               << m_fGvtStabilityExpected
               << m_iSuffrage
               << m_iGvtType
               << m_fPopPoliticalIdeology
               << m_iPopulation
               << m_iPopulationPoliticalControl
               << m_fEmigrationLevel
               << m_fImmigrationLevel
               << m_fPropagandaLevel
               << m_fCorruptionLevel
               << m_fCorruptionLevelExpected
               << m_fAreaTotal
               << m_fAreaWaterTotal
               << m_fAreaLandTotal
               << m_fArableLandLevel
               << m_fForestLandLevel
               << m_fParksLandLevel
               << m_fNotUsedLandLevel
               << m_fEconomicHealth
               << m_fNuclearReady
               << m_iHighestPoint
               << m_iLowestPoint
               << m_iCoastlines
               << m_iStandardElevation
               << m_iPoliticalParty
               << m_fCountryPoliticalIdeology
               << m_fAMDSLevel
               << m_iCountryGroup
               << static_cast<UINT8>(m_eAdvisorEconomicStatus)
               << static_cast<UINT8>(m_eAdvisorMilitaryStatus)
               << static_cast<UINT8>(m_eAdvisorPoliticStatus);

    out_Buffer << static_cast<UINT32>(m_AccuracyOfInformation.size());
    for(hash_map<UINT32, REAL32>::const_iterator l_It = m_AccuracyOfInformation.begin();
        l_It != m_AccuracyOfInformation.end(); ++l_It)
        out_Buffer << l_It->first << l_It->second;

    out_Buffer << m_NextElection.Serialize();
    for(UINT32 i = 0; i < EInternalLaws::ItemCount; ++i)
        out_Buffer << m_pInternalLaws[i];

    out_Buffer << static_cast<UINT32>(m_Religions.size());
    for(GReligionList::const_iterator l_It = m_Religions.begin();
        l_It != m_Religions.end(); ++l_It)
        out_Buffer << l_It->first << l_It->second;

    out_Buffer << static_cast<UINT32>(m_Languages.size());
    for(GLanguageList::const_iterator l_It = m_Languages.begin();
        l_It != m_Languages.end(); ++l_It)
        out_Buffer << l_It->first << l_It->second;

    out_Buffer << static_cast<UINT32>(m_ReligionOfficialStatus.size());
    for(set<INT32>::const_iterator l_It = m_ReligionOfficialStatus.begin();
        l_It != m_ReligionOfficialStatus.end(); ++l_It)
        out_Buffer << *l_It;

    out_Buffer << static_cast<UINT32>(m_ReligionIllegalStatus.size());
    for(set<INT32>::const_iterator l_It = m_ReligionIllegalStatus.begin();
        l_It != m_ReligionIllegalStatus.end(); ++l_It)
        out_Buffer << *l_It;

    out_Buffer << static_cast<UINT32>(m_LanguageOfficialStatus.size());
    for(set<INT32>::const_iterator l_It = m_LanguageOfficialStatus.begin();
        l_It != m_LanguageOfficialStatus.end(); ++l_It)
        out_Buffer << *l_It;

    out_Buffer << static_cast<UINT32>(m_LanguageIllegalStatus.size());
    for(set<INT32>::const_iterator l_It = m_LanguageIllegalStatus.begin();
        l_It != m_LanguageIllegalStatus.end(); ++l_It)
        out_Buffer << *l_It;

    out_Buffer << static_cast<UINT32>(m_vPoliticalParty.size());
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
        m_vPoliticalParty[i].Serialize(out_Buffer);

    m_pResearchInformation->Serialize(out_Buffer);
    const UINT8 l_iCompressBool = (UINT8)m_bEmigrationClosed
                                | (m_bImmigrationClosed << 1)
                                | (m_bMartialLaw << 2)
                                | (m_bActivated << 3)
                                | (m_bAcceptForeignOrder << 4);
    out_Buffer << l_iCompressBool;
    return true;
}

bool GCountryDataItf::UnserializeOtherData(GOBuffer& in_Buffer)
{
    in_Buffer >> m_iCountryID
              >> m_iNameID
              >> m_iPoliticRank
              >> m_iMilitaryRank
              >> m_fPoliticStrength
              >> m_fMilitaryStrength
              >> m_iPop15
              >> m_iPop1565
              >> m_iPop65
              >> m_fTelecomLevel
              >> m_fGvtApproval
              >> m_fGvtApprovalExpected
              >> m_fInfrastructure
              >> m_fBirthRate
              >> m_fBirthRateExpected
              >> m_fDeathRate
              >> m_fDeathRateExpected
              >> m_fHumanDevelopment
              >> m_fHumanDevelopmentAvg
              >> m_fOverallDiplomaticRelations
              >> m_fPressure
              >> m_fNationalSecurity
              >> m_iClimateNameID
              >> m_iMiliManpowerAvailable
              >> m_fPop1565Unemployed
              >> m_fPopInPoverty
              >> m_fGvtStability
              >> m_fGvtStabilityExpected
              >> m_iSuffrage
              >> m_iGvtType
              >> m_fPopPoliticalIdeology
              >> m_iPopulation
              >> m_iPopulationPoliticalControl
              >> m_fEmigrationLevel
              >> m_fImmigrationLevel
              >> m_fPropagandaLevel
              >> m_fCorruptionLevel
              >> m_fCorruptionLevelExpected
              >> m_fAreaTotal
              >> m_fAreaWaterTotal
              >> m_fAreaLandTotal
              >> m_fArableLandLevel
              >> m_fForestLandLevel
              >> m_fParksLandLevel
              >> m_fNotUsedLandLevel
              >> m_fEconomicHealth
              >> m_fNuclearReady
              >> m_iHighestPoint
              >> m_iLowestPoint
              >> m_iCoastlines
              >> m_iStandardElevation
              >> m_iPoliticalParty
              >> m_fCountryPoliticalIdeology
              >> m_fAMDSLevel
              >> m_iCountryGroup;

    UINT8 l_iAdvisorEconomicStatus;
    UINT8 l_iAdvisorMilitaryStatus;
    UINT8 l_iAdvisorPoliticStatus;
    in_Buffer >> l_iAdvisorEconomicStatus
              >> l_iAdvisorMilitaryStatus
              >> l_iAdvisorPoliticStatus;
    m_eAdvisorEconomicStatus = static_cast<EAdvisorStatus::Enum>(l_iAdvisorEconomicStatus);
    m_eAdvisorMilitaryStatus = static_cast<EAdvisorStatus::Enum>(l_iAdvisorMilitaryStatus);
    m_eAdvisorPoliticStatus = static_cast<EAdvisorStatus::Enum>(l_iAdvisorPoliticStatus);

    gassert(!_isnan(m_fEmigrationLevel), "GCountryDataItf::UnserializeOtherData(): NAN in emigration");
    gassert(m_fEmigrationLevel >= 0.f, "GCountryDataItf::SerializeOtherData(): emigration is negative");

    m_AccuracyOfInformation.clear();
    UINT32 l_iNbAccuracyOfInfo = 0;
    in_Buffer >> l_iNbAccuracyOfInfo;
    for(UINT32 i = 0; i < l_iNbAccuracyOfInfo; ++i)
    {
        UINT32 l_iCountryID = 0;
        REAL32 l_fAccuracy = 0.f;
        in_Buffer >> l_iCountryID >> l_fAccuracy;
        m_AccuracyOfInformation[l_iCountryID] = l_fAccuracy;
    }

    INT64 l_iElectionDate;
    in_Buffer >> l_iElectionDate;
    m_NextElection = GDateTime(l_iElectionDate);
    for(UINT32 i = 0; i < EInternalLaws::ItemCount; ++i)
        in_Buffer >> m_pInternalLaws[i];

    m_Religions.clear();
    UINT32 l_iSize;
    in_Buffer >> l_iSize;
    for(UINT32 i = 0; i < l_iSize; ++i)
    {
        INT32 l_Key;
        INT64 l_Value;
        in_Buffer >> l_Key >> l_Value;
        m_Religions.insert(GReligionList::value_type(l_Key, l_Value));
    }

    m_Languages.clear();
    in_Buffer >> l_iSize;
    for(UINT32 i = 0; i < l_iSize; ++i)
    {
        INT32 l_Key;
        INT64 l_Value;
        in_Buffer >> l_Key >> l_Value;
        m_Languages.insert(GLanguageList::value_type(l_Key, l_Value));
    }

    m_ReligionOfficialStatus.clear();
    in_Buffer >> l_iSize;
    for(UINT32 i = 0; i < l_iSize; ++i)
    {
        INT32 l_iValue;
        in_Buffer >> l_iValue;
        m_ReligionOfficialStatus.insert(l_iValue);
    }

    m_ReligionIllegalStatus.clear();
    in_Buffer >> l_iSize;
    for(UINT32 i = 0; i < l_iSize; ++i)
    {
        INT32 l_iValue;
        in_Buffer >> l_iValue;
        m_ReligionIllegalStatus.insert(l_iValue);
    }

    m_LanguageOfficialStatus.clear();
    in_Buffer >> l_iSize;
    for(UINT32 i = 0; i < l_iSize; ++i)
    {
        INT32 l_iValue;
        in_Buffer >> l_iValue;
        m_LanguageOfficialStatus.insert(l_iValue);
    }

    m_LanguageIllegalStatus.clear();
    in_Buffer >> l_iSize;
    for(UINT32 i = 0; i < l_iSize; ++i)
    {
        INT32 l_iValue;
        in_Buffer >> l_iValue;
        m_LanguageIllegalStatus.insert(l_iValue);
    }

    in_Buffer >> l_iSize;
    m_vPoliticalParty.resize(l_iSize);
    for(UINT32 i = 0; i < l_iSize; ++i)
        m_vPoliticalParty[i].Unserialize(in_Buffer);

    m_pResearchInformation->Unserialize(in_Buffer);

    UINT8 l_iCompressBool;
    in_Buffer >> l_iCompressBool;
    m_bEmigrationClosed = (l_iCompressBool & 0x1) != 0;
    m_bImmigrationClosed = (l_iCompressBool & 0x2) != 0;
    m_bMartialLaw = (l_iCompressBool & 0x4) != 0;
    m_bActivated = (l_iCompressBool & 0x8) != 0;
    m_bAcceptForeignOrder = (l_iCompressBool & 0x10) != 0;
    return true;
}

void GCountryDataItf::FlagCovertActionsCellsAsDirty()
{
    m_bCovertActionCellsDirty = true;
}

INT16 GCountryDataItf::CountryID() const
{
    return m_iCountryID;
}

REAL32 GCountryDataItf::InterestLevel() const
{
    return m_fInterestLevel;
}

REAL64 GCountryDataItf::MonetarySupplyAmount() const
{
    return m_fMonetarySupplyAmount;
}

INT64 GCountryDataItf::Pop15() const
{
    return m_iPop15;
}

INT64 GCountryDataItf::Pop1565() const
{
    return m_iPop1565;
}

INT64 GCountryDataItf::Pop65() const
{
    return m_iPop65;
}

REAL32 GCountryDataItf::TelecomLevel() const
{
    return m_fTelecomLevel;
}

REAL32 GCountryDataItf::TelecomLevelExpected() const
{
    return m_fTelecomLevelExpected;
}

REAL32 GCountryDataItf::GvtApproval() const
{
    return m_fGvtApproval;
}

REAL32 GCountryDataItf::GvtApprovalExpected() const
{
    return m_fGvtApprovalExpected;
}

REAL32 GCountryDataItf::InflationLevel() const
{
    return m_fInflationLevel;
}

REAL32 GCountryDataItf::Infrastructure() const
{
    return m_fInfrastructure;
}

REAL32 GCountryDataItf::InfrastructureExpected() const
{
    return m_fInfrastructureExpected;
}

REAL64 GCountryDataItf::GDPValue() const
{
    return m_fGDPValue;
}

REAL64 GCountryDataItf::GDPValueBase() const
{
    return m_fGDPValueBase;
}

REAL32 GCountryDataItf::BirthRate() const
{
    return m_fBirthRate;
}

REAL32 GCountryDataItf::DeathRate() const
{
    return m_fDeathRate;
}

REAL32 GCountryDataItf::BirthRateExpected() const
{
    return m_fBirthRateExpected;
}

REAL32 GCountryDataItf::DeathRateExpected() const
{
    return m_fDeathRateExpected;
}

REAL32 GCountryDataItf::InflationLevelExpected() const
{
    return m_fInflationLevelExpected;
}

REAL32 GCountryDataItf::HumanDevelopment() const
{
    return m_fHumanDevelopment;
}

REAL32 GCountryDataItf::OverallDiplomaticRelations() const
{
    return m_fOverallDiplomaticRelations;
}

REAL32 GCountryDataItf::Pressure() const
{
    return m_fPressure;
}

REAL64 GCountryDataItf::BudgetExpenseSecurity() const
{
    return m_fBudgetExpenseSecurity;
}

REAL64 GCountryDataItf::BudgetExpenseCorruption() const
{
    return m_fBudgetExpenseCorruption;
}

REAL64 GCountryDataItf::BudgetExpenseDiplomacy() const
{
    return m_fBudgetExpenseDiplomacy;
}

REAL64 GCountryDataItf::BudgetExpenseImports() const
{
    return m_fBudgetExpenseImports;
}

REAL64 GCountryDataItf::BudgetExpenseUnitUpkeep() const
{
    return m_fBudgetExpenseUnitUpkeep;
}

REAL64 GCountryDataItf::BudgetExpenseTelecomRatio() const
{
    return m_fBudgetExpenseRatioTelecom;
}

REAL64 GCountryDataItf::BudgetExpenseInfrastructureRatio() const
{
    return m_fBudgetExpenseRatioInfrastructure;
}

REAL64 GCountryDataItf::BudgetExpensePropagandaRatio() const
{
    return m_fBudgetExpenseRatioPropaganda;
}

REAL64 GCountryDataItf::BudgetExpenseIMFRatio() const
{
    return m_fBudgetExpenseRatioIMF;
}

REAL64 GCountryDataItf::BudgetExpenseGovernmentRatio() const
{
    return m_fBudgetExpenseRatioGovernment;
}

REAL64 GCountryDataItf::BudgetExpenseHealthcareRatio() const
{
    return m_fBudgetExpenseRatioHealthcare;
}

REAL64 GCountryDataItf::BudgetExpenseEducationRatio() const
{
    return m_fBudgetExpenseRatioEducation;
}

REAL64 GCountryDataItf::BudgetExpenseResearchRatio() const
{
    return m_fBudgetExpenseRatioResearch;
}

REAL64 GCountryDataItf::BudgetExpenseEnvironmentRatio() const
{
    return m_fBudgetExpenseRatioEnvironment;
}

REAL64 GCountryDataItf::BudgetExpenseTourismRatio() const
{
    return m_fBudgetExpenseRatioTourism;
}

REAL64 GCountryDataItf::EconomicActivity() const
{
    return m_fEconomicActivity;
}

INT64 GCountryDataItf::MiliManpowerAvailable() const
{
    return m_iMiliManpowerAvailable;
}

REAL32 GCountryDataItf::Pop1565Unemployed() const
{
    return m_fPop1565Unemployed;
}

REAL32 GCountryDataItf::PopInPoverty() const
{
    return m_fPopInPoverty;
}

REAL32 GCountryDataItf::GvtStability() const
{
    return m_fGvtStability;
}

REAL32 GCountryDataItf::GvtStabilityExpected() const
{
    return m_fGvtStabilityExpected;
}

REAL32 GCountryDataItf::GDPGrowth() const
{
    return m_fGDPGrowth;
}

bool GCountryDataItf::MartialLaw() const
{
    return m_bMartialLaw;
}

vector<GCovertActionCell>& GCountryDataItf::CovertActionCells()
{
    return m_vCovertActionCells;
}

GCovertActionCell& GCountryDataItf::CovertActionCell(UINT32 in_iID)
{
    for(UINT32 i = 0; i < m_vCovertActionCells.size(); ++i)
        if(m_vCovertActionCells[i].ID() == in_iID)
            return m_vCovertActionCells[i];

    gassert(false, "Asked for an invalid covert action cell");
    return m_vCovertActionCells.front();
}

void GCountryDataItf::AddCovertActionCell(GCovertActionCell& in_Cell, bool in_bLoading)
{
    m_bCovertActionCellsDirty = true;
    if(in_bLoading && in_Cell.ID() > GCovertActionCell::m_iNextId)
        GCovertActionCell::m_iNextId = in_Cell.ID();
    else
        in_Cell.ID(GCovertActionCell::m_iNextId);

    m_vCovertActionCells.push_back(in_Cell);
    ++GCovertActionCell::m_iNextId;
}

void GCountryDataItf::RemoveCovertActionCell(const GCovertActionCell& in_Cell)
{
    vector<GCovertActionCell>::iterator l_It = find(m_vCovertActionCells.begin(),
                                                   m_vCovertActionCells.end(),
                                                   in_Cell);
    if(l_It != m_vCovertActionCells.end())
        m_vCovertActionCells.erase(l_It);

    m_bCovertActionCellsDirty = true;
}

REAL32 GCountryDataItf::AccuracyInformation(UINT32 in_iCountryID) const
{
    hash_map<UINT32, REAL32>::const_iterator l_It = m_AccuracyOfInformation.find(in_iCountryID);
    if(l_It == m_AccuracyOfInformation.end())
        return 0.f;
    return l_It->second;
}

void GCountryDataItf::AccuracyInformation(UINT32 in_iCountryID, REAL32 in_fAccuracy)
{
    m_bOtherDataDirty = true;
    m_AccuracyOfInformation[in_iCountryID] = in_fAccuracy;
}

const SP2::GReligionList& GCountryDataItf::GetReligions() const
{
    return m_Religions;
}

const SP2::GLanguageList& GCountryDataItf::GetLanguages() const
{
    return m_Languages;
}

INT32 GCountryDataItf::ReligionGetStatus(INT32 in_iReligionID)
{
    if(m_ReligionIllegalStatus.find(in_iReligionID) != m_ReligionIllegalStatus.end())
        return 2;
    if(m_ReligionOfficialStatus.find(in_iReligionID) != m_ReligionOfficialStatus.end())
        return 3;
    return 1;
}

INT32 GCountryDataItf::LanguageGetStatus(INT32 in_iLanguageID)
{
    if(m_LanguageIllegalStatus.find(in_iLanguageID) != m_LanguageIllegalStatus.end())
        return 2;
    if(m_LanguageOfficialStatus.find(in_iLanguageID) != m_LanguageOfficialStatus.end())
        return 3;
    return 1;
}

void GCountryDataItf::ReligionChangeStatus(INT32 in_iReligionID, INT32 in_iReligionStatus)
{
    if(in_iReligionStatus == 1)
    {
        m_ReligionIllegalStatus.erase(in_iReligionID);
        m_ReligionOfficialStatus.erase(in_iReligionID);
    }
    else if(in_iReligionStatus == 2)
    {
        m_ReligionOfficialStatus.erase(in_iReligionID);
        m_ReligionIllegalStatus.insert(in_iReligionID);
    }
    else if(in_iReligionStatus == 3)
    {
        m_ReligionOfficialStatus.insert(in_iReligionID);
        m_ReligionIllegalStatus.erase(in_iReligionID);
    }
    else
    {
        gassert(false, "GCountryDataItf::ReligionChangeStatus: Unhandled religion status change ");
    }
    m_bOtherDataDirty = true;
}

void GCountryDataItf::LanguageChangeStatus(INT32 in_iLanguageID, INT32 in_iLanguageStatus)
{
    if(in_iLanguageStatus == 1)
    {
        m_LanguageIllegalStatus.erase(in_iLanguageID);
        m_LanguageOfficialStatus.erase(in_iLanguageID);
    }
    else if(in_iLanguageStatus == 2)
    {
        m_LanguageOfficialStatus.erase(in_iLanguageID);
        m_LanguageIllegalStatus.insert(in_iLanguageID);
    }
    else if(in_iLanguageStatus == 3)
    {
        m_LanguageOfficialStatus.insert(in_iLanguageID);
        m_LanguageIllegalStatus.erase(in_iLanguageID);
    }
    else
    {
        gassert(false, "GCountryDataItf::LanguageChangeStatus, unhandled language status change");
    }
    m_bOtherDataDirty = true;
}

INT64 GCountryDataItf::ReligionGetPopulation(INT32 in_iReligionID)
{
    GReligionList::iterator l_It = m_Religions.find(in_iReligionID);
    if(l_It != m_Religions.end())
        return l_It->second;
    return -1;
}

INT64 GCountryDataItf::LanguageGetPopulation(INT32 in_iLanguageID)
{
    GLanguageList::iterator l_It = m_Languages.find(in_iLanguageID);
    if(l_It != m_Languages.end())
        return l_It->second;
    return -1;
}

REAL32 GCountryDataItf::ReligionGetPourcentage(INT32 in_iReligionID)
{
    if(!m_iPopulation)
        return 0.f;
    return static_cast<REAL32>(static_cast<REAL64>(ReligionGetPopulation(in_iReligionID)) /
                               static_cast<REAL64>(m_iPopulation));
}

REAL32 GCountryDataItf::LanguageGetPourcentage(INT32 in_iLanguageID)
{
    if(!m_iPopulation)
        return 0.f;
    return static_cast<REAL32>(static_cast<REAL64>(LanguageGetPopulation(in_iLanguageID)) /
                               static_cast<REAL64>(m_iPopulation));
}

bool GCountryDataItf::HasReligion(INT32 in_iReligionID)
{
    GReligionList::iterator l_It = m_Religions.find(in_iReligionID);
    return l_It != m_Religions.end();
}

bool GCountryDataItf::HasLanguage(INT32 in_iLanguageID)
{
    GLanguageList::iterator l_It = m_Languages.find(in_iLanguageID);
    return l_It != m_Languages.end();
}

const vector< GPoliticalParty >& GCountryDataItf::PoliticalParty() const
{
    return m_vPoliticalParty;
}

bool GCountryDataItf::EmigrationClosed() const
{
    return m_bEmigrationClosed;
}

bool GCountryDataItf::ImmigrationClosed() const
{
    return m_bImmigrationClosed;
}

INT32 GCountryDataItf::GvtType() const
{
    return m_iGvtType;
}

REAL32 GCountryDataItf::GlobalTaxMod() const
{
    return m_fGlobalTaxMod;
}

REAL32 GCountryDataItf::PopPoliticalIdeology() const
{
    return m_fPopPoliticalIdeology;
}

REAL32 GCountryDataItf::PopEconomicModel() const
{
    return m_fPopEconomicModel;
}

INT64 GCountryDataItf::Population() const
{
    return m_iPopulation;
}

INT32 GCountryDataItf::NameID() const
{
    return m_iNameID;
}

INT64 GCountryDataItf::PopulationPoliticalControl() const
{
    return m_iPopulationPoliticalControl;
}

REAL32 GCountryDataItf::EmigrationLevel() const
{
    return m_fEmigrationLevel;
}

void GCountryDataItf::EmigrationLevel(REAL32 in_fEmigrationLevel)
{
    m_bOtherDataDirty = true;
    gassert(in_fEmigrationLevel >= 0.f, "GCountryDataItf::EmigrationLevel() Emigration should be greater than 0");
    m_fEmigrationLevel = in_fEmigrationLevel;
}

REAL32 GCountryDataItf::EmigrationLevelExpected() const
{
    return m_fEmigrationLevelExpected;
}

void GCountryDataItf::EmigrationLevelExpected(REAL32 in_fEmigrationLevelExpected)
{
    m_bOtherDataDirty = true;
    gassert(in_fEmigrationLevelExpected >= 0.f,
            "GCountryDataItf::EmigrationLevelExpected() Emigration should be greater than 0");
    m_fEmigrationLevelExpected = in_fEmigrationLevelExpected;
}

REAL32 GCountryDataItf::ImmigrationLevel() const
{
    return m_fImmigrationLevel;
}

REAL32 GCountryDataItf::CorruptionLevel() const
{
    return m_fCorruptionLevel;
}

REAL32 GCountryDataItf::CorruptionLevelExpected() const
{
    return m_fCorruptionLevelExpected;
}

REAL32 GCountryDataItf::AreaTotal() const
{
    return m_fAreaTotal;
}

REAL32 GCountryDataItf::AreaLandTotal() const
{
    return m_fAreaLandTotal;
}

REAL32 GCountryDataItf::AreaWaterTotal() const
{
    return m_fAreaWaterTotal;
}

REAL32 GCountryDataItf::ArableLandLevel() const
{
    return m_fArableLandLevel;
}

REAL32 GCountryDataItf::ForestLandLevel() const
{
    return m_fForestLandLevel;
}

REAL32 GCountryDataItf::ParksLandLevel() const
{
    return m_fParksLandLevel;
}

REAL32 GCountryDataItf::NotUsedLandLevel() const
{
    return m_fNotUsedLandLevel;
}

REAL32 GCountryDataItf::AMDSLevel() const
{
    return m_fAMDSLevel;
}

INT32 GCountryDataItf::LeadingPoliticalPartyID() const
{
    return m_iPoliticalParty;
}

INT32 GCountryDataItf::ClimateNameID() const
{
    return m_iClimateNameID;
}

INT32 GCountryDataItf::CountryGroup() const
{
    return m_iCountryGroup;
}

REAL32 GCountryDataItf::EconomicHealth() const
{
    return m_fEconomicHealth;
}

bool GCountryDataItf::Activated() const
{
    return m_bActivated;
}

REAL32 GCountryDataItf::NuclearReady() const
{
    return m_fNuclearReady;
}

bool GCountryDataItf::AcceptForeignOrder() const
{
    return m_bAcceptForeignOrder;
}

const vector<SP2::GNuclearMissile>& GCountryDataItf::GroundBasedNuclearMissiles() const
{
    return m_vGroundBasedNuclearMissiles;
}

const vector<SP2::GNuclearMissile>& GCountryDataItf::SubmarineBasedNuclearMissiles() const
{
    return m_vSubmarineBasedNuclearMissiles;
}

const GNuclearMissile& GCountryDataItf::NuclearMissile(UINT32 in_iId)
{
    GJoinedVectors<GNuclearMissile> l_Missiles = NuclearMissiles();
    GJoinedVectors<GNuclearMissile>::GIterator l_It = l_Missiles.Begin();
    GJoinedVectors<GNuclearMissile>::GIterator& l_End = l_Missiles.End();
    for(; l_It != l_End; l_It++)
    {
        if(l_It->m_iID == in_iId)
            return *l_It;
    }
    gassert(false, "Missile should be in the list");
    return *l_End;
}

GJoinedVectors<GNuclearMissile> GCountryDataItf::NuclearMissiles()
{
    GJoinedVectors<GNuclearMissile> l_Missiles;
    l_Missiles.AddVector(m_vGroundBasedNuclearMissiles);
    l_Missiles.AddVector(m_vSubmarineBasedNuclearMissiles);
    return l_Missiles;
}

void GCountryDataItf::NuclearMissilesSet(ENuclearMissileType::Enum in_eMissileType,
                                       vector<GNuclearMissile>& in_vNuclearMissiles)
{
    switch(in_eMissileType)
    {
    case ENuclearMissileType::OnSubmarines:
        m_vSubmarineBasedNuclearMissiles = in_vNuclearMissiles;
        break;
    case ENuclearMissileType::Standard:
        m_vGroundBasedNuclearMissiles = in_vNuclearMissiles;
        break;
    default:
        gassert(false, "Unsupported set for the nuclear missiles in the country data");
    }
}

GResearchInformationItf* GCountryDataItf::ResearchInfo()
{
    return m_pResearchInformation;
}

const GResearchInformationItf* GCountryDataItf::ResearchInfo() const
{
    return m_pResearchInformation;
}

INT16 GCountryDataItf::PoliticRank() const
{
    return m_iPoliticRank;
}

INT16 GCountryDataItf::EconomicRank() const
{
    return m_iEconomicRank;
}

INT16 GCountryDataItf::MilitaryRank() const
{
    return m_iMilitaryRank;
}

REAL32 GCountryDataItf::EconomicStrength() const
{
    return m_fEconomicStrength;
}

REAL32 GCountryDataItf::MilitaryStrength() const
{
    return m_fMilitaryStrength;
}

REAL32 GCountryDataItf::ResourceGDP(EResources::Enum in_ResourceID) const
{
    return m_pResourceGDP[in_ResourceID];
}

REAL64 GCountryDataItf::ResourceProduction(EResources::Enum in_ResourceID) const
{
    return m_pResourceProduction[in_ResourceID] * m_fResourceProductionModifier;
}

REAL64 GCountryDataItf::ResourceDemand(EResources::Enum in_ResourceID) const
{
    return m_pResourceDemand[in_ResourceID] * m_fResourceDemandModifier;
}

bool GCountryDataItf::ResourceLegal(EResources::Enum in_ResourceID) const
{
    return m_pResourceLegal[in_ResourceID];
}

bool GCountryDataItf::ResourceGvtCtrl(EResources::Enum in_ResourceID) const
{
    return m_pResourceGvtControl[in_ResourceID];
}

REAL32 GCountryDataItf::ResourceTaxes(EResources::Enum in_ResourceID) const
{
    return m_pResourceTaxes[in_ResourceID];
}

REAL64 GCountryDataItf::ResourceImportDesired(EResources::Enum in_ResourceID) const
{
    return m_pResourceImportDesired[in_ResourceID];
}

REAL64 GCountryDataItf::ResourceExportDesired(EResources::Enum in_ResourceID) const
{
    return m_pResourceExportDesired[in_ResourceID];
}

REAL64 GCountryDataItf::ResourceImport(EResources::Enum in_ResourceID) const
{
    return m_pResourceImport[in_ResourceID];
}

REAL64 GCountryDataItf::ResourceExport(EResources::Enum in_ResourceID) const
{
    return m_pResourceExport[in_ResourceID];
}

REAL32 GCountryDataItf::ResourceMarketShare(EResources::Enum in_ResourceID) const
{
    return m_pResourceMarketShare[in_ResourceID];
}

bool GCountryDataItf::ResourceMeetConsumption(EResources::Enum in_ResourceID) const
{
    return m_pResourceMeetDomesticConsumption[in_ResourceID];
}

bool GCountryDataItf::InternalLaw(EInternalLaws::Enum in_iLawType) const
{
    gassert(in_iLawType < EInternalLaws::ItemCount,
            "GCountryData::InternalLaw: Invalid law type");
    return m_pInternalLaws[in_iLawType];
}

REAL64 GCountryDataItf::ResourceBalance(EResources::Enum in_eResource) const
{
    gassert(in_eResource < EResources::ItemCount,
            "GCountryDataItf::ResourceBalance Invalid resource to check for");
    return ResourceProduction(in_eResource) + ResourceImport(in_eResource)
         - (ResourceDemand(in_eResource) + ResourceExport(in_eResource));
}

void GCountryDataItf::ResourceGvtCtrl(EResources::Enum in_ResourceID, bool in_Value)
{
    m_bOtherDataDirty = true;
    m_pResourceGvtControl[in_ResourceID] = in_Value;
}

void GCountryDataItf::ResourceLegal(EResources::Enum in_ResourceID, bool in_Value)
{
    m_bResourceDataDirty = true;
    m_pResourceLegal[in_ResourceID] = in_Value;
}

void GCountryDataItf::ResourceTaxes(EResources::Enum in_ResourceID, REAL32 in_Value)
{
    m_bResourceDataDirty = true;
    m_pResourceTaxes[in_ResourceID] = in_Value;
}

void GCountryDataItf::ResourceImport(EResources::Enum in_ResourceID, REAL64 in_Value)
{
    m_pResourceImport[in_ResourceID] = in_Value;
    m_bResourceDataDirty = true;
}

void GCountryDataItf::ResourceExport(EResources::Enum in_ResourceID, REAL64 in_Value)
{
    m_pResourceExport[in_ResourceID] = in_Value;
    m_bResourceDataDirty = true;
}

void GCountryDataItf::ResourceMarketShare(EResources::Enum in_ResourceID, REAL32 in_Value)
{
    m_pResourceMarketShare[in_ResourceID] = in_Value;
    m_bResourceDataDirty = true;
}

void GCountryDataItf::ResourceGDP(EResources::Enum in_ResourceID, REAL32 in_Value)
{
    m_pResourceGDP[in_ResourceID] = in_Value;
    m_bResourceDataDirty = true;
}

void GCountryDataItf::ResourceImportDesired(EResources::Enum in_ResourceID, REAL64 in_Value)
{
    if(in_Value >= 0)
    {
        m_pResourceImportDesired[in_ResourceID] = in_Value;
        m_bResourceDataDirty = true;
    }
}

void GCountryDataItf::ResourceExportDesired(EResources::Enum in_ResourceID, REAL64 in_Value)
{
    if(in_Value >= 0)
    {
        m_pResourceExportDesired[in_ResourceID] = in_Value;
        m_bResourceDataDirty = true;
    }
}

void GCountryDataItf::InternalLaw(EInternalLaws::Enum in_iLawType, bool in_bStatus)
{
    gassert(in_iLawType < EInternalLaws::ItemCount,
            "GCountryData::InternalLaw: Invalid law type");
    m_pInternalLaws[in_iLawType] = in_bStatus;
    m_bOtherDataDirty = true;
}

void GCountryDataItf::CountryID(INT16 in_iCountryID)
{
    m_iCountryID = in_iCountryID;
}

void GCountryDataItf::InterestLevel(REAL32 in_fInterestLevel)
{
    m_bEconomicDataDirty = true;
    m_fInterestLevel = in_fInterestLevel;
}

void GCountryDataItf::PersonalIncomeTax(REAL64 in_fPersonalIncomeTax)
{
    m_bEconomicDataDirty = true;
    m_fPersonalIncomeTax = in_fPersonalIncomeTax;
}

void GCountryDataItf::MonetarySupplyAmount(REAL64 in_fMonetarySupplyAmount)
{
    m_fMonetarySupplyAmount = in_fMonetarySupplyAmount;
    m_bBudgetDataDirty = true;
}

void GCountryDataItf::GvtApproval(REAL32 in_fGvtApproval)
{
    m_bOtherDataDirty = true;
    m_fGvtApproval = in_fGvtApproval;
}

void GCountryDataItf::GvtApprovalExpected(REAL32 in_fGvtApprovalExpected)
{
    m_bOtherDataDirty = true;
    m_fGvtApprovalExpected = in_fGvtApprovalExpected;
}

void GCountryDataItf::InflationLevel(REAL32 in_fInflationLevel)
{
    m_bEconomicDataDirty = true;
    m_fInflationLevel = in_fInflationLevel;
}

void GCountryDataItf::BirthRate(REAL32 in_fBirthRate)
{
    m_bOtherDataDirty = true;
    m_fBirthRate = in_fBirthRate;
}

void GCountryDataItf::DeathRate(REAL32 in_fDeathRate)
{
    m_bOtherDataDirty = true;
    m_fDeathRate = in_fDeathRate;
}

void GCountryDataItf::BirthRateExpected(REAL32 in_fBirthRateExpected)
{
    m_bOtherDataDirty = true;
    m_fBirthRateExpected = in_fBirthRateExpected;
}

void GCountryDataItf::DeathRateExpected(REAL32 in_fDeathRateExpected)
{
    m_bOtherDataDirty = true;
    m_fDeathRateExpected = in_fDeathRateExpected;
}

void GCountryDataItf::InflationLevelExpected(REAL32 in_fInflationLevelExpected)
{
    m_bEconomicDataDirty = true;
    m_fInflationLevelExpected = in_fInflationLevelExpected;
}

void GCountryDataItf::HumanDevelopment(REAL32 in_fHumanDevelopment)
{
    m_bOtherDataDirty = true;
    m_fHumanDevelopment = in_fHumanDevelopment;
}

void GCountryDataItf::HumanDevelopmentAvg(REAL32 in_fHumanDevelopmentAvg)
{
    m_bOtherDataDirty = true;
    m_fHumanDevelopmentAvg = in_fHumanDevelopmentAvg;
}

void GCountryDataItf::OverallDiplomaticRelations(REAL32 in_fOverallDiplomaticRelations)
{
    m_bOtherDataDirty = true;
    m_fOverallDiplomaticRelations = in_fOverallDiplomaticRelations;
}

void GCountryDataItf::Pressure(REAL32 in_fPressure)
{
    m_bOtherDataDirty = true;
    m_fPressure = in_fPressure;
}

void GCountryDataItf::NationalSecurity(REAL32 in_fNationalSecurity)
{
    m_fNationalSecurity = in_fNationalSecurity;
    m_bOtherDataDirty = true;
}

void GCountryDataItf::BudgetExpenseSecurity(REAL64 in_fBudgetExpenseSecurity)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseSecurity = in_fBudgetExpenseSecurity;
}

void GCountryDataItf::BudgetExpenseCorruption(REAL64 in_fBudgetExpenseCorruption)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseCorruption = in_fBudgetExpenseCorruption;
}

void GCountryDataItf::BudgetExpenseDiplomacy(REAL64 in_fBudgetExpenseDiplomacy)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseDiplomacy = in_fBudgetExpenseDiplomacy;
}

void GCountryDataItf::BudgetExpenseImports(REAL64 in_fBudgetExpenseImports)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseImports = in_fBudgetExpenseImports;
}

void GCountryDataItf::BudgetExpenseUnitUpkeep(REAL64 in_fBudgetExpenseUnitUpkeep)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseUnitUpkeep = in_fBudgetExpenseUnitUpkeep;
}

void GCountryDataItf::EconomicActivity(REAL64 in_fEconomicActivity)
{
    m_bEconomicDataDirty = true;
    m_fEconomicActivity = in_fEconomicActivity;
}

void GCountryDataItf::Pop1565Unemployed(REAL32 in_fPop1565Unemployed)
{
    m_bOtherDataDirty = true;
    m_fPop1565Unemployed = in_fPop1565Unemployed;
}

void GCountryDataItf::PopInPoverty(REAL32 in_fPopInPoverty)
{
    m_bOtherDataDirty = true;
    m_fPopInPoverty = in_fPopInPoverty;
}

void GCountryDataItf::GvtStability(REAL32 in_fGvtStability)
{
    m_bOtherDataDirty = true;
    m_fGvtStability = in_fGvtStability;
}

void GCountryDataItf::GvtStabilityExpected(REAL32 in_fGvtStabilityExpected)
{
    m_bOtherDataDirty = true;
    m_fGvtStabilityExpected = in_fGvtStabilityExpected;
}

void GCountryDataItf::GDPGrowth(REAL32 in_fGDPGrowth)
{
    m_bEconomicDataDirty = true;
    m_fGDPGrowth = in_fGDPGrowth;
}

void GCountryDataItf::MartialLaw(bool in_bMartialLaw)
{
    m_bOtherDataDirty = true;
    m_bMartialLaw = in_bMartialLaw;
}

void GCountryDataItf::AcceptForeignOrder(bool in_bAcceptForeignOrder)
{
    m_bOtherDataDirty = true;
    m_bAcceptForeignOrder = in_bAcceptForeignOrder;
}

void GCountryDataItf::ImmigrationClosed(bool in_bImmigrationClosed)
{
    m_bOtherDataDirty = true;
    m_bImmigrationClosed = in_bImmigrationClosed;
}

void GCountryDataItf::Suffrage(INT32 in_iSuffrage)
{
    m_bOtherDataDirty = true;
    m_iSuffrage = in_iSuffrage;
}

void GCountryDataItf::PropagandaLevel(REAL64 in_fPropaganda)
{
    m_bOtherDataDirty = true;
    m_fPropagandaLevel = in_fPropaganda;
}

void GCountryDataItf::GlobalTaxMod(REAL32 in_fGlobalTaxMod)
{
    m_bEconomicDataDirty = true;
    m_fGlobalTaxMod = in_fGlobalTaxMod;
}

void GCountryDataItf::PopPoliticalIdeology(REAL32 in_fPopPoliticalIdeology)
{
    m_bOtherDataDirty = true;
    m_fPopPoliticalIdeology = in_fPopPoliticalIdeology;
}

void GCountryDataItf::PopEconomicModel(REAL32 in_fPopEconomicModel)
{
    m_bEconomicDataDirty = true;
    m_fPopEconomicModel = in_fPopEconomicModel;
}

void GCountryDataItf::ImmigrationLevel(REAL32 in_fImmigrationLevel)
{
    m_bOtherDataDirty = true;
    m_fImmigrationLevel = in_fImmigrationLevel;
}

void GCountryDataItf::CorruptionLevel(REAL32 in_fCorruptionLevel)
{
    m_bOtherDataDirty = true;
    m_fCorruptionLevel = in_fCorruptionLevel;
}

void GCountryDataItf::CorruptionLevelExpected(REAL32 in_fCorruptionLevelExpected)
{
    m_bOtherDataDirty = true;
    m_fCorruptionLevelExpected = in_fCorruptionLevelExpected;
}

void GCountryDataItf::AMDSLevel(REAL32 in_fLevel)
{
    m_fAMDSLevel = in_fLevel;
}

void GCountryDataItf::EconomicRank(INT16 in_iRank)
{
    m_bEconomicDataDirty = true;
    m_iEconomicRank = in_iRank;
}

void GCountryDataItf::PoliticStrength(REAL32 in_fStrength)
{
    m_bOtherDataDirty = true;
    m_fPoliticStrength = in_fStrength;
}

void GCountryDataItf::EconomicStrength(REAL32 in_fStrength)
{
    m_bEconomicDataDirty = true;
    m_fEconomicStrength = in_fStrength;
}

void GCountryDataItf::MilitaryStrength(REAL32 in_fStrength)
{
    m_bOtherDataDirty = true;
    m_fMilitaryStrength = in_fStrength;
}

void GCountryDataItf::NuclearReady(REAL32 in_fNuclearReady)
{
    m_bOtherDataDirty = true;
    m_fNuclearReady = in_fNuclearReady;
}

void GCountryDataItf::ResourceProductionModifier(REAL64 in_fValue)
{
    m_fResourceProductionModifier = in_fValue;
}

void GCountryDataItf::ResourceDemandModifier(REAL64 in_fValue)
{
    m_fResourceDemandModifier = in_fValue;
}

void GCountryDataItf::NextElection(GDateTime in_NextElection)
{
    m_bOtherDataDirty = true;
    m_NextElection = in_NextElection;
}

void GCountryDataItf::BudgetExpenseTelecomRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioTelecom = in_fRatio;
}

void GCountryDataItf::BudgetExpenseInfrastructureRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioInfrastructure = in_fRatio;
}

void GCountryDataItf::BudgetExpensePropagandaRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioPropaganda = in_fRatio;
}

void GCountryDataItf::BudgetExpenseIMFRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioIMF = in_fRatio;
}

void GCountryDataItf::BudgetExpenseGovernmentRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioGovernment = in_fRatio;
}

void GCountryDataItf::BudgetExpenseHealthcareRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioHealthcare = in_fRatio;
}

void GCountryDataItf::BudgetExpenseEducationRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioEducation = in_fRatio;
}

void GCountryDataItf::BudgetExpenseEnvironmentRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioEnvironment = in_fRatio;
}

void GCountryDataItf::BudgetExpenseTourismRatio(REAL64 in_fRatio)
{
    m_bBudgetDataDirty = true;
    m_fBudgetExpenseRatioTourism = in_fRatio;
}

void GCountryDataItf::BudgetRevenueTax(REAL64 in_fRevenue)
{
    m_bBudgetDataDirty = true;
    m_fBudgetRevenueTax = in_fRevenue;
}

void GCountryDataItf::BudgetRevenueTrade(REAL64 in_fRevenue)
{
    m_bBudgetDataDirty = true;
    m_fBudgetRevenueTrade = in_fRevenue;
}

void GCountryDataItf::BudgetRevenueIMF(REAL64 in_fRevenue)
{
    m_bBudgetDataDirty = true;
    m_fBudgetRevenueIMF = in_fRevenue;
}

void GCountryDataItf::BudgetRevenueTourism(REAL64 in_fRevenue)
{
    m_bBudgetDataDirty = true;
    m_fBudgetRevenueTourism = in_fRevenue;
}

void GCountryDataItf::LeadingPoliticalPartyID(INT32 in_iPoliticalParty)
{
    m_iPoliticalParty = in_iPoliticalParty;
    m_bOtherDataDirty = true;
}

void GCountryDataItf::CountryGroup(INT32 in_iGroup)
{
    m_iCountryGroup = in_iGroup;
    m_bOtherDataDirty = true;
}

void GCountryDataItf::PoliticRank(INT16 in_iRank)
{
    m_iPoliticRank = in_iRank;
    m_bOtherDataDirty = true;
}

void GCountryDataItf::MilitaryRank(INT16 in_iRank)
{
    m_iMilitaryRank = in_iRank;
    m_bOtherDataDirty = true;
}

void GCountryDataItf::EmigrationClosed(bool in_bEmigrationClosed)
{
    m_bEmigrationClosed = in_bEmigrationClosed;
    m_bOtherDataDirty = true;
}

REAL32 GCountryDataItf::HumanDevelopmentAvg() const
{
    return m_fHumanDevelopmentAvg;
}

REAL32 GCountryDataItf::NationalSecurity() const
{
    return m_fNationalSecurity;
}

INT32 GCountryDataItf::Suffrage() const
{
    return m_iSuffrage;
}

REAL64 GCountryDataItf::PropagandaLevel() const
{
    return m_fPropagandaLevel;
}

REAL32 GCountryDataItf::PoliticStrength() const
{
    return m_fPoliticStrength;
}

GDateTime GCountryDataItf::NextElection() const
{
    return m_NextElection;
}

REAL64 GCountryDataItf::TotalDemand() const
{
    return m_fDemandTotal;
}

REAL64 GCountryDataItf::ResourceProductionModifier()
{
    return m_fResourceProductionModifier;
}

REAL64 GCountryDataItf::ResourceDemandModifier()
{
    return m_fResourceDemandModifier;
}

void GCountryDataItf::ClearModifications()
{
    m_bEconomicDataDirty = false;
    m_bBudgetDataDirty = false;
    m_bResourceDataDirty = false;
    m_bNuclearMissilesDataDirty = false;
    m_bOtherDataDirty = false;
    m_bCovertActionCellsDirty = false;
}

bool GCountryDataItf::Dirty() const
{
    return m_bOtherDataDirty || m_bResourceDataDirty || m_bEconomicDataDirty
        || m_bBudgetDataDirty || m_bNuclearMissilesDataDirty || m_bCovertActionCellsDirty;
}

REAL64 GCountryDataItf::PersonalIncomeTax() const
{
    if(m_iGvtType == EGovernmentType::Anarchy)
        return m_fGvtApproval * 0.5 * m_fPersonalIncomeTax;

    return m_fPersonalIncomeTax;
}

REAL64 GCountryDataItf::GDPPerCapita() const
{
    return GDPValue() / Population();
}

REAL32 GCountryDataItf::GrowthRate() const
{
    return m_fBirthRate - m_fDeathRate;
}

void GCountryDataItf::MiliManpowerAvailable(INT64 in_iManpower)
{
    m_bOtherDataDirty = true;
    m_iMiliManpowerAvailable = max(static_cast<INT64>(0), in_iManpower);
}

void GCountryDataItf::GvtType(INT32 in_iGvtType)
{
    m_iGvtType = in_iGvtType;
    m_bOtherDataDirty = true;
    m_bResourceDataDirty = true;
    if(in_iGvtType == EGovernmentType::Anarchy)
        m_fResourceProductionModifier = m_fGvtApproval * 0.5;
    else
        m_fResourceProductionModifier = c_pGvtTypeProductionModifier[in_iGvtType];
    m_fResourceDemandModifier = c_pGvtTypeDemandModifier[in_iGvtType];
}

void GCountryDataItf::EconomicHealth(REAL32 in_fEconomicHealth)
{
    if(in_fEconomicHealth < 0.f)
        m_fEconomicHealth = 0.f;
    else if(in_fEconomicHealth > 1.f)
        m_fEconomicHealth = 1.f;
    else
        m_fEconomicHealth = in_fEconomicHealth;

    m_bEconomicDataDirty = true;
}

void GCountryDataItf::Activated(bool in_bActivated)
{
    if(m_bActivated != in_bActivated)
    {
        m_bActivated = in_bActivated;
        m_bOtherDataDirty = true;
        if(!in_bActivated)
            Clear();
    }
}

REAL32 GCountryDataItf::CountryEconomicModel() const
{
    REAL64 l_fPrivateProduction = 0;
    REAL64 l_fTotalProduction = 0;
    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
    {
        if(!m_pResourceGvtControl[i])
            l_fPrivateProduction += m_pResourceProduction[i];
        l_fTotalProduction += m_pResourceProduction[i];
    }
    if(l_fTotalProduction == 0)
        return 0.5f;

    return static_cast<REAL32>(l_fPrivateProduction / l_fTotalProduction);
}

REAL64 GCountryDataItf::ResourceProduction() const
{
    REAL64 l_fTotal = 0;
    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
        l_fTotal += ResourceProduction(static_cast<EResources::Enum>(i));

    return l_fTotal;
}

REAL64 GCountryDataItf::ResourceBalance() const
{
    REAL64 l_fTotal = 0;
    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
        l_fTotal += ResourceBalance(static_cast<EResources::Enum>(i));

    return l_fTotal;
}

void GCountryDataItf::ResourceMeetConsumption(EResources::Enum in_ResourceID, bool in_bMeet)
{
    if(!ResourceMeetConsumption(in_ResourceID) && in_bMeet)
    {
        if(ResourceProduction(in_ResourceID) > ResourceDemand(in_ResourceID))
        {
            m_pResourceExportDesired[in_ResourceID] =
                ResourceProduction(in_ResourceID) - ResourceDemand(in_ResourceID);
            m_pResourceImportDesired[in_ResourceID] = 0;
        }
        else
        {
            m_pResourceExportDesired[in_ResourceID] = 0;
            m_pResourceImportDesired[in_ResourceID] =
                ResourceDemand(in_ResourceID) - ResourceProduction(in_ResourceID);
        }
    }

    m_pResourceMeetDomesticConsumption[in_ResourceID] = in_bMeet;
    m_bResourceDataDirty = true;
}

REAL64 GCountryDataItf::FindInflationModifierOnExpenses() const
{
    if(m_fInflationLevel <= 0.02f)
        return 1.0;

    return 1.0 + m_fInflationLevel;
}

REAL64 GCountryDataItf::FindInflationModifierOnRevenues() const
{
    if(m_fInflationLevel >= 0.02f)
        return 1.0;

    return 1.0 - (static_cast<REAL64>(0.02f) - m_fInflationLevel);
}

REAL64 GCountryDataItf::BudgetExpenseDebt() const
{
    if(m_fMonetarySupplyAmount >= 0.0)
        return 0.0;

    return m_fMonetarySupplyAmount * -0.1f;
}

REAL64 GCountryDataItf::BudgetRevenueTax() const
{
    return FindInflationModifierOnRevenues() * m_fBudgetRevenueTax;
}

REAL64 GCountryDataItf::BudgetRevenueTrade() const
{
    return FindInflationModifierOnRevenues() * m_fBudgetRevenueTrade;
}

REAL64 GCountryDataItf::BudgetRevenueIMF() const
{
    return FindInflationModifierOnRevenues() * m_fBudgetRevenueIMF;
}

REAL64 GCountryDataItf::BudgetRevenueTourism() const
{
    if(m_iGvtType == EGovernmentType::Anarchy)
        return 0.0;

    return FindInflationModifierOnRevenues() * m_fBudgetRevenueTourism;
}

REAL64 GCountryDataItf::BudgetRevenues() const
{
    return BudgetRevenueTrade() + BudgetRevenueIMF() + BudgetRevenueTax() + BudgetRevenueTourism();
}

REAL64 GCountryDataItf::BudgetExpenses() const
{
    return m_fBudgetExpenseDiplomacy + BudgetExpenseEducation() + BudgetExpenseEnvironment()
         + BudgetExpenseGovernment() + BudgetExpenseHealthcare() + BudgetExpenseIMF()
         + m_fBudgetExpenseImports + BudgetExpenseInfrastructure() + BudgetExpenseResearch()
         + BudgetExpensePropaganda() + m_fBudgetExpenseSecurity + BudgetExpenseTelecom()
         + BudgetExpenseTourism() + m_fBudgetExpenseUnitUpkeep + BudgetExpenseDebt()
         + BudgetExpenseCorruption();
}

void GCountryDataItf::BudgetExpenseResearchRatio(REAL64 in_fRatio)
{
    m_fBudgetExpenseRatioResearch = in_fRatio;
    m_bBudgetDataDirty = true;
    UpdateResearchExpenses();
}

void GCountryDataItf::PoliticalPartyChangeStatus(INT32 in_iPoliticalPartyID, INT32 in_iPoliticalPartyStatus)
{
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
    {
        if(m_vPoliticalParty[i].Id() == in_iPoliticalPartyID)
        {
            m_vPoliticalParty[i].Status(in_iPoliticalPartyStatus);
            m_bOtherDataDirty = true;
            break;
        }
    }
}

INT32 GCountryDataItf::PoliticalPartyGetStatus(INT32 in_iPoliticalPartyID) const
{
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
        if(m_vPoliticalParty[i].Id() == in_iPoliticalPartyID)
            return m_vPoliticalParty[i].Status();

    return -1;
}

const GPoliticalParty* GCountryDataItf::LeaderParty() const
{
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
        if(m_vPoliticalParty[i].Id() == m_iPoliticalParty)
            return &m_vPoliticalParty[i];

    return NULL;
}

INT32 GCountryDataItf::LeadingPoliticalPartyOfType(EGovernmentType::Enum in_iGvtType) const
{
    EGovernmentType::Enum l_iGvtType = in_iGvtType;
    if(l_iGvtType == EGovernmentType::SinglePartyDemocracy)
        l_iGvtType = EGovernmentType::MultiPartyDemocracy;

    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
    {
        if(m_vPoliticalParty[i].GvtType() == l_iGvtType && m_vPoliticalParty[i].InPower())
            return m_vPoliticalParty[i].Id();
    }

    INT32 l_iPartyID = -1;
    REAL32 l_fMaxPerc = 0.f;
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
    {
        if(m_vPoliticalParty[i].GvtType() == l_iGvtType
           && m_vPoliticalParty[i].Status() == 1
           && m_vPoliticalParty[i].PercentageValue() >= l_fMaxPerc)
        {
            l_iPartyID = m_vPoliticalParty[i].Id();
            l_fMaxPerc = m_vPoliticalParty[i].PercentageValue();
        }
    }
    return l_iPartyID;
}

REAL32 GCountryDataItf::CountryPoliticalIdeology() const
{
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
        if(m_vPoliticalParty[i].Id() == m_iPoliticalParty)
            return m_vPoliticalParty[i].PoliticalIdeology();

    g_Joshua.Log(L"SP2_COUNTRY_DATA_HOLDER::CountryPoliticalIdeology(): Trying to acces a party not available to country: " +
                 GString(static_cast<INT32>(m_iCountryID)), MSGTYPE_WARNING);
    return 0.5f;
}

void GCountryDataItf::CountryPoliticalIdeology(REAL32 in_fVal)
{
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
    {
        if(m_vPoliticalParty[i].Id() == m_iPoliticalParty)
        {
            m_vPoliticalParty[i].PoliticalIdeology(in_fVal);
            m_bOtherDataDirty = true;
            break;
        }
    }
}

void GCountryDataItf::ChangePoliticalPartyPercentageValue(INT32 in_iPoliticalParty, REAL32 in_fPerc)
{
    m_bOtherDataDirty = true;
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
    {
        if(m_vPoliticalParty[i].Id() == in_iPoliticalParty)
        {
            m_vPoliticalParty[i].PercentageValue(in_fPerc);
            break;
        }
    }
}

void GCountryDataItf::ChangePoliticalPartyInPower(INT32 in_iPoliticalParty, bool in_bInPower)
{
    m_bOtherDataDirty = true;
    for(UINT32 i = 0; i < m_vPoliticalParty.size(); ++i)
    {
        if(m_vPoliticalParty[i].Id() == in_iPoliticalParty)
        {
            m_vPoliticalParty[i].InPower(in_bInPower);
            break;
        }
    }
}

REAL64 GCountryDataItf::BudgetExpenseTelecomReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetTelecomValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetTelecomValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseTelecom() const
{
    return BudgetExpenseTelecomReturn(m_fBudgetExpenseRatioTelecom);
}

REAL64 GCountryDataItf::BudgetExpenseTelecomOnAverage() const
{
    return BudgetExpenseTelecomReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpenseInfrastructureReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetInfrastructureValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetInfrastructureValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseInfrastructure() const
{
    return BudgetExpenseInfrastructureReturn(m_fBudgetExpenseRatioInfrastructure);
}

REAL64 GCountryDataItf::BudgetExpenseInfrastructureOnAverage() const
{
    return BudgetExpenseInfrastructureReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpensePropagandaReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetPropagandaValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetPropagandaValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpensePropaganda() const
{
    return BudgetExpensePropagandaReturn(m_fBudgetExpenseRatioPropaganda);
}

REAL64 GCountryDataItf::BudgetExpensePropagandaOnAverage() const
{
    return BudgetExpensePropagandaReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpenseIMFReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetIMFValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetIMFValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseIMF() const
{
    return BudgetExpenseIMFReturn(m_fBudgetExpenseRatioIMF);
}

REAL64 GCountryDataItf::BudgetExpenseIMFOnAverage() const
{
    return BudgetExpenseIMFReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpenseGovernmentReturn(REAL64 in_fWantedRatio) const
{
    const REAL64 l_fGovernmentModifier = c_pGvtTypeGvtSpendingsModifier[m_iGvtType];
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetGovernmentValue
             * in_fWantedRatio * l_fGovernmentModifier * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetGovernmentValue
         * in_fWantedRatio * l_fGovernmentModifier + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseGovernment() const
{
    return BudgetExpenseGovernmentReturn(m_fBudgetExpenseRatioGovernment);
}

REAL64 GCountryDataItf::BudgetExpenseGovernmentOnAverage() const
{
    return BudgetExpenseGovernmentReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpenseHealthcareReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetHealthcareValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetHealthcareValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseHealthcare() const
{
    return BudgetExpenseHealthcareReturn(m_fBudgetExpenseRatioHealthcare);
}

REAL64 GCountryDataItf::BudgetExpenseHealthcareOnAverage() const
{
    return BudgetExpenseHealthcareReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpenseEducationReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetEducationValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetEducationValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseEducation() const
{
    return BudgetExpenseEducationReturn(m_fBudgetExpenseRatioEducation);
}

REAL64 GCountryDataItf::BudgetExpenseEducationOnAverage() const
{
    return BudgetExpenseEducationReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpenseResearchReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetResearchValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetResearchValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseResearch() const
{
    return BudgetExpenseResearchReturn(m_fBudgetExpenseRatioResearch);
}

REAL64 GCountryDataItf::BudgetExpenseResearchOnAverage() const
{
    return BudgetExpenseResearchReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpenseEnvironmentReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetEnvironmentValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetEnvironmentValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseEnvironment() const
{
    return BudgetExpenseEnvironmentReturn(m_fBudgetExpenseRatioEnvironment);
}

REAL64 GCountryDataItf::BudgetExpenseEnvironmentOnAverage() const
{
    return BudgetExpenseEnvironmentReturn(0.5);
}

REAL64 GCountryDataItf::BudgetExpenseTourismReturn(REAL64 in_fWantedRatio) const
{
    REAL64 l_fOverage = 0;
    if(in_fWantedRatio > 0.5)
        l_fOverage = FindInflationModifierOnExpenses() * m_fDemandTotal
             * c_fBudgetCalculatingConstant * c_fBudgetTourismValue
             * in_fWantedRatio * (in_fWantedRatio - 0.5);

    return FindInflationModifierOnExpenses() * m_fDemandTotal
         * c_fBudgetCalculatingConstant * c_fBudgetTourismValue
         * in_fWantedRatio + l_fOverage;
}

REAL64 GCountryDataItf::BudgetExpenseTourism() const
{
    return BudgetExpenseTourismReturn(m_fBudgetExpenseRatioTourism);
}

REAL64 GCountryDataItf::BudgetExpenseTourismOnAverage() const
{
    return BudgetExpenseTourismReturn(0.5);
}

void GCountryDataItf::UpdateResearchExpenses()
{
    const REAL64 l_fExpenses = BudgetExpenseResearch();
    GResearchInformationItf* l_pResearch = ResearchInfo();
    if(l_fExpenses != 0.0)
    {
        REAL64 l_fTotal = l_pResearch->m_fBudgetGround + l_pResearch->m_fBudgetAir
                        + l_pResearch->m_fBudgetNaval + l_pResearch->m_fBudgetNuclear;
        if(m_fNuclearReady < 0.f)
        {
            l_fTotal -= l_pResearch->m_fBudgetNuclear;
            l_pResearch->m_fBudgetNuclear = 0.0;
        }

        if(l_fTotal != 0.0)
        {
            l_pResearch->UpdateAirBudget(l_pResearch->m_fBudgetAir / l_fTotal * l_fExpenses);
            l_pResearch->UpdateGroundBudget(l_pResearch->m_fBudgetGround / l_fTotal * l_fExpenses);
            l_pResearch->UpdateNavalBudget(l_pResearch->m_fBudgetNaval / l_fTotal * l_fExpenses);
            l_pResearch->UpdateNuclearBudget(l_pResearch->m_fBudgetNuclear / l_fTotal * l_fExpenses);
        }
        else if(m_fNuclearReady < 0.f)
        {
            l_pResearch->UpdateAirBudget(l_fExpenses * 0.33f);
            l_pResearch->UpdateGroundBudget(l_fExpenses * 0.34f);
            l_pResearch->UpdateNavalBudget(l_fExpenses * 0.33f);
            l_pResearch->UpdateNuclearBudget(0.0);
        }
        else
        {
            const REAL64 l_fShare = l_fExpenses * 0.25;
            l_pResearch->UpdateAirBudget(l_fShare);
            l_pResearch->UpdateGroundBudget(l_fShare);
            l_pResearch->UpdateNavalBudget(l_fShare);
            l_pResearch->UpdateNuclearBudget(l_fShare);
        }
    }
    else
    {
        l_pResearch->UpdateAirBudget(0.0);
        l_pResearch->UpdateGroundBudget(0.0);
        l_pResearch->UpdateNavalBudget(0.0);
        l_pResearch->UpdateNuclearBudget(0.0);
    }

    m_bOtherDataDirty = true;
}
}
