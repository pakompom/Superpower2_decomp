#include "golem_pch.hpp"

#include <limits.h>

namespace Hector
{
   bool isINT8(INT64 value)
   {
      return value >= SCHAR_MIN && value <= SCHAR_MAX;
   }

   bool isINT16(INT64 value)
   {
      return value >= SHRT_MIN && value <= SHRT_MAX;
   }

   bool isINT32(INT64 value)
   {
      return value >= INT_MIN && value <= INT_MAX;
   }

   bool isINT64(INT64 value)
   {
      return true;
   }

   bool isUINT8(INT64 value)
   {
      return value >= 0 && value < (1ULL << 8);
   }

   bool isUINT16(INT64 value)
   {
      return value >= 0 && value < (1ULL << 16);
   }

   bool isUINT32(INT64 value)
   {
      return value >= 0 && value < (1ULL << 32);
   }

   bool isUINT64(UINT64 value)
   {
      return true;
   }

   bool isREAL32(REAL64 value)
   {
      const REAL64 l_fLimit = 3.4028235677e38;
      return value >= -l_fLimit && value <= l_fLimit;
   }

   bool isREAL64(REAL64 value)
   {
      return true;
   }

   bool isNumber(const GString& sValue, bool minusChar, bool decChar, bool sciChar)
   {
      for(size_t i = 0; i < sValue.length(); ++i)
      {
         switch(sValue[i])
         {
         case L'-':
            if(!minusChar)
               return false;
            break;
         case L'.':
            if(!decChar)
               return false;
            break;
         case L'+':
         case L'E':
         case L'e':
            if(!sciChar)
               return false;
            break;
         case L'0': case L'1': case L'2': case L'3': case L'4':
         case L'5': case L'6': case L'7': case L'8': case L'9':
            break;
         default:
            return false;
         }
      }
      return true;
   }

   bool isNumber(const string& sValue, bool minusChar, bool decChar, bool sciChar)
   {
      return isNumber(GString(sValue), minusChar, decChar, sciChar);
   }

   bool isINT8(const GString& sValue)
   {
      return isNumber(sValue) && isINT8(_wtoi64(sValue.c_str()));
   }

   bool isINT16(const GString& sValue)
   {
      return isNumber(sValue) && isINT16(_wtoi64(sValue.c_str()));
   }

   bool isINT32(const GString& sValue)
   {
      return isNumber(sValue) && isINT32(_wtoi64(sValue.c_str()));
   }

   bool isINT64(const GString& sValue)
   {
      return isNumber(sValue) && isINT64(_wtoi64(sValue.c_str()));
   }

   bool isUINT8(const GString& sValue)
   {
      return isNumber(sValue, false) && isUINT8(_wtoi64(sValue.c_str()));
   }

   bool isUINT16(const GString& sValue)
   {
      return isNumber(sValue, false) && isUINT16(_wtoi64(sValue.c_str()));
   }

   bool isUINT32(const GString& sValue)
   {
      return isNumber(sValue, false) && isUINT32(_wtoi64(sValue.c_str()));
   }

   bool isUINT64(const GString& sValue)
   {
      return isNumber(sValue, false) && isUINT64(static_cast<UINT64>(_wtoi64(sValue.c_str())));
   }

   bool isREAL32(const GString& sValue)
   {
      return isNumber(sValue, true, true, true) && isREAL32(_wtof(sValue.c_str()));
   }

   bool isREAL64(const GString& sValue)
   {
      return isNumber(sValue, true, true, true) && isREAL64(_wtof(sValue.c_str()));
   }

   bool isINT8(const string& sValue)   { return isINT8(GString(sValue)); }
   bool isINT16(const string& sValue)  { return isINT16(GString(sValue)); }
   bool isINT32(const string& sValue)  { return isINT32(GString(sValue)); }
   bool isINT64(const string& sValue)  { return isINT64(GString(sValue)); }
   bool isUINT8(const string& sValue)  { return isUINT8(GString(sValue)); }
   bool isUINT16(const string& sValue) { return isUINT16(GString(sValue)); }
   bool isUINT32(const string& sValue) { return isUINT32(GString(sValue)); }
   bool isUINT64(const string& sValue) { return isUINT64(GString(sValue)); }
   bool isREAL32(const string& sValue) { return isREAL32(GString(sValue)); }
   bool isREAL64(const string& sValue) { return isREAL64(GString(sValue)); }

   bool isDateTime(const GString& sValue)
   {
      return GDateTime::isDateTime(sValue);
   }

   bool isDateTime(const string& value)
   {
      return isDateTime(GString(value));
   }

   bool isTimeSpan(const GString& sValue)
   {
      return GTimeSpan::isTimeSpan(sValue);
   }

   bool isTimeSpan(const string& value)
   {
      return isTimeSpan(GString(value));
   }

   bool IsIP(const GString& in_String)
   {
      if(in_String.length() > 15)
         return false;

      const unsigned long l_iAddress = inet_addr(GSString(in_String));
      if(l_iAddress == INADDR_NONE)
         return false;

      UINT32 l_iDots = 0;
      UINT32 l_iDigits = 0;
      for(size_t i = 0; i < in_String.length(); ++i)
      {
         if(in_String[i] == L'.')
         {
            if(!l_iDigits)
               return false;
            ++l_iDots;
            l_iDigits = 0;
         }
         else
            ++l_iDigits;

         if(!iswdigit(in_String[i]) && in_String[i] != L'.')
            return false;
      }
      return l_iDots == 3 && iswdigit(in_String[in_String.length() - 1]);
   }
}
