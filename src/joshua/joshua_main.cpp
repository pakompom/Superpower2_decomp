#include "golem_pch.hpp"
#include "golem_sdk.h"
#include "golem_xml.h"
#include "joshua.h"
#include "mod_info.h"
#include <float.h>

LRESULT CALLBACK JoshuaWndProc(HWND in_hWnd, UINT in_iMsg, WPARAM in_wParam, LPARAM in_lParam)
{
   if(g_Joshua.GUIManager())
   {
      switch(in_iMsg)
      {
      case WM_DESTROY:
         g_Joshua.Quit();
         PostQuitMessage(0);
         break;

      case WM_SETCURSOR:
         g_Joshua.GUIManager()->OnSetCursorEvent();
         return TRUE;

      case WM_COMMAND:
         break;

      default:
         if(in_iMsg >= WM_KEYFIRST && in_iMsg <= WM_KEYLAST)
         {
            return g_Joshua.GUIManager()->OnKeyEvent(in_iMsg,
                                                    in_wParam,
                                                    reinterpret_cast<SDK::GUI::GWin32KeyEvent*>(in_lParam));
         }

         if(in_iMsg >= WM_MOUSEFIRST && in_iMsg <= WM_MOUSELAST)
         {
            if(in_iMsg == WM_MOUSEWHEEL)
            {
               POINT l_Origin = {0, 0};
               ClientToScreen(in_hWnd, &l_Origin);
               POINTS& l_Mouse = MAKEPOINTS(in_lParam);
               l_Mouse.x -= (INT16)l_Origin.x;
               l_Mouse.y -= (INT16)l_Origin.y;
               GVector2D<INT32> l_Position(l_Mouse.x, l_Mouse.y);
               return g_Joshua.GUIManager()->OnMouseEvent(in_iMsg, in_wParam, l_Position);
            }

            const POINTS& l_Mouse = MAKEPOINTS(in_lParam);
            GVector2D<INT32> l_Position(l_Mouse.x, l_Mouse.y);
            return g_Joshua.GUIManager()->OnMouseEvent(in_iMsg, in_wParam, l_Position);
         }
         break;
      }
   }

   return DefWindowProc(in_hWnd, in_iMsg, in_wParam, in_lParam);
}

namespace SDK
{
   int APIENTRY WinMain(HINSTANCE, HINSTANCE, LPSTR, int);
}

static void LoadUnicodeWrapper()
{
   if(!LoadLibraryA("unicows.dll"))
   {
      MessageBoxA(NULL, "Unicode wrapper not found", "Golemlabs Inc.", MB_ICONERROR);
      _exit(-1);
   }
   _clearfp();
   _control87(_CW_DEFAULT, 0xFFFFF);
}

int APIENTRY SDK::WinMain(HINSTANCE, HINSTANCE, LPSTR in_sCommandLine, int)
{
   OSVERSIONINFOA l_Version;
   l_Version.dwOSVersionInfoSize = sizeof(l_Version);
   if(!GetVersionExA(&l_Version))
      LoadUnicodeWrapper();
   else if(l_Version.dwMajorVersion < 5)
      LoadUnicodeWrapper();

   CoInitialize(NULL);

   GString l_sModCommandLine = L"";
   bool l_bConnect = false;
   bool l_bStartMultiplayer = false;
   GString l_sConnectAddress = L"";
   GString l_sOverrideMod = L"";

   INT32 l_iArgumentCount;
   const wchar_t* const* l_pArguments =
      JoshuaSplitCommandLine(GString(in_sCommandLine).c_str(), l_iArgumentCount);

   // BUG: The option checks below accept i + 1 == l_iArgumentCount.
   for(INT32 i = 0; i < l_iArgumentCount; ++i)
   {
      GString l_sArgument = l_pArguments[i];
      if(!_wcsicmp(l_sArgument.c_str(), L"-mod"))
      {
         if(l_iArgumentCount >= i + 1)
         {
            l_sOverrideMod = l_pArguments[i + 1];
            ++i;
         }
         continue;
      }
   }

   const bool l_bRunAsServer = !_wcsicmp(l_pArguments[0], L"-server");
   if(l_bRunAsServer)
   {
      for(INT32 i = 1; i < l_iArgumentCount; ++i)
      {
         GString l_sArgument = l_pArguments[i];
         if(!_wcsicmp(l_sArgument.c_str(), L"-servername"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.ServerName(l_sValue);
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-password"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.Password(l_sValue);
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-maxplayers"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.MaxPlayers(l_sValue.ToINT32());
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-minping"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.MinPing(l_sValue.ToINT32());
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-timelimit"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.TimeLimit(l_sValue.ToINT32());
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-port"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.Port(l_sValue.ToINT32());
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-private"))
         {
            g_Joshua.Private(true);
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-dependant"))
         {
            g_Joshua.Dependant(true);
            continue;
         }
         if(!_wcsnicmp(l_sArgument.c_str(), L"+", 1))
         {
            l_sModCommandLine += GString(" ") + GString(l_pArguments[i]);
            continue;
         }
      }
   }
   else
   {
      for(INT32 i = 0; i < l_iArgumentCount; ++i)
      {
         GString l_sArgument = l_pArguments[i];
         if(!_wcsicmp(l_sArgument.c_str(), L"-password"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.Password(l_sValue);
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-port"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.Port(l_sValue.ToINT32());
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-connect"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               l_sConnectAddress = l_pArguments[i + 1];
               l_bConnect = true;
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-startmp"))
         {
            l_bStartMultiplayer = true;
            l_bConnect = true;
            l_sConnectAddress = L"127.0.0.1";
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-servername"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.ServerName(l_sValue);
               ++i;
            }
            continue;
         }
         if(!_wcsicmp(l_sArgument.c_str(), L"-maxplayers"))
         {
            if(l_iArgumentCount >= i + 1)
            {
               const GString l_sValue = l_pArguments[i + 1];
               g_Joshua.MaxPlayers(l_sValue.ToINT32());
               ++i;
            }
            continue;
         }
      }
   }

   GEngineInfo l_EngineInfo;
   l_EngineInfo.m_Logger = new GLogger(l_bRunAsServer ? JOSHUA_LOG_FILE_SERVER : JOSHUA_LOG_FILE_CLIENT);

   GXMLParser l_Parser;
   CXML_Util l_XML;
   GTree<GXMLNode>* l_pConfig = l_Parser.Parse("joshua.cfg");
   if(!l_pConfig)
   {
      MessageBoxW(NULL, L"Couldnt find joshua's config file.", L"Joshua Engine", MB_ICONERROR);
      l_EngineInfo.m_Logger->Log(MSGTYPE_FATAL_ERROR, "Couldnt find joshua's config file");
      return -1;
   }

   list<GString> l_Mods;
   GString l_sConfiguredMod;
   if(l_XML.Get_XML_Node_Value(l_pConfig->Root(), L"MOD", l_sConfiguredMod))
      l_Mods.push_back(l_sConfiguredMod);

   GString l_sDefaultMod;
   if(l_XML.Get_XML_Node_Value(l_pConfig->Root(), L"DEFAULT_MOD", l_sDefaultMod))
      l_Mods.push_back(l_sDefaultMod);

   if(!l_sOverrideMod.empty())
      l_Mods.push_front(l_sOverrideMod);

   GModInfo l_ModInfo;
   GMod l_CurrentMod;
   bool l_bModLoaded = false;
   GString l_sLoadedMod;
   do
   {
      // BUG: With no configured or requested mod the list is empty.
      l_sLoadedMod = l_Mods.front();
      l_EngineInfo.m_Logger->Log(MSGTYPE_MSG, GString(L"Reading MOD information : ") + l_sLoadedMod);
      if(l_ModInfo.Read(GString(L"./MODS/") + l_sLoadedMod) == 0)
         l_bModLoaded = true;
      else
         l_EngineInfo.m_Logger->Log(MSGTYPE_MSG, GString(L"Error trying to load MOD : ") + l_sLoadedMod);

      l_Mods.pop_front();
   }
   while(!l_Mods.empty() && !l_bModLoaded);

   if(!l_bModLoaded)
   {
      MessageBoxW(NULL, L"Cannot find a valid MOD.", L"Joshua Engine", MB_ICONERROR);
      l_EngineInfo.m_Logger->Log(MSGTYPE_FATAL_ERROR, "Cannot find a valid MOD");
      return -1;
   }

   l_CurrentMod = l_ModInfo.Mod();
   if(_wcsicmp(l_sLoadedMod.c_str(), l_sConfiguredMod.c_str()))
   {
      CTreeXMLNode* l_pMod = l_XML.Search_Node(l_pConfig->Root(), L"MOD", GString(), NULL, 1);
      if(l_pMod)
      {
         l_pMod->Data().m_value = l_sLoadedMod;
      }
      else
      {
         GXMLNode l_Node;
         l_Node.m_sName = L"MOD";
         l_Node.m_value = l_sLoadedMod;
         l_pConfig->Root()->AddChild(l_Node);
      }

      l_EngineInfo.m_Logger->Log(MSGTYPE_MSG, GString("Updating config with loaded MOD : ") + l_sLoadedMod);
      GXMLWriter l_Writer;
      l_Writer.write("joshua.cfg", l_pConfig->Root());
   }

   const GMD5Signature& l_Signature = l_ModInfo.Signature();
   memcpy(g_Joshua.m_Info, l_Signature.m_iElements, sizeof(g_Joshua.m_Info));

   GString l_sModulePath;
   if(!l_XML.Get_XML_Node_Value(l_pConfig->Root(), "MODULE_PATH", l_sModulePath))
   {
      l_EngineInfo.m_Logger->Log(MSGTYPE_FATAL_ERROR,
                               "Cannot find directory where the game engine is located, trying .\\modules");
      l_sModulePath = L".\\modules\\";
   }

   CGFX_Renderer_Init_Mode l_RendererMode;
   l_EngineInfo.m_WndProc = JoshuaWndProc;
   l_EngineInfo.m_HWnd = NULL;
   l_EngineInfo.m_EventManager = NULL;

   {
      CTreeXMLNode* l_pGraphical = l_XML.Search_Node(l_pConfig->Root(), GString("GRAPHICAL"), GString(), NULL, 2);

      GString l_sWidth;
      if(!l_XML.Get_XML_Node_Value(l_pGraphical, "WIDTH", l_sWidth))
         l_sWidth = "1024";

      GString l_sHeight;
      if(!l_XML.Get_XML_Node_Value(l_pConfig->Root(), "HEIGHT", l_sHeight))
         l_sHeight = "768";

      GString l_sColorDepth;
      if(!l_XML.Get_XML_Node_Value(l_pConfig->Root(), "COLOR_DEPTH", l_sColorDepth))
         l_sColorDepth = "16";

      GString l_sFullscreen;
      if(!l_XML.Get_XML_Node_Value(l_pConfig->Root(), "FULLSCREEN", l_sFullscreen))
         l_sFullscreen = "TRUE";

      GString l_sRefresh;
      if(!l_XML.Get_XML_Node_Value(l_pConfig->Root(), "REFRESH", l_sRefresh))
         l_sRefresh = "0";

      GString l_sAdapter;
      if(!l_XML.Get_XML_Node_Value(l_pConfig->Root(), "ADAPTER", l_sAdapter))
         l_sAdapter = "0";

      l_RendererMode.m_DepthBufferBitDepth = 16;
      l_RendererMode.m_DeviceIdx = l_sAdapter.ToINT32();
      l_RendererMode.m_FrameBufferBitDepth = (INT16)l_sColorDepth.ToINT32();
      l_RendererMode.m_NumBackBuffer = 1;
      l_RendererMode.m_RefreshRate = l_sRefresh.ToINT32();
      l_RendererMode.m_Resolution = GVector2D<INT32>(l_sWidth.ToINT32(), l_sHeight.ToINT32());
      l_RendererMode.m_StencilBufferBitDepth = 8;
      l_RendererMode.m_UseMultiHead = false;
      l_RendererMode.m_UseStencilBuffer = false;
      l_RendererMode.m_Fullscreen = !(l_sFullscreen == "FALSE" || l_sFullscreen == "false");
   }

   if(l_bStartMultiplayer)
   {
      if(g_Joshua.Port() == -1)
         g_Joshua.Port(c_iServerDefaultPort);

      g_Joshua.SpawnServer(g_Joshua.ServerName(), g_Joshua.Password(), g_Joshua.MaxPlayers(),
                           0, g_Joshua.Port(), false, true, l_sModCommandLine);
      g_Joshua.SpawnedServer(true);
   }

   if(g_Joshua.Init(l_sModulePath, &l_EngineInfo, l_RendererMode, l_bRunAsServer,
                    l_CurrentMod, l_sModCommandLine) != JOSHUA_OK)
   {
      l_EngineInfo.m_Logger->Log(MSGTYPE_FATAL_ERROR, "Error initializing joshua, shutting down the engine");
      g_Joshua.Status(JSTATUS_SHUTTING_DOWN);
   }

   if(l_bConnect)
   {
      if(g_Joshua.Port() == -1)
         g_Joshua.Port(c_iServerDefaultPort);

      vector<string> l_PublicAndLocalIPs;
      l_PublicAndLocalIPs.clear();
      g_Joshua.Connect(l_sConnectAddress, GString(g_Joshua.Port()), g_Joshua.Password(),
                       true, l_PublicAndLocalIPs);
   }

   MSG l_Message;
   while(g_Joshua.Status() != JSTATUS_SHUTTING_DOWN)
   {
      g_Joshua.Iterate();
      while(PeekMessageW(&l_Message, NULL, 0, 0, PM_NOREMOVE))
      {
         GetMessageW(&l_Message, NULL, 0, 0);
         TranslateMessage(&l_Message);
         DispatchMessageW(&l_Message);
      }
   }

   SAFE_DELETE(l_pConfig);
   g_Joshua.Shutdown();
   return 0;
}

int APIENTRY WinMain(HINSTANCE in_hInstance, HINSTANCE in_hPreviousInstance, LPSTR in_sCommandLine, int in_iShowCommand)
{
   return SDK::WinMain(in_hInstance, in_hPreviousInstance, in_sCommandLine, in_iShowCommand);
}
