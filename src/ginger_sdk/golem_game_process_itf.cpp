#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   GString GGameProcessItf::location()
   {
      return m_location;
   }

   void GGameProcessItf::setLocation(GString in_sLocation)
   {
      m_location = in_sLocation;
   }

namespace Event
{
   GAME_MSG GGameEventProcessor::EnqueueEvent(GGameEventSPtr in_Event)
   {
      m_mutex.Lock();
      GHandler l_Handler;
      l_Handler.Event = in_Event;
      g_Joshua.EventHandlerInformation(in_Event, l_Handler.Function, l_Handler.Instance);
      if(VALID_HANDLER(l_Handler.Instance, l_Handler.Function))
         m_EventHandlerQueue.insert(make_pair(in_Event->m_iWhen, l_Handler));
      m_mutex.Unlock();
      return GAME_OK;
   }

   bool GGameEventProcessor::PopEvent(GGameEventSPtr& out_Event)
   {
      m_mutex.Lock();
      multimap<INT64, GHandler>::iterator l_It = m_EventHandlerQueue.begin();
      if(l_It == m_EventHandlerQueue.end() || !(static_cast<REAL64>(l_It->first) <= g_Joshua.GameTime()))
      {
         m_mutex.Unlock();
         return false;
      }

      out_Event = l_It->second.Event;
      m_EventHandlerQueue.erase(l_It);
      m_mutex.Unlock();
      return true;
   }

   bool GGameEventProcessor::PopAndCall(INT32 in_iSpecificTarget)
   {
      m_mutex.Lock();
      multimap<INT64, GHandler>::iterator l_It = m_EventHandlerQueue.begin();
      if(l_It == m_EventHandlerQueue.end() || !(static_cast<REAL64>(l_It->first) <= g_Joshua.GameTime()))
      {
         m_mutex.Unlock();
         return false;
      }

      GHandler l_Handler = l_It->second;
      if(l_Handler.Event->IsDone())
         m_EventHandlerQueue.erase(l_It);
      m_mutex.Unlock();

      if(g_Joshua.Client() && !g_Joshua.Connected() && l_Handler.Event->m_iSource == ESpecialTargets::Server)
         return false;

      l_Handler.Event->m_iSpecificTarget = in_iSpecificTarget;
      CALL_HANDLER(l_Handler.Instance, l_Handler.Function)(l_Handler.Event);
      return true;
   }
}
}
