#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   GString GThreadPool::m_sAdditionalRefName;

   GThreadPool::GPoolThread::GPoolThread()
   {
      m_pTaskFunc = NULL;
      m_pTaskArgs = NULL;
      m_pTaskInstance = NULL;
   }

   GThreadPool::GPoolThread::~GPoolThread()
   {
   }

   void GThreadPool::GPoolThread::Process(void* in_pArgs)
   {
      HANDLE l_Started = OpenEventW(EVENT_MODIFY_STATE, FALSE, (L"ThreadWaitUntilStarted" + AdditionalReferenceName()).c_str());
      if(!l_Started)
      {
         g_Joshua.Log(L"Could not notify the thread pool that the thread was started", MSGTYPE_ERROR);
         return;
      }

      const INT32 l_iThread = *static_cast<INT32*>(in_pArgs);
      GString l_sWaitEvent = L"ThreadPoolWaitEvent" + GString(l_iThread);
      HANDLE l_WaitEvent = CreateEventW(NULL, TRUE, FALSE, (l_sWaitEvent + AdditionalReferenceName()).c_str());
      SetEvent(l_Started);
      CloseHandle(l_Started);

      while(m_status != e_Thread_Terminating)
      {
         WaitForSingleObject(l_WaitEvent, INFINITE);
         CALL_HANDLER(m_pTaskInstance, m_pTaskFunc)(m_pTaskArgs);
         m_pTaskArgs = NULL;
         m_pTaskInstance = NULL;
         m_pTaskFunc = NULL;
         ResetEvent(l_WaitEvent);
      }

      CloseHandle(l_WaitEvent);
      m_status = e_Thread_Inactive;
   }

   GThreadPool::GThreadPool(const INT32 in_iNbThreads, const GString& in_sAdditionalRef)
   {
      m_sAdditionalRefName = in_sAdditionalRef;
      m_iNbThreads = in_iNbThreads;
      m_pThreadPool = new GPoolThread[m_iNbThreads];
      for(INT32 i = 0; i < m_iNbThreads; ++i)
      {
         HANDLE l_Started = CreateEventW(NULL, FALSE, FALSE, (L"ThreadWaitUntilStarted" + AdditionalReferenceName()).c_str());
         m_pThreadPool[i].Run(&i);
         WaitForSingleObject(l_Started, INFINITE);
         CloseHandle(l_Started);
      }
   }

   GThreadPool::~GThreadPool()
   {
      if(m_pThreadPool)
      {
         delete [] m_pThreadPool;
         m_pThreadPool = NULL;
      }
   }

   GString GThreadPool::AdditionalReferenceName()
   {
      return m_sAdditionalRefName;
   }

   bool GThreadPool::StartTask(void* in_pInstance, CALLBACK_HANDLER_bool_pvoid in_pFunc, void* in_pArgs)
   {
      bool l_bStarted = false;
      while(!l_bStarted)
      {
         for(INT32 i = 0; i < m_iNbThreads && !l_bStarted; ++i)
         {
            GString l_sWaitEvent = L"ThreadPoolWaitEvent" + GString(i);
            HANDLE l_WaitEvent = OpenEventW(SYNCHRONIZE | EVENT_MODIFY_STATE, FALSE, (l_sWaitEvent + AdditionalReferenceName()).c_str());
            if(!l_WaitEvent)
            {
               g_Joshua.Log(L"Thread pool, couldnt open the event on an idle thread... :" + GString(i), MSGTYPE_WARNING);
               continue;
            }

            DWORD l_iWait = WaitForSingleObject(l_WaitEvent, 0);
            if(l_iWait == WAIT_TIMEOUT)
            {
               m_pThreadPool[i].m_pTaskArgs = in_pArgs;
               m_pThreadPool[i].m_pTaskFunc = in_pFunc;
               m_pThreadPool[i].m_pTaskInstance = in_pInstance;
               SetEvent(l_WaitEvent);
               l_bStarted = true;
            }
            else if(l_iWait == WAIT_FAILED)
            {
               g_Joshua.Log(L"Thread pool, error when trying to synchronize : " + GString((UINT32)GetLastError()), MSGTYPE_WARNING);
            }
            CloseHandle(l_WaitEvent);
         }
         if(!l_bStarted)
            g_Joshua.Log(L"Thread pool, there is no available thread to execute a task", MSGTYPE_WARNING);
      }
      return true;
   }
}
