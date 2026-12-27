#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "../includes/Hector/golem_compression.h"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include <locale>

namespace SDK
{
   EJOSHUA_MSG GJoshua::RegisterEvents()
   {
      if(!m_pEventManager->RegisterEvent(e_EVT_QUIT_PROGRAM, (EVENT_HANDLING_FUNC_PTR)&GJoshua::OnTerminate, this))
      {
         Log("Registering e_EVT_QUIT_PROGRAM failed", MSGTYPE_ERROR);
         return JOSHUA_REGISTER_EVENTS_ERROR;
      }
      return JOSHUA_OK;
   }

   void GJoshua::OnTerminate(GDynamicData*)
   {
      m_Status = JSTATUS_SHUTTING_DOWN;
   }

   void GJoshua::RegisterGameEventInternal(const GString& in_sEventType,
                                           CREATE_GAME_EVENT_FUNC in_pCreateEventFunc,
                                           CALLBACK_HANDLER_bool_spGE in_pHandlingFunctionStd,
                                           void* in_pHandlingInstanceStd,
                                           CALLBACK_HANDLER_bool_spGE in_pHandlingFunctionAI,
                                           void* in_pHandlingInstanceAI)
   {
      GRegisteredGameEvent l_Event;
      l_Event.m_pGameEventCreationFunc = in_pCreateEventFunc;
      l_Event.m_pGameEventHandlerFuncStd = in_pHandlingFunctionStd;
      l_Event.m_pHandlingInstanceStd = in_pHandlingInstanceStd;
      l_Event.m_sName = in_sEventType;
      l_Event.m_pGameEventHandlerFuncAI = in_pHandlingFunctionAI;
      l_Event.m_pHandlingInstanceAI = in_pHandlingInstanceAI;

      const wchar_t* l_pName = l_Event.m_sName.c_str();
      const locale l_Locale("English_US");
      // BUG: collate::hash takes an exclusive end, so the final character is omitted.
      l_Event.m_iType = use_facet<collate<wchar_t> >(l_Locale).hash(l_pName, l_pName + wcslen(l_pName) - 1);
      m_RegGENameKeyMap[l_Event.m_sName] = l_Event.m_iType;
      m_RegGEKeyMap[l_Event.m_iType] = l_Event;
   }

   UINT32 GJoshua::GameEventKeyInternal(const GString in_sEventType) const
   {
      GRegisteredGEKeyByName::const_iterator l_It = m_RegGENameKeyMap.find(in_sEventType);
      if(l_It != m_RegGENameKeyMap.end())
         return l_It->second;
      return 0;
   }

   GGameEventSPtr GJoshua::CreateGameEventInternal(const GString& in_sEventType)
   {
      return CreateGameEventInternal(m_RegGENameKeyMap[in_sEventType]);
   }

   GGameEventSPtr GJoshua::CreateGameEventInternal(INT32 in_iEventType)
   {
      const GRegisteredGameEvent& l_Registered = m_RegGEKeyMap.find(in_iEventType)->second;
      GGameEventSPtr l_Event = l_Registered.m_pGameEventCreationFunc();
      l_Event->m_iType = l_Registered.m_iType;
      return l_Event;
   }

   void GJoshua::EventHandlerInformation(const GGameEventSPtr& in_Event,
                                         CALLBACK_HANDLER_bool_spGE& out_Function,
                                         void*& out_Instance)
   {
      const INT32 l_iType = in_Event->m_iType;
      const GRegisteredGameEvent& l_Registered = m_RegGEKeyMap[l_iType];
      if(in_Event->m_iTarget == Event::ESpecialTargets::Server || !g_Joshua.Server())
      {
         out_Function = l_Registered.m_pGameEventHandlerFuncStd;
         out_Instance = l_Registered.m_pHandlingInstanceStd;
      }
      else if(g_Joshua.Server())
      {
         out_Function = l_Registered.m_pGameEventHandlerFuncAI;
         out_Instance = l_Registered.m_pHandlingInstanceAI;
      }
   }

   GSPtrINT8 GJoshua::GameEventToStream(const GGameEventSPtr in_Event, INT32& out_iSize)
   {
      GSPtrINT8 l_Result;
      GIBuffer l_Stream;
      GIBuffer l_CompressedStream;
      l_Stream << (INT32)0 << in_Event.get()->m_iType << in_Event.get()->m_bCompressEvent;
      const UINT32 l_iHeaderSize = l_Stream.Size();
      in_Event->Serialize(l_Stream);

      bool l_bCompressed = false;
      const INT32 l_iEventSize = l_Stream.Size() - l_iHeaderSize;
      if(l_iEventSize > 4096 || in_Event.get()->m_bCompressEvent)
      {
         GDataCompressor l_Compressor;
         INT32 l_iCompressedSize;
         GSPtrUINT8 l_Compressed = l_Compressor.Compress(
            reinterpret_cast<const UINT8*>(l_Stream.Data().get()) + l_iHeaderSize,
            l_iEventSize, l_iCompressedSize);
         if(l_iCompressedSize < (INT32)(l_Stream.Size() - l_iHeaderSize))
         {
            l_bCompressed = true;
            l_CompressedStream << (INT32)0 << in_Event.get()->m_iType << true;
            l_CompressedStream << l_iEventSize;
            l_CompressedStream.push(reinterpret_cast<const INT8*>(l_Compressed.get()), l_iCompressedSize);
         }
      }

      if(l_bCompressed)
      {
         l_Result = l_CompressedStream.Data();
         out_iSize = l_CompressedStream.Size();
      }
      else
      {
         l_Result = l_Stream.Data();
         out_iSize = l_Stream.Size();
      }
      *reinterpret_cast<INT32*>(l_Result.get()) = out_iSize;
      return l_Result;
   }

   GGameEventSPtr GJoshua::StreamToGameEvent(const GSPtrINT8 in_StreamBuffer, INT32 in_iStreamSize)
   {
      GOBuffer l_Stream(in_StreamBuffer, in_iStreamSize);
      INT32 l_iEventType;
      bool l_bCompressed;
      l_Stream >> l_iEventType;
      l_Stream >> l_bCompressed;
      GGameEventSPtr l_Event = CreateGameEventInternal(l_iEventType);
      if(!l_Event.get())
      {
         char l_sEventType[32];
         itoa(l_iEventType, l_sEventType, 10);
         GString l_sMessage("Received an invalid game event with type: ");
         l_sMessage += l_sEventType;
         Log(l_sMessage, MSGTYPE_WARNING);
         return l_Event;
      }

      if(l_bCompressed)
      {
         INT32 l_iUncompressedSize;
         l_Stream >> l_iUncompressedSize;
         GDataCompressor l_Compressor;
         GSPtrUINT8 l_Uncompressed = l_Compressor.Uncompress(
            reinterpret_cast<const UINT8*>(l_Stream.PeekPtr()), l_Stream.Remaining(), l_iUncompressedSize);
         l_Uncompressed.IncRef();
         GSPtrINT8 l_UncompressedData(reinterpret_cast<INT8*>(l_Uncompressed.get()));
         l_UncompressedData.IncRef();
         GOBuffer l_UncompressedStream(l_UncompressedData, l_iUncompressedSize);
         l_Event->Unserialize(l_UncompressedStream);
      }
      else
      {
         l_Event->Unserialize(l_Stream);
      }
      return l_Event;
   }

   EJOSHUA_MSG GJoshua::RaiseEventLocal(GGameEventSPtr in_Event)
   {
      m_RaiseEventMutex.Lock();
      if(m_pClient)
         m_pClient->EnqueueEvent(in_Event);
      else if(m_pServer)
         m_pServer->EnqueueEvent(in_Event);
      m_RaiseEventMutex.Unlock();
      return JOSHUA_OK;
   }

   EJOSHUA_MSG GJoshua::RaiseEvent(GGameEventSPtr in_Event)
   {
      using namespace Event::ESpecialTargets;
      if(m_pServer)
      {
         m_RaiseEventMutex.Lock();
         set<GPlayer*> l_Recipients;
         if(in_Event->m_iTarget & SpecialTarget_Flag)
         {
            if(in_Event->m_iTarget & Server_Flag)
            {
               m_pServer->EnqueueEvent(in_Event);
            }
            else if(in_Event->m_iTarget & Broadcast_Flag)
            {
               switch(in_Event->m_iTarget)
               {
                  case BroadcastActiveHumanPlayers:
                     for(GPlayers::iterator i = m_ActivePlayers.begin(); i != m_ActivePlayers.end(); ++i)
                     {
                        if(!i->second->AIControlled())
                           l_Recipients.insert(i->second);
                     }
                     break;

                  case BroadcastActivePlayers:
                     for(GPlayers::iterator i = m_ActivePlayers.begin(); i != m_ActivePlayers.end(); ++i)
                        l_Recipients.insert(i->second);
                     break;

                  case BroadcastIdleHumanPlayers:
                     m_PlayerListMutex.Lock();
                     for(GPlayers::iterator i = m_HumanPlayers.begin(); i != m_HumanPlayers.end(); ++i)
                     {
                        if(i->second->PlayerStatus() == PLAYER_STATUS_IDLE)
                           l_Recipients.insert(i->second);
                     }
                     m_PlayerListMutex.Unlock();
                     break;

                  case BroadcastPlayers:
                     m_PlayerListMutex.Lock();
                     for(GPlayers::iterator i = m_HumanPlayers.begin(); i != m_HumanPlayers.end(); ++i)
                        l_Recipients.insert(i->second);
                     m_PlayerListMutex.Unlock();
                     for(GPlayers::iterator i = m_ActivePlayers.begin(); i != m_ActivePlayers.end(); ++i)
                     {
                        if(i->second->AIControlled())
                           l_Recipients.insert(i->second);
                     }
                     break;

                  case BroadcastHumanPlayers:
                     m_PlayerListMutex.Lock();
                     for(GPlayers::iterator i = m_HumanPlayers.begin(); i != m_HumanPlayers.end(); ++i)
                        l_Recipients.insert(i->second);
                     m_PlayerListMutex.Unlock();
                     break;

                  case BroadcastAIPlayers:
                     m_PlayerListMutex.Lock();
                     for(GPlayers::iterator i = m_ActivePlayers.begin(); i != m_ActivePlayers.end(); ++i)
                     {
                        if(i->second->AIControlled())
                           l_Recipients.insert(i->second);
                     }
                     m_PlayerListMutex.Unlock();
                     break;
               }
            }
         }
         else
         {
            GPlayer* l_pPlayer = FindPlayer(in_Event->m_iTarget);
            if(!l_pPlayer)
               Log("GJoshua::RaiseEvent : Game event is destinated to an unknown player", MSGTYPE_WARNING);
            else
               l_Recipients.insert(l_pPlayer);
         }
         m_RaiseEventMutex.Unlock();

         for(set<GPlayer*>::const_iterator i = l_Recipients.begin(); i != l_Recipients.end(); ++i)
         {
            if(*i && (*i)->Id() != in_Event->m_iSource)
            {
               if(!(*i)->AIControlled())
               {
                  in_Event->m_iSpecificTarget = (*i)->Id();
                  static_cast<GGenericNetworkClient*>((*i)->Client())->SendEventToRealClient(in_Event);
               }
               else
                  (*i)->Client()->EnqueueEvent(in_Event);
            }
         }
      }
      else
      {
         if(in_Event->m_iSource == m_pClient->Id())
         {
            INT32 l_iSize = 0;
            GSPtrINT8 l_Stream = g_Joshua.GameEventToStream(in_Event, l_iSize);
            if(!m_NetworkTool.Send(l_Stream.get(), l_iSize))
            {
               Log(m_NetworkTool.LastErrorMessage(), MSGTYPE_ERROR);
               g_Joshua.Log("Couldnt send the game event through the network ", MSGTYPE_ERROR);
            }
         }
         else if(in_Event->m_iTarget != m_pClient->Id() && !(in_Event->m_iTarget & Broadcast_Flag))
         {
            Log("GJoshua::RaiseEvent : No, I won't send events on behalf on someone else", MSGTYPE_WARNING);
         }
         else
         {
            return RaiseEventLocal(in_Event);
         }
      }
      return JOSHUA_OK;
   }

   DB::EError GJoshua::QueryDB(const GSString& in_sQuery, DB::GTable& out_Table)
   {
      vector<GSString> l_Queries;
      vector<DB::GTable*> l_Tables;
      l_Queries.push_back(in_sQuery);
      l_Tables.push_back(&out_Table);
      return QueryDB(l_Queries, l_Tables);
   }

   DB::EError GJoshua::QueryDB(const vector<GSString>& in_Queries, vector<DB::GTable*>& out_Tables)
   {
      if(g_Joshua.Server())
      {
         if(in_Queries.size() != out_Tables.size())
            return DB::DB_INVALID_INIT_PARAMETERS;

         for(size_t i = 0; i < in_Queries.size(); ++i)
         {
            DB::GDatabase* l_pDatabase = m_pDatabase;
            DB::EError l_Result = l_pDatabase->ExecuteQuery(in_Queries[i], *out_Tables[i]);
            if(l_Result != DB::DB_NO_ERROR)
               return l_Result;
         }
         return DB::DB_NO_ERROR;
      }

      if(g_Joshua.Connected())
      {
         GGameEventSPtr l_Event = CREATE_GAME_EVENT(Event::GEventDBQuery);
         l_Event->m_iSource = g_Joshua.Client()->Id();
         l_Event->m_iTarget = Event::ESpecialTargets::Server;
         l_Event->m_iWhen = 0;

         Event::GEventDBQuery* l_pQuery = static_cast<Event::GEventDBQuery*>(l_Event.get());
         for(vector<GSString>::const_iterator i = in_Queries.begin(); i != in_Queries.end(); ++i)
            l_pQuery->AddQuery(*i);
         l_pQuery->m_bAsync = false;

         if(g_Joshua.RaiseEvent(l_Event) != JOSHUA_OK)
            return DB::DB_FB_ERROR_EXECUTE_QUERY;
         return m_DefaultEventHandler.WaitForSyncDBRequestResults(l_pQuery->QueryID(), out_Tables);
      }
      return DB::DB_NOT_INITIALIZED;
   }

   bool GJoshua::QueryDBAsync(const GSString& in_sQuery, CALLBACK_HANDLER_bool_rGDBQRH in_pFunction,
                              void* in_pInstance)
   {
      vector<GSString> l_Queries;
      l_Queries.push_back(in_sQuery);
      return QueryDBAsync(l_Queries, in_pFunction, in_pInstance);
   }

   bool GJoshua::QueryDBAsync(const vector<GSString>& in_Queries, CALLBACK_HANDLER_bool_rGDBQRH in_pFunction,
                              void* in_pInstance)
   {
      if(!g_Joshua.Client() || !g_Joshua.Connected())
         return false;

      GGameEventSPtr l_Event = CREATE_GAME_EVENT(Event::GEventDBQuery);
      l_Event->m_iSource = g_Joshua.Client()->Id();
      l_Event->m_iTarget = Event::ESpecialTargets::Server;
      l_Event->m_iWhen = 0;

      Event::GEventDBQuery* l_pQuery = static_cast<Event::GEventDBQuery*>(l_Event.get());
      for(vector<GSString>::const_iterator i = in_Queries.begin(); i != in_Queries.end(); ++i)
         l_pQuery->AddQuery(*i);

      g_Joshua.Client()->AddDBRequestResultHandler(l_pQuery->QueryID(), in_pFunction, in_pInstance);
      if(g_Joshua.RaiseEvent(l_Event) != JOSHUA_OK)
         return false;
      return true;
   }
}
