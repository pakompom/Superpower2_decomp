#include "golem_pch.hpp"

namespace SP2
{
GRegion::GRegion()
{
    m_iOwnerId = 0;
    m_iOwnerMilitaryId = 0;
    m_Religions.clear();
    m_Languages.clear();
    memset(m_pProduction, 0, sizeof(m_pProduction));
    Memory::Fill<REAL32>(m_pRandomEvents, 0.0f, ERandomEvents::ItemCount);
}

GRegion::~GRegion()
{
    m_Religions.clear();
    m_Languages.clear();
}

void GRegion::Id(UINT32 in_iRegionID)
{
    m_iRegionId = in_iRegionID;
}

UINT32 GRegion::Id() const
{
    return m_iRegionId;
}

void GRegion::OwnerId(ENTITY_ID in_iOwnerID)
{
    m_iOwnerId = in_iOwnerID;
}

ENTITY_ID GRegion::OwnerId() const
{
    return m_iOwnerId;
}

void GRegion::OwnerMilitaryId(ENTITY_ID in_iOwnerMilitaryID)
{
    m_iOwnerMilitaryId = in_iOwnerMilitaryID;
}

ENTITY_ID GRegion::OwnerMilitaryId() const
{
    return m_iOwnerMilitaryId;
}

void GRegion::NameId(INT32 in_iNameID)
{
    m_iNameId = in_iNameID;
}

INT32 GRegion::NameId() const
{
    return m_iNameId;
}

void GRegion::PercentageValue(REAL32 in_fPercentageValue)
{
    if(in_fPercentageValue > 1.0f)
        in_fPercentageValue = 1.0f;
    m_fPercentageValue = in_fPercentageValue;
}

REAL32 GRegion::PercentageValue() const
{
    return m_fPercentageValue;
}

void GRegion::AreaLand(REAL32 in_fAreaLand)
{
    m_fAreaLand = in_fAreaLand;
}

REAL32 GRegion::AreaLand() const
{
    return m_fAreaLand;
}

void GRegion::AreaWater(REAL32 in_fAreaWater)
{
    m_fAreaWater = in_fAreaWater;
}

REAL32 GRegion::AreaWater() const
{
    return m_fAreaWater;
}

void GRegion::AreaTotal(REAL32 in_fAreaTotal)
{
    m_fAreaTotal = in_fAreaTotal;
}

REAL32 GRegion::AreaTotal() const
{
    return m_fAreaTotal;
}

INT64 GRegion::Population() const
{
    return m_iPopulation15 + m_iPopulation1565 + m_iPopulation65;
}

void GRegion::Population15(INT64 in_iPopulation15)
{
    m_iPopulation15 = in_iPopulation15;
}

INT64 GRegion::Population15() const
{
    return m_iPopulation15;
}

void GRegion::Population1565(INT64 in_iPopulation1565)
{
    m_iPopulation1565 = in_iPopulation1565;
}

INT64 GRegion::Population1565() const
{
    return m_iPopulation1565;
}

void GRegion::Population65(INT64 in_iPopulation65)
{
    m_iPopulation65 = in_iPopulation65;
}

INT64 GRegion::Population65() const
{
    return m_iPopulation65;
}

void GRegion::Infrastructure(REAL32 in_fInfrastructure)
{
    if(in_fInfrastructure > 1.0f)
        in_fInfrastructure = 1.0f;
    else if(in_fInfrastructure < 0.0f)
        in_fInfrastructure = 0.0f;
    m_fInfrastructure = in_fInfrastructure;
}

REAL32 GRegion::Infrastructure() const
{
    return m_fInfrastructure;
}

void GRegion::TelecomLevel(REAL32 in_fTelecomLevel)
{
    if(in_fTelecomLevel > 1.0f)
        in_fTelecomLevel = 1.0f;
    else if(in_fTelecomLevel < 0.0f)
        in_fTelecomLevel = 0.0f;
    m_fTelecomLevel = in_fTelecomLevel;
}

REAL32 GRegion::TelecomLevel() const
{
    return m_fTelecomLevel;
}

void GRegion::TourismIncome(REAL64 in_fTourismIncome)
{
    m_fTourismIncome = in_fTourismIncome;
}

REAL64 GRegion::TourismIncome() const
{
    return m_fTourismIncome;
}

void GRegion::ArableLand(REAL32 in_fArableLand)
{
    m_fArableLand = in_fArableLand;
}

REAL32 GRegion::ArableLand() const
{
    return m_fArableLand;
}

void GRegion::ForestLand(REAL32 in_fForestLand)
{
    m_fForestLand = in_fForestLand;
}

REAL32 GRegion::ForestLand() const
{
    return m_fForestLand;
}

void GRegion::ParksLand(REAL32 in_fParksLand)
{
    m_fParksLand = in_fParksLand;
}

REAL32 GRegion::ParksLand() const
{
    return m_fParksLand;
}

void GRegion::NotUsedLand(REAL32 in_fNotUsedLand)
{
    m_fNotUsedLand = in_fNotUsedLand;
}

REAL32 GRegion::NotUsedLand() const
{
    return m_fNotUsedLand;
}

void GRegion::HighestPoint(INT32 in_iHighestPoint)
{
    m_iHighestPoint = in_iHighestPoint;
}

INT32 GRegion::HighestPoint() const
{
    return m_iHighestPoint;
}

void GRegion::LowestPoint(INT32 in_iLowestPoint)
{
    m_iLowestPoint = in_iLowestPoint;
}

INT32 GRegion::LowestPoint() const
{
    return m_iLowestPoint;
}

void GRegion::StandardElevation(INT32 in_iStandardElevation)
{
    m_iStandardElevation = in_iStandardElevation;
}

INT32 GRegion::StandardElevation() const
{
    return m_iStandardElevation;
}

void GRegion::Coastlines(INT32 in_iCoastlines)
{
    m_iCoastlines = in_iCoastlines;
}

INT32 GRegion::Coastlines() const
{
    return m_iCoastlines;
}

void GRegion::ReligionChangePopulation(INT32 in_iReligionID, INT64 in_iReligionPopulation)
{
    GReligionList::iterator l_Itr = m_Religions.find(in_iReligionID);
    if(l_Itr != m_Religions.end())
        l_Itr->second = in_iReligionPopulation;
    else if(in_iReligionID > 0)
        m_Religions[in_iReligionID] = in_iReligionPopulation;
}

INT64 GRegion::ReligionGetPopulation(INT32 in_iReligionID)
{
    GReligionList::iterator l_Itr = m_Religions.find(in_iReligionID);
    if(l_Itr != m_Religions.end())
        return l_Itr->second;
    return 0;
}

void GRegion::LanguageChangePopulation(INT32 in_iLanguageID, INT64 in_iLanguagePopulation)
{
    GLanguageList::iterator l_Itr = m_Languages.find(in_iLanguageID);
    if(l_Itr != m_Languages.end())
        l_Itr->second = in_iLanguagePopulation;
    else if(in_iLanguageID > 0)
        m_Languages[in_iLanguageID] = in_iLanguagePopulation;
}

INT64 GRegion::LanguageGetPopulation(INT32 in_iLanguageID)
{
    GLanguageList::iterator l_Itr = m_Languages.find(in_iLanguageID);
    if(l_Itr != m_Languages.end())
        return l_Itr->second;
    return 0;
}

void GRegion::InsertReligion(INT32 in_iReligionID, INT32 in_iReligionPopulation)
{
    if(m_Religions.find(in_iReligionID) != m_Religions.end())
        g_Joshua.Log(L"Trying to add twice the same religion");
    else
        m_Religions[in_iReligionID] = in_iReligionPopulation;
}

void GRegion::InsertLanguage(INT32 in_iLanguageID, INT32 in_iLanguagePopulation)
{
    if(m_Languages.find(in_iLanguageID) != m_Languages.end())
        g_Joshua.Log(L"Trying to add twice the same language");
    else
        m_Languages[in_iLanguageID] = in_iLanguagePopulation;
}

void GRegion::GetReligions(GReligionList& out_Religions)
{
    out_Religions = m_Religions;
}

void GRegion::GetLanguages(GLanguageList& out_Languages)
{
    out_Languages = m_Languages;
}

REAL64 GRegion::ResourceProduction(EResources::Enum in_ResourceID) const
{
    return m_pProduction[in_ResourceID];
}

void GRegion::ResourceProduction(EResources::Enum in_ResourceID, REAL64 in_fNewProduction)
{
    gassert(!_isnan(in_fNewProduction), "Production is NAN");
    m_pProduction[in_ResourceID] = in_fNewProduction;
}

REAL32 GRegion::RandomEvent(ERandomEvents::Enum in_Event) const
{
    return m_pRandomEvents[in_Event];
}

void GRegion::RandomEvent(ERandomEvents::Enum in_Event, REAL32 in_fNewProbability)
{
    m_pRandomEvents[in_Event] = in_fNewProbability;
}

bool GRegion::Serialize(GIBuffer& io_Obj) const
{
    io_Obj << m_iOwnerId << m_iHistoricalClaim << m_iOwnerMilitaryId
           << m_iPopulation15 << m_iPopulation1565 << m_iPopulation65
           << m_fPercentageValue << m_fInfrastructure << m_fTelecomLevel << m_fTourismIncome;
    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
        io_Obj << m_pProduction[i];
    for(UINT32 i = 0; i < ERandomEvents::ItemCount; ++i)
        io_Obj << m_pRandomEvents[i];
    io_Obj << m_Religions << m_Languages;
    return true;
}

bool GRegion::Unserialize(GOBuffer& io_Obj)
{
    io_Obj >> m_iOwnerId >> m_iHistoricalClaim >> m_iOwnerMilitaryId
           >> m_iPopulation15 >> m_iPopulation1565 >> m_iPopulation65
           >> m_fPercentageValue >> m_fInfrastructure >> m_fTelecomLevel >> m_fTourismIncome;
    for(UINT32 i = 0; i < EResources::ItemCount; ++i)
        io_Obj >> m_pProduction[i];
    for(UINT32 i = 0; i < ERandomEvents::ItemCount; ++i)
        io_Obj >> m_pRandomEvents[i];
    m_Religions.clear();
    m_Languages.clear();
    io_Obj >> m_Religions >> m_Languages;
    return true;
}

UINT32 GRegion::HistoricalClaim() const
{
    return m_iHistoricalClaim;
}

void GRegion::HistoricalClaim(UINT32 in_iClaim)
{
    m_iHistoricalClaim = in_iClaim;
}
}
