#include "golem_pch.hpp"
#include "sp2_event_history_markers.h"


namespace SP2
{
namespace Event
{
SDK::GGameEventSPtr GHistoryMarkers::New()
{
   return SDK::GGameEventSPtr(new GHistoryMarkers);
}

bool GHistoryMarkers::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << m_fTime << m_vMarkers;
   return true;
}

bool GHistoryMarkers::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   in_Obj >> m_fTime >> m_vMarkers;
   return true;
}

GEventGetRegionsValues::GEventGetRegionsValues()
{
}

GEventGetRegionsValues::~GEventGetRegionsValues()
{
}

SDK::GGameEventSPtr GEventGetRegionsValues::New()
{
   return SDK::GGameEventSPtr(new GEventGetRegionsValues);
}

bool GEventGetRegionsValues::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCountryIdRequested << m_RegionsValues;
   return true;
}

bool GEventGetRegionsValues::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCountryIdRequested >> m_RegionsValues;
   return true;
}

GEventGroupSplit::GEventGroupSplit()
{
}

GEventGroupSplit::~GEventGroupSplit()
{
}

SDK::GGameEventSPtr GEventGroupSplit::New()
{
   return SDK::GGameEventSPtr(new GEventGroupSplit);
}

bool GEventGroupSplit::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iGroupToSplit;
   out_Buffer << m_UnitsToSplit;
   return true;
}

bool GEventGroupSplit::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iGroupToSplit;
   in_Buffer >> m_UnitsToSplit;
   return true;
}

GOneClickInvade::GOneClickInvade()
{
}

SDK::GGameEventSPtr GOneClickInvade::New()
{
   return SDK::GGameEventSPtr(new GOneClickInvade);
}

bool GOneClickInvade::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iOccupyingCountry << m_iOccupiedCountry << m_OtherCountriesToDeclareWar;
   return true;
}

bool GOneClickInvade::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iOccupyingCountry >> m_iOccupiedCountry >> m_OtherCountriesToDeclareWar;
   return true;
}

SDK::GGameEventSPtr GRequestTreatyConditionsCountries::New()
{
   return SDK::GGameEventSPtr(new GRequestTreatyConditionsCountries);
}

bool GRequestTreatyConditionsCountries::Serialize(GIBuffer& io_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Obj))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      io_Obj.push(reinterpret_cast<const INT8*>(m_iConditions), sizeof(m_iConditions));
      io_Obj << m_CountryList;
   }
   else
   {
      io_Obj << m_CountryList;
   }

   return true;
}

bool GRequestTreatyConditionsCountries::Unserialize(GOBuffer& io_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(io_Obj))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      io_Obj.pop(reinterpret_cast<INT8*>(m_iConditions), sizeof(m_iConditions));
      io_Obj >> m_CountryList;
   }
   else
   {
      io_Obj >> m_CountryList;
   }

   return true;
}

GEventFetchCountriesRelations::GEventFetchCountriesRelations()
{
   m_iCountryId = 0;
   m_vRelationsValues.clear();
}

GEventFetchCountriesRelations::~GEventFetchCountriesRelations()
{
}

SDK::GGameEventSPtr GEventFetchCountriesRelations::New()
{
   return SDK::GGameEventSPtr(new GEventFetchCountriesRelations);
}

bool GEventFetchCountriesRelations::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCountryId << m_vRelationsValues;
   return true;
}

bool GEventFetchCountriesRelations::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCountryId >> m_vRelationsValues;
   return true;
}
}
}
