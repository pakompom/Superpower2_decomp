#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GRelationHistoryFetch::GRelationHistoryFetch()
{
   m_iCountryA = 0;
   m_iCountryB = 0;
   m_bStartFetch = true;
}

GRelationHistoryFetch::~GRelationHistoryFetch()
{
}

SDK::GGameEventSPtr GRelationHistoryFetch::New()
{
   return SDK::GGameEventSPtr(new GRelationHistoryFetch);
}

bool GRelationHistoryFetch::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCountryA << m_iCountryB << m_vRelationsHistoryValues << m_bStartFetch;
   return true;
}

bool GRelationHistoryFetch::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCountryA >> m_iCountryB >> m_vRelationsHistoryValues >> m_bStartFetch;
   return true;
}
}
}
