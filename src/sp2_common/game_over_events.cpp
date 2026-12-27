#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GGameOver::GGameOver()
{
   m_bCanContinue = false;
   m_bWillContinue = false;
   m_bAllObjectivesCompletedSuccessfully = false;
   m_iWinnerCountry = 0;
   m_iTerminatedCountry = 0;
}

GGameOver::~GGameOver()
{
}

SDK::GGameEventSPtr GGameOver::New()
{
   return SDK::GGameEventSPtr(new GGameOver);
}

bool GGameOver::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_bCanContinue << m_bWillContinue << m_bAllObjectivesCompletedSuccessfully
              << m_iWinnerCountry << m_iTerminatedCountry
              << (UINT32)m_vCompletedObjectives.size() << (UINT32)m_vGameOverObjectives.size()
              << (UINT32)m_vGameTimedOutObjectives.size();
   for(UINT32 i = 0; i < m_vCompletedObjectives.size(); ++i)
      m_vCompletedObjectives[i].Serialize(out_Buffer);
   for(UINT32 i = 0; i < m_vGameOverObjectives.size(); ++i)
      m_vGameOverObjectives[i].Serialize(out_Buffer);
   for(UINT32 i = 0; i < m_vGameTimedOutObjectives.size(); ++i)
      m_vGameTimedOutObjectives[i].Serialize(out_Buffer);

   return true;
}

bool GGameOver::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   UINT32 l_iCompletedObjectiveSize;
   UINT32 l_iGameOverObjectiveSize;
   UINT32 l_iGameTimedOutObjectiveSize;
   in_Buffer >> m_bCanContinue >> m_bWillContinue >> m_bAllObjectivesCompletedSuccessfully
             >> m_iWinnerCountry >> m_iTerminatedCountry >> l_iCompletedObjectiveSize
             >> l_iGameOverObjectiveSize >> l_iGameTimedOutObjectiveSize;

   m_vCompletedObjectives.resize(l_iCompletedObjectiveSize);
   for(UINT32 i = 0; i < m_vCompletedObjectives.size(); ++i)
      m_vCompletedObjectives[i].Unserialize(in_Buffer);

   m_vGameOverObjectives.resize(l_iGameOverObjectiveSize);
   for(UINT32 i = 0; i < m_vGameOverObjectives.size(); ++i)
      m_vGameOverObjectives[i].Unserialize(in_Buffer);

   m_vGameTimedOutObjectives.resize(l_iGameTimedOutObjectiveSize);
   for(UINT32 i = 0; i < m_vGameTimedOutObjectives.size(); ++i)
      m_vGameTimedOutObjectives[i].Unserialize(in_Buffer);

   return true;
}

GObjectiveCompleted::GObjectiveCompleted()
{
   m_eStatus = EObjectiveStatus::NotReached;
}

GObjectiveCompleted::~GObjectiveCompleted()
{
}

SDK::GGameEventSPtr GObjectiveCompleted::New()
{
   return SDK::GGameEventSPtr(new GObjectiveCompleted);
}

bool GObjectiveCompleted::Serialize(GIBuffer& out_Buffer) const
{
   SDK::Event::GGameEvent::Serialize(out_Buffer);
   out_Buffer << m_iCompletedObjectivesID << m_eStatus;
   return true;
}

bool GObjectiveCompleted::Unserialize(GOBuffer& in_Buffer)
{
   SDK::Event::GGameEvent::Unserialize(in_Buffer);
   in_Buffer >> m_iCompletedObjectivesID >> m_eStatus;
   return true;
}
}
}
