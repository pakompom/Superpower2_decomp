#include "golem_pch.hpp"

namespace Hector
{
   GConsole::~GConsole()
   {
   }

   bool GConsole::RegisterQuitFunction(void* in_pInstance, CALLBACK_HANDLER_bool_void in_pQuitFunc)
   {
      return false;
   }

   bool GConsole::RegisterSendCommandFunction(void* in_pInstance, CALLBACK_HANDLER_bool_crGS in_pSendCommandFunc)
   {
      return false;
   }

   CALLBACK_HANDLER_bool_crGS GConsole::RetrieveSendCommandFunction()
   {
      return NULL;
   }

   void* GConsole::RetrieveSendCommandHandler()
   {
      return NULL;
   }

   CALLBACK_HANDLER_bool_void GConsole::RetrieveQuitCommandFunction()
   {
      return NULL;
   }

   void* GConsole::RetrieveQuitCommandHandler()
   {
      return NULL;
   }

   UINT32 GConsole::NbCommandHistory() const
   {
      return 0;
   }

   bool GConsole::NbCommandHistory(UINT32 in_iCount)
   {
      return false;
   }

   UINT32 GConsole::NbOutputLines() const
   {
      return 0;
   }

   bool GConsole::NbOutputLines(UINT32 in_iCount)
   {
      return false;
   }

   bool GConsole::Printf(const WCHAR* in_pFormat, ...)
   {
      WCHAR l_pBuffer[2048];
      va_list l_Arguments;
      va_start(l_Arguments, in_pFormat);
      vswprintf(l_pBuffer, in_pFormat, l_Arguments);
      va_end(l_Arguments);
      GString l_sText(l_pBuffer);
      return Print(l_sText);
   }

   bool GConsole::SetTitle(const GString& in_sTitle)
   {
      return false;
   }
}
