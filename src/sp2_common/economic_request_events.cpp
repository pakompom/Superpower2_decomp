#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GEventGetTechnologiesValues::GEventGetTechnologiesValues()
{
}

GEventGetTechnologiesValues::~GEventGetTechnologiesValues()
{
}

SDK::GGameEventSPtr GEventGetTechnologiesValues::New()
{
   return SDK::GGameEventSPtr(new GEventGetTechnologiesValues);
}

bool GEventGetTechnologiesValues::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCountryIdRequested;
   for(UINT32 i = 0; i < EUnitCategory::ItemCount; ++i)
      for(UINT32 j = 0; j < EUnitDesignCharacteristics::ItemCount; ++j)
         out_Buffer << m_Technologies[i][j];
   return true;
}

bool GEventGetTechnologiesValues::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCountryIdRequested;
   for(UINT32 i = 0; i < EUnitCategory::ItemCount; ++i)
      for(UINT32 j = 0; j < EUnitDesignCharacteristics::ItemCount; ++j)
         in_Buffer >> m_Technologies[i][j];
   return true;
}

GIncreaseProduction::GIncreaseProduction()
{
}

SDK::GGameEventSPtr GIncreaseProduction::New()
{
   return SDK::GGameEventSPtr(new GIncreaseProduction);
}

bool GIncreaseProduction::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iResourceID << m_fIncrease;
   return true;
}

bool GIncreaseProduction::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iResourceID >> m_fIncrease;
   return true;
}

GEventTradeProposal::GEventTradeProposal()
{
}

GEventTradeProposal::~GEventTradeProposal()
{
}

SDK::GGameEventSPtr GEventTradeProposal::New()
{
   return SDK::GGameEventSPtr(new GEventTradeProposal);
}

bool GEventTradeProposal::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   m_trdData.Serialize(out_Buffer);
   return true;
}

bool GEventTradeProposal::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   m_trdData.Unserialize(in_Buffer);
   return true;
}
}
}
