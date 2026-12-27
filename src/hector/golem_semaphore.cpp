#include "golem_pch.hpp"

namespace Hector
{
   GSemaphore::GSemaphore(UINT32 in_iMaxCount)
   {
      m_hSemaphore = CreateSemaphoreW(NULL, 0, in_iMaxCount, NULL);
   }

   GSemaphore::~GSemaphore()
   {
      CloseHandle(m_hSemaphore);
   }

   bool GSemaphore::Increment(UINT32 in_iCount)
   {
      return ReleaseSemaphore(m_hSemaphore, in_iCount, NULL) != FALSE;
   }

   void GSemaphore::WaitAndDecrement()
   {
      WaitForSingleObject(m_hSemaphore, INFINITE);
   }
}
