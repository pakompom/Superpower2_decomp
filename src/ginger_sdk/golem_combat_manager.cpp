#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   namespace Combat
   {
      GManager::GManager()
      {
         m_QuickRandom.Seed(static_cast<UINT32>(clock()));
         m_fClock = 0.0;
         m_pCombatOverHandlerFunc = NULL;
         m_pCombatOverHandlerInstance = NULL;
         m_pArenaConstrFunc = NULL;
      }

      GManager::~GManager()
      {
      }

      GManager& GManager::Instance()
      {
         static GManager l_Manager;
         return l_Manager;
      }

      void GManager::Iterate(REAL64 in_fTime)
      {
         m_fClock = in_fTime;

         vector<INT32> l_vFinished;
         for(vector<GArena*>::iterator i = m_vArenas.begin(); i != m_vArenas.end(); ++i)
         {
            const EBattleStatus::Enum l_Status = (*i)->Iterate();
            if(l_Status == EBattleStatus::Over || l_Status == EBattleStatus::Aborted)
            {
               NotifyCombatOver(l_Status, *i);
               l_vFinished.push_back(i - m_vArenas.begin());
            }
         }

         reverse(l_vFinished.begin(), l_vFinished.end());
         for(size_t i = 0; i < l_vFinished.size(); ++i)
            g_CombatManager.DeleteArena(m_vArenas[l_vFinished[i]]);
      }

      void GManager::Shutdown()
      {
         const vector<GArena*> l_vArenas(m_vArenas);
         for(size_t i = 0; i < l_vArenas.size(); ++i)
            DeleteArena(l_vArenas[i]);
         m_vArenas.clear();
      }

      GArena* GManager::CreateArena(UINT32 in_iId, const GVector2D<REAL32>& in_Coord)
      {
         GArenaInfo* l_pInfo = g_Joshua.UnitManager().CreateArenaInfo();
         l_pInfo->m_Coordinate = in_Coord;
         l_pInfo->m_iId = in_iId;
         g_Joshua.UnitManager().AddNewArenaInfo(l_pInfo);

         GArena* l_pArena = m_pArenaConstrFunc();
         l_pArena->m_pArenaInfo = l_pInfo;
         m_vArenas.push_back(l_pArena);
         return l_pArena;
      }

      GArena* GManager::CreateArena(GOBuffer& in_Buffer)
      {
         GArena* l_pArena = m_pArenaConstrFunc();
         l_pArena->Unserialize(in_Buffer);
         m_vArenas.push_back(l_pArena);
         return l_pArena;
      }

      GArena* GManager::Arena(UINT32 in_iId)
      {
         for(vector<GArena*>::const_iterator l_Arena = m_vArenas.begin(); l_Arena != m_vArenas.end(); ++l_Arena)
         {
            if((*l_Arena)->Info()->m_iId == in_iId)
               return *l_Arena;
         }
         return NULL;
      }

      bool GManager::DeleteArena(GArena* in_pArena)
      {
         vector<GArena*>::iterator l_Arena = find(m_vArenas.begin(), m_vArenas.end(), in_pArena);
         delete in_pArena;
         m_vArenas.erase(l_Arena);
         return true;
      }

      REAL32 GManager::RandomReal()
      {
         return m_QuickRandom.RandomReal();
      }

      bool GManager::RegisterOnCombatOverHandler(CALLBACK_HANDLER_void_int_pvoid in_pFunc, void* in_pHandlerInstance)
      {
         if(!in_pHandlerInstance || !in_pFunc)
            return false;

         m_pCombatOverHandlerFunc = in_pFunc;
         m_pCombatOverHandlerInstance = in_pHandlerInstance;
         return true;
      }

      void GManager::NotifyCombatOver(EBattleStatus::Enum in_Status, GArena* in_pArena)
      {
         if(m_pCombatOverHandlerFunc && m_pCombatOverHandlerInstance)
         {
            GCallbackHandlerItf* l_pHandler = static_cast<GCallbackHandlerItf*>(m_pCombatOverHandlerInstance);
            (l_pHandler->*m_pCombatOverHandlerFunc)(in_Status, in_pArena);
         }
      }

      void GManager::RegisterArenaCreationFunc(ARENA_CONSTR_FUNCTION in_pFunc)
      {
         m_pArenaConstrFunc = in_pFunc;
      }

      REAL64 GManager::Clock()
      {
         return m_fClock;
      }

      const vector<GArena*>& GManager::Arenas()
      {
         return m_vArenas;
      }
   }
}
