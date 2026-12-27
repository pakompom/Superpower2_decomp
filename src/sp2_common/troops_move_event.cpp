#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GRequestTroopsMove::GRequestTroopsMove()
{
}

GRequestTroopsMove::~GRequestTroopsMove()
{
}

SDK::GGameEventSPtr GRequestTroopsMove::New()
{
   return SDK::GGameEventSPtr(new GRequestTroopsMove);
}

bool GRequestTroopsMove::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   UINT32 l_iQty = (UINT32)UnitIDs.size();
   out_Buffer << Destination << Action << l_iQty;
   for(UINT32 i = 0; i < UnitIDs.size(); ++i)
      out_Buffer << UnitIDs[i];
   return true;
}

bool GRequestTroopsMove::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   UINT32 l_iQty;
   in_Buffer >> Destination >> Action >> l_iQty;
   UnitIDs.resize(l_iQty);
   for(UINT32 i = 0; i < UnitIDs.size(); ++i)
      in_Buffer >> UnitIDs[i];
   return true;
}
}
}
