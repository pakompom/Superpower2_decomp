#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_thq_client_session.h"
#include "../../SteamSDK/public/steam/steam_api.h"

namespace
{
   using SDK::GGameClientItf;
   using SDK::GListedServer;
   using SDK::GOnlineLobbyData;

   class HiddenGameClient : public THQNOEventWrapper
   {
      REAL32 m_fLastRequest;
      GTimeCounter m_Time;
      CCallResult<HiddenGameClient, LobbyMatchList_t> m_LobbyList;
      map<CSteamID, GOnlineLobbyData> m_SteamLobbies;
      bool m_bSteamInitialized;
      SDK::GTHQClientSession m_Session;
      map<CSteamID, GOnlineLobbyData> m_OnlineLobbies;
      GGameClientItf* m_pClient;
      bool* m_pRegisterPending;
      bool* m_pLoggedIn;
      bool* m_pListComplete;
      bool* m_pListAvailable;
      bool* m_pConnected;
      const GString* m_pUserName;
      const GString* m_pPassword;
      const GString* m_pEmail;

      GOnlineLobbyData ReadLobby(CSteamID in_Lobby) const;
      void NotifyNewServer(const GOnlineLobbyData& in_Data);
      void OnLobbyList(LobbyMatchList_t* in_pResult, bool in_bFailed);

   public:
      void Initialize(GGameClientItf* in_pClient, bool& io_bRegisterPending, bool& io_bLoggedIn,
                      bool& io_bListComplete, bool& io_bListAvailable, bool& io_bConnected,
                      const GString& in_sUserName, const GString& in_sPassword, const GString& in_sEmail);
      void Shutdown();
      void Connect();
      void Disconnect();
      void SignIn(const GString& in_sName, const GString& in_sPassword);
      void RegisterAccount(const GString& in_sName, const GString& in_sPassword, const GString& in_sEmail);
      void TickSteam();

      virtual void OnNetworkConnected();
      virtual void OnNetworkConnectFailed();
      virtual void OnNetworkDisconnected(GString);
      virtual void OnRegisterSucceeded(UINT64);
      virtual void OnRegisterFailed(GString in_sError);
      virtual void OnSignInSucceeded(UINT64);
      virtual void OnSignInFailed(GString in_sError);
      virtual void OnGamesUpdated();
   };

   static_assert(sizeof(HiddenGameClient) == 160, "HiddenGameClient Win32 layout");

   HiddenGameClient* g_pGameClient;

   void HiddenGameClient::Initialize(GGameClientItf* in_pClient, bool& io_bRegisterPending,
                                     bool& io_bLoggedIn, bool& io_bListComplete,
                                     bool& io_bListAvailable, bool& io_bConnected,
                                     const GString& in_sUserName, const GString& in_sPassword,
                                     const GString& in_sEmail)
   {
      if(!SteamAPI_Init())
      {
         m_bSteamInitialized = false;
         g_Joshua.Log("SteamAPI cannot init");
      }
      else
         m_bSteamInitialized = true;
      m_fLastRequest = m_Time.GetTime();
      m_pClient = in_pClient;
      m_pRegisterPending = &io_bRegisterPending;
      m_pLoggedIn = &io_bLoggedIn;
      m_pListComplete = &io_bListComplete;
      m_pListAvailable = &io_bListAvailable;
      m_pConnected = &io_bConnected;
      m_pUserName = &in_sUserName;
      m_pPassword = &in_sPassword;
      m_pEmail = &in_sEmail;
   }

   void HiddenGameClient::Shutdown()
   {
      if(m_bSteamInitialized)
         SteamAPI_Shutdown();
   }

   void HiddenGameClient::Connect()
   {
      m_Session.Connect();
   }

   void HiddenGameClient::Disconnect()
   {
      m_Session.Disconnect();
   }

   void HiddenGameClient::SignIn(const GString& in_sName, const GString& in_sPassword)
   {
      m_Session.SignIn(in_sName, in_sPassword);
   }

   void HiddenGameClient::RegisterAccount(const GString& in_sName, const GString& in_sPassword,
                                          const GString& in_sEmail)
   {
      m_Session.RegisterAccount(in_sName, in_sName, in_sPassword, in_sEmail);
   }

   void HiddenGameClient::OnNetworkConnected()
   {
      *m_pConnected = true;
      if(*m_pRegisterPending)
         RegisterAccount(*m_pUserName, *m_pPassword, *m_pEmail);
      else
         SignIn(*m_pUserName, *m_pPassword);
   }

   void HiddenGameClient::OnNetworkConnectFailed()
   {
   }

   void HiddenGameClient::OnNetworkDisconnected(GString)
   {
   }

   void HiddenGameClient::OnRegisterSucceeded(UINT64)
   {
      *m_pRegisterPending = false;
      GString l_sEmpty("");
      m_pClient->OnRGAPIRegisterCompleted(true, l_sEmpty);
   }

   void HiddenGameClient::OnRegisterFailed(GString in_sError)
   {
      *m_pRegisterPending = false;
      m_pClient->OnRGAPIRegisterCompleted(false, in_sError);
   }

   void HiddenGameClient::OnSignInSucceeded(UINT64)
   {
      *m_pLoggedIn = true;
      GString l_sEmpty("");
      m_pClient->OnRGAPILoginCompleted(true, l_sEmpty);
   }

   void HiddenGameClient::OnSignInFailed(GString in_sError)
   {
      m_pClient->OnRGAPILoginCompleted(false, in_sError);
   }

   void HiddenGameClient::OnGamesUpdated()
   {
      map<GTHQID, GOnlineLobbyData> l_Lobbies = m_Session.Lobbies();
      for(map<GTHQID, GOnlineLobbyData>::const_iterator i = l_Lobbies.begin(); i != l_Lobbies.end(); ++i)
      {
         if(!i->second.m_sIP.empty())
            NotifyNewServer(i->second);
      }
   }

   GOnlineLobbyData HiddenGameClient::ReadLobby(CSteamID in_Lobby) const
   {
      GOnlineLobbyData l_Data;
      if(m_bSteamInitialized && SteamMatchmaking())
      {
         GString l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "port");
         if(l_sValue != "")
            l_Data.m_iPort = std::stoi(l_sValue);
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "maxPlayers");
         if(l_sValue != "")
            l_Data.m_iMaxPlayers = std::stoi(l_sValue);
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "ipAddress");
         {
            const GSString l_sIP = l_sValue.operator GSString();
            l_Data.m_sIP = l_sIP;
         }
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "modName");
         l_Data.m_sModName = l_sValue;
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "modVersion");
         l_Data.m_sModVersion = l_sValue;
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "numPlayers");
         if(l_sValue != "")
            l_Data.m_iNumPlayers = std::stoi(l_sValue);
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "scenarioName");
         l_Data.m_sScenarioName = l_sValue;
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "serverName");
         l_Data.m_sServerName = l_sValue;
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "hasPassword");
         l_Data.m_bHasPassword = l_sValue == "true" ? true : false;
         l_sValue = SteamMatchmaking()->GetLobbyData(in_Lobby, "mapIsOfficial");
         l_Data.m_bOfficial = l_sValue == "true" ? true : false;
         char l_sMemberCount[255];
         const INT32 l_iMemberCount = SteamMatchmaking()->GetNumLobbyMembers(in_Lobby);
         _itoa_s(l_iMemberCount, l_sMemberCount, sizeof(l_sMemberCount), 10);
         l_sValue = l_sMemberCount;
      }
      return l_Data;
   }

   void HiddenGameClient::NotifyNewServer(const GOnlineLobbyData& in_Data)
   {
      sockaddr_in l_Address = { 0 };
      l_Address.sin_family = AF_INET;
      l_Address.sin_addr.s_addr = inet_addr(in_Data.m_sIP.c_str());
      l_Address.sin_port = static_cast<UINT16>(in_Data.m_iPort);
      if(!l_Address.sin_port)
         return;

      GListedServer l_Server;
      l_Server.m_bHasPassword = in_Data.m_bHasPassword;
      l_Server.m_iMaxPlayers = in_Data.m_iMaxPlayers;
      l_Server.m_iNbPlayers = in_Data.m_iNumPlayers;
      l_Server.m_iServerPort = l_Address.sin_port;
      l_Server.m_bPublic = true;
      memcpy(&l_Server.m_ServerAdress, &l_Address, sizeof(l_Address));
      l_Server.m_sModName = in_Data.m_sModName;
      l_Server.m_sScenarioName = in_Data.m_sScenarioName;
      l_Server.m_sServerName = in_Data.m_sServerName;
      l_Server.m_bOfficial = in_Data.m_bOfficial;
      vector<string> l_IPs;
      l_IPs.push_back(GSString(in_Data.m_sIP).c_str());
      l_Server.m_ips = l_IPs;
      if(!in_Data.m_sIP.empty())
         m_pClient->OnNewServerListed(false, l_Server);
      *m_pListComplete = true;
      *m_pListAvailable = false;
   }

   void HiddenGameClient::OnLobbyList(LobbyMatchList_t* in_pResult, bool in_bFailed)
   {
      if(m_bSteamInitialized && SteamMatchmaking() && !in_bFailed && in_pResult)
      {
         const INT32 l_iCount = in_pResult->m_nLobbiesMatching;
         m_SteamLobbies.clear();
         if(l_iCount)
         {
            for(INT32 i = 0; i < l_iCount; ++i)
            {
               CSteamID l_Lobby = SteamMatchmaking()->GetLobbyByIndex(i);
               GOnlineLobbyData l_Data = ReadLobby(l_Lobby);
               m_SteamLobbies[l_Lobby] = l_Data;
               NotifyNewServer(l_Data);
            }
         }
      }
   }

   void HiddenGameClient::TickSteam()
   {
      if(!m_bSteamInitialized || !SteamMatchmaking())
         return;
      const REAL32 l_fNow = m_Time.GetTime();
      if(l_fNow - m_fLastRequest > 10.f)
      {
         SteamMatchmaking()->AddRequestLobbyListDistanceFilter(k_ELobbyDistanceFilterWorldwide);
         const SteamAPICall_t l_Call = SteamMatchmaking()->RequestLobbyList();
         m_LobbyList.Set(l_Call, this, &HiddenGameClient::OnLobbyList);
         m_fLastRequest = l_fNow;
      }
   }
}

namespace SDK
{
   GGameClientItf::GGameClientItf()
   {
      m_iId = -1;
      m_bGameSpyAvailable = false;
      m_bGameSpyComplete = true;
      m_RGAPIConnected = false;
      m_RGAPILoggedIn = false;
      m_RGAPIIsInRegisterProcess = false;
      if(!g_pGameClient)
      {
         g_pGameClient = new HiddenGameClient;
         g_pGameClient->Initialize(this, m_RGAPIIsInRegisterProcess, m_RGAPILoggedIn,
                                   m_bGameSpyComplete, m_bGameSpyAvailable, m_RGAPIConnected,
                                   m_sPlayerName, m_sRGAPIPassword, m_sRGAPIEmail);
      }
   }

   GGameClientItf::~GGameClientItf()
   {
      RGAPIDisconnect();
      if(g_pGameClient)
      {
         g_pGameClient->Shutdown();
         delete g_pGameClient;
         g_pGameClient = NULL;
      }
   }

   bool GGameClientItf::InitRGAPI()
   {
      g_pGameClient->Connect();
      return true;
   }

   void GGameClientItf::RGAPIDisconnect()
   {
      if(g_pGameClient)
         g_pGameClient->Disconnect();
      m_RGAPIConnected = false;
      m_RGAPILoggedIn = false;
   }

   void GGameClientItf::RGAPILogin(const GString& in_sName, const GString& in_sPassword)
   {
      m_sPlayerName = in_sName;
      m_sRGAPIPassword = in_sPassword;
      if(!m_RGAPIConnected)
      {
         m_RGAPIIsInRegisterProcess = false;
         InitRGAPI();
      }
      else
         g_pGameClient->SignIn(in_sName, in_sPassword);
   }

   void GGameClientItf::RAGPIRegisterAccount(const GString& in_sName, const GString& in_sPassword,
                                            const GString& in_sEmail)
   {
      m_sPlayerName = in_sName;
      m_sRGAPIPassword = in_sPassword;
      m_sRGAPIEmail = in_sEmail;
      if(!m_RGAPIConnected)
      {
         m_RGAPIIsInRegisterProcess = true;
         InitRGAPI();
      }
      else
         g_pGameClient->RegisterAccount(in_sName, in_sPassword, in_sEmail);
   }

   void GGameClientItf::RGAPIIterate()
   {
      if(g_pGameClient)
         g_pGameClient->TickSteam();
   }
}
