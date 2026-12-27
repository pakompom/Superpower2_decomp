#include "golem_pch.hpp"

namespace Hector
{
   GThread::GThread()
      : m_args(NULL), m_status(e_Thread_Inactive), m_handle(-1)
   {
   }

   GThread::~GThread()
   {
      Terminate(true);
   }

   bool GThread::Run(void* args)
   {
      m_args = args;
      if(m_status != e_Thread_Inactive)
         return false;

      if(Start_Thread())
      {
         m_status = e_Thread_Running;
         return true;
      }
      m_status = e_Thread_Inactive;
      return false;
   }

   bool GThread::Start_Thread()
   {
      if(m_handle != -1 || m_status == e_Thread_Suspended)
         return false;

      DWORD id;
      m_handle = (INT32)CreateThread(NULL, 0, EntryPoint, this, 0, &id);
      if(!m_handle)
         return false;
      return true;
   }

   DWORD WINAPI GThread::EntryPoint(void* in_pThread)
   {
      static_cast<GThread*>(in_pThread)->Process(args(in_pThread));
      return 0;
   }

   bool GThread::Suspend()
   {
      if(m_status != e_Thread_Running)
         return false;

      if(SuspendThread(reinterpret_cast<HANDLE>(m_handle)) == static_cast<DWORD>(-1))
         return false;

      m_status = e_Thread_Suspended;
      return true;
   }

   bool GThread::Resume()
   {
      if(m_handle == -1)
         return false;
      if(m_status != e_Thread_Suspended)
         return false;
      if(ResumeThread(reinterpret_cast<HANDLE>(m_handle)) == static_cast<DWORD>(-1))
         return false;

      m_status = e_Thread_Running;
      return true;
   }

   bool GThread::Terminate(bool Force_Terminate)
   {
      if(Force_Terminate)
      {
         this->Force_Terminate();
         Finalize();
         m_handle = -1;
         m_status = e_Thread_Inactive;
      }

      bool l_bTerminated = false;
      if(m_handle <= 0 || m_status == e_Thread_Inactive)
         return true;

      if(m_status == e_Thread_Suspended && !Resume())
      {
         l_bTerminated = this->Force_Terminate();
         Finalize();
         return l_bTerminated;
      }

      m_status = e_Thread_Terminating;
      for(UINT32 i = 0;i < TERMINATE_TIMEOUT_SECS * 100;i++)
      {
         if(m_status == e_Thread_Inactive)
         {
            l_bTerminated = true;
            break;
         }
         Util::Sleep(0.01);
      }

      if(m_status != e_Thread_Inactive)
         l_bTerminated = this->Force_Terminate();
      Finalize();
      if(l_bTerminated == true)
      {
         m_handle = -1;
         m_status = e_Thread_Inactive;
      }
      return l_bTerminated;
   }

   bool GThread::Force_Terminate()
   {
      if(TerminateThread(reinterpret_cast<HANDLE>(m_handle), 0))
         return true;
      return false;
   }

   void GThread::Finalize()
   {
   }

   INT32 GThread::Thread_Priority()
   {
      return GetThreadPriority(reinterpret_cast<HANDLE>(m_handle));
   }

   bool GThread::Thread_Priority(INT32 priority)
   {
      if(SetThreadPriority(reinterpret_cast<HANDLE>(m_handle), priority))
         return true;
      return false;
   }

   EThread_Status GThread::Status()
   {
      return m_status;
   }

   void GThread::Status(EThread_Status in_eStatus)
   {
      m_status = in_eStatus;
   }
}
