#include "golem_pch.hpp"

namespace Hector
{
   GBasicCharScanner::GBasicCharScanner()
   {
      m_iPosScan = 0;
      m_iTextLength = 0;
      m_bMultipleDelimiter = false;
      m_Delimiter.clear();
   }

   GBasicCharScanner::~GBasicCharScanner()
   {
      m_Delimiter.clear();
   }

   bool GBasicCharScanner::MultipleDelimiterAsOne()
   {
      return m_bMultipleDelimiter;
   }

   void GBasicCharScanner::MultipleDelimiterAsOne(bool in_bMult)
   {
      m_bMultipleDelimiter = in_bMult;
   }

   bool GBasicCharScanner::AddDelimiter(char in_cDelimiter)
   {
      m_Delimiter.push_back(in_cDelimiter);
      return true;
   }

   bool GBasicCharScanner::SetText(const string& in_sText)
   {
      m_Buffer.Data(const_cast<char*>(in_sText.c_str()), static_cast<UINT32>(in_sText.length()) + 1);
      m_iTextLength = static_cast<UINT32>(in_sText.length());
      return ResetScan();
   }

   bool GBasicCharScanner::SetText(const char* in_pText)
   {
      if(!in_pText)
         return false;
      m_iTextLength = static_cast<UINT32>(strlen(in_pText));
      m_Buffer.Data(const_cast<char*>(in_pText), m_iTextLength + 1);
      return ResetScan();
   }

   bool GBasicCharScanner::ResetScan()
   {
      m_iPosScan = 0;
      return true;
   }

   bool GBasicCharScanner::GetFirstToken(string& out_sTokenText)
   {
      char ldummy;
      return GetFirstToken(out_sTokenText, ldummy);
   }

   bool GBasicCharScanner::GetFirstToken(string& out_sTokenText, char& in_cDelimiter)
   {
      ResetScan();
      return GetNextToken(out_sTokenText, in_cDelimiter);
   }

   bool GBasicCharScanner::GetNextToken(string& out_sTokenText)
   {
      char ldummy;
      return GetNextToken(out_sTokenText, ldummy);
   }

   bool GBasicCharScanner::GetNextToken(string& out_sTokenText, char& in_cDelimiter)
   {
      in_cDelimiter = 0;
      if(m_iPosScan >= m_iTextLength)
         return false;

      UINT32 lDebTokenPos = m_iPosScan;
      vector<char>::iterator i;
      if(m_bMultipleDelimiter)
      {
         bool lFinished = false;
         while(!lFinished)
         {
            char c = ((char*)m_Buffer.Buffer())[lDebTokenPos];
            if(!c)
               lFinished = true;

            i = m_Delimiter.begin();
            bool lFound = false;
            while(i != m_Delimiter.end() && !lFound && !lFinished)
            {
               if(c == *i)
                  lFound = true;
               else
                  i++;
            }
            if(!lFound)
               lFinished = true;
            if(!lFinished)
               lDebTokenPos++;
         }
      }

      UINT32 lEndToken = lDebTokenPos;
      bool lFinished = false;
      while(!lFinished)
      {
         char c = ((char*)m_Buffer.Buffer())[lEndToken];
         if(!c)
            lFinished = true;
         else
         {
            i = m_Delimiter.begin();
            while(i != m_Delimiter.end() && !lFinished)
            {
               if(c == *i)
               {
                  in_cDelimiter = c;
                  lFinished = true;
               }
               else
                  i++;
            }
            if(!lFinished)
               lEndToken++;
         }
      }

      if(lEndToken == lDebTokenPos)
         out_sTokenText = "";
      else
      {
         // BUG: Neither scan checks the token length against the fixed buffer.
         char lTokenText[4096];
         memset(lTokenText, 0, sizeof(lTokenText));
         strncpy(lTokenText, (char*)m_Buffer.Buffer() + lDebTokenPos, lEndToken - lDebTokenPos);
         out_sTokenText = lTokenText;
      }
      m_iPosScan = lEndToken + 1;
      return true;
   }

   bool GBasicCharScanner::GetLastToken(string& out_sTokenText)
   {
      char lDummy;
      return GetLastToken(out_sTokenText, lDummy);
   }

   bool GBasicCharScanner::GetLastToken(string& out_sTokenText, char& in_cDelimiter)
   {
      if(!m_Buffer.Size() || !m_iTextLength)
         return false;

      in_cDelimiter = 0;
      UINT32 lEndToken = m_iTextLength;
      UINT32 lDebTokenPos = lEndToken - 1;
      bool lFinished = false;
      vector<char>::iterator i;
      while(!lFinished)
      {
         char c = ((char*)m_Buffer.Buffer())[lDebTokenPos];
         if(!c)
            lFinished = true;

         i = m_Delimiter.begin();
         bool lFound = false;
         while(i != m_Delimiter.end() && !lFound && !lFinished)
         {
            if(c == *i)
            {
               lFound = true;
               in_cDelimiter = c;
            }
            else
               i++;
         }
         if(lFound)
         {
            lFinished = true;
            lDebTokenPos++;
         }
         else if(!lFinished)
            // BUG: The original keeps scanning backward past the first character.
            lDebTokenPos--;
      }

      if(lEndToken == lDebTokenPos)
      {
         out_sTokenText = "";
         return false;
      }

      char lTokenText[4096];
      memset(lTokenText, 0, sizeof(lTokenText));
      strncpy(lTokenText, (char*)m_Buffer.Buffer() + lDebTokenPos, lEndToken - lDebTokenPos);
      out_sTokenText = lTokenText;
      m_iPosScan = m_iTextLength;
      return true;
   }
}
