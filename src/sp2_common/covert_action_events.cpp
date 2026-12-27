#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GEventCellCreation::GEventCellCreation()
{
}

GEventCellCreation::~GEventCellCreation()
{
}

SDK::GGameEventSPtr GEventCellCreation::New()
{
   return SDK::GGameEventSPtr(new GEventCellCreation);
}

bool GEventCellCreation::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iAssignedCountryID << m_sName << m_eTraining;
   return true;
}

bool GEventCellCreation::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iAssignedCountryID >> m_sName >> m_eTraining;
   return true;
}

GEventCellUpdateStatus::GEventCellUpdateStatus()
{
   m_iCellID = 0;
   m_iToCountryID = 0;
   m_bToDormant = false;
   m_bToActive = false;
   m_bCancelMission = false;
   m_bEraseCell = false;
   m_bTrain = false;
   m_bStartMission = false;
}

GEventCellUpdateStatus::~GEventCellUpdateStatus()
{
}

SDK::GGameEventSPtr GEventCellUpdateStatus::New()
{
   return SDK::GGameEventSPtr(new GEventCellUpdateStatus);
}

bool GEventCellUpdateStatus::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCellID << m_iToCountryID << m_bTrain
              << m_bToDormant << m_bToActive << m_bCancelMission
              << m_bEraseCell << m_bStartMission;
   return true;
}

bool GEventCellUpdateStatus::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCellID >> m_iToCountryID >> m_bTrain
             >> m_bToDormant >> m_bToActive >> m_bCancelMission
             >> m_bEraseCell >> m_bStartMission;
   return true;
}

GEventCellNewMission::GEventCellNewMission()
{
}

GEventCellNewMission::~GEventCellNewMission()
{
}

SDK::GGameEventSPtr GEventCellNewMission::New()
{
   return SDK::GGameEventSPtr(new GEventCellNewMission);
}

bool GEventCellNewMission::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_eType << m_eComplexity << m_eSector
              << m_eResourceType << m_eUnitCategory << m_iFramedCountry << m_iCellID;
   return true;
}

bool GEventCellNewMission::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_eType >> m_eComplexity >> m_eSector
             >> m_eResourceType >> m_eUnitCategory >> m_iFramedCountry >> m_iCellID;
   return true;
}

SDK::GGameEventSPtr GSendCovertOpsMissionDone::New()
{
   return SDK::GGameEventSPtr(new GSendCovertOpsMissionDone);
}

bool GSendCovertOpsMissionDone::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCellID << m_iCellSourceCountry << m_sCellName
              << m_eType << m_eTargetSector << m_eComplexity << m_iResourceOrUnitType
              << m_iTargetCountry << m_iFramedCountry
              << m_bSuccessful << m_bCaptured << m_bKnowAttacker;
   return true;
}

bool GSendCovertOpsMissionDone::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCellID >> m_iCellSourceCountry >> m_sCellName
             >> m_eType >> m_eTargetSector >> m_eComplexity >> m_iResourceOrUnitType
             >> m_iTargetCountry >> m_iFramedCountry
             >> m_bSuccessful >> m_bCaptured >> m_bKnowAttacker;
   return true;
}
}
}
