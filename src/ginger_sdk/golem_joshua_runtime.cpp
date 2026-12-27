#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_game_time_sync_packet.h"
#include "golem_steam_wrapper_types.h"

namespace SDK
{
   GJoshua::~GJoshua()
   {
      SAFE_DELETE(m_pLogger);
      SAFE_DELETE(m_pFileManager);
   }

   GJoshua& GJoshua::Instance()
   {
      static GJoshua l_Instance;
      return l_Instance;
   }

   const GMod& GJoshua::CurrentMod()
   {
      return m_CurrentMod;
   }

   void GJoshua::Console(GConsole* in_pConsole)
   {
      m_pConsole = in_pConsole;
   }

   const GString& GJoshua::ModPath() const
   {
      return m_sModPath;
   }

   void GJoshua::ModPath(const GString& in_sPath)
   {
      m_sModPath = in_sPath;
   }

   const GString& GJoshua::ModulesPath() const
   {
      return m_sModulePath;
   }

   void GJoshua::ModulesPath(const GString& in_sPath)
   {
      m_sModulePath = in_sPath;
   }

   DWORD GJoshua::MainThreadID()
   {
      return m_iMainThreadID;
   }

   bool GJoshua::SetProcessPriorityHigh()
   {
      return static_cast<bool>(SetPriorityClass(GetCurrentProcess(), HIGH_PRIORITY_CLASS));
   }

   bool GJoshua::SetProcessPriorityNormal()
   {
      return static_cast<bool>(SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS));
   }

   bool GJoshua::SetProcessPriorityLow()
   {
      return static_cast<bool>(SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS));
   }

   bool GJoshua::IsOfficial() const
   {
      return Memory::Compare(m_Info, m_CurrentMod.m_Signature.m_iElements, sizeof(m_Info)) == 0;
   }

   EJOSHUA_MSG GJoshua::CreateServer(bool, bool)
   {
      m_pServer = NULL;
      GString l_sServer;
      if(!m_pFileManager->File(L"server.dll", m_ServerDll))
      {
         Log("Couldnt find the server dll in the .glm file or in the directory", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_CREATE_SERVER_ERROR;
      }
      if(!m_ServerDll.Extract(l_sServer))
         Log("Couldnt extract the server dll from the .glm file", MSGTYPE_CRITICAL_ERROR);

      if(!m_ServerLoader.Load(GSString(l_sServer)))
      {
         Log("Couldnt load/find the server DLL (server.dll)...", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_CREATE_SERVER_ERROR;
      }
      Log("Server dll successfully loaded");
      Log("Getting server instance (Object)");
      m_pServer = static_cast<GGameServerItf*>(m_ServerLoader.Object("Get_Server"));
      if(!m_pServer)
      {
         Log("Couldnt get server instance (Object failed)", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_CREATE_SERVER_ERROR;
      }
      Log("Server instance correctly created");
      m_pServer->setLocation("");
      Log("Initializing the server ... ");
      if(m_pServer->Initialize() != GAME_OK)
      {
         Log("Error Initializing the server dll", MSGTYPE_CRITICAL_ERROR);
         return JOSHUA_INIT_SERVER_ERROR;
      }

      if(g_Joshua.ServerName() == L"")
         ServerName(L"SuperPower 2 Server");
      m_pServer->ScenarioName(L"Free For All");
      Log("Server successfully started !!! ");
      return JOSHUA_OK;
   }

   bool GJoshua::Quit()
   {
      if(m_ServerMutexHandle && m_bSpawnedServer && m_pClient && m_bConnectedToServer)
      {
         GGameEventSPtr l_Event = CREATE_GAME_EVENT(Event::GSystemGameEvent);
         static_cast<Event::GSystemGameEvent*>(l_Event.get())->SystemEventType(Event::GSystemGameEvent::TERMINATE_SERVER);
         l_Event->m_iSource = m_pClient->Id();
         l_Event->m_iTarget = Event::ESpecialTargets::Server;
         RaiseEvent(l_Event);
      }
      else if(m_bRunningAsServer)
      {
         g_Joshua.SendDisconnectionReasonToPlayer(Event::ESpecialTargets::BroadcastHumanPlayers,
                                                   ConnectionLostReason::TerminatedByHost);
      }
      m_Status = JSTATUS_SHUTTING_DOWN;
      return true;
   }

   void GJoshua::IterateAI()
   {
      const REAL64 l_fClock = m_fClock;
      if(l_fClock >= m_fNextAIIteration)
      {
         if(!m_ActivePlayers.empty())
         {
            if(m_LastPlayerIterated != m_ActivePlayers.end())
               ++m_LastPlayerIterated;
            if(m_LastPlayerIterated == m_ActivePlayers.end())
               m_LastPlayerIterated = m_ActivePlayers.begin();
            if(m_LastPlayerIterated->second)
               EHE::GManager::Iterate(m_LastPlayerIterated->second->ModID(), m_fGameTime);
         }
         m_fNextAIIteration = l_fClock + m_fAIIterationPeriod;
      }
   }

   bool GJoshua::MustIterateAI() const
   {
      return m_bIterateAI;
   }

   void GJoshua::MustIterateAI(const bool in_bIterateAI)
   {
      m_bIterateAI = in_bIterateAI;
   }

   REAL64 GJoshua::AIIterationPeriod() const
   {
      return m_fAIIterationPeriod;
   }

   void GJoshua::AIIterationPeriod(REAL64 in_fPeriod)
   {
      m_fAIIterationPeriod = in_fPeriod;
   }

   REAL64 GJoshua::Clock() const
   {
      return m_fClock;
   }

   REAL64 GJoshua::GameTime() const
   {
      return m_fGameTime;
   }

   REAL64 GJoshua::GameTime()
   {
      return m_fGameTime;
   }

   REAL64 GJoshua::GameTimeImmediate() const
   {
      return (m_TimeCounter.GetPrecisionTime() - m_fStartClock - m_fStartGameClock) *
             m_fGameSpeed + m_fStartGameTime;
   }

   void GJoshua::GameTime(REAL64 in_fNewTime)
   {
      m_SyncMutex.Lock();
      const REAL64 l_fPreviousTime = m_fGameTime;
      m_fGameTime = in_fNewTime;
      m_fStartGameTime = in_fNewTime;
      m_fStartGameClock = m_TimeCounter.GetPrecisionTime() - m_fStartClock;
      if(m_pClient)
      {
         m_fSyncGameTimeValue = m_fGameTime;
         m_fSyncGameSpeedValue = m_fGameSpeed;
         m_fSyncGameTimeClock = m_fStartGameClock;
      }
      else if(m_pServer && m_bAutoGameTimeSpeedSync)
      {
         GGameTimeSyncTimeChange l_Change;
         l_Change.m_fSpeedAtChange = m_fGameSpeed;
         l_Change.m_fPreviousTime = l_fPreviousTime;
         l_Change.m_fNewTime = in_fNewTime;
         BroadcastPacketUDP(&l_Change, sizeof(l_Change), EUdpPacketType::SDKPacket);
      }
      m_SyncMutex.Unlock();
   }

   REAL64 GJoshua::GameSpeed() const
   {
      return m_fGameSpeed;
   }

   void GJoshua::GameSpeed(REAL64 in_fNewSpeed)
   {
      const REAL64 l_fPreviousSpeed = m_fGameSpeed;
      m_fGameSpeed = in_fNewSpeed;
      m_fStartGameTime = m_fGameTime;
      m_fStartGameClock = m_fClock;
      if(m_pServer && m_bAutoGameTimeSpeedSync)
      {
         GGameTimeSyncSpeedChange l_Change;
         l_Change.m_fTimeAtChange = m_fGameTime;
         l_Change.m_fPreviousSpeed = l_fPreviousSpeed;
         l_Change.m_fNewSpeed = in_fNewSpeed;
         BroadcastPacketUDP(&l_Change, sizeof(l_Change), EUdpPacketType::SDKPacket);
      }
   }

   bool GJoshua::StringTableInit(const GFile& in_File)
   {
      m_pStringTable = new GStringTable;
      if(!m_pStringTable->Open(in_File))
      {
         SAFE_DELETE(m_pStringTable);
         return false;
      }
      return true;
   }

   GStringTable* GJoshua::StringTable()
   {
      return m_pStringTable;
   }

   void GJoshua::IterateSteam()
   {
      if(mSteamWrapper)
         mSteamWrapper->Iterate();
   }

   GString GJoshua::GetSteamLanguage()
   {
      if(mSteamWrapper && mSteamWrapper->SteamPresent())
         return GString(mSteamWrapper->mLanguage);
      return "english";
   }

   void GJoshua::PassSteamAchievement(int in_iID)
   {
      if(mSteamWrapper)
         mSteamWrapper->PassAchievement(in_iID);
   }

   void GJoshua::ServerSetSteamAchievementState(int in_iID, bool in_bState)
   {
      if(mSteamWrapperServer && (UINT32)in_iID <= NB_ACHIEVEMENTS - 1)
         mSteamWrapperServer->SetAchievementState(in_iID, in_bState);
   }

   bool GJoshua::ServerGetSteamAchievementState(int in_iID)
   {
      if(mSteamWrapperServer && (UINT32)in_iID <= NB_ACHIEVEMENTS - 1)
         return mSteamWrapperServer->GetAchievementState(in_iID);
      return false;
   }

   bool GJoshua::Log(const GString& in_sMsg, EMessageType in_eType)
   {
      GString l_sPrefix;
      switch(in_eType)
      {
         case MSGTYPE_WARNING:
            l_sPrefix = "WARNING: ";
            break;
         case MSGTYPE_ERROR:
            l_sPrefix = "*****\r\nERROR: ";
            break;
         case MSGTYPE_CRITICAL_ERROR:
            l_sPrefix = "*****\r\nCRITICAL ERROR:\r\n****\r\n\t";
            break;
         case MSGTYPE_FATAL_ERROR:
            l_sPrefix = "###########\r\nFATAL ERROR:\r\n###########\r\n\t";
            break;
         default:
            l_sPrefix = "";
            break;
      }
      if(m_pConsole)
         m_pConsole->Printf(L"%s %s", l_sPrefix.c_str(), in_sMsg.c_str());
      if(m_pLogger)
         m_pLogger->Log(in_eType, in_sMsg);
      return true;
   }

   bool GJoshua::Log(const GString& in_sMsg, const GString& in_sLocation, EMessageType in_eType)
   {
      GString l_sMessage = in_sMsg + L" in " + in_sLocation;
      return Log(l_sMessage, in_eType);
   }
}
