#include "golem_pch.hpp"

namespace Hector
{
   GEventManager::GEventManager()
   {
      m_registeredEvtList.clear();
   }

   GEventManager::~GEventManager()
   {
   }

   bool GEventManager::RegisterEvent(EEventType event, EVENT_HANDLING_FUNC_PTR funcPtr,
                                     void* thisPtr)
   {
      GRegisteredEvent newRegEvt;
      newRegEvt.EventType(event);
      newRegEvt.FuncPtr(funcPtr);
      newRegEvt.ThisPtr(thisPtr);
      m_registeredEvtList.push_back(newRegEvt);
      return true;
   }

   bool GEventManager::RaiseEvent(GEvent* eventPtr)
   {
      eventPtr->Time(GetTickCount());
      const size_t l_iCount = m_registeredEvtList.size();
      for(size_t l_iIndex = 0; l_iIndex < l_iCount; ++l_iIndex)
      {
         GRegisteredEvent regEvt = m_registeredEvtList[l_iIndex];
         if(regEvt.EventType() == eventPtr->Type())
         {
            UINT32 dataSize = 0;
            CallHandlerFunction(regEvt.ThisPtr(), eventPtr->Data(dataSize), regEvt.FuncPtr());
         }
      }

      UINT32 size;
      delete eventPtr->Data(size);
      delete eventPtr;
      return true;
   }

   bool GEventManager::RaiseEvent(EEventType eventType, GDynamicData* data,
                                  EEventPriority priority)
   {
      GEvent* l_pEvent = new GEvent;
      l_pEvent->Data(data);
      l_pEvent->Priority(priority);
      l_pEvent->Type(eventType);
      return RaiseEvent(l_pEvent);
   }

   bool GEventManager::RaiseEvent(EEventType eventType, GDynamicData* data)
   {
      return RaiseEvent(eventType, data, e_EP_NORMAL);
   }

   bool GEventManager::RaiseEvent(EEventType eventType)
   {
      return RaiseEvent(eventType, NULL, e_EP_NORMAL);
   }

   void GEventManager::ReportError(char* string)
   {
      Util::ReportError("Event manager", string, "source\\golem_event_manager.cpp", 135);
   }

   void GEventManager::CallHandlerFunction(void* thisPtr, GDynamicData* data,
                                           EVENT_HANDLING_FUNC_PTR func)
   {
      if(thisPtr && func)
         (static_cast<GEventHandler*>(thisPtr)->*func)(data);
      else
         ReportError("Invalid arguments in CallHandlerFunction");
   }
}
