#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GBombardmentNotification::GBombardmentNotification()
{
   m_iTargetRegion = 0;
}

GBombardmentNotification::~GBombardmentNotification()
{
   m_bStarting = true;
}

SDK::GGameEventSPtr GBombardmentNotification::New()
{
   return SDK::GGameEventSPtr(new GBombardmentNotification);
}

bool GBombardmentNotification::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iTargetRegion << m_bStarting;
   out_Buffer << (UINT32)m_vBombardedPoints.size();
   for(UINT32 i = 0; i < m_vBombardedPoints.size(); ++i)
      out_Buffer << m_vBombardedPoints[i];

   return true;
}

bool GBombardmentNotification::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iTargetRegion >> m_bStarting;
   UINT32 l_iSize = 0;
   in_Buffer >> l_iSize;
   m_vBombardedPoints.resize(l_iSize);
   for(UINT32 i = 0; i < m_vBombardedPoints.size(); ++i)
      in_Buffer >> m_vBombardedPoints[i];

   return true;
}

GPerformOffshoreBombardment::GPerformOffshoreBombardment()
{
   m_vBombardingUnitGroups.clear();
   m_iTargetRegion = 0;
}

GPerformOffshoreBombardment::~GPerformOffshoreBombardment()
{
}

SDK::GGameEventSPtr GPerformOffshoreBombardment::New()
{
   return SDK::GGameEventSPtr(new GPerformOffshoreBombardment);
}

bool GPerformOffshoreBombardment::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_vBombardingUnitGroups << m_iTargetRegion;
   return true;
}

bool GPerformOffshoreBombardment::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_vBombardingUnitGroups >> m_iTargetRegion;
   return true;
}
}
}
