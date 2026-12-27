#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_steam_wrapper_types.h"

namespace SDK
{
   // Steam server shutdown needs the lobby state owned by the server network interface.
   void ShutdownSteamGameServer();

   EJOSHUA_MSG GJoshua::Iterate()
   {
      m_fClock = m_TimeCounter.GetPrecisionTime() - m_fStartClock;
      m_fGameTime = (m_fClock - m_fStartGameClock) * m_fGameSpeed + m_fStartGameTime;
      if(m_bRunningAsServer)
         return IterateAsServer();
      return IterateAsClient();
   }

   EJOSHUA_MSG GJoshua::IterateAsClient()
   {
      m_RaiseEventMutex.Lock();
      if(m_bJustDisconnected)
      {
         m_bConnectedToServer = false;
         m_bJustDisconnected = false;
         m_pClient->OnServerDisconnected(m_eLastConnectionError);
         g_Joshua.m_eLastConnectionError = ConnectionLostReason::TotalReason;
      }
      else if(m_bJustConnected)
      {
         const bool l_bConnected = m_bConnectedToServer;
         m_bJustConnected = false;
         NotifyConnectionToClient(l_bConnected);
      }
      m_RaiseEventMutex.Unlock();

      RequestGameTimeSync();
      if(m_pGUIManager)
      {
         m_pGUIManager->ReleaseAsyncObjects();
         m_pGUIManager->Update();
      }
      if(m_pRenderer)
         m_pRenderer->Render();
      if(m_pSoundPlayer)
         m_pSoundPlayer->Iterate();
      if(m_pClient)
      {
         m_pClient->Iterate(NULL);
         m_pClient->RGAPIIterate();

         const REAL64 l_fStart = m_TimeCounter.GetPrecisionTime();
         bool l_bProcessed;
         REAL64 l_fNow;
         do
         {
            l_bProcessed = m_pClient->PopAndCall();
            l_fNow = m_TimeCounter.GetPrecisionTime();
         }
         while(l_bProcessed && l_fNow - l_fStart < 0.05);
      }
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::IterateAsServer()
   {
      const INT64 l_iStart = GDateTime::Now().Serialize();
      m_PlayerListMutex.Lock();
      for(size_t i = 0; i < m_vPendingPlayers.size(); ++i)
      {
         GPlayer* l_pPlayer = m_vPendingPlayers[i].first;
         GGenericNetworkClient* l_pClient = static_cast<GGenericNetworkClient*>(l_pPlayer->Client());
         l_pClient->Run(NULL);
         bool l_bLostPlayer = false;
         while(!l_pClient->m_bIsReceivingThreadRunning)
         {
            if(l_pClient->Status() == e_Thread_Inactive)
            {
               g_Joshua.Log("Lost a player during its connection");
               l_bLostPlayer = true;
               break;
            }
            Util::Sleep(0.001);
         }
         if(l_bLostPlayer)
            continue;
         g_Joshua.m_HumanPlayers[l_pPlayer->Id()] = l_pPlayer;
         const GSocketAddr l_Address(m_vPendingPlayers[i].second);
         g_Joshua.m_ClientAddrToPlayerID[l_Address] = l_pPlayer->Id();
         l_pClient->m_InternetAddress = m_vPendingPlayers[i].second;
         if(g_Joshua.m_iAdminPlayer == -1)
            g_Joshua.m_iAdminPlayer = l_pPlayer->Id();
         m_pServer->OnNewPlayerJoined(l_pPlayer);
         m_pServer->RGAPIDirty();
      }
      m_vPendingPlayers.clear();
      m_PlayerListMutex.Unlock();

      set<INT32> l_DisconnectedPlayers;
      for(GPlayers::iterator i = m_ActivePlayers.begin(); i != m_ActivePlayers.end(); ++i)
      {
         if(i->second->AIControlled())
            i->second->Client()->Iterate(NULL);
      }

      m_PlayerListMutex.Lock();
      for(GPlayers::iterator i = m_HumanPlayers.begin(); i != m_HumanPlayers.end(); ++i)
      {
         GGenericNetworkClient* l_pClient = static_cast<GGenericNetworkClient*>(i->second->Client());
         if(!l_pClient->m_connected)
            l_DisconnectedPlayers.insert(i->first);
      }
      for(set<INT32>::const_iterator i = l_DisconnectedPlayers.begin(); i != l_DisconnectedPlayers.end(); ++i)
      {
         RemoveHumanPlayer(m_HumanPlayers[*i]->Id());
         m_pServer->RGAPIDirty();
      }
      m_PlayerListMutex.Unlock();

      l_DisconnectedPlayers.clear();
      m_pServer->Iterate(NULL);
      while(m_pServer->PopAndCall())
      {
      }
      if(m_bIterateAI && GameSpeed() > 0.0)
         IterateAI();
      m_pServer->RGAPIIterate();

      const INT64 l_iNow = GDateTime::Now().Serialize();
      // BUG: Integer division discards fractional seconds before the frame delay is calculated.
      const REAL32 l_fElapsed = static_cast<REAL32>((l_iNow - l_iStart) / 10);
      const REAL32 l_fWait = 1.f / SERVER_NB_ITERATIONS_BY_SEC - l_fElapsed;
      if(l_fWait > 0.f)
         Util::Sleep(l_fWait);
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::Shutdown()
   {
      if(m_Status != JSTATUS_SHUTTING_DOWN)
         return JOSHUA_INVALID_STATE;

      SAFE_DELETE(mSteamWrapperServer);
      if(m_pServer)
         ShutdownSteamGameServer();
      if(mSteamWrapper)
      {
         mSteamWrapper->Shutdown();
         SAFE_DELETE(mSteamWrapper);
      }

      Disconnect();
      SAFE_SHUTDOWN(m_pClient);
      if(m_pServer)
      {
         g_Joshua.Private(true);
         CloseHandle(m_ServerMutexHandle);
      }
      SAFE_SHUTDOWN(m_pServer);
      EHE::GManager::Clear();

      Util::StopThread(m_iThreadAcceptFromNetwork);
      Util::StopThread(m_iThreadReceiveMsgFromServer);
      Util::StopThread(m_iThreadReceiveUDP);
      m_PlayerListMutex.Lock();
      for(GPlayers::iterator i = m_ActivePlayers.begin(); i != m_ActivePlayers.end(); ++i)
      {
         GPlayer* l_pPlayer = i->second;
         if(l_pPlayer->AIControlled())
         {
            delete l_pPlayer->Client();
            delete l_pPlayer;
         }
      }
      m_ActivePlayers.clear();
      for(GPlayers::iterator i = m_HumanPlayers.begin(); i != m_HumanPlayers.end(); ++i)
      {
         GPlayer* l_pPlayer = i->second;
         delete l_pPlayer->Client();
         delete l_pPlayer;
      }
      m_HumanPlayers.clear();
      m_ClientAddrToPlayerID.clear();
      m_PlayerListMutex.Unlock();

      SAFE_SHUTDOWN(m_pGUIManager);
      SAFE_DELETE(m_pGUIManager);
      if(m_pRenderer)
      {
         GString l_sFPS = "FPS: ";
         l_sFPS += GString(m_pRenderer->Get_FPS());
         Log(l_sFPS);
         m_pRenderer->Close();
         m_pRenderer->Release();
      }
      if(m_pSoundPlayer)
      {
         m_pSoundPlayer->Close();
         m_pSoundPlayer->Release();
      }
      Combat::GManager::Instance().Shutdown();
      SAFE_SHUTDOWN(m_pUnitManager);
      SAFE_DELETE(m_pUnitManager);

      SAFE_DELETE(m_pClient);
      m_ClientLoader.Unload();
      SAFE_DELETE(m_pServer);
      m_ServerLoader.Unload();
      SAFE_DELETE(m_pDatabase);
      m_DBLoader.Unload();
      SAFE_DELETE(m_pSoundPlayer);
      m_SoundLoader.Unload();
      m_RendererLoader.Unload();

      m_ServerDll.Unextract();
      m_ClientDll.Unextract();
      GFileManager* l_pFileManager = m_pFileManager;
      m_Status = JSTATUS_SHUTTED_DOWN;
      l_pFileManager->Close();
      SAFE_DELETE(m_pThreadPool);
      if(m_pStringTable)
         m_pStringTable->Close();
      SAFE_DELETE(m_pStringTable);
      SAFE_DELETE(m_pLogger);
      WSACleanup();
      return JOSHUA_OK;
   }
}
