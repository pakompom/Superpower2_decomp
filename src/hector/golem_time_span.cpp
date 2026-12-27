#include "golem_pch.hpp"

namespace Hector
{
   const GString GTimeSpan::esfDD(L"DD");
   const GString GTimeSpan::esfhh(L"hh");
   const GString GTimeSpan::esfmm(L"mm");
   const GString GTimeSpan::esfss(L"ss");
   const GString GTimeSpan::esft(L"t");
   const GString GTimeSpan::esfhhmm(L"hh:mm");
   const GString GTimeSpan::esfhhmmss(L"hh:mm:ss");
   const GString GTimeSpan::esfhhmmsst(L"hh:mm:ss.t");
   const GString GTimeSpan::esfDDhh(L"DD d, hh");
   const GString GTimeSpan::esfDDhhmm(L"DD d, hh:mm");
   const GString GTimeSpan::esfDDhhmmss(L"DD d, hh:mm:ss");
   const GString GTimeSpan::esfDDhhmmsst(L"DD d, hh:mm:ss.t");

   GTimeSpan::GTimeSpan(INT64 in_iDays, INT64 in_iHours, INT64 in_iMinutes,
                        INT64 in_iSeconds, INT64 in_iTenths)
      : m_data(in_iTenths + MAXTENTH * (in_iSeconds + MAXSEC * (in_iMinutes +
         MAXMIN * (in_iHours + MAXHOUR * in_iDays))))
   {
   }

   GTimeSpan::GTimeSpan(const GTimeSpan& in_Other)
      : m_data(in_Other.m_data)
   {
   }

   GTimeSpan::GTimeSpan(INT64 in_iTenths)
      : m_data(in_iTenths)
   {
   }

   GTimeSpan::GTimeSpan()
      : m_data(0)
   {
   }

   REAL64 GTimeSpan::Days() const
   {
      return static_cast<REAL64>(m_data) / TENTHSINDAY;
   }

   REAL64 GTimeSpan::Hours() const
   {
      return fmod(static_cast<REAL64>(m_data) / TENTHSINHOUR, MAXHOUR);
   }

   REAL64 GTimeSpan::Minutes() const
   {
      return fmod(static_cast<REAL64>(m_data) / TENTHSINMIN, MAXMIN);
   }

   REAL64 GTimeSpan::Seconds() const
   {
      return fmod(static_cast<REAL64>(m_data) / TENTHSINSEC, MAXSEC);
   }

   INT64 GTimeSpan::Tenths() const
   {
      return m_data - (m_data / MAXTENTH) * MAXTENTH;
   }

   REAL64 GTimeSpan::Total_Hours() const
   {
      return static_cast<REAL64>(m_data) / TENTHSINHOUR;
   }

   REAL64 GTimeSpan::Total_Minutes() const
   {
      return static_cast<REAL64>(m_data) / TENTHSINMIN;
   }

   REAL64 GTimeSpan::Total_Seconds() const
   {
      return static_cast<REAL64>(m_data) / TENTHSINSEC;
   }

   INT64 GTimeSpan::Total_Tenths() const
   {
      return m_data;
   }

   INT64 GTimeSpan::Serialize() const
   {
      return m_data;
   }

   GTimeSpan GTimeSpan::operator+(const GTimeSpan& in_Other) const
   {
      return GTimeSpan(m_data + in_Other.m_data);
   }

   GDateTime GTimeSpan::operator+(const GDateTime& in_Date) const
   {
      GDateTime l_Result(in_Date);
      l_Result.Tenths(m_data + l_Result.Tenths());
      return l_Result;
   }

   GTimeSpan GTimeSpan::operator-(const GTimeSpan& in_Other) const
   {
      return GTimeSpan(m_data - in_Other.m_data);
   }

   GTimeSpan GTimeSpan::operator*(int in_iFactor) const
   {
      return GTimeSpan(m_data * in_iFactor);
   }

   GTimeSpan GTimeSpan::operator/(int in_iDivisor) const
   {
      return GTimeSpan(m_data / in_iDivisor);
   }

   void GTimeSpan::operator+=(const GTimeSpan& in_Other)
   {
      m_data += in_Other.m_data;
   }

   void GTimeSpan::operator-=(const GTimeSpan& in_Other)
   {
      m_data -= in_Other.m_data;
   }

   void GTimeSpan::operator*=(int in_iFactor)
   {
      m_data *= in_iFactor;
   }

   void GTimeSpan::operator/=(int in_iDivisor)
   {
      m_data /= in_iDivisor;
   }

   bool GTimeSpan::Parse(GString timespan)
   {
      char work[50];
      char* fields[5];
      int day = 0, hour, minute, second, tenth = 0;
      int i = 0;

      if(timespan.length() >= sizeof(work))
         return false;

      strcpy(work, GSString(timespan));
      const bool hasTenth = strchr(work, '.') != NULL;

      fields[0] = strtok(work, ":. hdms");
      fields[1] = strtok(NULL, ":. hdms");
      fields[2] = strtok(NULL, ":. hdms");
      fields[3] = strtok(NULL, ":. hdms");
      fields[4] = strtok(NULL, ":. hdms");

      if(!fields[2] || (hasTenth && !fields[3]))
         return false;

      if(!hasTenth && fields[3])
         day = atoi(fields[i++]);

      hour = atoi(fields[i]);
      minute = atoi(fields[i + 1]);
      second = atoi(fields[i + 2]);

      if(fields[i + 3])
         tenth = atoi(fields[i + 3]);

      if(hour < 0 || hour > MAXHOUR) return false;
      if(minute < 0 || minute > MAXMIN) return false;
      if(second < 0 || second > MAXSEC) return false;
      if(tenth < 0 || tenth > MAXTENTH) return false;

      m_data = tenth + MAXTENTH * (second + MAXSEC * (minute + MAXMIN * (hour + MAXHOUR * day)));
      return true;
   }

   bool GTimeSpan::isTimeSpan(GString in_TimeSpan)
   {
      GTimeSpan l_TimeSpan;
      return l_TimeSpan.Parse(in_TimeSpan);
   }

   GString GTimeSpan::FormatNumber(INT64 number, int count)
   {
      // BUG: The minimum width does not bound the number of digits written.
      char buffer[8];
      sprintf(buffer, "%04i", static_cast<int>(number));
      if(count == 1 && number > 10)
         count = 2;
      return GString(buffer).substr(strlen(buffer) - count);
   }

   GString GTimeSpan::TokenToDate(wchar_t in_cToken, int& io_iCount) const
   {
      int l_iCount = io_iCount;
      io_iCount = 0;

      if(l_iCount <= 2)
      {
         switch(in_cToken)
         {
         case L'D': return FormatNumber(static_cast<INT64>(Days()), l_iCount);
         case L'h': return FormatNumber(static_cast<INT64>(Hours()), l_iCount);
         case L'm': return FormatNumber(static_cast<INT64>(Minutes()), l_iCount);
         case L's': return FormatNumber(static_cast<INT64>(Seconds()), l_iCount);
         case L't':
            if(l_iCount == 2)
               l_iCount = 1;
            return FormatNumber(Tenths(), l_iCount);
         }
      }
      return wstring(l_iCount, in_cToken);
   }

   GString GTimeSpan::ToString(const GString& format) const
   {
      wchar_t curtok[2] = {0, 0};
      int TokenCount = 0;
      wchar_t token = 0;
      GString l_Result;
      for(UINT32 i = 0; i < format.length(); ++i)
      {
         curtok[0] = format[i];
         switch(curtok[0])
         {
         case L'D':
         case L'h':
         case L'm':
         case L's':
         case L't':
            if(TokenCount)
            {
               if(token == curtok[0])
               {
                  ++TokenCount;
                  break;
               }
               l_Result += TokenToDate(token, TokenCount);
            }
            TokenCount = 1;
            token = curtok[0];
            break;
         default:
            if(TokenCount)
            {
               l_Result += TokenToDate(token, TokenCount);
               TokenCount = 0;
            }
            l_Result += GString(curtok);
            break;
         }
      }
      if(TokenCount)
         l_Result += TokenToDate(token, TokenCount);
      return l_Result;
   }
}
