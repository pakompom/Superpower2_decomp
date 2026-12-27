#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GRequestMilitaryStatusChange::GRequestMilitaryStatusChange()
{
}

SDK::GGameEventSPtr GRequestMilitaryStatusChange::New()
{
   return SDK::GGameEventSPtr(new GRequestMilitaryStatusChange);
}

bool GRequestMilitaryStatusChange::Serialize(GIBuffer& io_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Obj))
      return false;

   io_Obj << m_eNewStatus << (UINT32)m_vGroupIDs.size();
   for(UINT32 i = 0; i < m_vGroupIDs.size(); ++i)
      io_Obj << m_vGroupIDs[i];

   return true;
}

bool GRequestMilitaryStatusChange::Unserialize(GOBuffer& io_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(io_Obj))
      return false;

   UINT32 l_iNbGroups;
   io_Obj >> m_eNewStatus >> l_iNbGroups;
   m_vGroupIDs.resize(l_iNbGroups);
   for(UINT32 i = 0; i < l_iNbGroups; ++i)
      io_Obj >> m_vGroupIDs[i];

   return true;
}

SDK::GGameEventSPtr GRefuseMilitaryAction::New()
{
   return SDK::GGameEventSPtr(new GRefuseMilitaryAction);
}

bool GRefuseMilitaryAction::Serialize(GIBuffer& io_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Buffer))
      return false;

   io_Buffer << (UINT32)m_vRefusedMoves.size();
   for(UINT32 i = 0; i < m_vRefusedMoves.size(); ++i)
      io_Buffer << m_vRefusedMoves[i].first << m_vRefusedMoves[i].second;

   return true;
}

bool GRefuseMilitaryAction::Unserialize(GOBuffer& io_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(io_Buffer))
      return false;

   UINT32 l_iNbRefusedMoves;
   io_Buffer >> l_iNbRefusedMoves;
   m_vRefusedMoves.resize(l_iNbRefusedMoves);
   for(UINT32 i = 0; i < l_iNbRefusedMoves; ++i)
      io_Buffer >> m_vRefusedMoves[i].first >> m_vRefusedMoves[i].second;

   return true;
}
}
}
