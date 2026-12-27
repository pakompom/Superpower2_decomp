#include "golem_pch.hpp"

namespace SP2
{
GTreaty::GTreaty()
    : m_iID(0),
      m_sName(L""),
      m_iNameID(-1),
      m_iCreatorCountry(0),
      m_Type(ETreatyType::Undefined),
      m_bPrivate(false),
      m_bActive(false)
{
    for(UINT32 i = 0; i < ETreatyConditions::ItemCount; ++i)
        m_pConditions[i] = 0;
}

GTreaty::~GTreaty()
{
}

UINT32 GTreaty::ID() const
{
    return m_iID;
}

void GTreaty::ID(UINT32 in_iID)
{
    m_iID = in_iID;
}

GString GTreaty::Name() const
{
    return m_sName;
}

void GTreaty::Name(const GString& in_sName)
{
    m_sName = in_sName;
}

INT32 GTreaty::NameID() const
{
    return m_iNameID;
}

void GTreaty::NameID(INT32 in_iNameID)
{
    m_iNameID = in_iNameID;
}

ETreatyType::Enum GTreaty::Type() const
{
    return m_Type;
}

void GTreaty::Type(ETreatyType::Enum in_Type)
{
    m_Type = in_Type;
}

EDiplomaticStatus::Enum GTreaty::DiplomaticStatus() const
{
    switch(m_Type)
    {
    case ETreatyType::Alliance:
        return EDiplomaticStatus::Allied;
    case ETreatyType::War:
        return EDiplomaticStatus::Hostile;
    case ETreatyType::MilitaryAccess:
        return EDiplomaticStatus::MilitaryAccess;
    default:
        return EDiplomaticStatus::Neutral;
    }
}

bool GTreaty::Ponctual() const
{
    return Ponctual(m_Type);
}

bool GTreaty::Ponctual(const ETreatyType::Enum& in_eType)
{
    switch(in_eType)
    {
    case ETreatyType::War:
    case ETreatyType::AssumeForeignDebt:
    case ETreatyType::RequestMilitaryPresenceRemoval:
    case ETreatyType::Annexation:
    case ETreatyType::FreeRegion:
        return true;
    default:
        return false;
    }
}

const UINT32* GTreaty::Conditions() const
{
    return m_pConditions;
}

void GTreaty::AddCondition(ETreatyConditions::Enum in_eCondition, UINT32 in_iConditionStatus)
{
    switch(in_eCondition)
    {
    case ETreatyConditions::EconomicStrengthSimilitude:
        if(in_iConditionStatus >= EConditionStatusRank::ItemCount)
        {
            gassert(false, "SP2::GTreaty::AddCondition: Condition status added is not valid");
            break;
        }
        m_pConditions[ETreatyConditions::EconomicStrengthSimilitude] = in_iConditionStatus;
        break;
    case ETreatyConditions::GeographicProximity:
        if(in_iConditionStatus >= EConditionStatusGeo::ItemCount)
        {
            gassert(false, "SP2::GTreaty::AddCondition: Condition status added is not valid");
            break;
        }
        m_pConditions[ETreatyConditions::GeographicProximity] = in_iConditionStatus;
        break;
    case ETreatyConditions::MilitaryStrengthSimilitude:
        if(in_iConditionStatus >= EConditionStatusRank::ItemCount)
        {
            gassert(false, "SP2::GTreaty::AddCondition: Condition status added is not valid");
            break;
        }
        m_pConditions[ETreatyConditions::MilitaryStrengthSimilitude] = in_iConditionStatus;
        break;
    case ETreatyConditions::PoliticalSimilitude:
        if(in_iConditionStatus >= EConditionStatusPolitical::ItemCount)
        {
            gassert(false, "SP2::GTreaty::AddCondition: Condition status added is not valid");
            break;
        }
        m_pConditions[ETreatyConditions::PoliticalSimilitude] = in_iConditionStatus;
        break;
    case ETreatyConditions::RelationsNotAtWar:
        if(in_iConditionStatus >= EConditionStatusRelation::ItemCount)
        {
            gassert(false, "SP2::GTreaty::AddCondition: Condition status added is not valid");
            break;
        }
        m_pConditions[ETreatyConditions::RelationsNotAtWar] = in_iConditionStatus;
        break;
    case ETreatyConditions::ResearchLevelSimilitude:
        if(in_iConditionStatus >= EConditionStatusResearch::ItemCount)
        {
            gassert(false, "SP2::GTreaty::AddCondition: Condition status added is not valid");
            break;
        }
        m_pConditions[ETreatyConditions::ResearchLevelSimilitude] = in_iConditionStatus;
        break;
    default:
        gassert(false, "SP2::GTreaty::AddCondition: Condition added is not valid");
    }
}

UINT32 GTreaty::Sides() const
{
    switch(m_Type)
    {
    case ETreatyType::War:
    case ETreatyType::MilitaryAccess:
    case ETreatyType::EconomicAid:
    case ETreatyType::AssumeForeignDebt:
    case ETreatyType::EconomicEmbargo:
    case ETreatyType::WeaponTradeEmbargo:
    case ETreatyType::RequestMilitaryPresenceRemoval:
    case ETreatyType::Annexation:
    case ETreatyType::FreeRegion:
        return 2;
    default:
        return 1;
    }
}

UINT32 GTreaty::CountrySide(UINT32 in_iCountryID) const
{
    if(m_vSideA.count(in_iCountryID) || m_vSideAOriginals.count(in_iCountryID))
        return 1;
    if(m_vSideB.count(in_iCountryID) || m_vSideBOriginals.count(in_iCountryID))
        return 2;
    if(m_vPressure.count(in_iCountryID))
        return 3;
    return 0;
}

void GTreaty::AddMemberSideA(UINT32 in_iCountryID, bool in_bActive, bool in_bOriginal)
{
    m_vSideA.insert(in_iCountryID);
    if(in_bActive)
        m_vSideAActive.insert(in_iCountryID);
    else
        m_vSideAActive.erase(in_iCountryID);
    if(in_bOriginal)
        m_vSideAOriginals.insert(in_iCountryID);
}

void GTreaty::AddMemberSideB(UINT32 in_iCountryID, bool in_bActive, bool in_bOriginal)
{
    m_vSideB.insert(in_iCountryID);
    if(in_bActive)
        m_vSideBActive.insert(in_iCountryID);
    else
        m_vSideBActive.erase(in_iCountryID);
    if(in_bOriginal)
        m_vSideBOriginals.insert(in_iCountryID);
}

void GTreaty::AddMemberPressure(UINT32 in_iCountryID)
{
    m_vPressure.insert(in_iCountryID);
}

void GTreaty::RemoveMemberSideA(UINT32 in_iCountryID)
{
    m_vSideA.erase(in_iCountryID);
    m_vSideAActive.erase(in_iCountryID);
}

void GTreaty::RemoveMemberSideB(UINT32 in_iCountryID)
{
    m_vSideB.erase(in_iCountryID);
    m_vSideBActive.erase(in_iCountryID);
}

void GTreaty::RemoveMemberPressure(UINT32 in_iCountryID)
{
    m_vPressure.erase(in_iCountryID);
}

const set<UINT32>& GTreaty::MembersSideA(bool in_bActive) const
{
    return in_bActive ? m_vSideAActive : m_vSideA;
}

const set<UINT32>& GTreaty::MembersSideB(bool in_bActive) const
{
    return in_bActive ? m_vSideBActive : m_vSideB;
}

const set<UINT32>& GTreaty::MembersPressure() const
{
    return m_vPressure;
}

bool GTreaty::Active() const
{
    return m_bActive;
}

void GTreaty::Active(bool in_bActive)
{
    m_bActive = in_bActive;
}

bool GTreaty::Private() const
{
    return m_bPrivate;
}

void GTreaty::Private(bool in_bPrivate)
{
    m_bPrivate = in_bPrivate;
}

bool GTreaty::IsAnOriginalA(UINT32 in_iCountryID) const
{
    if(m_vSideAOriginals.find(in_iCountryID) != m_vSideAOriginals.end())
        return true;
    return false;
}

bool GTreaty::IsAnOriginalB(UINT32 in_iCountryID) const
{
    if(m_vSideBOriginals.find(in_iCountryID) != m_vSideBOriginals.end())
        return true;
    return false;
}

bool GTreaty::ShouldBeActive() const
{
   if(m_vSideA.size() + m_vSideB.size() < 2)
      return false;

   gassert(m_vSideAOriginals.size(), "GTreaty::ShouldBeActive(): Should have at least 1 original inside side A of that treaty");
   if(m_Type == ETreatyType::EconomicEmbargo)
   {
      if(m_vSideA.size() == m_vSideAActive.size())
         return true;
      return false;
   }

   if(Sides() == 1)
   {
      if(Ponctual())
      {
         if(m_vSideAActive.size() == m_vSideAOriginals.size())
            return true;
         return false;
      }
      if(static_cast<REAL32>(m_vSideAActive.size()) / static_cast<REAL32>(m_vSideAOriginals.size()) >= c_fTreatyActivationRatio)
         return true;
   }
   else
   {
      gassert(m_vSideBOriginals.size(), "GTreaty::ShouldBeActive(): Should have at least 1 original inside side B of that treaty");
      if(Ponctual())
      {
         if(m_vSideAActive.size() == m_vSideAOriginals.size()
            && m_vSideBActive.size() == m_vSideBOriginals.size())
            return true;
      }
      else if(static_cast<REAL32>(m_vSideAActive.size()) / static_cast<REAL32>(m_vSideAOriginals.size()) >= c_fTreatyActivationRatio
              && static_cast<REAL32>(m_vSideBActive.size()) / static_cast<REAL32>(m_vSideBOriginals.size()) >= c_fTreatyActivationRatio)
         return true;
   }
   return false;
}

bool GTreaty::SideBCanLeave() const
{
    switch(m_Type)
    {
    case ETreatyType::War:
    case ETreatyType::EconomicEmbargo:
    case ETreatyType::WeaponTradeEmbargo:
    case ETreatyType::Annexation:
        return false;
    default:
        return true;
    }
}

void GTreaty::SuspendCountry(UINT32 in_iCountryID)
{
    if(Ponctual())
        return;

    if(m_vSuspensionWasActive.find(in_iCountryID) != m_vSuspensionWasActive.end())
        return;
    if(m_vSuspensionWasNotActive.find(in_iCountryID) != m_vSuspensionWasNotActive.end())
        return;

    if(m_vSideA.find(in_iCountryID) != m_vSideA.end())
    {
        if(m_vSideAActive.find(in_iCountryID) != m_vSideAActive.end())
        {
            m_vSuspensionWasActive.insert(in_iCountryID);
            m_vSideAActive.erase(in_iCountryID);
        }
        else
            m_vSuspensionWasNotActive.insert(in_iCountryID);
    }
    else if(m_vSideB.find(in_iCountryID) != m_vSideB.end())
    {
        if(m_vSideBActive.find(in_iCountryID) != m_vSideBActive.end())
        {
            m_vSuspensionWasActive.insert(in_iCountryID);
            m_vSideBActive.erase(in_iCountryID);
        }
        else
            m_vSuspensionWasNotActive.insert(in_iCountryID);
    }
#ifdef GOLEM_DEBUG
    g_Joshua.Log(L"Country " + GString(in_iCountryID) + L" has been suspended from " + m_sName + L" With ID: " + GString(m_iID));
#endif
}

void GTreaty::CancelSuspension(UINT32 in_iCountryID)
{
    if(Ponctual())
        return;

    if(m_vSuspensionWasActive.find(in_iCountryID) != m_vSuspensionWasActive.end())
    {
        if(m_vSideA.find(in_iCountryID) != m_vSideA.end())
        {
            m_vSideAActive.insert(in_iCountryID);
            m_vSuspensionWasActive.erase(in_iCountryID);
        }
        else if(m_vSideB.find(in_iCountryID) != m_vSideB.end())
        {
            m_vSideBActive.insert(in_iCountryID);
            m_vSuspensionWasActive.erase(in_iCountryID);
        }
    }
    else if(m_vSuspensionWasNotActive.find(in_iCountryID) != m_vSuspensionWasNotActive.end())
    {
        if(m_vSideA.find(in_iCountryID) != m_vSideA.end())
        {
            m_vSideAActive.insert(in_iCountryID);
            m_vSuspensionWasNotActive.erase(in_iCountryID);
        }
        else if(m_vSideB.find(in_iCountryID) != m_vSideB.end())
        {
            m_vSideBActive.insert(in_iCountryID);
            m_vSuspensionWasNotActive.erase(in_iCountryID);
        }
    }
}

bool GTreaty::IsSuspended(UINT32 in_iCountryID) const
{
    if(m_vSuspensionWasNotActive.count(in_iCountryID) == 1
       || m_vSuspensionWasActive.count(in_iCountryID) == 1)
        return true;
    return false;
}

const set<UINT32>& GTreaty::MembersOriginalsA() const
{
    return m_vSideAOriginals;
}

const set<UINT32>& GTreaty::MembersOriginalsB() const
{
    return m_vSideBOriginals;
}

REAL64 GTreaty::CostForCountry(UINT32 in_iCountryID) const
{
    const hash_map<UINT32, REAL64>::const_iterator l_It = m_CostByCountry.find(in_iCountryID);
    return l_It == m_CostByCountry.end() ? 0.0 : l_It->second;
}

void GTreaty::CostForCountry(UINT32 in_iCountryID, REAL64 in_fCost)
{
    m_CostByCountry[in_iCountryID] = in_fCost;
}

void GTreaty::ClearCosts()
{
    m_CostByCountry.clear();
}

void GTreaty::Creator(UINT32 in_iCountryID)
{
    m_iCreatorCountry = in_iCountryID;
}

UINT32 GTreaty::Creator() const
{
    return m_iCreatorCountry;
}

void GTreaty::ClearPressure()
{
    m_vPressure.clear();
}

void GTreaty::RemoveOriginal(UINT32 in_iCountryID)
{
    m_vSideAOriginals.erase(in_iCountryID);
    m_vSideBOriginals.erase(in_iCountryID);
}

set<UINT32>& GTreaty::EligibleCountries()
{
    return m_EligibleCountries;
}

void GTreaty::EligibleCountries(const set<UINT32>& in_EligibleCountries)
{
    m_EligibleCountries = in_EligibleCountries;
}

bool GTreaty::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_iID << m_sName << m_iNameID << m_iCreatorCountry
               << m_vSideA << m_vSideAActive << m_vSideAOriginals
               << m_vSideB << m_vSideBActive << m_vSideBOriginals
               << m_vPressure << m_Type << m_bPrivate << m_bActive
               << m_vSuspensionWasActive << m_vSuspensionWasNotActive << m_bEligibleDirty;
    out_Buffer << m_pConditions[ETreatyConditions::EconomicStrengthSimilitude]
               << m_pConditions[ETreatyConditions::GeographicProximity]
               << m_pConditions[ETreatyConditions::MilitaryStrengthSimilitude]
               << m_pConditions[ETreatyConditions::PoliticalSimilitude]
               << m_pConditions[ETreatyConditions::RelationsNotAtWar]
               << m_pConditions[ETreatyConditions::ResearchLevelSimilitude];
    if(m_bEligibleDirty)
        out_Buffer << m_EligibleCountries;
    out_Buffer << static_cast<UINT32>(m_CostByCountry.size());
    for(hash_map<UINT32, REAL64>::const_iterator l_It = m_CostByCountry.begin();
        l_It != m_CostByCountry.end(); ++l_It)
    {
        out_Buffer << l_It->first << l_It->second;
    }
    return true;
}

bool GTreaty::Unserialize(GOBuffer& in_Buffer)
{
    m_vSideA.clear();
    m_vSideAActive.clear();
    m_vSideAOriginals.clear();
    m_vSideB.clear();
    m_vSideBActive.clear();
    m_vSideBOriginals.clear();
    m_vPressure.clear();

    in_Buffer >> m_iID >> m_sName >> m_iNameID >> m_iCreatorCountry
              >> m_vSideA >> m_vSideAActive >> m_vSideAOriginals
              >> m_vSideB >> m_vSideBActive >> m_vSideBOriginals
              >> m_vPressure >> m_Type >> m_bPrivate >> m_bActive
              >> m_vSuspensionWasActive >> m_vSuspensionWasNotActive >> m_bEligibleDirty;
    in_Buffer >> m_pConditions[ETreatyConditions::EconomicStrengthSimilitude]
              >> m_pConditions[ETreatyConditions::GeographicProximity]
              >> m_pConditions[ETreatyConditions::MilitaryStrengthSimilitude]
              >> m_pConditions[ETreatyConditions::PoliticalSimilitude]
              >> m_pConditions[ETreatyConditions::RelationsNotAtWar]
              >> m_pConditions[ETreatyConditions::ResearchLevelSimilitude];
    if(m_bEligibleDirty)
        in_Buffer >> m_EligibleCountries;

    UINT32 l_iCostCount = 0;
    in_Buffer >> l_iCostCount;
    for(UINT32 i = 0; i < l_iCostCount; ++i)
    {
        UINT32 l_iCountryID = 0;
        REAL64 l_fCost = 0.0;
        in_Buffer >> l_iCountryID >> l_fCost;
        m_CostByCountry[l_iCountryID] = l_fCost;
    }
    return true;
}

GTreatyRefusalDetails::GTreatyRefusalDetails()
    : m_sTreatyName(L"")
{
}

GTreatyRefusalDetails::~GTreatyRefusalDetails()
{
}

GString GTreatyRefusalDetails::TreatyName() const
{
    return m_sTreatyName;
}

void GTreatyRefusalDetails::TreatyName(const GString& in_sTreatyName)
{
    m_sTreatyName = in_sTreatyName;
}

vector<pair<UINT32, ETreatyRefusal::Enum> >& GTreatyRefusalDetails::CountriesThatRefused()
{
    return m_CountriesThatRefused;
}

void GTreatyRefusalDetails::CountriesThatRefused(
    const vector<pair<UINT32, ETreatyRefusal::Enum> >& in_CountriesThatRefused)
{
    m_CountriesThatRefused = in_CountriesThatRefused;
}

hash_set<UINT32>& GTreatyRefusalDetails::CountriesThatAccepted()
{
    return m_CountriesThatAccepted;
}

void GTreatyRefusalDetails::CountriesThatAccepted(const hash_set<UINT32>& in_CountriesThatAccepted)
{
    m_CountriesThatAccepted = in_CountriesThatAccepted;
}

bool GTreatyRefusalDetails::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_sTreatyName;
    out_Buffer << m_CountriesThatAccepted;
    out_Buffer << static_cast<UINT32>(m_CountriesThatRefused.size());
    for(UINT32 i = 0; i < m_CountriesThatRefused.size(); ++i)
    {
        out_Buffer << m_CountriesThatRefused[i].first;
        out_Buffer << m_CountriesThatRefused[i].second;
    }
    return true;
}

bool GTreatyRefusalDetails::Unserialize(GOBuffer& in_Buffer)
{
    m_CountriesThatAccepted.clear();
    m_CountriesThatRefused.clear();
    in_Buffer >> m_sTreatyName;
    in_Buffer >> m_CountriesThatAccepted;
    UINT32 l_iRefusalCount = 0;
    in_Buffer >> l_iRefusalCount;
    for(UINT32 i = 0; i < l_iRefusalCount; ++i)
    {
        UINT32 l_iCountryID = 0;
        ETreatyRefusal::Enum l_eReason = ETreatyRefusal::Unknown;
        in_Buffer >> l_iCountryID;
        in_Buffer >> l_eReason;
        m_CountriesThatRefused.push_back(make_pair(l_iCountryID, l_eReason));
    }
    return true;
}
}
