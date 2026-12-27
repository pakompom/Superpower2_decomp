#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GSendAvailableCountries::GSendAvailableCountries()
{
}

GSendAvailableCountries::~GSendAvailableCountries()
{
}

SDK::GGameEventSPtr GSendAvailableCountries::New()
{
   return SDK::GGameEventSPtr(new GSendAvailableCountries);
}

void GSendAvailableCountries::AvailableCountries(vector<UINT16> in_vIDs)
{
   m_vIDs = in_vIDs;
}

vector<UINT16> GSendAvailableCountries::AvailableCountries()
{
   return m_vIDs;
}

bool GSendAvailableCountries::Serialize(GIBuffer& io_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Obj))
      return false;

   io_Obj << (INT32)m_vIDs.size();
   for(UINT32 i = 0; i < m_vIDs.size(); ++i)
      io_Obj << m_vIDs[i];
   return true;
}

bool GSendAvailableCountries::Unserialize(GOBuffer& io_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(io_Obj))
      return false;

   INT32 l_vIDsSize;
   io_Obj >> l_vIDsSize;
   for(INT32 i = 0; i < l_vIDsSize; ++i)
   {
      UINT16 l_iCountryID;
      io_Obj >> l_iCountryID;
      m_vIDs.push_back(l_iCountryID);
   }
   return true;
}

bool GGetRegionsCharacteristic::Serialize(GIBuffer& io_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Obj))
      return false;

   io_Obj << SelectedCountry << Characteristic;
   return true;
}

bool GGetRegionsCharacteristic::Unserialize(GOBuffer& io_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(io_Obj))
      return false;

   io_Obj >> SelectedCountry >> Characteristic;
   return true;
}

bool GGetRegionsCharacteristicResult::Serialize(GIBuffer& io_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Obj))
      return false;

   io_Obj << Characteristic;
   io_Obj << Results;
   io_Obj << m_vAdditionalResults;
   return true;
}

bool GGetRegionsCharacteristicResult::Unserialize(GOBuffer& io_Obj)
{
   if(SDK::Event::GGameEvent::Unserialize(io_Obj))
   {
      io_Obj >> Characteristic;
      Results.clear();
      io_Obj >> Results;
      io_Obj >> m_vAdditionalResults;
   }
   return false;
}

GSetPlayerInfo::GSetPlayerInfo()
{
   m_PlayerInfo.ClientID = -1;
   m_PlayerInfo.CountryID = -1;
   m_PlayerInfo.PlayerName = "";
   m_PlayerInfo.PlayerStatus = SDK::PLAYER_STATUS_IDLE;
   m_PlayerInfo.PartyID = -1;
}

SDK::GGameEventSPtr GSetPlayerInfo::New()
{
   return SDK::GGameEventSPtr(new GSetPlayerInfo);
}

bool GSetPlayerInfo::Serialize(GIBuffer& io_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Obj))
      return false;

   io_Obj << m_PlayerInfo.ClientID << m_PlayerInfo.PlayerName << m_PlayerInfo.CountryID
          << m_PlayerInfo.PlayerStatus << m_PlayerInfo.PartyID;
   return true;
}

bool GSetPlayerInfo::Unserialize(GOBuffer& io_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(io_Obj))
      return false;

   io_Obj >> m_PlayerInfo.ClientID >> m_PlayerInfo.PlayerName >> m_PlayerInfo.CountryID
          >> m_PlayerInfo.PlayerStatus >> m_PlayerInfo.PartyID;
   return true;
}

INT32 GGetPlayersList::AdminPlayerID()
{
   return m_iPlayerAdminID;
}

bool GGetPlayersList::Serialize(GIBuffer& io_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Obj))
      return false;

   io_Obj << m_iPlayerAdminID;
   io_Obj << (INT32)PlayersList.size();
   for(vector<Player>::const_iterator i = PlayersList.begin(); i < PlayersList.end(); ++i)
      io_Obj << i->ClientID << i->PlayerName << i->CountryID << i->PlayerStatus;
   return true;
}

bool GGetPlayersList::Unserialize(GOBuffer& io_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(io_Obj))
      return false;

   io_Obj >> m_iPlayerAdminID;
   INT32 listSize;
   io_Obj >> listSize;
   for(INT32 i = 0; i < listSize; ++i)
   {
      Player p;
      io_Obj >> p.ClientID >> p.PlayerName >> p.CountryID >> p.PlayerStatus;
      PlayersList.push_back(p);
   }
   return true;
}
}
}
