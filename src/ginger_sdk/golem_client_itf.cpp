#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_game_time_sync_packet.h"

namespace SDK
{
   void GGameClientItf::Id(INT32 in_iID)
   {
      m_iId = in_iID;
      if(m_sPlayerName.empty())
         m_sPlayerName = L"Player " + GString(in_iID);
      m_bGameSpyAvailable = false;
      m_bGameSpyComplete = true;
   }

   bool GGameClientItf::AddDBRequestResultHandler(INT32 in_iID,
                                                 CALLBACK_HANDLER_bool_rGDBQRH in_pFunction,
                                                 void* in_pInstance)
   {
      SQueryHandler l_Handler;
      l_Handler.m_func = in_pFunction;
      l_Handler.m_instance = in_pInstance;
      m_queryHandlers[in_iID] = l_Handler;
      return true;
   }

   bool GGameClientItf::CallDBRequestResultHandler(Event::GEventDBQueryResult::GDBQueryResultHolder& in_Result)
   {
      stdext::hash_map<INT32, SQueryHandler>::iterator l_It = m_queryHandlers.find(in_Result.QueryID());
      if(l_It == m_queryHandlers.end())
         return false;
      GCallbackHandlerItf* l_pInstance = static_cast<GCallbackHandlerItf*>(l_It->second.m_instance);
      (l_pInstance->*l_It->second.m_func)(in_Result);
      m_queryHandlers.erase(l_It);
      return true;
   }

   void GGameClientItf::GetLocalServerListAsync()
   {
      sockaddr_in l_BroadcastAddress;
      l_BroadcastAddress.sin_family = AF_INET;
      l_BroadcastAddress.sin_port = htons(c_iServerDefaultPort);
      l_BroadcastAddress.sin_addr.s_addr = INADDR_BROADCAST;
      g_Joshua.SendPacketUDP(&c_UDPEventGimmeLanGames, sizeof(c_UDPEventGimmeLanGames),
                             l_BroadcastAddress, EUdpPacketType::SDKPacket);
   }

   void GGameClientItf::OnUDPPacketReception(INT8 in_iType, GOBuffer& io_Packet,
                                           const sockaddr_in& in_From)
   {
      if(in_iType == EUdpPacketType::SDKPacket)
      {
         UINT32 l_iEventType;
         io_Packet.Peek(reinterpret_cast<INT8*>(&l_iEventType), sizeof(l_iEventType));
         switch(l_iEventType)
         {
         case c_UDPEventConnect:
         {
            UINT32 l_iAcknowledgement;
            io_Packet >> l_iEventType;
            io_Packet >> l_iAcknowledgement;
            if(l_iAcknowledgement == c_iAckValue)
               g_Joshua.m_bWaitingServerAck = false;
            break;
         }
         case c_UDPEventGimmeLanGames:
         {
            GListedServer l_Server;
            io_Packet >> l_iEventType;
            io_Packet >> l_Server.m_sServerName >> l_Server.m_sScenarioName >> l_Server.m_sModName;
            io_Packet >> l_Server.m_iNbPlayers >> l_Server.m_iMaxPlayers >> l_Server.m_iServerPort;
            io_Packet >> l_Server.m_bHasPassword >> l_Server.m_bPublic;
            if(io_Packet.Remaining())
               io_Packet >> l_Server.m_bOfficial;
            else
               l_Server.m_bOfficial = false;
            memcpy(&l_Server.m_ServerAdress, &in_From, sizeof(l_Server.m_ServerAdress));
            l_Server.m_iPingTime = 0;
            if(l_Server.m_iMaxPlayers != 1)
               OnNewServerListed(true, l_Server);
            break;
         }
         case c_UDPEventTimeSyncResponse:
         {
            GGameTimeSyncResponse l_Response;
            io_Packet >> l_Response;
            g_Joshua.ReceiveTimeSync(l_Response);
            break;
         }
         case c_UDPEventTimeSyncTimeChange:
         {
            GGameTimeSyncTimeChange l_Change;
            io_Packet >> l_Change;
            g_Joshua.ReceiveTimeChange(l_Change);
            break;
         }
         case c_UDPEventTimeSyncSpeedChange:
         {
            GGameTimeSyncSpeedChange l_Change;
            io_Packet >> l_Change;
            g_Joshua.ReceiveSpeedChange(l_Change);
            break;
         }
         }
      }
      else if(in_iType == EUdpPacketType::CustomPacket)
         OnUDPPacketReception(io_Packet, in_From);
   }

   void GGameClientItf::OnChatMessage(INT32 in_iFromID, const GString& in_sMessage, bool in_bPrivate)
   {
      if(g_Joshua.Console())
      {
         if(!in_bPrivate)
            g_Joshua.Console()->Printf(L"CHAT: %s > %s", GString(in_iFromID).c_str(), in_sMessage.c_str());
         else
            g_Joshua.Console()->Printf(L"PRIVATE CHAT: %s > %s", GString(in_iFromID).c_str(), in_sMessage.c_str());
      }
   }

   void GGameClientItf::OnUDPPacketReception(GOBuffer&, const sockaddr_in&)
   {
   }

   void GGameClientItf::OnConnectedToServer(INT32)
   {
   }

   void GGameClientItf::OnServerDisconnected(ConnectionLostReason::Enum)
   {
   }

   void GGameClientItf::OnConnectionError(ConnectionLostReason::Enum)
   {
   }

   void GGameClientItf::OnNewServerListed(bool, const GListedServer&)
   {
   }

   void GGameClientItf::OnGlobalHotkey(const GUI::GEventData&)
   {
   }

   void GGameClientItf::OnRGAPILoginCompleted(bool, const GString&)
   {
   }

   void GGameClientItf::OnRGAPIRegisterCompleted(bool, const GString&)
   {
   }

   void GGameClientItf::onRGEvent(unsigned int, RGData::RGData*)
   {
   }

   void GGameClientItf::onRGAPIGameHostedEvent(RGData::RoomGameHosted*)
   {
   }

   void GGameClientItf::onRGAPIGameDataUpdatedEvent(RGData::GameDataUpdated*)
   {
   }

   void GGameClientItf::GetRGAPIServerListAsync()
   {
   }

   bool GGameClientItf::RGAPIPlayerIsLoggedIn()
   {
      return m_RGAPILoggedIn;
   }

   void GGameClientItf::InitLanguage()
   {
   }

   GClientAI::GClientAI()
   {
   }

   GClientAI::~GClientAI()
   {
   }

   GAME_MSG GClientAI::Initialize()
   {
      return GAME_OK;
   }

   GAME_MSG GClientAI::Iterate(void*)
   {
      PopAndCall(m_iId);
      return GAME_OK;
   }

   GAME_MSG GClientAI::Shutdown()
   {
      return GAME_OK;
   }
}
