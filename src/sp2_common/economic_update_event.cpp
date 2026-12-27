#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GEconomicUpdate::GEconomicUpdate()
{
}

GEconomicUpdate::~GEconomicUpdate()
{
}

SDK::GGameEventSPtr GEconomicUpdate::New()
{
   return SDK::GGameEventSPtr(new GEconomicUpdate);
}

bool GEconomicUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      out_Buffer << CountryId;
   }
   else
   {
      out_Buffer << Expense << Income << RessRatio << AvailableMoney
                 << EconomicModel << EconomicHealth;
   }
   return true;
}

bool GEconomicUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      in_Buffer >> CountryId;
   }
   else
   {
      in_Buffer >> Expense >> Income >> RessRatio >> AvailableMoney
                >> EconomicModel >> EconomicHealth;
   }
   return true;
}
}
}
