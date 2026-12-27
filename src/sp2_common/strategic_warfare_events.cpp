#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GStrategicWarfareLaunch::GStrategicWarfareLaunch()
{
}

GStrategicWarfareLaunch::~GStrategicWarfareLaunch()
{
}

SDK::GGameEventSPtr GStrategicWarfareLaunch::New()
{
   return SDK::GGameEventSPtr(new GStrategicWarfareLaunch);
}

bool GStrategicWarfareLaunch::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << (UINT32)m_vNukeLaunchRequests.size();
   for(UINT32 i = 0; i < m_vNukeLaunchRequests.size(); ++i)
      m_vNukeLaunchRequests[i].Serialize(out_Buffer);
   return true;
}

bool GStrategicWarfareLaunch::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   UINT32 l_iSize;
   in_Buffer >> l_iSize;
   m_vNukeLaunchRequests.resize(l_iSize);
   for(UINT32 i = 0; i < l_iSize; ++i)
      m_vNukeLaunchRequests[i].Unserialize(in_Buffer);
   return true;
}

SDK::GGameEventSPtr GStrategicWarfareNotify::New()
{
   return SDK::GGameEventSPtr(new GStrategicWarfareNotify);
}

bool GStrategicWarfareNotify::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << (UINT32)m_vLaunchedNukes.size();
   for(UINT32 i = 0; i < m_vLaunchedNukes.size(); ++i)
      m_vLaunchedNukes[i].Serialize(out_Buffer);
   return true;
}

bool GStrategicWarfareNotify::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   UINT32 l_iQty = 0;
   in_Buffer >> l_iQty;
   m_vLaunchedNukes.resize(l_iQty);
   for(UINT32 i = 0; i < l_iQty; ++i)
      m_vLaunchedNukes[i].Unserialize(in_Buffer);
   return true;
}
}
}
