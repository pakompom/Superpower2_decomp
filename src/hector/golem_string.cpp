#include "golem_pch.hpp"
#include <stdarg.h>
#include <wctype.h>

namespace Hector
{
   wchar_t GString::s_sWBuffer[15];
   char GString::s_sCBuffer[15];
   char GSString::s_sCBuffer[15];

   GSString::GSString()
   {
   }

   GSString::GSString(const string& in_sValue)
      : string(in_sValue)
   {
   }

   GSString::GSString(const wstring& in_sValue)
      : string(in_sValue.size(), '\0')
   {
      const size_t l_iSize = in_sValue.size();
      for(size_t i = 0; i < l_iSize; ++i)
         at(i) = static_cast<char>(in_sValue[i] % 256);
   }

   GSString::GSString(const char* in_sValue)
      : string(in_sValue)
   {
   }

   GSString::GSString(INT32 in_iValue)
      : string(itoa(in_iValue, s_sCBuffer, 10))
   {
   }

   GSString::GSString(INT64 in_iValue)
      : string(_i64toa(in_iValue, s_sCBuffer, 10))
   {
   }

   GSString::GSString(REAL32 in_fValue)
   {
      sprintf(s_sCBuffer, "%7f", in_fValue);
      assign(string(GString(s_sCBuffer).Trim().operator GSString()));
   }

   GSString::GSString(REAL64 in_fValue)
   {
      sprintf(s_sCBuffer, "%15f", in_fValue);
      assign(string(GString(s_sCBuffer).Trim().operator GSString()));
   }

   GSString::GSString(UINT32 in_iValue)
      : string(_ui64toa(in_iValue, s_sCBuffer, 10))
   {
   }

   GSString GSString::operator+(const GSString& in_Other) const
   {
      return string(*this) + string(in_Other);
   }

   GSString GSString::operator+(const string& in_Other) const
   {
      return *this + GSString(in_Other);
   }

   GSString GSString::operator+(const char* in_sOther) const
   {
      return *this + GSString(in_sOther);
   }

   void GSString::operator+=(const GSString& in_Other)
   {
      append(in_Other);
   }

   void GSString::operator+=(const string& in_Other)
   {
      append(GSString(in_Other));
   }

   void GSString::operator+=(const char* in_sOther)
   {
      append(GSString(in_sOther));
   }

   bool GSString::operator==(const GSString& in_Other) const
   {
      return string(*this) == string(in_Other);
   }

   bool GSString::operator==(const string& in_Other) const
   {
      return *this == in_Other.c_str();
   }

   bool GSString::operator==(const char* in_sOther) const
   {
      return string(*this) == in_sOther;
   }

   bool GSString::operator!=(const GSString& in_Other) const
   {
      return !(*this == in_Other);
   }

   bool GSString::operator!=(const string& in_Other) const
   {
      return !(*this == in_Other);
   }

   bool GSString::operator!=(const char* in_sOther) const
   {
      return !(*this == in_sOther);
   }

   GSString::operator const char*() const
   {
      return c_str();
   }

   GSString::operator const signed char*() const
   {
      return reinterpret_cast<const signed char*>(c_str());
   }

   GSString::operator const unsigned char*() const
   {
      return reinterpret_cast<const unsigned char*>(c_str());
   }

   GSString::operator GString() const
   {
      return GString(static_cast<const string&>(*this));
   }

   GSString GSString::ToUpper() const
   {
      GSString l_Result(*this);
      // BUG: Both case conversions pass signed characters directly to the CRT.
      for(iterator l_It = l_Result.begin(); l_It != l_Result.end(); l_It++)
         *l_It = static_cast<char>(toupper(*l_It));
      return l_Result;
   }

   GSString GSString::ToLower() const
   {
      GSString l_Result(*this);
      for(iterator l_It = l_Result.begin(); l_It != l_Result.end(); l_It++)
         *l_It = static_cast<char>(tolower(*l_It));
      return l_Result;
   }

   GString::GString()
   {
   }

   GString::GString(const wstring& in_sValue)
      : wstring(in_sValue)
   {
   }

   GString::GString(const wchar_t* in_sValue)
      : wstring(in_sValue)
   {
   }

   GString::GString(const string& in_sValue)
      : wstring(in_sValue.length(), L'\0')
   {
      const size_t l_iSize = in_sValue.length();
      for(size_t i = 0; i < l_iSize; ++i)
         at(i) = static_cast<unsigned char>(in_sValue[i]);
   }

   GString::GString(const char* in_sValue)
      : wstring(strlen(in_sValue), L'\0')
   {
      const size_t l_iSize = strlen(in_sValue);
      for(size_t i = 0; i < l_iSize; ++i)
         at(i) = static_cast<unsigned char>(in_sValue[i]);
   }

   GString::GString(INT32 in_iValue)
      : wstring(_itow(in_iValue, s_sWBuffer, 10))
   {
   }

   GString::GString(INT64 in_iValue)
      : wstring(_i64tow(in_iValue, s_sWBuffer, 10))
   {
   }

   GString::GString(REAL32 in_fValue)
   {
      swprintf(s_sWBuffer, L"%7f", in_fValue);
      assign(s_sWBuffer);
   }

   GString::GString(REAL64 in_fValue)
   {
      swprintf(s_sWBuffer, L"%15f", in_fValue);
      assign(s_sWBuffer);
   }

   GString::GString(UINT32 in_iValue)
      : wstring(GString(_ui64tow(in_iValue, s_sWBuffer, 10)))
   {
   }

   INT32 GString::ToINT32() const
   {
      return _wtoi(c_str());
   }

   INT64 GString::ToINT64() const
   {
      return _wtoi64(c_str());
   }

   REAL32 GString::ToREAL32() const
   {
      return static_cast<REAL32>(_wtof(c_str()));
   }

   REAL64 GString::ToREAL64() const
   {
      return _wtof(c_str());
   }

   GString GString::operator+(const GString& in_Other) const
   {
      return wstring(*this) + wstring(in_Other);
   }

   GString GString::operator+(const string& in_Other) const
   {
      return *this + GString(in_Other);
   }

   GString GString::operator+(const char* in_sOther) const
   {
      return *this + GString(in_sOther);
   }

   GString GString::operator+(const wchar_t* in_sOther) const
   {
      return wstring(*this) + wstring(in_sOther);
   }

   void GString::operator+=(const GString& in_Other)
   {
      append(in_Other);
   }

   void GString::operator+=(const string& in_Other)
   {
      append(GString(in_Other));
   }

   void GString::operator+=(const char* in_sOther)
   {
      append(GString(in_sOther));
   }

   void GString::operator+=(const wchar_t* in_sOther)
   {
      append(in_sOther);
   }

   bool GString::operator==(const GString& in_Other) const
   {
      return wstring(*this) == wstring(in_Other);
   }

   bool GString::operator==(const string& in_Other) const
   {
      return *this == in_Other.c_str();
   }

   bool GString::operator==(const wchar_t* in_sOther) const
   {
      return wstring(*this) == in_sOther;
   }

   bool GString::operator==(const char* in_sOther) const
   {
      const wchar_t* l_sValue = c_str();
      const INT32 l_iLength = static_cast<INT32>(length());
      for(INT32 i = 0; i < l_iLength; ++i)
         if(static_cast<char>(l_sValue[i]) != in_sOther[i])
            return false;
      return true;
   }

   bool GString::operator!=(const GString& in_Other) const
   {
      return !(*this == in_Other);
   }

   bool GString::operator!=(const wchar_t* in_sOther) const
   {
      return !(*this == in_sOther);
   }

   bool GString::operator!=(const string& in_Other) const
   {
      return !(*this == in_Other);
   }

   bool GString::operator!=(const char* in_sOther) const
   {
      return !(*this == in_sOther);
   }

   GString::operator GSString() const
   {
      return GSString(static_cast<const wstring&>(*this));
   }

   GString GString::ToUpper() const
   {
      GString l_Result(*this);
      for(iterator l_It = l_Result.begin(); l_It != l_Result.end(); l_It++)
         *l_It = towupper(*l_It);
      return l_Result;
   }

   GString GString::ToLower() const
   {
      GString l_Result(*this);
      for(iterator l_It = l_Result.begin(); l_It != l_Result.end(); l_It++)
         *l_It = towlower(*l_It);
      return l_Result;
   }

   GString GString::RTrim(wchar_t in_cBlank) const
   {
      if(size() == 0)
         return *this;

      INT32 l_iEnd = (INT32)size() - 1;
      while(l_iEnd > 0 && at(l_iEnd) == in_cBlank)
         --l_iEnd;
      return substr(0, l_iEnd + 1);
   }

   GString GString::LTrim(wchar_t in_cBlank) const
   {
      if(size() == 0)
         return *this;

      INT32 l_iStart = 0;
      const INT32 l_iLength = (INT32)size();
      while(l_iStart < l_iLength && at(l_iStart) == in_cBlank)
         ++l_iStart;
      return substr(l_iStart);
   }

   GString GString::Trim(wchar_t in_cBlank) const
   {
      return RTrim(in_cBlank).LTrim(in_cBlank);
   }

   GString GString::ReplaceNextPattern(const GString& in_sReplacement, const GString& in_sPattern) const
   {
      const size_t l_iPosition = find(in_sPattern);
      if(l_iPosition != npos)
      {
         GString l_sResult;
         l_sResult.reserve(length() + in_sReplacement.length() - in_sPattern.length());
         l_sResult.insert(0, *this, 0, l_iPosition);
         l_sResult.insert(l_iPosition, in_sReplacement);
         l_sResult.insert(l_sResult.length(), *this, l_iPosition + in_sPattern.length(),
                          length() - in_sPattern.length() - l_iPosition);
         return l_sResult;
      }
      return *this;
   }

   GString GString::FormatString(const GString& in_sPattern, const GString& in_sFirst, ...)
   {
      GString l_sResult(in_sPattern);
      GString l_sIt(in_sFirst);
      UINT32 l_iCounter = 1;
      GString l_sSearchedString(L"%s");

      va_list l_Args;
      // BUG: With a reference parameter, VC10 advances from the referenced string.
      va_start(l_Args, in_sFirst);
      while(true)
      {
         INT32 l_iPosition = l_sResult.find(l_sSearchedString + GString(l_iCounter));
         if(l_iPosition < 0)
            break;

         // BUG: The formatter removes three characters even for a two-digit index.
         l_sResult = l_sResult.substr(0, l_iPosition) + l_sIt + l_sResult.substr(l_iPosition + 3);
         // BUG: The original reads the next argument before looking for its placeholder.
         l_sIt = va_arg(l_Args, GString);
         l_iCounter++;
      }
      va_end(l_Args);
      return l_sResult;
   }

   GString GString::FormatNumber(REAL64 in_fNumber,
                                 GString in_sNumberDelimiter,
                                 GString in_sDecimalDelimiter,
                                 GString in_sPrefix,
                                 GString in_sSuffix,
                                 INT8 in_iGrouping,
                                 INT8 in_iPrecision,
                                 bool in_iAbbreviate)
   {
      if(in_iAbbreviate)
      {
         if(fabsf((REAL32)in_fNumber) >= 1.0e10f)
         {
            in_fNumber /= 1.0e9;
            in_sSuffix += GString(L" B");
         }
         if(fabsf((REAL32)in_fNumber) >= 1.0e7f)
         {
            in_fNumber /= 1.0e6;
            in_sSuffix += GString(L" M");
         }
         // BUG: fabsf applies to the comparison, so negative thousands are never abbreviated.
         if(fabsf((REAL32)(in_fNumber >= 1.0e4)))
         {
            in_fNumber /= 1.0e3;
            in_sSuffix += GString(L" K");
         }
      }

      GString l_sNumber(in_fNumber);
      l_sNumber = l_sNumber.LTrim();
      l_sNumber = l_sNumber.RTrim();

      const INT32 l_iDecimal = (INT32)l_sNumber.find(L'.');
      if(l_iDecimal == l_sNumber.length() - 1)
         l_sNumber = l_sNumber.substr(0, l_sNumber.length() - 1);

      if(l_iDecimal + in_iPrecision < (INT32)l_sNumber.length())
      {
         if(in_iPrecision > 0)
         {
            l_sNumber = l_sNumber.substr(0, l_iDecimal) + in_sDecimalDelimiter +
               l_sNumber.substr(l_iDecimal + 1, in_iPrecision);
         }
         else
         {
            l_sNumber = l_sNumber.substr(0, l_iDecimal + in_iPrecision);
            if(l_sNumber == "-0")
               l_sNumber = "0";
         }
      }

      if(in_iGrouping)
      {
         for(INT8 i = (INT8)(l_iDecimal - in_iGrouping); i > 0; i -= in_iGrouping)
            l_sNumber.insert(i, in_sNumberDelimiter);
      }
      l_sNumber.insert(0, in_sPrefix);
      l_sNumber.append(in_sSuffix);
      return l_sNumber;
   }

   GString GString::FormatNumber(REAL64 in_fNumber, INT8 in_iPrecision)
   {
      return FormatNumber(in_fNumber, L"", L".", L"", L"", 0, in_iPrecision);
   }

   GString operator+(const wchar_t* in_sLeft, const GString& in_Right)
   {
      return GString(in_sLeft).append(in_Right);
   }

   GString operator+(const char* in_sLeft, const GString& in_Right)
   {
      return GString(in_sLeft).append(in_Right);
   }

   GSString operator+(const char* in_sLeft, const GSString& in_Right)
   {
      return GSString(in_sLeft).append(in_Right);
   }
}
