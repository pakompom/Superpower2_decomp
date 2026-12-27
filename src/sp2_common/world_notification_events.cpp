#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
SDK::GGameEventSPtr GSendNews::New()
{
   return SDK::GGameEventSPtr(new GSendNews);
}

bool GSendNews::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   m_News.Serialize(out_Buffer);
   return true;
}

bool GSendNews::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   m_News.Unserialize(in_Buffer);
   return true;
}

SDK::GGameEventSPtr GRandomEvent::New()
{
   return SDK::GGameEventSPtr(new GRandomEvent);
}

bool GRandomEvent::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_RandomEvent << m_iCountryID << m_iRegionID << m_fLongitude << m_fLatitude
              << m_iPopulationChange << m_fInfrastructureChange << m_fMoneyChange
              << m_fApprovalChange << m_fStabilityChange;
   for(UINT32 i = 0; i < EResources::ItemCount; ++i)
      out_Buffer << m_pResourceProductionChange[i];
   return true;
}

bool GRandomEvent::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_RandomEvent >> m_iCountryID >> m_iRegionID >> m_fLongitude >> m_fLatitude
             >> m_iPopulationChange >> m_fInfrastructureChange >> m_fMoneyChange
             >> m_fApprovalChange >> m_fStabilityChange;
   for(UINT32 i = 0; i < EResources::ItemCount; ++i)
      in_Buffer >> m_pResourceProductionChange[i];
   return true;
}
}
}
