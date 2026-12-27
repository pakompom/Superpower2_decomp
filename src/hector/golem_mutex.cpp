#include "golem_pch.hpp"

namespace Hector
{
   GMutex::GMutex()
   {
      InitializeCriticalSection(&m_Mtx);
   }

   GMutex::~GMutex()
   {
      Unlock();
      DeleteCriticalSection(&m_Mtx);
   }

   void GMutex::Lock()
   {
      EnterCriticalSection(&m_Mtx);
   }

   void GMutex::Unlock()
   {
      LeaveCriticalSection(&m_Mtx);
   }
}
