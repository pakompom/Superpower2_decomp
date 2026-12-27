#include "golem_pch.hpp"

namespace Hector
{
   namespace Random
   {
      UINT32 GQuick::Random()
      {
         m_iRandomNumber = 1664525u * m_iRandomNumber + 1013904223u;
         return m_iRandomNumber;
      }

      REAL32 GQuick::RandomReal()
      {
         return Random() * AMfQ;
      }

      void GFull::Seed(UINT32 in_iSeedNumber)
      {
         if(in_iSeedNumber >= RANDOM_MAX + 1)
            in_iSeedNumber = RANDOM_MAX;

         if(in_iSeedNumber == 0)
            m_iRandomNumber = 1;
         else
            m_iRandomNumber = in_iSeedNumber;

         m_iRandomNumber2 = m_iRandomNumber;
         for(INT32 i = RANDOM_TABLE + 7; i >= 0; --i)
         {
            const UINT32 k = m_iRandomNumber / IQ1;
            m_iRandomNumber = IA1 * (m_iRandomNumber - k * IQ1) - k * IR1;
            if(m_iRandomNumber >= RANDOM_MAX + 1)
               m_iRandomNumber += IM1;

            if(static_cast<UINT32>(i) < RANDOM_TABLE)
               m_pShuffleTable[i] = m_iRandomNumber;
         }
         m_iResult = in_iSeedNumber;
      }

      UINT32 GFull::Random()
      {
         UINT32 k = m_iRandomNumber / IQ1;
         m_iRandomNumber = IA1 * (m_iRandomNumber - k * IQ1) - k * IR1;
         if(m_iRandomNumber >= RANDOM_MAX + 1)
            m_iRandomNumber += IM1;

         k = m_iRandomNumber2 / IQ2;
         m_iRandomNumber2 = IA2 * (m_iRandomNumber2 - k * IQ2) - k * IR2;
         if(m_iRandomNumber2 >= RANDOM_MAX + 1)
            m_iRandomNumber2 += IM2;

         const UINT32 l_iIndex = m_iResult / DIVTABLE;
         // BUG: The highest seeds can index one past the table on the first draw.
         m_iResult = m_pShuffleTable[l_iIndex] - m_iRandomNumber2;
         m_pShuffleTable[l_iIndex] = m_iRandomNumber;
         if(m_iResult >= RANDOM_MAX + 1)
            m_iResult += IMM1;
         return m_iResult;
      }

      REAL32 GFull::RandomReal()
      {
         return Random() * AMfF;
      }
   }
}
