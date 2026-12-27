#include "golem_pch.hpp"

namespace Hector
{
   GLogger::GLogger(GString in_sFilename)
   {
      wchar_t l_sFullPath[MAX_PATH];
      GetFullPathNameW(in_sFilename.c_str(), MAX_PATH, l_sFullPath, NULL);
      m_sFilename = l_sFullPath;
      InitializeFile();
   }

   GLogger::~GLogger()
   {
   }

   bool GLogger::InitializeFile()
   {
      const string l_sFilename = string(m_sFilename);
      FILE* l_pFile = fopen(l_sFilename.c_str(), "wb+");
      if(!l_pFile)
         return false;
      fputwc(0xFEFF, l_pFile);
      fclose(l_pFile);
      return true;
   }

   bool GLogger::WriteUnicode(GString* in_pText)
   {
      const string l_sFilename = string(m_sFilename);
      FILE* l_pFile = fopen(l_sFilename.c_str(), "ab");
      if(!l_pFile)
         return false;
      fwrite(in_pText->c_str(), sizeof(wchar_t), in_pText->length(), l_pFile);
      fclose(l_pFile);
      return true;
   }

   void GLogger::ReportError(char* in_sMessage)
   {
      Util::ReportError("GLogger", in_sMessage, "Error#:", 0);
   }

   bool GLogger::Log(EMessageType in_eType, GString in_sMessage)
   {
      bool l_bWritten = true;
      if(in_eType != MSGTYPE_CSV)
      {
         GString l_sTime = Util::TimeStamp();
         if(!WriteUnicode(&l_sTime))
         {
            l_bWritten = false;
            ReportError("Error writing timestamp");
         }
      }

      GString l_sIdentifier;
      switch(in_eType)
      {
         case MSGTYPE_WARNING:        l_sIdentifier = "\r\n\tWARNING : \t"; break;
         case MSGTYPE_ERROR:          l_sIdentifier = "\r\n  #ERROR :\r\n\t"; break;
         case MSGTYPE_CRITICAL_ERROR: l_sIdentifier = "\r\n  ###CRITICAL### :\r\n\t"; break;
         case MSGTYPE_FATAL_ERROR:    l_sIdentifier = "\r\n  #############\r\n  FATAL ERROR :\r\n  #############\r\n\t"; break;
         case MSGTYPE_CSV:            l_sIdentifier = "\r\n"; break;
         default:                     l_sIdentifier = "\r\n\t"; break;
      }
      if(!WriteUnicode(&l_sIdentifier))
      {
         l_bWritten = false;
         ReportError("Error writing msg identifier");
      }
      if(!WriteUnicode(&in_sMessage))
      {
         l_bWritten = false;
         ReportError("Error writing the msg to log");
      }

      if(in_eType != MSGTYPE_CSV)
         OutputDebugStringW((in_sMessage + L"\r\n").c_str());

      if(in_eType != MSGTYPE_CSV)
      {
         GString l_sNewline = "\r\n";
         if(!WriteUnicode(&l_sNewline))
         {
            l_bWritten = false;
            ReportError("Error writing a newline");
         }
      }
      return l_bWritten;
   }

   bool GLogger::Log(EMessageType in_eType, char* in_sMessage)
   {
      GString l_sMessage(in_sMessage);
      return Log(in_eType, l_sMessage);
   }
}
