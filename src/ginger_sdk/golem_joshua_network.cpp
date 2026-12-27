#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "../includes/Hector/golem_float.h"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_game_time_sync_packet.h"
#include <nb30.h>

namespace
{
   bool g_bAcceptThreadReady;
   UINT32 g_iClientsConnecting;
   const UINT32 c_iNbPingSamples = 8;
   REAL64 g_fPingSamples[c_iNbPingSamples];
   UINT32 g_iPingSample;

   void GetMacAddress(GString& out_sAddress)
   {
      NCB l_Request;
      LANA_ENUM l_Adapters;
      memset(&l_Request, 0, sizeof(l_Request));
      l_Request.ncb_command = NCBENUM;
      l_Request.ncb_buffer = reinterpret_cast<UCHAR*>(&l_Adapters);
      l_Request.ncb_length = sizeof(l_Adapters);
      Netbios(&l_Request);

      for(INT32 i = 0; i < l_Adapters.length; ++i)
      {
         memset(&l_Request, 0, sizeof(l_Request));
         l_Request.ncb_command = NCBRESET;
         l_Request.ncb_lana_num = l_Adapters.lana[i];
         Netbios(&l_Request);

         UCHAR l_Status[600];
         memset(&l_Request, 0, sizeof(l_Request));
         l_Request.ncb_lana_num = l_Adapters.lana[i];
         strcpy(reinterpret_cast<char*>(l_Request.ncb_callname), "*               ");
         l_Request.ncb_command = NCBASTAT;
         l_Request.ncb_buffer = l_Status;
         l_Request.ncb_length = sizeof(l_Status);
         if(!Netbios(&l_Request))
         {
            char l_sAddress[1024];
            sprintf(l_sAddress, "%02x%02x%02x%02x%02x%02x",
                    l_Status[0], l_Status[1], l_Status[2], l_Status[3],
                    l_Status[4], l_Status[5]);
            const GString l_Address(l_sAddress);
            out_sAddress = l_Address;
            return;
         }
      }
   }
}

namespace SDK
{
   bool GJoshua::Connected()
   {
      return m_bConnectedToServer;
   }

   bool GJoshua::Connecting()
   {
      return m_bAsyncConnect || m_bJustConnected;
   }

   void GJoshua::SpawnedServer(bool in_bSpawnedServer)
   {
      m_bSpawnedServer = in_bSpawnedServer;
   }

   EJOSHUA_MSG GJoshua::SpawnServer(GString in_sServerName, GString in_sPassword,
                                    UINT32 in_iMaxPlayers, UINT32 in_iTimeLimit, UINT32 in_iPort,
                                    bool in_bPrivate, bool in_bDedicated, GString in_sModCommandLine)
   {
      if(m_SpawnedServerHandle)
         return JOSHUA_SERVER_ALREADY_RUNNING;

      GString l_sExecutable("joshua.exe -server ");
      GString l_sArguments = L"-servername \"" + in_sServerName + L"\"";
      if(!in_sPassword.empty())
         l_sArguments += L" -password \"" + in_sPassword + L"\"";
      l_sArguments += L" -maxplayers " + GString(in_iMaxPlayers);
      l_sArguments += L" -timelimit " + GString(in_iTimeLimit);
      l_sArguments += L" -port " + GString(in_iPort);
      if(in_bPrivate)
         l_sArguments += L" -private";
      if(!in_bDedicated)
         l_sArguments += L" -dependant";
      if(!in_sModCommandLine.empty())
         l_sArguments += GString(L" ") + in_sModCommandLine;

      const string l_sCommand = static_cast<string>(l_sExecutable + l_sArguments);
      STARTUPINFOA l_StartupInfo = {};
      l_StartupInfo.cb = sizeof(l_StartupInfo);
      PROCESS_INFORMATION l_ProcessInfo;
      CHAR l_sCommandLine[2 * MAX_PATH];
      l_sCommandLine[0] = 0;
      memcpy(l_sCommandLine, l_sCommand.c_str(), MAX_PATH);
      CHAR l_sCurrentDirectory[MAX_PATH];
      GetCurrentDirectoryA(MAX_PATH, l_sCurrentDirectory);
      const BOOL l_bCreated = CreateProcessA(NULL, l_sCommandLine, NULL, NULL, FALSE, 0, NULL,
                                             l_sCurrentDirectory, &l_StartupInfo, &l_ProcessInfo);
      if(l_bCreated == FALSE)
      {
         m_SpawnedServerHandle = NULL;
         const UINT32 l_iError = GetLastError();
         Log(GString("Server spawn error : ") + GString(l_iError));
         return JOSHUA_SPAWN_SERVER_ERROR;
      }

      m_SpawnedServerHandle = l_ProcessInfo.hProcess;
      if(!in_bDedicated)
         m_bSpawnedServer = true;
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::KillServer()
   {
      Log("Killing spawned server");
      if(m_bSpawnedServer)
      {
         HANDLE l_Mutex = OpenMutexW(MUTEX_ALL_ACCESS, FALSE, SPAWNED_SERVER_MUTEX_NAME);
         if(l_Mutex)
         {
            CloseHandle(l_Mutex);
            if(TerminateProcess(m_SpawnedServerHandle, 0))
            {
               Log("TerminateProcess");
               for(l_Mutex = OpenMutexW(MUTEX_ALL_ACCESS, FALSE, SPAWNED_SERVER_MUTEX_NAME);
                   l_Mutex;
                   l_Mutex = OpenMutexW(MUTEX_ALL_ACCESS, FALSE, SPAWNED_SERVER_MUTEX_NAME))
               {
                  CloseHandle(l_Mutex);
                  Log("WaitingOnMutexDestruction");
                  Sleep(20);
               }
            }
            else
               Log("Unable to TerminateProcess");
         }
         else
            Log("Server already killed");

         m_bSpawnedServer = false;
         m_SpawnedServerHandle = NULL;
         return JOSHUA_OK;
      }
      return JOSHUA_ERROR;
   }

   INT32 GJoshua::MaxPlayers() const
   {
      return m_iMaxPlayers;
   }

   void GJoshua::MaxPlayers(INT32 in_iMaxPlayers)
   {
      m_iMaxPlayers = static_cast<INT16>(in_iMaxPlayers);
      if(m_pServer)
         m_pServer->RGAPIDirty();
   }

   const GString& GJoshua::ServerName() const
   {
      return m_sServerName;
   }

   void GJoshua::ServerName(const GString& in_sName)
   {
      m_sServerName = in_sName;
      if(m_pServer)
         m_pServer->RGAPIDirty();
   }

   const GString& GJoshua::Password() const
   {
      return m_sPassword;
   }

   void GJoshua::Password(const GString& in_sPassword)
   {
      m_sPassword = in_sPassword;
      if(m_pServer)
         m_pServer->RGAPIDirty();
   }

   INT32 GJoshua::TimeLimit() const
   {
      return m_iTimeLimit;
   }

   void GJoshua::TimeLimit(INT32 in_iTimeLimit)
   {
      m_iTimeLimit = in_iTimeLimit;
      if(m_pServer)
         m_pServer->RGAPIDirty();
   }

   INT32 GJoshua::MinPing() const
   {
      return m_iMinPing;
   }

   void GJoshua::MinPing(INT32 in_iMinPing)
   {
      m_iMinPing = in_iMinPing;
   }

   bool GJoshua::Private() const
   {
      return m_bPrivate;
   }

   void GJoshua::Private(bool in_bPrivate)
   {
      if(m_bRunningAsServer)
      {
         if(in_bPrivate)
         {
            if(!m_bPrivate)
               m_pServer->RGAPIShutDown();
         }
         else if(m_bPrivate)
            m_pServer->RGAPIDirty();
      }
      m_bPrivate = in_bPrivate;
   }

   bool GJoshua::Dependant() const
   {
      return m_bDependant;
   }

   void GJoshua::Dependant(bool in_bDependant)
   {
      m_bDependant = in_bDependant;
   }

   const GString& GJoshua::ModCommandLine() const
   {
      return m_sModCommandLine;
   }

   INT32 GJoshua::Port() const
   {
      return m_iListenPort;
   }

   void GJoshua::Port(INT32 in_iPort)
   {
      m_iListenPort = in_iPort;
   }

   bool GJoshua::Connect(const GString& in_sIP, const GString& in_sPort, const GString&,
                        bool in_bAsynchronous, const vector<string>& in_vsPublicAndLocalIPs)
   {
      if(m_bConnectedToServer == true)
      {
         Log(L"Already connected to a server... ignoring request", MSGTYPE_WARNING);
         return true;
      }
      if(m_bAsyncConnect == true || m_bJustConnected == true)
      {
         Log(L"Already trying a to connect to a server... ignoring request", MSGTYPE_WARNING);
         return true;
      }

      m_sServerIP = in_sIP;
      m_vsPublicAndLocalIPs = in_vsPublicAndLocalIPs;
      m_iPublicAndLocalIPs_currentIndex = 0;
      const string l_sPort = GSString(in_sPort);
      m_iServerPort = static_cast<INT16>(atoi(l_sPort.c_str()));
      if(in_bAsynchronous)
      {
         m_bAsyncConnect = true;
         m_ConnectionQueue.Increment();
         return true;
      }

      const bool l_bConnected = ConnectToServer();
      NotifyConnectionToClient(l_bConnected);
      return l_bConnected;
   }

   unsigned long __stdcall GJoshua::ConnectAsynchronously(void* in_pJoshua)
   {
      GJoshua* l_pJoshua = static_cast<GJoshua*>(in_pJoshua);
      for(;;)
      {
         l_pJoshua->m_ConnectionQueue.WaitAndDecrement();
         l_pJoshua->ConnectToServer();
         l_pJoshua->m_RaiseEventMutex.Lock();
         if(l_pJoshua->m_bCancelConnect)
         {
            l_pJoshua->m_NetworkTool.Close();
            l_pJoshua->m_bConnectedToServer = false;
            l_pJoshua->m_pClient->Id(-1);
         }
         else
         {
            l_pJoshua->m_bJustConnected = true;
         }
         l_pJoshua->m_bAsyncConnect = false;
         l_pJoshua->m_bCancelConnect = false;
         l_pJoshua->m_RaiseEventMutex.Unlock();
      }
   }

   void GJoshua::NotifyConnectionToClient(bool in_bConnected)
   {
      if(in_bConnected)
      {
         m_iThreadReceiveMsgFromServer = Util::StartThread(ReceiveNetworkMessagesFromServer, NULL);
         Util::Sleep(0.1);
         m_bSyncResetPing = true;
         m_pClient->OnConnectedToServer(m_pClient->Id());
      }
      else
      {
         m_pClient->OnConnectionError(m_eLastConnectionError);
      }
      g_Joshua.m_eLastConnectionError = ConnectionLostReason::TotalReason;
   }

   bool GJoshua::Disconnect()
   {
      if(m_pClient)
         m_pClient->RGAPIDisconnect();

      m_RaiseEventMutex.Lock();
      if(m_bAsyncConnect)
         m_bCancelConnect = true;
      if(m_bConnectedToServer)
      {
         SendDisconnectionToServer(m_pClient->Id());
         Sleep(100);
         m_NetworkTool.Close();
         m_bConnectedToServer = false;
         m_pClient->Id(-1);
      }
      if(m_bSpawnedServer)
         KillServer();
      m_RaiseEventMutex.Unlock();

      while(m_iThreadReceiveMsgFromServer)
         Sleep(30);
      Log("Disconnection from server complete");
      m_eLastConnectionError = ConnectionLostReason::DisconnectedByUser;
      return true;
   }

   EJOSHUA_MSG GJoshua::SendDisconnectionToServer(INT32 in_iPlayerKey)
   {
      GGameEventSPtr l_Event = CREATE_GAME_EVENT(Event::GSystemGameEvent);
      Event::GSystemGameEvent* l_pEvent = static_cast<Event::GSystemGameEvent*>(l_Event.get());
      l_pEvent->m_iSystemEventType = Event::GSystemGameEvent::TERMINATE_SERVER;
      l_Event->m_iSource = in_iPlayerKey;
      l_Event->m_iTarget = Event::ESpecialTargets::Server;
      g_Joshua.RaiseEvent(l_Event);
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::SendDisconnectionReasonToPlayer(INT32 in_iPlayerKey,
                                                       ConnectionLostReason::Enum in_eReason)
   {
      GGameEventSPtr l_Event = CREATE_GAME_EVENT(Event::GSystemGameEvent);
      Event::GSystemGameEvent* l_pEvent = static_cast<Event::GSystemGameEvent*>(l_Event.get());
      l_pEvent->m_iSystemEventType = Event::GSystemGameEvent::DISCONNECT;
      l_Event->m_iSource = Event::ESpecialTargets::Server;
      l_Event->m_iTarget = in_iPlayerKey;
      l_pEvent->m_iSystemEventData = in_eReason;
      g_Joshua.RaiseEvent(l_Event);
      return JOSHUA_OK;
   }

   unsigned long __stdcall GJoshua::ReceiveNetworkMessagesFromServer(void*)
   {
      g_Joshua.Log("Receving events from server");
      SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
      bool l_bConnectionLost = false;
      do
      {
         INT32 l_iSize = sizeof(INT32);
         GSPtrINT8 l_Data = g_Joshua.m_NetworkTool.ReceiveLen(l_iSize);
         if(l_Data.get())
         {
            l_iSize = *reinterpret_cast<const INT32*>(l_Data.get()) - sizeof(INT32);
            l_Data = g_Joshua.m_NetworkTool.ReceiveLen(l_iSize);
            if(l_Data.get())
            {
               GGameEventSPtr l_Event = g_Joshua.StreamToGameEvent(l_Data, l_iSize);
               if(l_Event.get())
               {
                  l_Event->m_fTimeAtReception = g_Joshua.m_TimeCounter.GetPrecisionTime();
                  g_Joshua.RaiseEvent(l_Event);
               }
            }
            else
            {
               {
                  GString l_sError(g_Joshua.m_NetworkTool.LastErrorMessage());
                  g_Joshua.Log(l_sError, MSGTYPE_ERROR);
               }
               l_bConnectionLost = true;
            }
         }
         else
         {
            {
               GString l_sError(g_Joshua.m_NetworkTool.LastErrorMessage());
               g_Joshua.Log(l_sError, MSGTYPE_ERROR);
            }
            l_bConnectionLost = true;
         }
      }
      while(!l_bConnectionLost);

      g_Joshua.Log(L"Connection to the server lost, exiting receiving thread\n");
      g_Joshua.m_RaiseEventMutex.Lock();
      g_Joshua.m_bJustDisconnected = true;
      g_Joshua.m_bSpawnedServer = false;
      g_Joshua.m_SpawnedServerHandle = NULL;
      g_Joshua.m_RaiseEventMutex.Unlock();
      g_Joshua.m_iThreadReceiveMsgFromServer = 0;
      return 0;
   }

   bool GJoshua::SendPacketUDP(const void* in_pData, short in_iSize,
                               const sockaddr_in& in_Address, EUdpPacketType::Enum in_eType)
   {
      GIBuffer l_Buffer;
      l_Buffer << static_cast<INT8>(in_eType);
      l_Buffer.push(static_cast<const INT8*>(in_pData), in_iSize);

      bool l_bSent;
      {
         const GOBuffer l_Packet(l_Buffer);
         l_bSent = m_UDPStream.Send(l_Packet, in_Address);
      }
      if(!l_bSent)
      {
         const GString l_sError(m_UDPStream.LastErrorMessage());
         Log(l_sError, MSGTYPE_ERROR);
      }
      return l_bSent;
   }

   bool GJoshua::BroadcastPacketUDP(const void* in_pData, short in_iSize,
                                    EUdpPacketType::Enum in_eType)
   {
      bool l_bSent = true;
      m_PlayerListMutex.Lock();
      for(GPlayers::iterator l_It = m_HumanPlayers.begin(); l_It != m_HumanPlayers.end(); ++l_It)
      {
         GGenericNetworkClient* l_pClient = static_cast<GGenericNetworkClient*>(l_It->second->Client());
         l_bSent &= SendPacketUDP(in_pData, in_iSize, l_pClient->m_InternetAddress, in_eType);
      }
      m_PlayerListMutex.Unlock();
      return l_bSent;
   }

   void GJoshua::GameTimeSpeedSynchroEnable(bool in_bActivate, UINT32 in_iSyncInterval)
   {
      if(in_bActivate != m_bAutoGameTimeSpeedSync)
         m_bSyncResetPing = true;
      m_bAutoGameTimeSpeedSync = in_bActivate;
      m_iSyncInterval = in_iSyncInterval;
   }

   bool GJoshua::GameTimeSpeedSynchroIsEnabled(UINT32& out_iSyncInterval) const
   {
      out_iSyncInterval = m_iSyncInterval;
      return m_bAutoGameTimeSpeedSync;
   }

   INT16 GJoshua::Latency()
   {
      return m_iPing;
   }

   void GJoshua::RequestGameTimeSync()
   {
      if(!m_bConnectedToServer || !m_bAutoGameTimeSpeedSync)
         return;

      m_SyncMutex.Lock();
      if(m_bSyncGameTimeUpdate)
      {
         m_fStartGameClock = m_fSyncGameTimeClock;
         m_fStartGameTime = m_fSyncGameTimeValue;
         m_fGameSpeed = m_fSyncGameSpeedValue;
         m_fGameTime = (m_fClock - m_fStartGameClock) * m_fGameSpeed + m_fStartGameTime;
      }

      if(++m_iSyncIterCount <= m_iSyncInterval)
      {
         GGameTimeSyncRequest l_Request;
         l_Request.m_iPacketID = m_iSyncID;
         l_Request.m_fClientGameTime = GameTimeImmediate();
         l_Request.m_fClientGameSpeed = m_fGameSpeed;
         const REAL64 l_fSentAt = m_TimeCounter.GetPrecisionTime();
         SendPacketUDP(&l_Request, sizeof(l_Request), m_ServerAddress, EUdpPacketType::SDKPacket);
         m_SyncRequests.push_back(make_pair(m_iSyncID, l_fSentAt));
         ++m_iSyncID;
         m_iSyncIterCount = 0;
      }
      m_SyncMutex.Unlock();
      Sleep(0);
   }

   void GJoshua::RespondToTimeSync(const GGameTimeSyncRequest& in_Request,
                                   const sockaddr_in& in_From)
   {
      if(!m_bAutoGameTimeSpeedSync)
         return;

      m_SyncMutex.Lock();
      GGameTimeSyncResponse l_Response;
      l_Response.m_Request = in_Request;
      l_Response.m_fServerGameTime = GameTimeImmediate();
      l_Response.m_fServerGameSpeed = m_fGameSpeed;
      m_SyncMutex.Unlock();
      SendPacketUDP(&l_Response, sizeof(l_Response), in_From, EUdpPacketType::SDKPacket);

      GGenericNetworkClient* l_pClient = ClientByAddress(in_From);
      if(l_pClient && l_Response.m_fServerGameSpeed == in_Request.m_fClientGameSpeed)
      {
         l_pClient->m_fPing = (l_Response.m_fServerGameTime - in_Request.m_fClientGameTime) /
                             l_Response.m_fServerGameSpeed;
      }
   }

   void GJoshua::ReceiveTimeSync(const GGameTimeSyncResponse& in_Response)
   {
      if(!m_bAutoGameTimeSpeedSync)
         return;

      const REAL64 l_fNow = m_TimeCounter.GetPrecisionTime();
      m_SyncMutex.Lock();
      // BUG: A response with no outstanding requests reads front() on an empty list.
      if(in_Response.m_Request.m_iPacketID >= m_SyncRequests.front().first ||
         m_iSyncID < m_SyncRequests.front().first)
      {
         list<pair<UINT32, REAL64> >::iterator l_It = m_SyncRequests.begin();
         while(l_It != m_SyncRequests.end() && l_It->first != in_Response.m_Request.m_iPacketID)
            ++l_It;
         if(l_It != m_SyncRequests.end())
         {
            const REAL64 l_fSentAt = l_It->second;
            m_SyncRequests.erase(m_SyncRequests.begin(), l_It);
            REAL64 l_fPing = l_fNow - l_fSentAt;
            if(m_bSyncResetPing)
            {
               fill_n(g_fPingSamples, c_iNbPingSamples, l_fPing);
               g_iPingSample = 0;
               m_bSyncResetPing = false;
            }
            else
            {
               g_fPingSamples[g_iPingSample] = l_fPing;
               g_iPingSample = (g_iPingSample + 1) % c_iNbPingSamples;
               l_fPing = 0.0;
               for(UINT32 i = 0; i < c_iNbPingSamples; ++i)
                  l_fPing += g_fPingSamples[i];
               l_fPing /= c_iNbPingSamples;
            }

            m_iPing = static_cast<INT16>(Hector::RoundToInt(l_fPing * 1000.0));
            const REAL64 l_fOneWayTime = l_fPing * 0.5;
            m_bSyncGameTimeUpdate = true;
            if(in_Response.m_Request.m_fClientGameSpeed == in_Response.m_fServerGameSpeed)
            {
               const REAL64 l_fServerTime = l_fOneWayTime * in_Response.m_fServerGameSpeed +
                                            in_Response.m_fServerGameTime;
               const REAL64 l_fClientTime = (l_fNow - m_fSyncGameTimeClock) *
                                            m_fSyncGameSpeedValue + m_fSyncGameTimeValue;
               const REAL64 l_fGameTime = l_fServerTime * 0.25 + l_fClientTime * 0.75;
               m_fSyncGameTimeClock = l_fNow;
               m_fSyncGameTimeValue = l_fGameTime;
            }
            else
            {
               m_fSyncGameTimeClock = l_fNow - l_fOneWayTime;
               m_fSyncGameTimeValue = in_Response.m_fServerGameTime;
            }
            m_fSyncGameSpeedValue = in_Response.m_fServerGameSpeed;
         }
      }
      m_SyncMutex.Unlock();
   }

   void GJoshua::ReceiveTimeChange(const GGameTimeSyncTimeChange& in_Change)
   {
      if(!m_bAutoGameTimeSpeedSync)
         return;

      const REAL64 l_fNow = m_TimeCounter.GetPrecisionTime();
      m_SyncMutex.Lock();
      if(m_fSyncGameSpeedValue == in_Change.m_fSpeedAtChange)
      {
         if(m_fSyncGameSpeedValue != 0.0)
            m_fSyncGameTimeClock += (in_Change.m_fPreviousTime - m_fSyncGameTimeValue) /
                                    m_fSyncGameSpeedValue;
         else
            m_fSyncGameTimeClock = m_TimeCounter.GetPrecisionTime();
         const REAL64 l_fNewTime = in_Change.m_fNewTime;
         m_bSyncGameTimeUpdate = true;
         m_fSyncGameTimeValue = l_fNewTime;
      }
      else
      {
         m_bSyncGameTimeUpdate = true;
         m_fSyncGameTimeClock = l_fNow - m_iPing * 0.0005;
         m_fSyncGameTimeValue = in_Change.m_fNewTime;
         m_fSyncGameSpeedValue = in_Change.m_fSpeedAtChange;
      }
      m_SyncMutex.Unlock();
   }

   void GJoshua::ReceiveSpeedChange(const GGameTimeSyncSpeedChange& in_Change)
   {
      if(!m_bAutoGameTimeSpeedSync)
         return;

      const REAL64 l_fNow = m_TimeCounter.GetPrecisionTime();
      m_SyncMutex.Lock();
      if(m_fSyncGameSpeedValue != in_Change.m_fNewSpeed)
      {
         if(m_fSyncGameSpeedValue != in_Change.m_fPreviousSpeed || m_fSyncGameSpeedValue == 0.0)
            m_fSyncGameTimeClock = l_fNow - m_iPing * 0.0005;
         else
            m_fSyncGameTimeClock += (in_Change.m_fTimeAtChange - m_fSyncGameTimeValue) /
                                    m_fSyncGameSpeedValue;
         m_bSyncGameTimeUpdate = true;
         m_fSyncGameTimeValue = in_Change.m_fTimeAtChange;
         m_fSyncGameSpeedValue = in_Change.m_fNewSpeed;
      }
      m_SyncMutex.Unlock();
   }

   bool GJoshua::ConnectToServer()
   {
      if(m_bSpawnedServer &&
         (m_sServerIP == "" || m_sServerIP == "127.0.0.1" ||
          m_sServerIP == GSimpleNetwork::LocalIP()))
      {
         Log("Waiting for local server to be ready");
         for(INT32 l_iAttempt = 0; l_iAttempt < NUMBER_OF_CONNECTION_TRIES &&
                                !m_ServerMutexHandle && !m_bCancelConnect; ++l_iAttempt)
         {
            m_ServerMutexHandle = OpenMutex(MUTEX_ALL_ACCESS, FALSE, SPAWNED_SERVER_MUTEX_NAME);
            if(!m_ServerMutexHandle)
               Util::Sleep(NUMBER_OF_SECS_BETWEEN_TRIES);
         }
         if(!m_ServerMutexHandle)
         {
            Log(ERROR_CANT_CONNECT_SERVER, MSGTYPE_ERROR);
            m_eLastConnectionError = ConnectionLostReason::CantStartServer;
            return false;
         }

         DWORD l_iWaitResult = WAIT_TIMEOUT;
         while(l_iWaitResult == WAIT_TIMEOUT && !m_bCancelConnect)
            l_iWaitResult = WaitForSingleObject(m_ServerMutexHandle, 500);
         CloseHandle(m_ServerMutexHandle);
         m_ServerMutexHandle = NULL;
         if(m_bCancelConnect)
         {
            m_eLastConnectionError = ConnectionLostReason::ConnectionTimeOut;
            return false;
         }
         if(l_iWaitResult != WAIT_OBJECT_0)
         {
            Log(ERROR_CANT_CONNECT_SERVER, MSGTYPE_ERROR);
            m_eLastConnectionError = ConnectionLostReason::CantConnect;
            return false;
         }
      }

      Log(GString(L"Connecting to ") + GString(m_sServerIP) + GString(":") +
          GString(m_iServerPort));
      bool l_bConnected = m_NetworkTool.Connect(m_sServerIP, m_iServerPort) != 0;
      ++m_iPublicAndLocalIPs_currentIndex;
      while(!l_bConnected && m_iPublicAndLocalIPs_currentIndex < m_vsPublicAndLocalIPs.size())
      {
         m_sServerIP = m_vsPublicAndLocalIPs[m_iPublicAndLocalIPs_currentIndex];
         l_bConnected = m_NetworkTool.Connect(m_sServerIP, m_iServerPort) != 0;
         ++m_iPublicAndLocalIPs_currentIndex;
      }
      if(!l_bConnected)
      {
         Log(m_NetworkTool.LastErrorMessage(), MSGTYPE_ERROR);
         m_bConnectedToServer = false;
         m_eLastConnectionError = ConnectionLostReason::CantConnect;
         return false;
      }

      m_ServerAddress.sin_family = AF_INET;
      m_ServerAddress.sin_addr.s_addr = inet_addr(GSString(m_sServerIP).c_str());
      m_ServerAddress.sin_port = htons(m_iServerPort);

      {
         // The version record carries an eight-character mod ID and a 16-byte signature.
         INT8 l_Version[33];
         l_Version[0] = 0;
         l_Version[1] = SDK_VERSION_MAJOR;
         l_Version[2] = SDK_VERSION_MINOR;
         l_Version[3] = SDK_VERSION_REVISION;
         l_Version[4] = 0;
         l_Version[5] = static_cast<INT8>(g_Joshua.m_CurrentMod.m_iVersionMajor);
         l_Version[6] = static_cast<INT8>(g_Joshua.m_CurrentMod.m_iVersionMinor);
         l_Version[7] = static_cast<INT8>(g_Joshua.m_CurrentMod.m_iVersionRevision);
         l_Version[8] = 0;
         for(UINT32 i = 9; i < 17; ++i)
         {
            const UINT32 l_iModOffset = i - 9;
            if(l_iModOffset < g_Joshua.m_CurrentMod.m_sID.size())
               l_Version[i] = static_cast<INT8>(g_Joshua.m_CurrentMod.m_sID[l_iModOffset]);
            else
               l_Version[i] = 0;
         }
         memcpy(l_Version + 17, m_CurrentMod.m_Signature.m_iElements, 16);
         if(!m_NetworkTool.Send(l_Version, sizeof(l_Version)))
            Log(m_NetworkTool.LastErrorMessage(), MSGTYPE_ERROR);
      }

      INT32 l_iSize = 5;
      GSPtrINT8 l_Response = m_NetworkTool.ReceiveLen(l_iSize);
      if(!l_Response.get())
      {
         g_Joshua.Log(L"Connection to the server lost, invalid version\n");
         m_eLastConnectionError = ConnectionLostReason::InvalidSDKVersion;
         g_Joshua.m_bConnectedToServer = false;
         return false;
      }
      else if(!l_Response.get()[0])
      {
         g_Joshua.Log(L"Connection to the server lost, Server is running different SDK version\n");
         m_eLastConnectionError = ConnectionLostReason::InvalidSDKVersion;
         g_Joshua.m_bConnectedToServer = false;
         return false;
      }
      else if(!l_Response.get()[1])
      {
         g_Joshua.Log(L"Connection to the server lost, Server is running different mod\n");
         m_eLastConnectionError = ConnectionLostReason::InvalidMod;
         g_Joshua.m_bConnectedToServer = false;
         return false;
      }
      else if(!l_Response.get()[2])
      {
         g_Joshua.Log(L"Connection to the server lost, Server is running different mod version\n");
         m_eLastConnectionError = ConnectionLostReason::InvalidModVersion;
         g_Joshua.m_bConnectedToServer = false;
         return false;
      }
      else if(!l_Response.get()[3])
      {
         g_Joshua.Log(L"Connection to the server lost, Server is running a different type of mod \n");
         m_eLastConnectionError = ConnectionLostReason::InvalidModVersion;
         g_Joshua.m_bConnectedToServer = false;
         return false;
      }
      else if(l_Response.get()[4] == 1)
      {
         g_Joshua.Log(L"Connection to the server lost, Server is is full\n");
         m_eLastConnectionError = ConnectionLostReason::ServerIsFull;
         g_Joshua.m_bConnectedToServer = false;
         return false;
      }

      {
         INT32 l_iSize = 1;
         GSPtrINT8 l_Authentication = m_NetworkTool.ReceiveLen(l_iSize);
         if(!l_Authentication.get() || !l_Authentication.get()[0])
         {
            g_Joshua.Log(L"Connection to the server lost, invalid authentification\n");
            m_eLastConnectionError = ConnectionLostReason::InvalidAuthentification;
            g_Joshua.m_bConnectedToServer = false;
            return false;
         }
      }

      GString l_sMacAddress;
      GetMacAddress(l_sMacAddress);
      if(!m_NetworkTool.Send(reinterpret_cast<const INT8*>(l_sMacAddress.c_str()), 26))
         Log(m_NetworkTool.LastErrorMessage(), MSGTYPE_ERROR);

      l_iSize = 4;
      l_Response = m_NetworkTool.ReceiveLen(l_iSize);
      if(!l_Response.get() || l_Response.get()[0] != 1 || l_Response.get()[1] != 2 ||
         l_Response.get()[2] != 3 || l_Response.get()[3] != 4)
      {
         g_Joshua.Log(L"Connection to the server lost, invalid version\n");
         m_eLastConnectionError = ConnectionLostReason::BanFromServer;
         g_Joshua.m_bConnectedToServer = false;
         return false;
      }

      {
         GMD5 l_MD5;
         char* l_pPassword = l_MD5.Generate_Signature(const_cast<wchar_t*>(g_Joshua.m_sPassword.c_str()),
                                                     g_Joshua.m_sPassword.size() * sizeof(wchar_t));
         if(!m_NetworkTool.Send(reinterpret_cast<const INT8*>(l_pPassword), 33))
            Log(m_NetworkTool.LastErrorMessage(), MSGTYPE_ERROR);
         // BUG: Generate_Signature allocates an array, but the handshake uses scalar delete.
         SAFE_DELETE(l_pPassword);
      }
      l_iSize = sizeof(INT32);
      l_Response = m_NetworkTool.ReceiveLen(l_iSize);
      if(!l_Response.get())
      {
         g_Joshua.Log(m_NetworkTool.LastErrorMessage(), MSGTYPE_ERROR);
         g_Joshua.Log(L"Connection to the server lost, unable to fetch player ID\n");
         m_eLastConnectionError = ConnectionLostReason::InvalidPassword;
         g_Joshua.m_bConnectedToServer = false;
         return false;
      }

      m_pClient->Id(*reinterpret_cast<const INT32*>(l_Response.get()));
      g_Joshua.Log(GString(L"Client connection ID :") + GString(m_pClient->Id()));
      if(!g_Joshua.m_bWaitingServerAck)
         Log("Already have a synchronized server");

      g_Joshua.m_bWaitingServerAck = true;
      INT32 l_iAttempts = 40;
      while(g_Joshua.m_bWaitingServerAck && l_iAttempts)
      {
         GIBuffer l_Buffer;
         l_Buffer << c_UDPEventConnect << m_pClient->Id();
         g_Joshua.SendPacketUDP(l_Buffer.Data().get(), static_cast<short>(l_Buffer.Size()),
                                m_ServerAddress, EUdpPacketType::SDKPacket);
         m_bConnectedToServer = true;
         Sleep(500);
         --l_iAttempts;
      }
      // BUG: Exhausting the retry count also reaches this success path without an acknowledgment.
      g_Joshua.m_bWaitingServerAck = true;
      g_Joshua.Log("Connection successful");
      return true;
   }

   unsigned long __stdcall GJoshua::AcceptConnections(void*)
   {
      GSimpleNetwork l_Listener;
      if(!l_Listener.PrepareServer(static_cast<UINT16>(g_Joshua.m_iListenPort), 5))
      {
         g_Joshua.Log(l_Listener.LastErrorMessage(), MSGTYPE_ERROR);
         g_Joshua.Log(GString(L"Unable to listen on server port. Port may be already used or there is a critical problem with the network."),
                      MSGTYPE_FATAL_ERROR);
         g_Joshua.Quit();
         g_bAcceptThreadReady = true;
         return 0;
      }

      g_Joshua.Log("Acepting incoming network connections");
      g_bAcceptThreadReady = true;
      sockaddr_in l_Address;
      for(;;)
      {
         INT32 l_iSocket = l_Listener.AcceptConnection(reinterpret_cast<sockaddr*>(&l_Address));
         GString l_sAddress = inet_ntoa(l_Address.sin_addr);
         if(l_iSocket == INVALID_SOCKET)
         {
            const INT32 l_iError = WSAGetLastError();
            g_Joshua.Log(GString(L"Unable to accept connection on server port. Port may be already used or there is a critical problem with the network : ") +
                         GString(l_iError), MSGTYPE_FATAL_ERROR);
            g_Joshua.Quit();
            break;
         }

         g_Joshua.Log(L"TCP/IP connection detected. Socket: " + GString(l_iSocket));
         GGenericNetworkClient* l_pClient = new GGenericNetworkClient;
         GSimpleNetwork* l_pNetworkTool = new GSimpleNetwork(l_iSocket);
         ++g_iClientsConnecting;
         l_pClient->m_tcpTool = l_pNetworkTool;
         l_pClient->m_connected = true;

         {
            INT32 l_iSize = 33;
            GSPtrINT8 l_Version = l_pNetworkTool->ReceiveLen(l_iSize);
            if(l_Version.get() == NULL)
            {
               g_Joshua.Log(l_pClient->m_tcpTool->LastErrorMessage(), MSGTYPE_ERROR);
               g_Joshua.Log("Failed client connection, couldnt receive version ID.");
               l_pClient->Shutdown();
               delete l_pClient;
               l_pClient = NULL;
            }
            else
            {
               bool l_bSDKVersion = false;
               bool l_bModVersion = false;
               bool l_bConnectionRecord = false;
               bool l_bServerFull = false;
               if(g_iClientsConnecting + g_Joshua.HumanPlayers().size() >
                  static_cast<UINT32>(g_Joshua.MaxPlayers()))
               {
                  g_Joshua.Log("Server is full");
                  l_bServerFull = true;
               }

               if(l_Version.get()[0] == 0)
                  l_bConnectionRecord = true;
               if(l_Version.get()[1] == SDK_VERSION_MAJOR && l_Version.get()[2] == SDK_VERSION_MINOR)
                  l_bSDKVersion = true;
               if(static_cast<UINT8>(l_Version.get()[5]) == g_Joshua.CurrentMod().m_iVersionMajor &&
                  static_cast<UINT8>(l_Version.get()[6]) == g_Joshua.CurrentMod().m_iVersionMinor)
                  l_bModVersion = true;
               bool l_bModID = true;
               for(UINT32 i = 9; i < 17; ++i)
               {
                  if(i - 9 < g_Joshua.CurrentMod().m_sID.size())
                  {
                     const UINT32 l_iModOffset = i - 9;
                     if(l_Version[i] != static_cast<INT8>(g_Joshua.CurrentMod().m_sID[l_iModOffset]))
                        l_bModID = false;
                  }
                  else if(l_Version[i] != 0)
                     l_bModID = false;
               }

               bool l_bModSignature = true;
               if(g_Joshua.IsOfficial())
               {
                  for(UINT32 i = 0; i < 16 && l_bModSignature; ++i)
                  {
                     if(static_cast<UINT8>(l_Version.get()[17 + i]) !=
                        g_Joshua.CurrentMod().m_Signature.m_iElements[i])
                        l_bModSignature = false;
                  }
               }

               if(l_bConnectionRecord)
               {
                  const INT8 l_Reply[] =
                  {
                     l_bSDKVersion, l_bModVersion, l_bModID, l_bConnectionRecord,
                     l_bServerFull, l_bModSignature
                  };
                  l_pClient->Send(l_Reply, sizeof(l_Reply));
               }
               if(!l_bModID || !l_bModVersion || !l_bSDKVersion || !l_bModSignature || l_bServerFull)
               {
                  g_Joshua.Log("Failed the identification phase or couldnt receive version ID properly.");
                  l_pClient->Shutdown();
                  delete l_pClient;
                  l_pClient = NULL;
               }
            }
         }

         if(l_pClient)
         {
            INT32 l_iSize = 26;
            GSPtrINT8 l_MacAddress = l_pClient->m_tcpTool->ReceiveLen(l_iSize);
            GString l_sMacAddress(reinterpret_cast<const wchar_t*>(l_MacAddress.get()));
            list<GString>::const_iterator l_It = g_Joshua.m_bannedMacAddressList.begin();
            for(; l_It != g_Joshua.m_bannedMacAddressList.end(); ++l_It)
            {
               if(*l_It == l_sMacAddress)
               {
                  g_Joshua.Log("Banned client tried to connect, shutdown client");
                  l_pClient->Shutdown();
                  delete l_pClient;
                  l_pClient = NULL;
                  break;
               }
            }

            if(l_pClient)
            {
               l_pClient->m_MacAddress = l_sMacAddress;
               const INT8 l_Reply[] = { 1, 2, 3, 4 };
               l_pClient->Send(l_Reply, sizeof(l_Reply));
            }
         }

         if(l_pClient)
         {
            INT32 l_iSize = 33;
            GSPtrINT8 l_Password = l_pClient->m_tcpTool->ReceiveLen(l_iSize);
            if(!l_Password.get())
            {
               g_Joshua.Log(l_pClient->m_tcpTool->LastErrorMessage(), MSGTYPE_ERROR);
               g_Joshua.Log("Failed client connection, couldnt receive the password.");
               l_pClient->Shutdown();
               delete l_pClient;
            }
            else
            {
               GMD5 l_MD5;
               char* l_pPassword = l_MD5.Generate_Signature(const_cast<wchar_t*>(g_Joshua.m_sPassword.c_str()),
                                                           g_Joshua.m_sPassword.size() * sizeof(wchar_t));
               const bool l_bPasswordAccepted = l_MD5.Compare_Signature(
                  reinterpret_cast<char*>(l_Password.get()), l_pPassword);
               // BUG: Generate_Signature allocates an array, but the handshake uses scalar delete.
               SAFE_DELETE(l_pPassword);

               if(!l_bPasswordAccepted)
               {
                  g_Joshua.Log("Password not accepted, terminating connection");
                  l_pClient->Shutdown();
                  delete l_pClient;
               }
               else
               {
                  l_pClient->Id(g_Joshua.m_iNextID++);
                  const UINT32 l_iClientID = l_pClient->Id();
                  g_Joshua.m_vReceivedUDPConnect.erase(l_iClientID);
                  l_pClient->Initialize();
                  g_Joshua.Log("Synchronizing with client");

                  bool l_bReceived = false;
                  INT32 l_iAttempts = 500;
                  do
                  {
                     g_Joshua.m_PlayerListMutex.Lock();
                     const UINT32 l_iClientID = l_pClient->Id();
                     const size_t l_iCount = g_Joshua.m_vReceivedUDPConnect.count(l_iClientID);
                     g_Joshua.m_PlayerListMutex.Unlock();
                     if(l_iCount)
                        l_bReceived = true;
                     else
                        Sleep(30);
                     --l_iAttempts;
                  }
                  while(!l_bReceived && l_iAttempts);

                  if(l_bReceived)
                  {
                     GPlayer* l_pPlayer = new GPlayer;
                     l_pPlayer->Local(false);
                     l_pPlayer->Id(l_pClient->Id());
                     l_pPlayer->ModID(-1);
                     l_pPlayer->Client(l_pClient);
                     g_Joshua.m_PlayerListMutex.Lock();
                     const UINT32 l_iClientID = l_pClient->Id();
                     const pair<GPlayer*, sockaddr_in> l_PendingPlayer(
                        l_pPlayer, g_Joshua.m_vReceivedUDPConnect[l_iClientID]);
                     g_Joshua.m_vPendingPlayers.push_back(l_PendingPlayer);
                     g_Joshua.m_PlayerListMutex.Unlock();
                  }
                  else
                  {
                     g_Joshua.Log("Client UDP connection timed out");
                     l_pClient->Shutdown();
                     delete l_pClient;
                  }
               }
            }
         }

         --g_iClientsConnecting;
      }

      return 0;
   }

   unsigned long __stdcall GJoshua::ReceiveUDPPacketsThread(void*)
   {
      const bool l_bValid = g_Joshua.m_UDPStream.Initialize(
         g_Joshua.m_pServer ? c_iServerDefaultPort : c_iClientDefaultPort);
      if(!l_bValid)
      {
         const GString l_sError(g_Joshua.m_UDPStream.LastErrorMessage());
         g_Joshua.Log(l_sError, MSGTYPE_ERROR);
      }

      g_Joshua.m_bUDPStarted = true;
      g_Joshua.m_bUDPValid = l_bValid;
      if(l_bValid)
      {
         SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
         for(;;)
         {
            GIBuffer l_Buffer;
            sockaddr_in l_From;
            if(g_Joshua.m_UDPStream.Recv(l_Buffer, l_From))
            {
               if(l_Buffer.Size())
               {
                  GOBuffer l_Packet(l_Buffer);
                  INT8 l_iPacketType;
                  l_Packet >> l_iPacketType;
                  if(g_Joshua.m_pServer)
                     g_Joshua.m_pServer->OnUDPPacketReception(l_iPacketType, l_Packet, l_From);
                  else
                     g_Joshua.m_pClient->OnUDPPacketReception(l_iPacketType, l_Packet, l_From);
               }
            }
            else
            {
               const INT32 l_iError = WSAGetLastError();
               g_Joshua.Log(GString(L"UDP Transmission failed with error : ") + GString(l_iError),
                            MSGTYPE_FATAL_ERROR);
            }
         }
      }
      g_Joshua.m_iThreadReceiveUDP = 0;
      return 1;
   }

   EJOSHUA_MSG GJoshua::AcceptConnections(INT32 in_iPort)
   {
      if(!m_pServer)
         return JOSHUA_ACCEPT_CONNECTIONS_ERROR;
      if(in_iPort <= 0)
         return JOSHUA_ACCEPT_CONNECTIONS_ERROR;

      m_iListenPort = in_iPort;
      g_bAcceptThreadReady = false;
      m_iThreadAcceptFromNetwork = Util::StartThread(GJoshua::AcceptConnections, NULL);
      while(!g_bAcceptThreadReady)
         Sleep(10);

      return m_iThreadAcceptFromNetwork ? JOSHUA_OK : JOSHUA_ACCEPT_CONNECTIONS_ERROR;
   }
}
