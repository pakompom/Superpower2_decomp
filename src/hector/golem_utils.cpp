#include "golem_pch.hpp"
#include <intrin.h>

namespace Hector
{
   namespace Util
   {
      GString TimeStamp()
      {
         char timeStamp[21]; // MM/DD/YY at HH:MM:SS, including the terminator.
         char dbuffer[9];
         char tbuffer[9];
         _strdate(dbuffer);
         _strtime(tbuffer);
         strcpy(timeStamp, dbuffer);
         strcpy(timeStamp + 8, " at ");
         strcpy(timeStamp + 12, tbuffer);
         return timeStamp;
      }

      GString ReplaceEndLinesByRealEndLines(const GString& in_String)
      {
         GString l_sOriginal = in_String;
         GString l_Result = in_String;
         for(;;)
         {
            l_Result = l_Result.ReplaceNextPattern(L"\n", L"\\n");
            if(!(l_Result != l_sOriginal))
               break;
            l_sOriginal = l_Result;
         }
         return l_Result;
      }

      void Sleep(REAL64 seconds)
      {
         ::Sleep(static_cast<DWORD>(seconds * 1000.));
      }

      int StartThread(LPTHREAD_START_ROUTINE ptr, void* arg)
      {
         DWORD threadId;
         return reinterpret_cast<int>(::CreateThread(NULL, 0, ptr, arg, 0, &threadId));
      }

      bool StopThread(UINT32 threadHandle)
      {
         if(!threadHandle)
            return true;
         if(!::TerminateThread(reinterpret_cast<HANDLE>(threadHandle), 0))
            return false;
         return true;
      }

      double BiteSwap64(double value)
      {
         UINT8* l_pBytes = reinterpret_cast<UINT8*>(&value);
         UINT8 temp = l_pBytes[0];
         l_pBytes[0] = l_pBytes[7];
         l_pBytes[7] = temp;

         temp = l_pBytes[1];
         l_pBytes[1] = l_pBytes[6];
         l_pBytes[6] = temp;

         temp = l_pBytes[2];
         l_pBytes[2] = l_pBytes[5];
         l_pBytes[5] = temp;

         temp = l_pBytes[3];
         l_pBytes[3] = l_pBytes[4];
         l_pBytes[4] = temp;
         return value;
      }

      WORD BiteSwap16(WORD w)
      {
         return _rotr16(w, 8);
      }

      DWORD BiteSwap32(DWORD dw)
      {
         return ((((dw >> 16) | (dw & 0xff0000)) >> 8) |
                 (((dw << 16) | (dw & 0xff00)) << 8));
      }

      WORD GetBigWord(FILE* fp)
      {
         int w = fgetc(fp) & 0xff;
         w = (w << 8) | (fgetc(fp) & 0xff);
         return static_cast<WORD>(w);
      }

      WORD GetLittleWord(FILE* fp)
      {
         int w = fgetc(fp) & 0xff;
         w |= (fgetc(fp) & 0xff) << 8;
         return static_cast<WORD>(w);
      }

      DWORD GetBigDoubleWord(FILE* fp)
      {
         DWORD dw = fgetc(fp) & 0xff;
         dw = (dw << 8) | (fgetc(fp) & 0xff);
         dw = (dw << 8) | (fgetc(fp) & 0xff);
         dw = (dw << 8) | (fgetc(fp) & 0xff);
         return dw;
      }

      DWORD GetLittleDoubleWord(FILE* fp)
      {
         DWORD dw = fgetc(fp) & 0xff;
         dw |= (fgetc(fp) & 0xff) << 8;
         dw |= (fgetc(fp) & 0xff) << 16;
         dw |= static_cast<DWORD>(fgetc(fp) & 0xff) << 24;
         return dw;
      }

      void PutBigWord(WORD w, FILE* fp)
      {
         fputc(w >> 8, fp);
         fputc(w & 0xff, fp);
      }

      void PutLittleWord(WORD w, FILE* fp)
      {
         fputc(w & 0xff, fp);
         fputc(w >> 8, fp);
      }

      void PutBigDoubleWord(DWORD dw, FILE* fp)
      {
         fputc(dw >> 24, fp);
         fputc((dw >> 16) & 0xff, fp);
         fputc((dw >> 8) & 0xff, fp);
         fputc(dw & 0xff, fp);
      }

      void PutLittleDoubleWord(DWORD dw, FILE* fp)
      {
         fputc(dw & 0xff, fp);
         fputc((dw >> 8) & 0xff, fp);
         fputc((dw >> 16) & 0xff, fp);
         fputc(dw >> 24, fp);
      }

      void ReportError(const GString& modulename, const GString& errormsg,
                       const GString& filename, UINT32 linenb)
      {
         cerr << "Error in module : " << GSString(modulename)
              << " Error " << GSString(errormsg) << " in file : " << GSString(filename)
              << " line # " << linenb << endl;
      }

      bool CreateDirectory(const GString& path)
      {
         if(path.length() == 0)
            return false;

         GBasicCharScanner scanner;
         scanner.AddDelimiter('\\');
         scanner.AddDelimiter('/');
         scanner.SetText(GSString(path));

         string res;
         if(scanner.GetFirstToken(res))
            _mkdir(res.c_str());
         else
            return false;

         string createPath = res;
         while(scanner.GetNextToken(res))
         {
            createPath += "\\";
            createPath += res;
            // BUG: An existing subdirectory also makes _mkdir fail.
            if(_mkdir(createPath.c_str()) == -1)
               return false;
         }
         return true;
      }

      UINT32 RoundToPowerOfTwo(UINT32 in_iValue)
      {
         // BUG: For values above 0x80000000 the x86 shift count wraps to zero.
         UINT32 l_iReturn;
         __asm
         {
            mov eax, in_iValue
            bsr edx, eax
            jz done
            bsf ecx, eax
            cmp edx, ecx
            setne cl
            add cl, dl
            mov eax, 1
            shl eax, cl
         done:
            mov l_iReturn, eax
         }
         return l_iReturn;
      }
   }
}
