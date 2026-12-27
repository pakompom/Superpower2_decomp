#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
SDK::GGameEventSPtr GUpdateUnitValue::New()
{
   return SDK::GGameEventSPtr(new GUpdateUnitValue);
}

bool GUpdateUnitValue::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_DirtyCountryUnitValue;
   return true;
}

bool GUpdateUnitValue::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_DirtyCountryUnitValue;
   return true;
}
}
}
