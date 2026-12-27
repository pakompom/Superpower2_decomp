#include "golem_pch.hpp"

namespace SP2
{
GUnitGroup::GUnitGroup()
{
    m_eCombatStatus = EMilitaryStatus::Ready;
    m_eStatus = EMilitaryStatus::Parked;
    m_eNextStatus = EMilitaryStatus::Parked;
    m_pArenaInfo = NULL;
    m_Path.Reset();
    m_iRegionToBombard = 0;
    m_bUnitGroupIsDirtyForNaval = true;
    m_bIsNaval = false;
}

GUnitGroup::~GUnitGroup()
{
}

SDK::Combat::GUnitGroup* GUnitGroup::New()
{
    return new GUnitGroup;
}

EMilitaryStatus::Enum GUnitGroup::Status() const
{
    return m_eStatus;
}

EMilitaryStatus::Enum GUnitGroup::Status(REAL32 in_fTime) const
{
    if(in_fTime < m_fTimeAtNextStatus)
        return m_eStatus;
    return m_eNextStatus;
}

void GUnitGroup::ChangeStatus(EMilitaryStatus::Enum in_eNewStatus)
{
    m_eStatus = in_eNewStatus;
    m_eNextStatus = in_eNewStatus;
}

void GUnitGroup::ChangeStatus(EMilitaryStatus::Enum in_eNewStatus, REAL32 in_fTime, REAL32 in_fChangeLength)
{
    m_eNextStatus = in_eNewStatus;
    m_fTimeAtPrevStatus = in_fTime;
    m_fTimeAtNextStatus = in_fTime + in_fChangeLength;
}

EMilitaryStatus::Enum GUnitGroup::NextStatus() const
{
    return m_eNextStatus;
}

REAL32 GUnitGroup::StatusChangeStartTime() const
{
    return m_fTimeAtPrevStatus;
}

REAL32 GUnitGroup::StatusChangeEndTime() const
{
    return m_fTimeAtNextStatus;
}

REAL32 GUnitGroup::StatusChangeProgress(REAL32 in_fTime) const
{
    if(m_eStatus != m_eNextStatus)
        return max(0.0f, min(1.0f, (in_fTime - m_fTimeAtPrevStatus) / (m_fTimeAtNextStatus - m_fTimeAtPrevStatus)));
    return 1.0f;
}

EMilitaryStatus::Enum GUnitGroup::CombatStatus() const
{
    return m_eCombatStatus;
}

REAL64 GUnitGroup::Value() const
{
    REAL64 l_fTotalVal = 0.0;
    for(UINT32 i = 0; i < Units().size(); ++i)
    {
        const GUnit* l_pUnit = static_cast<const GUnit*>(Units()[i]);
        const REAL64 l_fCost = l_pUnit->Design()->Cost();
        l_fTotalVal += static_cast<REAL32>(l_pUnit->Qty()) * l_fCost;
    }
    return l_fTotalVal;
}

bool GUnitGroup::CanPerformOffShoreBombardment() const
{
    if(!IsNaval())
        return false;
    switch(CombatStatus())
    {
    case EMilitaryStatus::InDeployement:
    case EMilitaryStatus::Attacking:
    case EMilitaryStatus::Training:
    case EMilitaryStatus::Upgrading:
    case EMilitaryStatus::ForSale:
    case EMilitaryStatus::InTransit:
    case EMilitaryStatus::ReadyToDeploy:
        return false;
    }

    for(UINT32 i = 0; i < Units().size(); ++i)
    {
        const GUnitDesign* l_pDesign = static_cast<const GUnitDesign*>(Units()[i]->Design());
        const UINT32 l_iType = l_pDesign->Type()->Id();
        if(l_iType == EUnitType::Destroyer || l_iType == EUnitType::AircraftCarrier)
            return true;
    }
    return false;
}

void GUnitGroup::ContentChanged()
{
    m_bUnitGroupIsDirtyForNaval = true;
}

bool GUnitGroup::UpdatePath(REAL64 in_fTime)
{
    GVector2D<REAL32> l_Position;
    const bool l_bCompleted = m_Path.Update((REAL32)in_fTime, l_Position);
    Position(l_Position);
    return l_bCompleted;
}

bool GUnitGroup::IsNaval() const
{
    if(!m_bUnitGroupIsDirtyForNaval)
        return m_bIsNaval;

    m_bUnitGroupIsDirtyForNaval = false;
    for(vector<SDK::Combat::GUnit*>::const_iterator l_It = Units().begin(); l_It != Units().end(); ++l_It)
    {
        const GUnit* l_pUnit = static_cast<const GUnit*>(*l_It);
        const GUnitDesign* l_pDesign = static_cast<const GUnitDesign*>(l_pUnit->Design());
        if(!l_pDesign)
            return m_bIsNaval = false;
        if(l_pDesign->Type()->Category() != EUnitCategory::Air)
            return m_bIsNaval = l_pUnit->IsNaval();
    }
    return m_bIsNaval = false;
}

UINT16 GUnitGroup::RegionToBombard() const
{
    return m_iRegionToBombard;
}

void GUnitGroup::RegionToBombard(UINT16 in_iRegion)
{
    m_iRegionToBombard = in_iRegion;
}

bool GUnitGroup::Serialize(GIBuffer& out_Buffer) const
{
    if(!SDK::Combat::GUnitGroup::Serialize(out_Buffer))
        return false;

    out_Buffer << m_eStatus << m_iRegionToBombard << m_eCombatStatus
               << m_eNextStatus << m_fTimeAtPrevStatus << m_fTimeAtNextStatus;
    if(m_pArenaInfo)
        out_Buffer << m_pArenaInfo->m_iId;
    else
        out_Buffer << (UINT32)0;
    m_Path.Serialize(out_Buffer);
    return true;
}

bool GUnitGroup::Unserialize(GOBuffer& in_Buffer)
{
    if(!SDK::Combat::GUnitGroup::Unserialize(in_Buffer))
        return false;

    in_Buffer >> m_eStatus >> m_iRegionToBombard >> m_eCombatStatus
              >> m_eNextStatus >> m_fTimeAtPrevStatus >> m_fTimeAtNextStatus >> m_iArenaInfoId;
    m_Path.Unserialize(in_Buffer);
    return true;
}
}
