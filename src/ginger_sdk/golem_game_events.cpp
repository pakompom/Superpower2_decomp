#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace Event
{
   GGameEvent::GGameEvent()
   {
      m_iSource = -1;
      m_iTarget = -1;
      m_iWhen = 0;
      m_iSpecificTarget = -1;
      m_fTimeAtReception = -1.0;
      m_bCompressEvent = false;
   }

   GGameEventSPtr GGameEvent::New()
   {
      return GGameEventSPtr(new GGameEvent);
   }

   bool GGameEvent::Serialize(GIBuffer& io_Buffer) const
   {
      io_Buffer << m_iSource << m_iTarget << m_iWhen << m_iSpecificTarget;
      return true;
   }

   bool GGameEvent::Unserialize(GOBuffer& io_Buffer)
   {
      io_Buffer >> m_iSource >> m_iTarget >> m_iWhen >> m_iSpecificTarget;
      return true;
   }

   GSystemGameEvent::GSystemGameEvent()
   {
   }

   GSystemGameEvent::~GSystemGameEvent()
   {
   }

   GGameEventSPtr GSystemGameEvent::New()
   {
      return GGameEventSPtr(new GSystemGameEvent);
   }

   void GSystemGameEvent::SystemEventType(ESystemEventType in_eType)
   {
      m_iSystemEventType = in_eType;
   }

   bool GSystemGameEvent::Serialize(GIBuffer& io_Buffer) const
   {
      if(!GGameEvent::Serialize(io_Buffer))
         return false;
      io_Buffer << m_iSystemEventType;
      io_Buffer << m_iSystemEventData;
      return true;
   }

   bool GSystemGameEvent::Unserialize(GOBuffer& io_Buffer)
   {
      GGameEvent::Unserialize(io_Buffer);
      io_Buffer >> m_iSystemEventType;
      io_Buffer >> m_iSystemEventData;
      return m_iSystemEventType != static_cast<ESystemEventType>(-1);
   }

   GChatEvent::GChatEvent() : m_bPrivate(false)
   {
   }

   GGameEventSPtr GChatEvent::New()
   {
      return GGameEventSPtr(new GChatEvent);
   }

   void GChatEvent::Message(const GString& in_sMessage)
   {
      m_Message = in_sMessage;
   }

   void GChatEvent::Private(bool in_bPrivate)
   {
      m_bPrivate = in_bPrivate;
   }

   bool GChatEvent::Private()
   {
      return m_bPrivate;
   }

   bool GChatEvent::Serialize(GIBuffer& io_Buffer) const
   {
      if(!GGameEvent::Serialize(io_Buffer))
         return false;
      io_Buffer << m_Message;
      io_Buffer << m_bPrivate;
      return true;
   }

   bool GChatEvent::Unserialize(GOBuffer& io_Buffer)
   {
      GGameEvent::Unserialize(io_Buffer);
      io_Buffer >> m_Message;
      io_Buffer >> m_bPrivate;
      return true;
   }
}
}
