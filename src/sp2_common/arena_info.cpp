#include "golem_pch.hpp"

namespace SP2
{
bool GUnitTypeCbtInfo::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << (UINT8)m_eAction << (UINT8)m_fPosition << m_fUnitsValue << m_iUnitQty;
    return true;
}

bool GUnitTypeCbtInfo::Unserialize(GOBuffer& in_Buffer)
{
    UINT8 l_iAction;
    UINT8 l_iPosition;
    in_Buffer >> l_iAction;
    in_Buffer >> l_iPosition;
    m_eAction = (EUnitAction::Enum)l_iAction;
    m_fPosition = (REAL32)l_iPosition;
    in_Buffer >> m_fUnitsValue >> m_iUnitQty;
    // BUG: The original reports failure even after reading all four fields.
    return false;
}

GActorInfo::GActorInfo()
{
    m_fMaxFrontLine = c_iBattleArenaSize / 2.0f;
    m_bRetreating = false;
}

GActorInfo::~GActorInfo()
{
}

bool GActorInfo::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << (UINT8)m_fMaxFrontLine << m_iCountryID << (UINT8)m_Side << (UINT32)m_vUnitTypeInfo.size();
    for(vector<GUnitTypeCbtInfo>::const_iterator l_It = m_vUnitTypeInfo.begin();
        l_It != m_vUnitTypeInfo.end(); ++l_It)
    {
        l_It->Serialize(out_Buffer);
    }
    return true;
}

bool GActorInfo::Unserialize(GOBuffer& in_Buffer)
{
    UINT8 l_iMaxFrontLine;
    in_Buffer >> l_iMaxFrontLine;
    m_fMaxFrontLine = (REAL32)l_iMaxFrontLine;
    UINT8 l_iSide;
    in_Buffer >> m_iCountryID;
    in_Buffer >> l_iSide;
    m_Side = (ECombatSide::Enum)l_iSide;

    UINT32 l_iUnitTypeCount;
    in_Buffer >> l_iUnitTypeCount;
    m_vUnitTypeInfo.resize(l_iUnitTypeCount);
    for(UINT32 i = 0; i < l_iUnitTypeCount; ++i)
        m_vUnitTypeInfo[i].Unserialize(in_Buffer);
    return true;
}

INT32 GActorInfo::UnitQty(EUnitCategory::Enum in_Category) const
{
    INT32 l_iQty = 0;
    for(vector<GUnitTypeCbtInfo>::const_iterator l_It = m_vUnitTypeInfo.begin();
        l_It != m_vUnitTypeInfo.end(); ++l_It)
    {
        if(GDALInterface::Instance->UnitTypes()[l_It - m_vUnitTypeInfo.begin()]->Category() == in_Category)
        {
            // BUG: Counts occupied unit types, not the total number of units.
            if(l_It->m_iUnitQty)
                ++l_iQty;
        }
    }
    return l_iQty;
}

void GActorInfo::CountUnitTypes(UINT32 io_pCounts[EUnitCategory::ItemCount]) const
{
    for(UINT32 i = 0; i < m_vUnitTypeInfo.size(); ++i)
    {
        const GUnitTypeCbtInfo& l_Info = m_vUnitTypeInfo[i];
        const GUnitType* l_pType = GDALInterface::Instance->UnitTypes()[i];
        EUnitCategory::Enum l_Category = l_pType->Category();

        io_pCounts[l_Category] += l_Info.m_iUnitQty;
    }
}

GArenaInfo::GArenaInfo()
{
    m_fFurthestAttackerUnit = (REAL32)c_iBattleArenaSize;
    m_fFurthestDefenderUnit = 0.0f;
    memset(m_pArenaLosses, 0, sizeof(m_pArenaLosses));
    m_eWinnerSide = ECombatSide::CantDetermine;
}

GArenaInfo::~GArenaInfo()
{
}

SDK::Combat::GArenaInfo* GArenaInfo::New()
{
    return new GArenaInfo;
}

bool GArenaInfo::Serialize(GIBuffer& out_Buffer) const
{
    if(!SDK::Combat::GArenaInfo::Serialize(out_Buffer))
        return false;

    out_Buffer << m_fFurthestAttackerUnit << m_fFurthestDefenderUnit << m_eWinnerSide << m_iRegionID;
    for(UINT32 i = 0; i < ECombatSide::ItemCount; ++i)
        for(UINT32 j = 0; j < EUnitCategory::ItemCount; ++j)
            out_Buffer << m_pArenaLosses[i][j];

    out_Buffer << (UINT32)m_Actors.size();
    for(hash_map<UINT32,GActorInfo>::const_iterator l_It = m_Actors.begin(); l_It != m_Actors.end(); ++l_It)
        l_It->second.Serialize(out_Buffer);

    out_Buffer << (UINT32)m_vUnitGroupIDs.size();
    for(UINT32 i = 0; i < m_vUnitGroupIDs.size(); ++i)
        out_Buffer << m_vUnitGroupIDs[i];
    out_Buffer << m_vAttackerCountriesList;
    out_Buffer << m_vDefenderCountriesList;
    return true;
}

bool GArenaInfo::Unserialize(GOBuffer& in_Buffer)
{
    if(!SDK::Combat::GArenaInfo::Unserialize(in_Buffer))
        return false;

    in_Buffer >> m_fFurthestAttackerUnit >> m_fFurthestDefenderUnit >> m_eWinnerSide >> m_iRegionID;
    for(UINT32 i = 0; i < ECombatSide::ItemCount; ++i)
        for(UINT32 j = 0; j < EUnitCategory::ItemCount; ++j)
            in_Buffer >> m_pArenaLosses[i][j];

    UINT32 l_iCount;
    UINT32 l_iGroupID;
    in_Buffer >> l_iCount;
    for(UINT32 i = 0; i < l_iCount; ++i)
    {
        GActorInfo l_Actor;
        l_Actor.Unserialize(in_Buffer);
        m_Actors[l_Actor.m_iCountryID] = l_Actor;
    }

    in_Buffer >> l_iCount;
    for(UINT32 i = 0; i < l_iCount; ++i)
    {
        in_Buffer >> l_iGroupID;
        m_vUnitGroupIDs.push_back(l_iGroupID);
    }
    in_Buffer >> m_vAttackerCountriesList;
    in_Buffer >> m_vDefenderCountriesList;
    return true;
}

GActorInfo* GArenaInfo::Actor(UINT32 in_iCountryID)
{
    hash_map<UINT32,GActorInfo>::iterator l_It = m_Actors.find(in_iCountryID);
    if(l_It == m_Actors.end())
        return NULL;

    return &l_It->second;
}

const hash_map<UINT32,GActorInfo>& GArenaInfo::Actors() const
{
    return m_Actors;
}
}
