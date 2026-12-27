#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GStartGameRequest::GStartGameRequest()
{
}

GStartGameRequest::~GStartGameRequest()
{
}

SDK::GGameEventSPtr GStartGameRequest::New()
{
   return SDK::GGameEventSPtr(new GStartGameRequest);
}

bool GStartGameRequest::Serialize(GIBuffer& out_Buffer) const
{
   return SDK::Event::GGameEvent::Serialize(out_Buffer);
}

bool GStartGameRequest::Unserialize(GOBuffer& in_Buffer)
{
   return SDK::Event::GGameEvent::Unserialize(in_Buffer);
}

SDK::GGameEventSPtr GStartGame::New()
{
   return SDK::GGameEventSPtr(new GStartGame);
}

bool GStartGame::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << StartDate;
   return true;
}

bool GStartGame::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> StartDate;
   return true;
}

GNotifyClient::GNotifyClient()
{
   m_fLatitude = 0;
   m_iTargetRegion = 0;
   m_fLongitude = 0;
   m_iTargetCountry = 0;
}

GNotifyClient::~GNotifyClient()
{
}

SDK::GGameEventSPtr GNotifyClient::New()
{
   return SDK::GGameEventSPtr(new GNotifyClient);
}

void GNotifyClient::Set(const REAL32& in_fLatitude, const REAL32& in_fLongitude,
                        const INT32& in_iTargetRegion, const INT32& in_iTargetCountry,
                        const GString& in_sMsg)
{
   m_fLatitude = in_fLatitude;
   m_fLongitude = in_fLongitude;
   m_iTargetRegion = in_iTargetRegion;
   m_iTargetCountry = in_iTargetCountry;
   m_sMsg = in_sMsg;
}

bool GNotifyClient::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_fLatitude << m_fLongitude << m_iTargetCountry << m_iTargetRegion << m_sMsg;
   return true;
}

bool GNotifyClient::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_fLatitude >> m_fLongitude >> m_iTargetCountry >> m_iTargetRegion >> m_sMsg;
   return true;
}

SDK::GGameEventSPtr GAcknowledge::New()
{
   return SDK::GGameEventSPtr(new GAcknowledge);
}

bool GAcknowledge::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iEventID << m_bAcknowledge;
   return true;
}

bool GAcknowledge::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iEventID >> m_bAcknowledge;
   return true;
}

SDK::GGameEventSPtr GProgress::New()
{
   return SDK::GGameEventSPtr(new GProgress);
}

bool GProgress::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iProgressID << m_fProgress;
   return true;
}

bool GProgress::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iProgressID >> m_fProgress;
   return true;
}

SDK::GGameEventSPtr GResetGame::New()
{
   return SDK::GGameEventSPtr(new GResetGame);
}
}
}
