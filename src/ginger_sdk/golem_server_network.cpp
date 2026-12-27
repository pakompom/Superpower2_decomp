#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_game_time_sync_packet.h"
#include "golem_thq_client_session.h"
#include "../../SteamSDK/public/steam/steam_api.h"
#include "../../SteamSDK/public/steam/steam_gameserver.h"

namespace
{
   string LobbyIPAddress(uint32 in_iIP)
   {
      string l_sAddress("");
      char l_sOctet[256];
      _itoa_s(static_cast<UINT8>(in_iIP >> 24), l_sOctet, 255, 10);
      l_sAddress += l_sOctet;
      _itoa_s((in_iIP >> 16) & 255, l_sOctet, 255, 10);
      l_sAddress += ".";
      l_sAddress += l_sOctet;
      _itoa_s((in_iIP >> 8) & 255, l_sOctet, 255, 10);
      l_sAddress += ".";
      l_sAddress += l_sOctet;
      const INT32 l_iLastOctet = static_cast<UINT8>(in_iIP);
      _itoa_s(l_iLastOctet, l_sOctet, 255, 10);
      l_sAddress += ".";
      l_sAddress += l_sOctet;
      return l_sAddress;
   }

   class HiddenGameServer : public THQNOEventWrapper
   {
      friend class SDK::GGameServerItf;

      REAL32 m_fLastCallbacks;
      GTimeCounter m_Time;
      CCallResult<HiddenGameServer, LobbyCreated_t> m_LobbyCreated;
      uint64 m_iLobby;
      bool m_bSteamInitialized;
      SDK::GOnlineLobbyData m_Data;
      SDK::GTHQClientSession m_Session;
      SDK::GGameServerItf* m_pServer;

      void UpdateServerGameData();
      char* LobbyText(GString in_sText);
      bool PublishLobbyData();
      void OnLobbyCreated(LobbyCreated_t* in_pResult, bool in_bIOFailure);

   public:
      void Initialize();
      void Shutdown();
      void Publish();
      void Iterate();
      const GSString& PublicIP() const { return m_Data.m_sIP; }

      virtual void OnNetworkConnected();
      virtual void OnNetworkConnectFailed() {}
      virtual void OnNetworkDisconnected(GString) {}
      virtual void OnRegisterSucceeded(UINT64) {}
      virtual void OnRegisterFailed(GString) {}
      virtual void OnSignInSucceeded(UINT64);
      virtual void OnSignInFailed(GString) {}
      virtual void OnGamesUpdated() {}
   };

   static_assert(sizeof(HiddenGameServer) == 256, "HiddenGameServer Win32 layout");

   HiddenGameServer* g_pGameServer;

   void HiddenGameServer::OnNetworkConnected()
   {
      Random::GQuick l_Random;
      l_Random.Seed(rand());
      m_Session.SignIn(GString(l_Random.Random()), GString(l_Random.Random()));
   }

   void HiddenGameServer::OnSignInSucceeded(UINT64)
   {
      m_pServer->RGAPIDirty();
   }

   void HiddenGameServer::Initialize()
   {
      using SDK::GJoshua;
      g_Joshua.Log("Init Steam Api...");
      m_bSteamInitialized = true;
      if(!SteamAPI_Init())
      {
         m_bSteamInitialized = false;
         g_Joshua.Log("cannot init SteamAPI");
      }
      g_Joshua.Log("Steam Api Init Successful");
      m_fLastCallbacks = m_Time.GetTime();
      if(m_bSteamInitialized)
      {
         g_Joshua.Log("Steam Game Server Init");
         SteamGameServer_Init(0, 5556, 5557, 5558, eServerModeAuthentication, "1");
         if(SteamGameServer())
         {
            g_Joshua.Log("Steam Game Server Initted");
            SteamGameServer()->LogOnAnonymous();
         }
         else
            g_Joshua.Log("Steam Game Server not initted");
      }
      m_iLobby = 0;
   }

   void HiddenGameServer::Shutdown()
   {
      using SDK::GJoshua;
      if(m_bSteamInitialized && SteamMatchmaking())
      {
         g_Joshua.Log("leaving Lobby");
         SteamMatchmaking()->LeaveLobby(m_iLobby);
         g_Joshua.Log("Server shutting down");
         SteamGameServer_Shutdown();
         SteamAPI_Shutdown();
      }
   }

   void HiddenGameServer::Iterate()
   {
      using SDK::GJoshua;
      if(m_bSteamInitialized && SteamMatchmaking())
      {
         const REAL32 l_fNow = m_Time.GetTime();
         if(l_fNow - m_fLastCallbacks > 2.f)
         {
            g_Joshua.Log("Running Steam Callbacks");
            SteamAPI_RunCallbacks();
            m_fLastCallbacks = l_fNow;
         }
      }
   }

   void HiddenGameServer::UpdateServerGameData()
   {
      using SDK::GJoshua;
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData()");
      m_Data.m_iPort = g_Joshua.Port();
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting port");
      m_Data.m_bHasPassword = g_Joshua.Server() && g_Joshua.Password() != L"";
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting has password");
      m_Data.m_bOfficial = g_Joshua.IsOfficial();
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting is official");
      m_Data.m_iNumPlayers = m_pServer->CountHumanPlayers();
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting num players");
      m_Data.m_iMaxPlayers = g_Joshua.MaxPlayers();
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting max players");
      m_Data.m_sServerName = g_Joshua.ServerName();
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting server name");
      m_Data.m_sModName = m_pServer->ModName();
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting mod name");
      m_Data.m_sModVersion = g_Joshua.CurrentMod().m_sVersion;
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting mod version");
      m_Data.m_sScenarioName = m_pServer->ScenarioName();
      g_Joshua.Log("HiddenGameServer::UpdateServerGameData() -> Getting scenario name");

      if(m_bSteamInitialized && SteamGameServer())
      {
         const uint32 l_iAddress = SteamGameServer()->GetPublicIP().m_unIPv4;
         m_Data.m_sIP = LobbyIPAddress(l_iAddress);
         g_Joshua.Log("HiddenGameServer::UpdateServerGameData()  IP FOUND :" + m_Data.m_sIP);
      }
      else
      {
         g_Joshua.Log("HiddenGameServer::UpdateServerGameData() IP NOT FOUND");
         m_Data.m_sIP = "0.0.0.0";
      }
   }

   char* HiddenGameServer::LobbyText(GString in_sText)
   {
      const wchar_t* l_pSource = in_sText.c_str();
      const size_t l_iSize = (wcslen(l_pSource) + 1) * sizeof(wchar_t);
      size_t l_iConverted = 0;
      char* l_pText = new char[l_iSize];
      wcstombs_s(&l_iConverted, l_pText, l_iSize, l_pSource, _TRUNCATE);
      return l_pText;
   }

   bool HiddenGameServer::PublishLobbyData()
   {
      using SDK::GJoshua;
      if(!m_bSteamInitialized || !SteamMatchmaking())
         return false;

      char l_sPort[256];
      g_Joshua.Log("Updating lobby info : Port");
      const INT32 l_iPort = m_Data.m_iPort;
      _itoa_s(l_iPort, l_sPort, 255, 10);
      string l_sNumber = l_sPort;
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "port", l_sPort))
         return false;
      char l_sMaxPlayers[256];
      g_Joshua.Log("Updating lobby info : MaxPlayers");
      const INT32 l_iMaxPlayers = m_Data.m_iMaxPlayers;
      _itoa_s(l_iMaxPlayers, l_sMaxPlayers, 255, 10);
      l_sNumber = l_sMaxPlayers;
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "maxPlayers", l_sMaxPlayers))
         return false;
      g_Joshua.Log("Updating lobby info : ModName");
      const char* l_pModName = LobbyText(m_Data.m_sModName);
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "modName", l_pModName))
         return false;
      g_Joshua.Log("Updating lobby info : ModVersion");
      const char* l_pModVersion = LobbyText(m_Data.m_sModVersion);
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "modVersion", l_pModVersion))
         return false;
      char l_sNumPlayers[256];
      g_Joshua.Log("Updating lobby info : NumPlayers");
      _itoa_s(m_Data.m_iNumPlayers, l_sNumPlayers, 255, 10);
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "numPlayers", l_sNumPlayers))
         return false;
      g_Joshua.Log("Updating lobby info : scenarioName");
      const char* l_pScenarioName = LobbyText(m_Data.m_sScenarioName);
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "scenarioName", l_pScenarioName))
         return false;
      g_Joshua.Log("Updating lobby info : ServerName");
      const char* l_pServerName = LobbyText(m_Data.m_sServerName);
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "serverName", l_pServerName))
         return false;
      g_Joshua.Log("Updating lobby info : HasPassword");
      GSString l_sFlag(m_Data.m_bHasPassword ? "true" : "false");
      const char* l_pHasPassword = l_sFlag.c_str();
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "hasPassword", l_pHasPassword))
         return false;
      g_Joshua.Log("Updating lobby info : MapIsOfficial");
      l_sFlag.assign(m_Data.m_bOfficial ? "true" : "false");
      const char* l_pOfficial = l_sFlag.c_str();
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "mapIsOfficial", l_pOfficial))
         return false;
      g_Joshua.Log("Updating lobby info : IpAddress");
      const char* l_pIP = m_Data.m_sIP.c_str();
      if(!SteamMatchmaking()->SetLobbyData(m_iLobby, "ipAddress", l_pIP))
         return false;
      return true;
   }

   void HiddenGameServer::OnLobbyCreated(LobbyCreated_t* in_pResult, bool)
   {
      using SDK::GJoshua;
      g_Joshua.Log("Steam Lobby Created");
      if(in_pResult->m_eResult == k_EResultOK)
      {
         m_iLobby = in_pResult->m_ulSteamIDLobby;
         const GString l_sMessage = L"lobbyId : " + GString(std::to_string(m_iLobby));
         g_Joshua.Log(l_sMessage);
         UpdateServerGameData();
         PublishLobbyData();
      }
   }

   void HiddenGameServer::Publish()
   {
      using SDK::GJoshua;
      if(!m_bSteamInitialized || !SteamMatchmaking())
         return;
      const INT32 l_iDataCount = SteamMatchmaking()->GetLobbyDataCount(m_iLobby);
      const GString l_sDataCount(l_iDataCount);
      if(!l_iDataCount)
      {
         g_Joshua.Log("Creating Steam Lobbies");
         const SteamAPICall_t l_Call = SteamMatchmaking()->CreateLobby(k_ELobbyTypePublic, 32);
         m_LobbyCreated.Set(l_Call, this, &HiddenGameServer::OnLobbyCreated);
      }
      else
      {
         UpdateServerGameData();
         PublishLobbyData();
      }
   }
}

namespace SDK
{
   void ShutdownSteamGameServer()
   {
      if(g_pGameServer)
      {
         g_pGameServer->Shutdown();
         delete g_pGameServer;
         g_pGameServer = NULL;
      }
   }

   GGameServerItf::GGameServerItf()
   {
      if(!g_pGameServer)
      {
         g_pGameServer = new HiddenGameServer;
         g_pGameServer->Initialize();
         g_pGameServer->m_pServer = this;
      }
      m_bRGAPIGameHosted = false;
      m_RGAPI = NULL;
      m_sServerName = L"";
      m_sScenarioName = L"";
      m_sModName = L"";
      m_bPublic = true;
   }

   GGameServerItf::~GGameServerItf()
   {
      ShutdownSteamGameServer();
   }

   GAME_MSG GGameServerItf::Shutdown()
   {
      g_Joshua.Log("GGameServerItf::Shutdown");
      ShutdownSteamGameServer();
      return GAME_OK;
   }

   void GGameServerItf::OnNewPlayerJoined(GPlayer*)
   {
   }

   void GGameServerItf::OnPlayerDisconnect(GPlayer*)
   {
   }

   void GGameServerItf::OnUDPPacketReception(GOBuffer&, const sockaddr_in&)
   {
   }

   void GGameServerItf::ScenarioName(const GString& in_sScenarioName)
   {
      m_sScenarioName = in_sScenarioName;
   }

   const GString& GGameServerItf::ScenarioName() const
   {
      return m_sScenarioName;
   }

   void GGameServerItf::ModName(const GString& in_sName)
   {
      m_sModName = in_sName;
   }

   const GString& GGameServerItf::ModName() const
   {
      return m_sModName;
   }

   unsigned int GGameServerItf::CountHumanPlayers()
   {
      unsigned int l_iCount = 0;
      for(GPlayers::const_iterator i = g_Joshua.m_ActivePlayers.begin();
          i != g_Joshua.m_ActivePlayers.end(); ++i)
         l_iCount += !i->second->AIControlled();
      return l_iCount;
   }

   void GGameServerItf::onRGEvent(unsigned int, RGData::RGData*)
   {
   }

   void GGameServerItf::RGAPIGetData(imap&, smap&)
   {
   }

   bool GGameServerItf::InitRGAPI()
   {
      return true;
   }

   bool GGameServerItf::RGAPIReportServer()
   {
      return true;
   }

   void GGameServerItf::RGAPIDirty()
   {
      if(!g_Joshua.m_bPrivate)
      {
         g_Joshua.Log("publishing game");
         if(g_pGameServer)
            g_pGameServer->Publish();
      }
   }

   void GGameServerItf::RGAPIIterate()
   {
      if(g_pGameServer)
      {
         g_pGameServer->Iterate();
         if(g_pGameServer->m_Data.m_sIP == "0.0.0.0")
         {
            g_Joshua.Log("Ip Not Valid shutting down ");
            Shutdown();
         }
      }
   }

   void GGameServerItf::RGAPIShutDown()
   {
      ShutdownSteamGameServer();
   }

   void GGameServerItf::OnUDPPacketReception(INT8 in_iType, GOBuffer& io_Packet,
                                           const sockaddr_in& in_From)
   {
      switch(in_iType)
      {
      case EUdpPacketType::SDKPacket:
         break;
      case EUdpPacketType::CustomPacket:
         OnUDPPacketReception(io_Packet, in_From);
         return;
      default:
         return;
      }

      UINT32 l_iEventType;
      io_Packet.Peek(reinterpret_cast<INT8*>(&l_iEventType), sizeof(l_iEventType));
      switch(l_iEventType)
      {
      case c_UDPEventConnect:
      {
         INT32 l_iID;
         io_Packet >> l_iEventType;
         io_Packet >> l_iID;
         g_Joshua.m_PlayerListMutex.Lock();
         g_Joshua.m_vReceivedUDPConnect[l_iID] = in_From;
         g_Joshua.m_PlayerListMutex.Unlock();

         GIBuffer l_Reply;
         l_Reply << l_iEventType << c_iAckValue;
         g_Joshua.SendPacketUDP(l_Reply.Data().get(), static_cast<short>(l_Reply.Size()),
                                in_From, EUdpPacketType::SDKPacket);
         break;
      }
      case c_UDPEventGimmeLanGames:
      {
         GIBuffer l_Reply;
         l_Reply << l_iEventType << g_Joshua.ServerName() << ScenarioName() << ModName();
         l_Reply << CountHumanPlayers() << g_Joshua.MaxPlayers();
         l_Reply << g_Joshua.Port() << !g_Joshua.Password().empty() << !g_Joshua.Private() << g_Joshua.IsOfficial();

         sockaddr_in l_Client = in_From;
         l_Client.sin_port = htons(c_iClientDefaultPort);
         g_Joshua.SendPacketUDP(l_Reply.Data().get(), static_cast<short>(l_Reply.Size()),
                                l_Client, EUdpPacketType::SDKPacket);
         break;
      }
      case c_UDPEventTimeSyncRequest:
      {
         GGameTimeSyncRequest l_Request;
         io_Packet >> l_Request;
         g_Joshua.RespondToTimeSync(l_Request, in_From);
         break;
      }
      }
   }
}
