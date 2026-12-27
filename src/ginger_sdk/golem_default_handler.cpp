#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace Event
{
   GDefaultHandler::GDefaultHandler()
   {
   }

   GDefaultHandler::~GDefaultHandler()
   {
   }

   bool GDefaultHandler::HandleChatEvents(GGameEventSPtr in_Event)
   {
      const GChatEvent* l_pChat = static_cast<const GChatEvent*>(in_Event.get());
      g_Joshua.Client()->OnChatMessage(l_pChat->m_iSource, l_pChat->m_Message, l_pChat->m_bPrivate);
      return true;
   }

   bool GDefaultHandler::HandleSystemEvents(GGameEventSPtr in_Event)
   {
      GSystemGameEvent* l_pEvent = static_cast<GSystemGameEvent*>(in_Event.get());
      switch(l_pEvent->SystemEventType())
      {
         case GSystemGameEvent::TERMINATE_SERVER:
            if(l_pEvent->m_iSource == g_Joshua.AdminPlayerID() || l_pEvent->m_iSource == ESpecialTargets::Server)
               g_Joshua.Quit();
            break;

         case GSystemGameEvent::KICK_PLAYER:
            if(in_Event->m_iSource == g_Joshua.AdminPlayerID() &&
               l_pEvent->m_iSystemEventData != g_Joshua.AdminPlayerID())
            {
               g_Joshua.SendDisconnectionReasonToPlayer(l_pEvent->m_iSystemEventData, ConnectionLostReason::KickedFromServer);
               g_Joshua.RemoveHumanPlayer(l_pEvent->m_iSystemEventData);
            }
            break;

         case GSystemGameEvent::BAN_PLAYER:
            if(in_Event->m_iSource == g_Joshua.AdminPlayerID() &&
               l_pEvent->m_iSystemEventData != g_Joshua.AdminPlayerID())
            {
               g_Joshua.Banned(l_pEvent->m_iSystemEventData);
               g_Joshua.SendDisconnectionReasonToPlayer(l_pEvent->m_iSystemEventData, ConnectionLostReason::BanFromServer);
               g_Joshua.RemoveHumanPlayer(l_pEvent->m_iSystemEventData);
            }
            break;

         case GSystemGameEvent::BANNED_PLAYER_LIST_COMMAND:
            if(l_pEvent->m_iSource == g_Joshua.AdminPlayerID() && l_pEvent->m_iSystemEventData == 1)
               g_Joshua.ClearBanList();
            break;

         case GSystemGameEvent::DISCONNECT:
            g_Joshua.m_eLastConnectionError = static_cast<ConnectionLostReason::Enum>(l_pEvent->m_iSystemEventData);
            break;

         default:
            break;
      }
      return true;
   }

   bool GDefaultHandler::HandleDBQuery(GGameEventSPtr in_Event)
   {
      if(!g_Joshua.Database())
         return false;

      GEventDBQuery* l_pQuery = static_cast<GEventDBQuery*>(in_Event.get());
      GGameEventSPtr l_Result = CREATE_GAME_EVENT(GEventDBQueryResult);
      l_Result->m_iSource = ESpecialTargets::Server;
      l_Result->m_iTarget = l_pQuery->m_iSource;
      GEventDBQueryResult* l_pResult = static_cast<GEventDBQueryResult*>(l_Result.get());
      l_pResult->m_bAsync = l_pQuery->m_bAsync;
      l_pResult->m_iQueryID = l_pQuery->m_iQueryID;
      l_pResult->m_iErrorCode = DB::DB_NO_ERROR;

      for(UINT32 i = 0; i < l_pQuery->m_iQueryCount; ++i)
      {
         DB::GTable l_Table;
         const GSString l_sQuery = l_pQuery->FetchQueryString();
         const DB::EError l_eError = g_Joshua.QueryDB(l_sQuery, l_Table);
         if(l_eError != DB::DB_NO_ERROR)
         {
            l_pResult->ResultCode(l_eError);
            break;
         }
         l_pResult->AddQueryResult(l_Table);
      }
      g_Joshua.RaiseEvent(l_Result);
      return true;
   }

   bool GDefaultHandler::HandleDBQueryResults(GGameEventSPtr in_Event)
   {
      GEventDBQueryResult* l_pResult = static_cast<GEventDBQueryResult*>(in_Event.get());
      GEventDBQueryResult::GDBQueryResultHolder l_Holder(in_Event);
      if(l_pResult->m_bAsync)
         return g_Joshua.Client()->CallDBRequestResultHandler(l_Holder);

      HANDLE l_WaitEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE,
                                    (L"SyncDBQueryWait" + GString(l_pResult->m_iQueryID)).c_str());
      if(!l_WaitEvent)
      {
         g_Joshua.Log(L"No waiting event for the synchronous request id:" + GString(l_pResult->m_iQueryID),
                      MSGTYPE_ERROR);
         return false;
      }

      HANDLE l_ReturnEvent = CreateEventW(NULL, FALSE, FALSE,
                                        (L"SyncDBQueryWait" + GString(l_pResult->m_iQueryID) + L"_RETURN").c_str());
      m_HolderMutex.Lock();
      m_Holder = &l_Holder;
      m_HolderQueryID = l_pResult->m_iQueryID;
      SetEvent(l_WaitEvent);
      CloseHandle(l_WaitEvent);
      WaitForSingleObject(l_ReturnEvent, 40000);
      m_HolderMutex.Unlock();
      CloseHandle(l_ReturnEvent);
      return true;
   }

   DB::EError GDefaultHandler::WaitForSyncDBRequestResults(UINT32 in_iQueryID, vector<DB::GTable*>& out_Tables)
   {
      HANDLE l_WaitEvent = CreateEventW(NULL, FALSE, FALSE,
                                      (L"SyncDBQueryWait" + GString(in_iQueryID)).c_str());
      if(WaitForSingleObject(l_WaitEvent, 40000) != WAIT_OBJECT_0)
      {
         CloseHandle(l_WaitEvent);
         g_Joshua.Log("Waiting for the results of a synchronous request timed out", MSGTYPE_ERROR);
         return DB::DB_QUERY_TIMEOUT;
      }
      CloseHandle(l_WaitEvent);

      const DB::EError l_eError = m_Holder->ErrorCode();
      m_Holder->FillTables(out_Tables);
      HANDLE l_ReturnEvent = OpenEventW(EVENT_MODIFY_STATE, FALSE,
                                      (L"SyncDBQueryWait" + GString(in_iQueryID) + L"_RETURN").c_str());
      SetEvent(l_ReturnEvent);
      CloseHandle(l_ReturnEvent);
      return l_eError;
   }
}
}
