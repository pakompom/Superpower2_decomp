#include "golem_pch.hpp"

namespace Hector
{
   GEvent::GEvent()
   {
      m_type = e_EVT_UNDEFINED;
      m_priority = e_EP_NORMAL;
      m_size = 0;
      m_data = NULL;
   }

   GEvent::~GEvent()
   {
   }

   void GEvent::Time(UINT32 in_iTime)
   {
      m_time = in_iTime;
   }

   UINT32 GEvent::Time()
   {
      return m_time;
   }

   void GEvent::Data(GDynamicData* in_pData)
   {
      if(in_pData)
         m_data = new GDynamicData(*in_pData);
   }

   GDynamicData* GEvent::Data(UINT32& out_iSize)
   {
      out_iSize = m_size;
      return m_data;
   }

   void GEvent::Type(EEventType in_eType)
   {
      m_type = in_eType;
   }

   EEventType GEvent::Type()
   {
      return m_type;
   }

   void GEvent::Priority(EEventPriority in_ePriority)
   {
      m_priority = in_ePriority;
   }

   EEventPriority GEvent::Priority()
   {
      return m_priority;
   }
}
