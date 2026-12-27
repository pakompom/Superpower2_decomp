#include "golem_pch.hpp"
#include "joshua.h"

const wchar_t* const* JoshuaSplitCommandLine(const wchar_t* in_pCommandLine, INT32& out_iCount)
{
   const INT32 c_iMaxArguments = 32;
   const INT32 c_iArgumentLength = 64;
   static wchar_t s_ArgumentText[c_iMaxArguments][c_iArgumentLength];
   static const wchar_t* s_pArguments[c_iMaxArguments];

   if(!s_pArguments[0])
   {
      const wchar_t** l_pArgument = s_pArguments;
      wchar_t (*l_pText)[c_iArgumentLength] = s_ArgumentText;
      for(INT32 l_iRemaining = c_iMaxArguments; l_iRemaining; --l_iRemaining)
      {
         *l_pArgument = *l_pText;
         ++l_pText;
         ++l_pArgument;
      }
   }

   INT32 l_iPosition = 0;
   out_iCount = 0;
   while(in_pCommandLine[l_iPosition])
   {
      if(in_pCommandLine[l_iPosition] != L' ')
      {
         wchar_t l_End = L' ';
         if(in_pCommandLine[l_iPosition] == L'"')
         {
            l_End = L'"';
            ++l_iPosition;
         }

         INT32 l_iLength = 0;
         // BUG: Neither the argument count nor the length is checked against the fixed array.
         while(in_pCommandLine[l_iPosition] && in_pCommandLine[l_iPosition] != l_End)
         {
            s_ArgumentText[out_iCount][l_iLength++] = in_pCommandLine[l_iPosition++];
         }
         s_ArgumentText[out_iCount++][l_iLength] = L'\0';
         if(!in_pCommandLine[l_iPosition])
            continue;
      }
      ++l_iPosition;
   }
   return s_pArguments;
}
