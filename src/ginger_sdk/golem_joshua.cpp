#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_steam_wrapper_types.h"

namespace SDK
{
   GJoshua::GJoshua()
   {
      m_pUnitManager = NULL;
      m_pStringTable = NULL;
      m_pClient = NULL;
      m_pServer = NULL;
      m_pEventManager = NULL;
      m_pGUIManager = NULL;
      m_pDatabase = NULL;
      m_pRenderer = NULL;
      m_pSoundPlayer = NULL;
      m_ServerMutexHandle = NULL;
      m_SpawnedServerHandle = NULL;
      m_pConsole = NULL;
      m_pLogger = NULL;
      m_pThreadPool = NULL;
      mSteamWrapper = NULL;
      mSteamWrapperServer = NULL;
      m_pFileManager = new GFileManager;

      m_fClock = 0.0;
      m_fStartClock = 0.0;
      m_fGameSpeed = 0.0;
      m_bWaitingServerAck = true;
      m_iMainThreadID = 0;
      m_iAdminPlayer = -1;
      m_iNextID = 1;
      m_iThreadAcceptFromNetwork = 0;
      m_iThreadReceiveMsgFromServer = 0;
      m_iThreadReceiveUDP = 0;
      m_bUDPStarted = false;
      m_bUDPValid = false;
      m_iListenPort = -1;
      m_iPing = -1;
      m_iMaxPlayers = 32;
      m_bAutoGameTimeSpeedSync = false;
      m_iSyncInterval = 0;
      m_iSyncIterCount = 0;
      m_iSyncID = 0;
      m_bSyncResetPing = false;
      m_sServerName = L"";
      m_sPassword = L"";
      m_bPrivate = false;
      m_bDependant = false;
      m_iTimeLimit = 0;
      m_iMinPing = 0;
      m_sModCommandLine = L"";
      m_eLastConnectionError = ConnectionLostReason::TotalReason;
      m_bConnectedToServer = false;
      m_bJustDisconnected = false;
      m_bRunningAsServer = false;
      m_bSpawnedServer = false;
      m_bIterateAI = false;
      m_bAsyncConnect = false;
      m_bCancelConnect = false;
      m_bJustConnected = false;
      memset(&m_ServerAddress, 0, sizeof(m_ServerAddress));
      m_ServerAddress.sin_addr.s_addr = INADDR_NONE;
      m_Status = JSTATUS_NOT_INITIALIZED;

      m_ActivePlayers.clear();
      m_HumanPlayers.clear();
      m_ClientAddrToPlayerID.clear();
      m_RegGEKeyMap.clear();
      m_RegGENameKeyMap.clear();

      m_fAIIterationPeriod = 0.0;
      m_fNextAIIteration = 0.0;
      m_LastPlayerIterated = m_ActivePlayers.end();

      RegisterConsoleCommand(L"ping", GString(), L"ping - pings the server",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"say", L"S", L"say \"message\" - sends a broadcast chat message",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"help", L"", L"help - lists all available commands",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"crashexit", L"", L"crashexit - quits immediately. You may lose your current game. Not recommended...",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"clock", L"", L"clock - Display the engine clock",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"time", L"", L"time - Display the game time",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"set_time", L"S", L"set_time ms - Set the game time",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"speed", L"", L"speed - Display the game speed",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"set_speed", L"S", L"set_speed seed_value - Set the game speed",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"set_aggr", L"S", L"set_aggr seed_value - Set the game AI aggressiveness (between 0 and 1)",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
      RegisterConsoleCommand(L"priority", L"S", L"priority low|normal|high - Set the process priority",
                             (CALLBACK_HANDLER_GS_crGS_cvrGS)&GJoshua::ConsoleSystemCommandsHandler, this);
   }

   EJOSHUA_MSG GJoshua::Init(const GString& in_sModulePath, GEngineInfo* in_pEngineInfo,
                           CGFX_Renderer_Init_Mode in_RendererMode, bool in_bRunAsServer,
                           GMod& in_CurrentMod, const GString& in_sModCommandLine)
   {
      m_CurrentMod = in_CurrentMod;
      if(m_Status == JSTATUS_INITIALIZED)
         return JOSHUA_ALREADY_INITIALIZED;

      m_fStartClock = m_TimeCounter.GetPrecisionTime();
      GameTime(0.0);
      GameSpeed(1.0);
      m_pLogger = in_pEngineInfo->m_Logger;

      Log("SDK Version is : " + GString((INT32)SDK_VERSION_MAJOR) + "." +
          GString((INT32)SDK_VERSION_MINOR) + "." + GString((INT32)SDK_VERSION_REVISION));
      Log("Running Mod : " + g_Joshua.CurrentMod().m_sName);
      Log("Mod Version is : " + g_Joshua.CurrentMod().m_sVersion);

      if(!mSteamWrapper)
      {
         mSteamWrapper = new GSteamWrapper;
         mSteamWrapper->Init();
      }
      if(!mSteamWrapperServer)
         mSteamWrapperServer = new GSteamWrapperServer;

      GSimpleNetwork::InitializeWinsock();
      m_iMainThreadID = GetCurrentThreadId();
      m_pConsole = GWin32UIConsole::Instance();
      if(in_bRunAsServer)
         m_pConsole->SetTitle(L"Joshua Server's Console");
      else
         m_pConsole->SetTitle(L"Joshua Client's Console");
      m_pConsole->RegisterQuitFunction(this, (CALLBACK_HANDLER_bool_void)&GJoshua::Quit);
      m_pConsole->RegisterSendCommandFunction(this, (CALLBACK_HANDLER_bool_crGS)&GJoshua::ExecuteConsoleCommand);

      in_pEngineInfo->m_FileManager = m_pFileManager;
      m_sModulePath = in_sModulePath;
      m_sModCommandLine = in_sModCommandLine;

      const GMod* l_pMod = &g_Joshua.CurrentMod();
      list<GString> l_ModPaths;
      do
      {
         l_ModPaths.push_back(l_pMod->m_sPath);
         l_pMod = l_pMod->m_pParentMod;
      } while(l_pMod);
      m_pFileManager->Initialize(l_ModPaths);
      in_pEngineInfo->m_ConsoleOut = m_pConsole;

      Log("Initialize the event manager");
      m_pEventManager = new GEventManager;

      if(!in_bRunAsServer)
      {
         if(InitAsClient(in_pEngineInfo, in_RendererMode) != JOSHUA_OK)
            return JOSHUA_INIT_ERROR;
      }
      else if(InitAsServer() != JOSHUA_OK)
      {
         return JOSHUA_INIT_ERROR;
      }

      m_iThreadReceiveUDP = Hector::Util::StartThread(ReceiveUDPPacketsThread, NULL);
      while(!m_bUDPStarted)
         Sleep(10);
      if(!m_bUDPValid)
      {
         if(in_bRunAsServer)
            MessageBoxW(NULL, L"Unable to create game because UDP port 5555 cannot be opened.",
                        L"Joshua Engine", MB_ICONERROR);
         else
            MessageBoxW(NULL, L"Unable to create game because UDP port 5556 cannot be opened.",
                        L"Joshua Engine", MB_ICONERROR);
         Log("Unable to create UDP socket", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }

      Log("Register events");
      if(RegisterEvents() != JOSHUA_OK)
      {
         Log("Error trying to register events", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      Log("Events successfully registered");

      REGISTER_GAME_EVENT(Event::GEventDBQuery, &Event::GDefaultHandler::HandleDBQuery, &m_DefaultEventHandler);
      REGISTER_GAME_EVENT(Event::GEventDBQueryResult, &Event::GDefaultHandler::HandleDBQueryResults, &m_DefaultEventHandler);
      REGISTER_GAME_EVENT(Event::GSystemGameEvent, &Event::GDefaultHandler::HandleSystemEvents, &m_DefaultEventHandler);
      REGISTER_GAME_EVENT(Event::GChatEvent, &Event::GDefaultHandler::HandleChatEvents, &m_DefaultEventHandler);
      REGISTER_GAME_EVENT(Event::GSyncCombatData, &Combat::GUnitManager::SynchronizeData, m_pUnitManager);
      REGISTER_GAME_EVENT(Event::GSyncCombatDataFirst, &Combat::GUnitManager::SynchronizeDataFirst, m_pUnitManager);

      m_Status = JSTATUS_INITIALIZED;
      m_bRunningAsServer = in_bRunAsServer;
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::InitAsServer()
   {
      m_ServerMutexHandle = CreateMutexW(NULL, TRUE, SPAWNED_SERVER_MUTEX_NAME);
      if((m_ServerMutexHandle && GetLastError() == ERROR_ALREADY_EXISTS) || !m_ServerMutexHandle)
      {
         Log(ERROR_SERVER_ALREADY_RUNNING, MSGTYPE_FATAL_ERROR);
         return JOSHUA_INIT_SERVER_ERROR;
      }

      GString l_sDatabase = m_sModulePath + L"firebird.dll";
      if(!m_DBLoader.Load(GSString(l_sDatabase)))
      {
         Log("Couldnt load the database DLL", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_SERVER_ERROR;
      }
      m_pDatabase = static_cast<GDatabase*>(m_DBLoader.Object("Get_Database_Object"));
      if(!m_pDatabase)
      {
         Log("Couldnt load the database DLL", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_SERVER_ERROR;
      }
      Log("Database successfully initialized");

      if(g_Joshua.m_iListenPort == -1)
         g_Joshua.m_iListenPort = c_iServerDefaultPort;
      EHE::GManager::Clear();
      EHE::GManager::Logger(g_Joshua.m_pLogger);
      m_pUnitManager = new Combat::GUnitManager(true);

      if(CreateServer(true, false) != JOSHUA_OK)
         return JOSHUA_INIT_SERVER_ERROR;
      LoadBanPlayerList();
      if(!AcceptConnections(Port()))
         return JOSHUA_INIT_SERVER_ERROR;

      ReleaseMutex(m_ServerMutexHandle);
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::InitAsClient(GEngineInfo* in_pEngineInfo, CGFX_Renderer_Init_Mode in_InitMode)
   {
      m_pThreadPool = new GThreadPool(THREAD_POOL_DEFAULT_NUMBER_THREADS, L"Client");
      m_pUnitManager = new Combat::GUnitManager(false);

      Log("Initialize the renderer");
      GString l_sRenderer = m_sModulePath + L"GingerGraphicDX.dll";
      m_RendererLoader.Load(GSString(l_sRenderer));
      m_pRenderer = static_cast<CGFX_Renderer_Itf*>(m_RendererLoader.Object("GetRendererObject"));
      if(!m_pRenderer)
      {
         Log("Couldnt load / find the renderer dll", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      if(!m_pRenderer->Startup(in_pEngineInfo) || !m_pRenderer->Init(&in_InitMode))
      {
         MessageBoxW(NULL, L"Unable to init renderer!\r\n"
                          L"Make sure you have DirectX 9.0c installed.\r\n"
                          L"You may also have to run the video configuration utility.",
                     L"Joshua Engine", MB_ICONERROR);
         Log("Error, couldnt Initialize the renderer", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      Log("Renderer successfully initialized");

      Log("Initialize the GUI manager");
      m_pGUIManager = new GUI::GManager;
      if(!m_pGUIManager->Initialize())
      {
         Log("GUI Manager initialization failed", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      Log("GUI Manager successfully initialized");

      Log("Initialize the sound engine (loading/initializing)");
      GString l_sSound = m_sModulePath + L"GingerSoundDX.dll";
      m_SoundLoader.Load(GSString(l_sSound));
      m_pSoundPlayer = static_cast<CSFX_Player_Itf*>(m_SoundLoader.Object("Get_Player_Object"));
      if(!m_pSoundPlayer)
      {
         Log("Couldnt create the sound player instance", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }

      CSFX_Player_Init_Mode l_SoundMode;
      l_SoundMode.m_BitRate = 16;
      l_SoundMode.m_NbChannels = 2;
      l_SoundMode.m_SamplingFreq = 44100;
      l_SoundMode.m_DeviceIdx = 0;
      if(!m_pSoundPlayer->Startup(in_pEngineInfo))
      {
         Log("Couldnt startup the soundPlayer instance", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      m_pSoundPlayer->Init(l_SoundMode);
      Hector::Util::StartThread(ConnectAsynchronously, this);

      GString l_sClient;
      if(!m_pFileManager->File(L"client.dll", m_ClientDll))
      {
         Log("Couldnt find the client dll in the .glm file", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      if(!m_ClientDll.Extract(l_sClient))
         Log("Couldnt extract the client dll from the .glm file", MSGTYPE_CRITICAL_ERROR);

      Log("Initialize the game client (client.dll)");
      if(!m_ClientLoader.Load(GSString(l_sClient)))
      {
         Log("Couldnt load the client DLL", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      m_pClient = static_cast<GGameClientItf*>(m_ClientLoader.Object("Get_Client"));
      if(!m_pClient)
      {
         Log("Cannot create client instance", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      m_pClient->setLocation("");
      if(m_pClient->Initialize() != GAME_OK)
      {
         Log("Cannot Initialize client instance", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_ERROR;
      }
      Log("Game client (client.dll) successfully loaded");
      return JOSHUA_OK;
   }

   bool GJoshua::StartTaskInThread(void* in_pInstance, CALLBACK_HANDLER_bool_pvoid in_pFunc, void* in_pArgs)
   {
      return m_pThreadPool->StartTask(in_pInstance, in_pFunc, in_pArgs);
   }
}
