#include "golem_pch.hpp"

namespace Hector
{
   GRegisteredEvent::GRegisteredEvent()
      : m_func(NULL), m_type(e_EVT_UNDEFINED)
   {
   }

   GRegisteredEvent::~GRegisteredEvent()
   {
   }

   void GRegisteredEvent::FuncPtr(EVENT_HANDLING_FUNC_PTR in_pFunction)
   {
      m_func = in_pFunction;
   }

   EVENT_HANDLING_FUNC_PTR GRegisteredEvent::FuncPtr()
   {
      return m_func;
   }

   void GRegisteredEvent::EventType(EEventType in_eType)
   {
      m_type = in_eType;
   }

   EEventType GRegisteredEvent::EventType()
   {
      return m_type;
   }

   void GRegisteredEvent::ThisPtr(void* in_pInstance)
   {
      m_thisPtr = in_pInstance;
   }

   void* GRegisteredEvent::ThisPtr()
   {
      return m_thisPtr;
   }
}
