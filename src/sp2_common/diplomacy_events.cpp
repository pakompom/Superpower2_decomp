#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
SDK::GGameEventSPtr GTreatyOffer::New()
{
   return SDK::GGameEventSPtr(new GTreatyOffer);
}

bool GTreatyOffer::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << TreatyID;
   return true;
}

bool GTreatyOffer::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> TreatyID;
   return true;
}

SDK::GGameEventSPtr GTreatyJoin::New()
{
   return SDK::GGameEventSPtr(new GTreatyJoin);
}

bool GTreatyJoin::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << TreatyID << NewMemberID << Side;
   return true;
}

bool GTreatyJoin::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> TreatyID >> NewMemberID >> Side;
   return true;
}

SDK::GGameEventSPtr GTreatyLeave::New()
{
   return SDK::GGameEventSPtr(new GTreatyLeave);
}

bool GTreatyLeave::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << TreatyID << OldMemberID;
   return true;
}

bool GTreatyLeave::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> TreatyID >> OldMemberID;
   return true;
}

SDK::GGameEventSPtr GTreatyPeaceSigned::New()
{
   return SDK::GGameEventSPtr(new GTreatyPeaceSigned);
}

bool GTreatyPeaceSigned::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << CountryA << CountryB;
   return true;
}

bool GTreatyPeaceSigned::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> CountryA >> CountryB;
   return true;
}

SDK::GGameEventSPtr GWarDeclarationNotify::New()
{
   return SDK::GGameEventSPtr(new GWarDeclarationNotify);
}

bool GWarDeclarationNotify::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << WarId;
   return true;
}

bool GWarDeclarationNotify::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> WarId;
   return true;
}

GConquerCountry::GConquerCountry()
{
}

SDK::GGameEventSPtr GConquerCountry::New()
{
   return SDK::GGameEventSPtr(new GConquerCountry);
}

bool GConquerCountry::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iConqeredID << m_iConqueringID;
   return true;
}

bool GConquerCountry::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iConqeredID >> m_iConqueringID;
   return true;
}

GEventUpdateWarState::GEventUpdateWarState()
{
}

GEventUpdateWarState::~GEventUpdateWarState()
{
}

SDK::GGameEventSPtr GEventUpdateWarState::New()
{
   return SDK::GGameEventSPtr(new GEventUpdateWarState);
}

bool GEventUpdateWarState::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iWarID << m_bJoinWar << m_bAttacker << m_bWantPeace;
   return true;
}

bool GEventUpdateWarState::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iWarID >> m_bJoinWar >> m_bAttacker >> m_bWantPeace;
   return true;
}

GTreatyDetailsTreatyAdd::GTreatyDetailsTreatyAdd()
{
}

GTreatyDetailsTreatyAdd::~GTreatyDetailsTreatyAdd()
{
}

SDK::GGameEventSPtr GTreatyDetailsTreatyAdd::New()
{
   return SDK::GGameEventSPtr(new GTreatyDetailsTreatyAdd);
}

bool GTreatyDetailsTreatyAdd::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   const GSerializable& l_Treaty = m_Treaty;
   l_Treaty.Serialize(out_Buffer);
   return true;
}

bool GTreatyDetailsTreatyAdd::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   GSerializable& l_Treaty = m_Treaty;
   l_Treaty.Unserialize(in_Buffer);
   return true;
}

SDK::GGameEventSPtr GEventTreatyRefusalDetails::New()
{
   return SDK::GGameEventSPtr(new GEventTreatyRefusalDetails);
}

bool GEventTreatyRefusalDetails::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   m_TreatyRefusalDetails.Serialize(out_Buffer);
   return true;
}

bool GEventTreatyRefusalDetails::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   m_TreatyRefusalDetails.Unserialize(in_Buffer);
   return true;
}

GUpdateTreaty::GUpdateTreaty()
{
   m_iRemovedTreaty = UINT32(-1);
}

SDK::GGameEventSPtr GUpdateTreaty::New()
{
   return SDK::GGameEventSPtr(new GUpdateTreaty);
}

bool GUpdateTreaty::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iRemovedTreaty;
   if(m_iRemovedTreaty == UINT32(-1))
   {
      const GSerializable& l_Treaty = m_ModifiedTreaty;
      l_Treaty.Serialize(out_Buffer);
   }
   return true;
}

bool GUpdateTreaty::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iRemovedTreaty;
   if(m_iRemovedTreaty == UINT32(-1))
   {
      GSerializable& l_Treaty = m_ModifiedTreaty;
      l_Treaty.Unserialize(in_Buffer);
   }
   return true;
}

GUpdateWar::GUpdateWar()
{
   m_iRemovedWar = UINT32(-1);
}

SDK::GGameEventSPtr GUpdateWar::New()
{
   return SDK::GGameEventSPtr(new GUpdateWar);
}

bool GUpdateWar::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iRemovedWar;
   if(m_iRemovedWar == UINT32(-1))
   {
      const GSerializable& l_War = m_ModifiedWar;
      l_War.Serialize(out_Buffer);
   }
   return true;
}

bool GUpdateWar::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iRemovedWar;
   if(m_iRemovedWar == UINT32(-1))
   {
      GSerializable& l_War = m_ModifiedWar;
      l_War.Unserialize(in_Buffer);
   }
   return true;
}
}
}
