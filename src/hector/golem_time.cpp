#include "golem_pch.hpp"

namespace Hector
{
   GTimeCounter::GTimeCounter()
   {
      LARGE_INTEGER l_Frequency;
      if (QueryPerformanceFrequency(&l_Frequency))
      {
         m_bUsePerformanceCounter = true;
         m_fTimerResolution = 1.0 / static_cast<REAL64>(l_Frequency.QuadPart);
         QueryPerformanceCounter(reinterpret_cast<LARGE_INTEGER*>(&m_iTimerStart));
      }
      else
      {
         m_bUsePerformanceCounter = false;
         m_fTimerResolution = 0.001;
         m_iMMTimerStart = timeGetTime();
      }
   }

   REAL64 GTimeCounter::GetPrecisionTime() const
   {
      if (m_bUsePerformanceCounter)
      {
         LARGE_INTEGER l_Count;
         QueryPerformanceCounter(&l_Count);
         return (static_cast<UINT64>(l_Count.QuadPart) - m_iTimerStart) * m_fTimerResolution;
      }
      return (timeGetTime() - m_iMMTimerStart) * m_fTimerResolution;
   }

   REAL32 GTimeCounter::GetTime() const
   {
      return static_cast<REAL32>(GetPrecisionTime());
   }
}
