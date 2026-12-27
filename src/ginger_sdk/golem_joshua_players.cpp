#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   INT32 GJoshua::NextID()
   {
      return m_iNextID++;
   }

   INT32 GJoshua::AdminPlayerID()
   {
      return m_iAdminPlayer;
   }

   void GJoshua::AdminPlayerID(INT32 in_iAdminPlayerID)
   {
      m_iAdminPlayer = in_iAdminPlayerID;
   }

   GPlayer* GJoshua::ActivePlayer(INT32 in_iID)
   {
      GPlayers::iterator l_It = m_ActivePlayers.find(in_iID);
      return l_It == m_ActivePlayers.end() ? NULL : l_It->second;
   }

   GPlayer* GJoshua::ActivePlayerByModID(INT32 in_iModID)
   {
      map<INT32, INT32>::iterator l_It = m_MapModIDActivePlayerID.find(in_iModID);
      if(l_It == m_MapModIDActivePlayerID.end())
         return NULL;
      return ActivePlayer(l_It->second);
   }

   GPlayer* GJoshua::HumanPlayer(INT32 in_iID)
   {
      m_PlayerListMutex.Lock();
      GPlayers::iterator l_It = m_HumanPlayers.find(in_iID);
      if(l_It == m_HumanPlayers.end())
      {
         m_PlayerListMutex.Unlock();
         Log("GJoshua::HumanPlayer : Human player not found", MSGTYPE_WARNING);
         return NULL;
      }
      m_PlayerListMutex.Unlock();
      return l_It->second;
   }

   GPlayer* GJoshua::FindPlayer(INT32 in_iID)
   {
      m_PlayerListMutex.Lock();
      GPlayers::iterator l_It = m_HumanPlayers.find(in_iID);
      if(l_It == m_HumanPlayers.end())
      {
         m_PlayerListMutex.Unlock();
         l_It = m_ActivePlayers.find(in_iID);
         if(l_It == m_ActivePlayers.end())
            return NULL;
         return l_It->second;
      }
      m_PlayerListMutex.Unlock();
      return l_It->second;
   }

   INT32 GJoshua::NbActivePlayers()
   {
      return static_cast<INT32>(m_ActivePlayers.size());
   }

   const GPlayers& GJoshua::ActivePlayers()
   {
      return m_ActivePlayers;
   }

   const GPlayers& GJoshua::HumanPlayers()
   {
      return m_HumanPlayers;
   }

   GGenericNetworkClient* GJoshua::ClientByAddress(const sockaddr_in& in_ClientAddress)
   {
      GGenericNetworkClient* l_pClient = NULL;
      m_PlayerListMutex.Lock();
      hash_map<GSocketAddr, INT32>::iterator l_It = m_ClientAddrToPlayerID.find(GSocketAddr(in_ClientAddress));
      if(l_It != m_ClientAddrToPlayerID.end() && m_HumanPlayers.count(l_It->second) == 1)
         l_pClient = static_cast<GGenericNetworkClient*>(HumanPlayer(l_It->second)->Client());
      m_PlayerListMutex.Unlock();
      return l_pClient;
   }

   EJOSHUA_MSG GJoshua::ActivatePlayer(GPlayer* in_pPlayer)
   {
      if(!in_pPlayer)
      {
         g_Joshua.Log("Invalid player pointer");
         return JOSHUA_INVALID_PLAYER;
      }
      if(in_pPlayer->ModID() <= 0)
      {
         g_Joshua.Log("Invalid Mod ID to activate player");
         return JOSHUA_INVALID_PLAYER;
      }
      if(!in_pPlayer->Id())
      {
         g_Joshua.Log("Player ID 0 is the server and should not be in the activate list");
         return JOSHUA_INVALID_PLAYER;
      }

      m_MapModIDActivePlayerID[in_pPlayer->ModID()] = in_pPlayer->Id();
      m_ActivePlayers[in_pPlayer->Id()] = in_pPlayer;
      in_pPlayer->PlayerStatus(PLAYER_STATUS_ACTIVE);
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::DeletePlayer(INT32 in_iID)
   {
      m_PlayerListMutex.Lock();
      GPlayers::iterator l_It = m_ActivePlayers.find(in_iID);
      if(l_It != m_ActivePlayers.end())
      {
         if(m_LastPlayerIterated == l_It)
            ++m_LastPlayerIterated;
         if(!m_HumanPlayers.count(l_It->first))
         {
            delete l_It->second->Client();
            SAFE_DELETE(l_It->second);
         }
         else
         {
            l_It->second->PlayerStatus(PLAYER_STATUS_IDLE);
         }
         m_ActivePlayers.erase(l_It);
         m_MapModIDActivePlayerID.erase(in_iID);
      }
      m_PlayerListMutex.Unlock();
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::DeleteAllPlayers()
   {
      m_PlayerListMutex.Lock();
      GPlayers::iterator l_It = m_ActivePlayers.begin();
      while(l_It != m_ActivePlayers.end())
      {
         GPlayers::iterator l_Current = l_It++;
         if(!m_HumanPlayers.count(l_Current->first))
         {
            delete l_Current->second->Client();
            SAFE_DELETE(l_Current->second);
            m_ActivePlayers.erase(l_Current);
         }
         else
         {
            l_Current->second->PlayerStatus(PLAYER_STATUS_IDLE);
            m_ActivePlayers.erase(l_Current);
         }
      }
      m_LastPlayerIterated = m_ActivePlayers.end();
      m_MapModIDActivePlayerID.clear();
      m_PlayerListMutex.Unlock();
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::ReplaceHumanByAIPlayer(GPlayer* in_pPlayer)
   {
      if(in_pPlayer->PlayerStatus() == PLAYER_STATUS_ACTIVE)
      {
         in_pPlayer->PlayerStatus(PLAYER_STATUS_IDLE);
         if(m_LastPlayerIterated->first == in_pPlayer->Id())
            ++m_LastPlayerIterated;
         m_ActivePlayers.erase(in_pPlayer->Id());

         GPlayer* l_pPlayer = new GPlayer;
         l_pPlayer->Id(g_Joshua.NextID());
         l_pPlayer->ModID(in_pPlayer->ModID());
         GClientAI* l_pClient = new GClientAI;
         l_pClient->Id(l_pPlayer->Id());
         l_pPlayer->Client(l_pClient, true);
         ActivatePlayer(l_pPlayer);
      }
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::ReplaceAIPlayerByHuman(GPlayer* in_pPlayer)
   {
      if(!in_pPlayer)
      {
         g_Joshua.Log("Invalid player pointer");
         return JOSHUA_INVALID_PLAYER;
      }
      GPlayer* l_pAI = FindPlayer(m_MapModIDActivePlayerID[in_pPlayer->ModID()]);
      if(!l_pAI)
      {
         g_Joshua.Log("Trying to replace an AI player that doesnt exist");
         return JOSHUA_ERROR;
      }
      if(!l_pAI->AIControlled())
      {
         g_Joshua.Log("Trying to replace a human player");
         return JOSHUA_ERROR;
      }

      if(m_LastPlayerIterated->first == l_pAI->Id())
         ++m_LastPlayerIterated;
      m_ActivePlayers.erase(l_pAI->Id());
      delete l_pAI->Client();
      delete l_pAI;
      return ActivatePlayer(in_pPlayer);
   }

   EJOSHUA_MSG GJoshua::RemoveHumanPlayer(INT32 in_iPlayerKey, bool in_bReplaceByAI)
   {
      g_Joshua.Log(L"Removing human player Id: " + GString(in_iPlayerKey));
      GPlayer* l_pPlayer = HumanPlayer(in_iPlayerKey);
      if(!l_pPlayer)
      {
         g_Joshua.Log("Pointer not found");
         return JOSHUA_INVALID_PLAYER;
      }
      if(l_pPlayer->AIControlled() == true)
      {
         g_Joshua.Log("Trying to remove an AI Player in the RemoveHumanPlayer Method");
         return JOSHUA_INVALID_PLAYER;
      }

      m_PlayerListMutex.Lock();
      GGenericNetworkClient* l_pClient = static_cast<GGenericNetworkClient*>(l_pPlayer->Client());
      const INT32 l_iClientID = l_pClient->Id();
      const sockaddr_in l_Address = l_pClient->m_InternetAddress;
      l_pClient->Terminate(true);
      delete l_pClient;
      const GPlayers::iterator l_Human = m_HumanPlayers.find(in_iPlayerKey);
      m_vReceivedUDPConnect.erase(l_iClientID);
      m_ClientAddrToPlayerID.erase(l_Address);
      m_HumanPlayers.erase(l_Human);
      g_Joshua.Log("Player successfully removed");
      m_PlayerListMutex.Unlock();

      m_pServer->OnPlayerDisconnect(l_pPlayer);
      if(l_pPlayer->PlayerStatus() == PLAYER_STATUS_ACTIVE)
      {
         if(in_bReplaceByAI)
         {
            GClientAI* l_pAI = new GClientAI;
            l_pAI->Id(l_iClientID);
            l_pPlayer->Id(l_iClientID);
            l_pPlayer->Client(l_pAI, true);
         }
         else
         {
            GPlayers::iterator l_It = m_ActivePlayers.find(in_iPlayerKey);
            if(l_It == m_LastPlayerIterated)
               ++m_LastPlayerIterated;
            m_ActivePlayers.erase(l_It);
         }
      }

      if(!m_pServer->CountHumanPlayers() && m_iMaxPlayers <= 1)
      {
         Log(L"The lone client of this single-player game has been disconnected. Quitting");
         g_Joshua.Quit();
         exit(0);
      }
      if(l_iClientID == g_Joshua.m_iAdminPlayer)
      {
         if(m_pServer->CountHumanPlayers())
         {
            const INT32 l_iAdmin = m_HumanPlayers.begin()->first;
            g_Joshua.m_iAdminPlayer = l_iAdmin;
         }
         else
            g_Joshua.m_iAdminPlayer = -1;
      }
      return JOSHUA_OK;
   }

   void GJoshua::Banned(INT32 in_iClientID)
   {
      GPlayer* l_pPlayer = HumanPlayer(in_iClientID);
      if(l_pPlayer)
      {
         GGenericNetworkClient* l_pClient = static_cast<GGenericNetworkClient*>(l_pPlayer->Client());
         m_bannedMacAddressList.push_back(l_pClient->m_MacAddress);
         SaveBanPlayerList();
      }
   }

   void GJoshua::ClearBanList()
   {
      m_bannedMacAddressList.clear();
      g_Joshua.Log("Banned player list clear");
      SaveBanPlayerList();
   }

   void GJoshua::SaveBanPlayerList()
   {
      FILE* l_pFile = fopen("BanList.txt", "w");
      if(l_pFile)
      {
         list<GString>::iterator l_It = m_bannedMacAddressList.begin();
         while(l_It != m_bannedMacAddressList.end())
         {
            const string l_sAddress = string(*l_It);
            fprintf(l_pFile, "%s\n", l_sAddress.c_str());
            ++l_It;
         }
         fclose(l_pFile);
      }
   }

   void GJoshua::LoadBanPlayerList()
   {
      m_bannedMacAddressList.clear();
      FILE* l_pFile = fopen("BanList.txt", "r");
      if(l_pFile)
      {
         char l_sAddress[1024];
         while(fscanf(l_pFile, "%s\n", l_sAddress) != EOF)
            m_bannedMacAddressList.push_back(GString(l_sAddress));
         fclose(l_pFile);
      }
   }
}
