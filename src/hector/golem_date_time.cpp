#include "golem_pch.hpp"
#include <sys/timeb.h>

namespace Hector
{
   const INT8 GDateTime::MONTHMAX[] = { 1, -1, 1, 0, 1, 0, 1, 1, 0, 1, 0, 1 };

   const GString GDateTime::m_Months[] =
   {
      L"January", L"February", L"March", L"April", L"May", L"June",
      L"July", L"August", L"September", L"October", L"November", L"December"
   };

   const GString GDateTime::m_WeekDays[] =
   {
      L"Sunday", L"Monday", L"Tuesday", L"Wednesday",
      L"Thursday", L"Friday", L"Saturday", L"Sunday"
   };

   const GString GDateTime::etfhhmmss(L"hh:mm:ss");
   const GString GDateTime::etfhhmmsst(L"hh:mm:ss.t");
   const GString GDateTime::etfYYMMDD(L"YY/MM/DD");
   const GString GDateTime::etfYYYYMMDD(L"YYYY/MM/DD");
   const GString GDateTime::etfDDMMYY(L"DD/MM/YY");
   const GString GDateTime::etfDDMMYYYY(L"DD/MM/YYYY");
   const GString GDateTime::etfMMDDYY(L"MM/DD/YY");
   const GString GDateTime::etfMMDDYYYY(L"MM/DD/YYYY");
   const GString GDateTime::etfYYMMDDhhmmss(L"YY/MM/DD hh:mm:ss");
   const GString GDateTime::etfYYYYMMDDhhmmss(L"YYYY/MM/DD hh:mm:ss");
   const GString GDateTime::etfDDMMYYhhmmss(L"DD/MM/YY hh:mm:ss");
   const GString GDateTime::etfDDMMYYYYhhmmss(L"DD/MM/YYYY hh:mm:ss");
   const GString GDateTime::etfMMDDYYhhmmss(L"MM/DD/YY hh:mm:ss");
   const GString GDateTime::etfMMDDYYYYhhmmss(L"MM/DD/YYYY hh:mm:ss");
   const GString GDateTime::etfYYMMDDhhmmsst(L"YY/MM/DD hh:mm:ss.t");
   const GString GDateTime::etfYYYYMMDDhhmmsst(L"YYYY/MM/DD hh:mm:ss.t");
   const GString GDateTime::etfDDMMYYhhmmsst(L"DD/MM/YY hh:mm:ss.t");
   const GString GDateTime::etfDDMMYYYYhhmmsst(L"DD/MM/YYYY hh:mm:ss.t");
   const GString GDateTime::etfMMDDYYhhmmsst(L"MM/DD/YY hh:mm:ss.t");
   const GString GDateTime::etfMMMMDDYYYYhhmm(L"MMMM DD, YYYY, hh:mm");

   bool GDateTime::IsBissextile(INT64 in_iYear)
   {
      if (!(in_iYear % 4) && in_iYear % 100)
         return true;
      return false;
   }

   INT64 GDateTime::GetMonthMax(INT64 in_iYear, UINT64 in_iMonth)
   {
      switch(MONTHMAX[in_iMonth % MAXMONTH])
      {
      case -1: return IsBissextile(in_iYear) ? 29 : 28;
      case 0: return 30;
      case 1: return 31;
      default: return 0;
      }
   }

   void GDateTime::FitTime(INT64& io_iBig, INT64& io_iLittle, INT64 in_iLittleMax)
   {
      if(io_iLittle >= in_iLittleMax)
      {
         io_iBig += io_iLittle / in_iLittleMax;
         io_iLittle %= in_iLittleMax;
      }
      else if(io_iLittle < 0)
      {
         io_iLittle = -io_iLittle;
         io_iBig -= io_iLittle / in_iLittleMax + 1;
         io_iLittle = in_iLittleMax - io_iLittle % in_iLittleMax;
      }
   }

   void GDateTime::FitDay(INT64& io_iYear, INT64& io_iMonth, INT64& io_iDay)
   {
      FitTime(io_iYear, io_iMonth, MAXMONTH);
      while(io_iDay < 0)
      {
         --io_iMonth;
         FitTime(io_iYear, io_iMonth, MAXMONTH);
         io_iDay += GetMonthMax(io_iYear, io_iMonth);
      }

      while(io_iDay > GetMonthMax(io_iYear, io_iMonth))
      {
         io_iDay -= GetMonthMax(io_iYear, io_iMonth++);
         FitTime(io_iYear, io_iMonth, MAXMONTH);
      }
   }

   void GDateTime::FitTime()
   {
      FitTime(m_data.second, m_data.tenth, MAXTENTH);
      FitTime(m_data.minute, m_data.second, MAXSEC);
      FitTime(m_data.hour, m_data.minute, MAXMIN);
      FitTime(m_data.day, m_data.hour, MAXHOUR);
      FitDay(m_data.year, m_data.month, m_data.day);
   }

   void GDateTime::DateSerial(INT64 in_iYear, INT64 in_iMonth, INT64 in_iDay,
                              INT64 in_iHour, INT64 in_iMinute, INT64 in_iSecond, INT64 in_iTenth)
   {
      const GMyTime l_Data = {in_iYear, in_iMonth - 1, in_iDay, in_iHour, in_iMinute, in_iSecond, in_iTenth};
      m_data = l_Data;
      FitTime();
   }

   GDateTime::GDateTime()
   {
      m_data = Now().m_data;
   }

   GDateTime::GDateTime(const GDateTime& in_Other)
      : m_data(in_Other.m_data)
   {
   }

   GDateTime::GDateTime(const tm& in_Time, short in_iTenths)
   {
      DateSerial(in_Time.tm_year + 1900, in_Time.tm_mon + 1, in_Time.tm_mday,
                 in_Time.tm_hour, in_Time.tm_min, in_Time.tm_sec, in_iTenths);
      FitTime();
   }

   GDateTime::GDateTime(INT64 in_iYear, INT64 in_iMonth, INT64 in_iDay,
                        INT64 in_iHour, INT64 in_iMinute, INT64 in_iSecond, INT64 in_iTenth)
   {
      DateSerial(in_iYear, in_iMonth, in_iDay, in_iHour, in_iMinute, in_iSecond, in_iTenth);
   }

   GDateTime::GDateTime(INT64 in_iSerialized)
   {
      DateSerial(in_iSerialized / TENTHSINYEAR,
                 in_iSerialized / TENTHSINMONTH % MAXMONTH + 1,
                 in_iSerialized / TENTHSINDAY % MAXDAY + 1,
                 in_iSerialized / TENTHSINHOUR % MAXHOUR,
                 in_iSerialized / TENTHSINMIN % MAXMIN,
                 in_iSerialized / TENTHSINSEC % MAXSEC,
                 in_iSerialized % MAXTENTH);
   }

   GDateTime::~GDateTime()
   {
   }

   GDateTime GDateTime::Now()
   {
      __timeb64 l_Time;
      _ftime64(&l_Time);
      return GDateTime(*_localtime64(&l_Time.time), l_Time.millitm / 100);
   }

   GDateTime& GDateTime::operator=(const GDateTime& in_Other)
   {
      m_data = in_Other.m_data;
      return *this;
   }

   INT64 GDateTime::Serialize() const
   {
      return m_data.tenth + MAXTENTH * (m_data.second + MAXSEC * (m_data.minute +
         MAXMIN * (m_data.hour + MAXHOUR * (m_data.day - 1 +
         MAXDAY * (m_data.month + MAXMONTH * m_data.year)))));
   }

   INT64 GDateTime::Year() const
   {
      return m_data.year;
   }

   UINT64 GDateTime::Month() const
   {
      return m_data.month + 1;
   }

   UINT64 GDateTime::Day() const
   {
      return m_data.day;
   }

   UINT64 GDateTime::Hours() const
   {
      return m_data.hour;
   }

   UINT64 GDateTime::Minutes() const
   {
      return m_data.minute;
   }

   UINT64 GDateTime::Seconds() const
   {
      return m_data.second;
   }

   UINT64 GDateTime::Tenths() const
   {
      return m_data.tenth;
   }

   void GDateTime::Year(INT64 in_iValue)
   {
      m_data.year = in_iValue;
      FitTime();
   }

   void GDateTime::Month(INT64 in_iValue)
   {
      m_data.month = in_iValue - 1;
      FitTime();
   }

   void GDateTime::Day(INT64 in_iValue)
   {
      m_data.day = in_iValue;
      FitTime();
   }

   void GDateTime::Hours(INT64 in_iValue)
   {
      m_data.hour = in_iValue;
      FitTime();
   }

   void GDateTime::Minutes(INT64 in_iValue)
   {
      m_data.minute = in_iValue;
      FitTime();
   }

   void GDateTime::Seconds(INT64 in_iValue)
   {
      m_data.second = in_iValue;
      FitTime();
   }

   void GDateTime::Tenths(INT64 in_iValue)
   {
      m_data.tenth = in_iValue;
      FitTime();
   }

   bool GDateTime::operator<(const GDateTime& in_Other) const
   {
      return Serialize() < in_Other.Serialize();
   }

   bool GDateTime::operator>(const GDateTime& in_Other) const
   {
      return Serialize() > in_Other.Serialize();
   }

   bool GDateTime::operator<=(const GDateTime& in_Other) const
   {
      return Serialize() <= in_Other.Serialize();
   }

   bool GDateTime::operator>=(const GDateTime& in_Other) const
   {
      return Serialize() >= in_Other.Serialize();
   }

   bool GDateTime::operator==(const GDateTime& in_Other) const
   {
      return Serialize() == in_Other.Serialize();
   }

   bool GDateTime::operator!=(const GDateTime& in_Other) const
   {
      return Serialize() != in_Other.Serialize();
   }

   void GDateTime::operator+=(const GTimeSpan& in_TimeSpan)
   {
      Tenths(Tenths() + in_TimeSpan.Total_Tenths());
   }

   void GDateTime::operator-=(const GTimeSpan& in_TimeSpan)
   {
      Tenths(Tenths() - in_TimeSpan.Total_Tenths());
   }

   GDateTime GDateTime::operator+(const GTimeSpan& in_TimeSpan) const
   {
      GDateTime l_Result(*this);
      l_Result += in_TimeSpan;
      return l_Result;
   }

   GDateTime GDateTime::operator-(const GTimeSpan& in_TimeSpan) const
   {
      GDateTime l_Result(*this);
      l_Result -= in_TimeSpan;
      return l_Result;
   }

   GTimeSpan GDateTime::operator-(const GDateTime& rsh) const
   {
      GDateTime l_Latest, l_Soonest;
      if(*this > rsh)
      {
         l_Latest = *this;
         l_Soonest = rsh;
      }
      else
      {
         l_Soonest = *this;
         l_Latest = rsh;
      }

      INT64 l_iDays = 0;
      for(INT64 y = l_Soonest.m_data.year; y < l_Latest.m_data.year; ++y)
         l_iDays += IsBissextile(y) ? 366 : 365;

      INT64 l_iActualYear = l_Soonest.m_data.year;

      INT64 l_iMonthDelta, l_iActualMonth;
      bool l_bAddition;
      if(l_Latest.m_data.month >= l_Soonest.m_data.month)
      {
         l_iMonthDelta = l_Latest.m_data.month - l_Soonest.m_data.month;
         l_iActualMonth = l_Soonest.m_data.month;
         l_bAddition = true;
      }
      else
      {
         l_iMonthDelta = l_Soonest.m_data.month - l_Latest.m_data.month;
         l_iActualMonth = l_Latest.m_data.month;
         l_bAddition = false;
      }

      INT64 l_iMonthDeltaInDays = 0;
      for(INT64 m = 0; m < l_iMonthDelta; ++m)
      {
         l_iMonthDeltaInDays += GetMonthMax(l_iActualYear, l_iActualMonth);
         ++l_iActualMonth;
         if(l_iActualMonth > MAXMONTH)
            ++l_iActualYear;
         if(l_iActualMonth == MAXMONTH + 1)
            l_iActualMonth = 1;
      }
      if(l_bAddition)
         l_iDays += l_iMonthDeltaInDays;
      else
         l_iDays -= l_iMonthDeltaInDays;

      if(l_Latest.m_data.day >= l_Soonest.m_data.day)
         l_iDays += l_Latest.m_data.day - l_Soonest.m_data.day;
      else
         l_iDays -= l_Soonest.m_data.day - l_Latest.m_data.day;

      INT64 l_iTenths = l_iDays * TENTHSINDAY;
      if(l_Latest.m_data.hour >= l_Soonest.m_data.hour)
         l_iTenths += (l_Latest.m_data.hour - l_Soonest.m_data.hour) * TENTHSINHOUR;
      else
         l_iTenths -= (l_Soonest.m_data.hour - l_Latest.m_data.hour) * TENTHSINHOUR;

      if(l_Latest.m_data.minute >= l_Soonest.m_data.minute)
         l_iTenths += (l_Latest.m_data.minute - l_Soonest.m_data.minute) * TENTHSINMIN;
      else
         l_iTenths -= (l_Soonest.m_data.minute - l_Latest.m_data.minute) * TENTHSINMIN;

      if(l_Latest.m_data.second >= l_Soonest.m_data.second)
         l_iTenths += (l_Latest.m_data.second - l_Soonest.m_data.second) * TENTHSINSEC;
      else
         l_iTenths -= (l_Soonest.m_data.second - l_Latest.m_data.second) * TENTHSINSEC;

      if(l_Latest.m_data.tenth >= l_Soonest.m_data.tenth)
         l_iTenths += l_Latest.m_data.tenth - l_Soonest.m_data.tenth;
      else
         l_iTenths -= l_Soonest.m_data.tenth - l_Latest.m_data.tenth;

      return GTimeSpan(l_iTenths);
   }

   bool GDateTime::Parse(GString time)
   {
      char work[50];
      if(time.length() >= sizeof(work))
         return false;

      strcpy(work, GSString(time));
      char* datepart = strtok(work, " ");
      char* timepart = strtok(NULL, " ");

      // BUG: An empty input leaves datepart null. A leading time replaces
      // the date pointer without swapping the two tokens.
      if(strchr(datepart, ':'))
         datepart = timepart;

      if(!timepart && !datepart)
         return false;

      int year = 0, month = 0, day = 0;
      int hour = 0, minute = 0, second = 0, tenth = 0;
      if(datepart)
      {
         char* fields[3];
         fields[0] = strtok(datepart, "-/");
         fields[1] = strtok(NULL, "-/");
         fields[2] = strtok(NULL, "-/");
         if(!fields[1] || !fields[2])
            return false;
         if(strlen(fields[0]) > 2 || atoi(fields[2]) > MAXDAY)
         {
            year = atoi(fields[0]);
            month = atoi(fields[1]);
            day = atoi(fields[2]);
         }
         else
         {
            year = atoi(fields[2]);
            if(atoi(fields[0]) > MAXMONTH)
            {
               month = atoi(fields[1]);
               day = atoi(fields[0]);
            }
            else
            {
               month = atoi(fields[0]);
               day = atoi(fields[1]);
            }
         }

         if(month > MAXMONTH || month < 1) return false;
         // BUG: GetMonthMax expects a zero-based month.
         if(day > GetMonthMax(year, month) || day < 0) return false;
      }
      if(timepart)
      {
         char* fields[4];
         fields[0] = strtok(timepart, "h:.");
         fields[1] = strtok(NULL, "h:.");
         fields[2] = strtok(NULL, "h:.");
         fields[3] = strtok(NULL, "h:.");
         if(!fields[1]) return false;
         hour = atoi(fields[0]);
         minute = atoi(fields[1]);
         if(fields[2]) second = atoi(fields[2]);
         if(fields[3]) tenth = atoi(fields[3]);
         if(hour > MAXHOUR || hour < 0) return false;
         if(minute > MAXMIN || minute < 0) return false;
         if(second > MAXSEC || second < 0) return false;
         if(tenth > MAXTENTH || tenth < 0) return false;
      }

      DateSerial(year, month, day, hour, minute, second, tenth);
      return true;
   }

   bool GDateTime::isDateTime(GString in_Time)
   {
      GDateTime l_DateTime;
      return l_DateTime.Parse(in_Time);
   }

   GString GDateTime::FormatNumber(INT64 in_iNumber, int in_iCount)
   {
      char l_sBuffer[25];
      sprintf(l_sBuffer, "%04i", static_cast<int>(in_iNumber));
      if(in_iCount == 1 && in_iNumber > 10)
         in_iCount = 2;
      return GString(l_sBuffer).substr(strlen(l_sBuffer) - in_iCount);
   }

   GString GDateTime::TokenToDate(wchar_t token, int& count) const
   {
      int n = count;
      count = 0;

      if(n <= 4)
      {
         switch(token)
         {
         case L'Y':
            switch(n)
            {
            case 2:
            case 4: return FormatNumber(Year(), n);
            }
            // BUG: Other year widths fall through to the month format.
         case L'M':
            switch(n)
            {
            case 1:
            case 2: return FormatNumber(Month(), n);
            // BUG: Month() is one-based. December indexes past the array.
            case 3: return m_Months[Month()].substr(0, 3);
            case 4: return m_Months[Month()];
            }
         case L'D':
            switch(n)
            {
            case 1:
            case 2: return FormatNumber(Day(), n);
            // BUG: The day of the month is used as a weekday index.
            case 3: return m_WeekDays[Day()].substr(0, 3);
            case 4: return m_WeekDays[Day()];
            }
         }
      }

      if(n <= 2)
      {
         switch(token)
         {
         case L'h': return FormatNumber(Hours(), n);
         case L'm': return FormatNumber(Minutes(), n);
         case L's': return FormatNumber(Seconds(), n);
         case L't':
            if(n == 2)
               n = 1;
            return FormatNumber(Tenths(), n);
         }
      }
      return wstring(n, token);
   }

   GString GDateTime::ToString(const GString& format) const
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
         case L'M':
         case L'Y':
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
               l_Result += TokenToDate(token, TokenCount);
            l_Result += GString(curtok);
            break;
         }
      }
      if(TokenCount)
         l_Result += TokenToDate(token, TokenCount);
      return l_Result;
   }
}
