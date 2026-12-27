#include "golem_pch.hpp"
#include <commctrl.h>

namespace Hector
{
   GWin32UIConsole* GWin32UIConsole::m_Instance = NULL;
   WNDPROC GWin32UIConsole::m_EditWndProc = NULL;
   WNDPROC GWin32UIConsole::m_ListWndProc = NULL;

   GWin32UIConsole::GWin32UIConsole()
      : m_pQuitHandlerInstance(NULL),
        m_pSendCommandHandlerInstance(NULL),
        m_pQuitFunction(NULL),
        m_pSendCommandFunction(NULL)
   {
      m_Instance = this;
      HANDLE l_Event = CreateEvent(NULL, FALSE, FALSE, L"ConsoleCreationEvent");
      m_WndThread.Run(NULL);
      WaitForSingleObject(l_Event, INFINITE);
      CloseHandle(l_Event);
   }

   GWin32UIConsole::~GWin32UIConsole()
   {
      DestroyWindow(m_Window);
      m_WndThread.Terminate(true);
   }

   GWin32UIConsole* GWin32UIConsole::Instance()
   {
      static GWin32UIConsole l_Instance;
      return m_Instance;
   }

   bool GWin32UIConsole::SetTitle(const GString& in_sTitle)
   {
      SetWindowText(m_Window, in_sTitle.c_str());
      InvalidateRect(m_Window, NULL, TRUE);
      return true;
   }

   bool GWin32UIConsole::RegisterQuitFunction(void* in_pInstance, CALLBACK_HANDLER_bool_void in_pQuitFunc)
   {
      m_pQuitHandlerInstance = in_pInstance;
      m_pQuitFunction = in_pQuitFunc;
      return true;
   }

   bool GWin32UIConsole::RegisterSendCommandFunction(void* in_pInstance, CALLBACK_HANDLER_bool_crGS in_pSendCommandFunc)
   {
      m_pSendCommandFunction = in_pSendCommandFunc;
      m_pSendCommandHandlerInstance = in_pInstance;
      return true;
   }

   CALLBACK_HANDLER_bool_crGS GWin32UIConsole::RetrieveSendCommandFunction()
   {
      return m_pSendCommandFunction;
   }

   void* GWin32UIConsole::RetrieveSendCommandHandler()
   {
      return m_pSendCommandHandlerInstance;
   }

   CALLBACK_HANDLER_bool_void GWin32UIConsole::RetrieveQuitCommandFunction()
   {
      return m_pQuitFunction;
   }

   void* GWin32UIConsole::RetrieveQuitCommandHandler()
   {
      return m_pQuitHandlerInstance;
   }

   bool GWin32UIConsole::On_Quit()
   {
      bool l_bResult;
      if(m_pQuitHandlerInstance && m_pQuitFunction)
         l_bResult = CALL_HANDLER(m_pQuitHandlerInstance, m_pQuitFunction)();
      else
         l_bResult = false;
      m_pQuitFunction = NULL;
      m_pQuitHandlerInstance = NULL;
      return l_bResult;
   }

   bool GWin32UIConsole::On_Send(const GString& in_sCommand)
   {
      if(m_pSendCommandHandlerInstance && m_pSendCommandFunction)
         return CALL_HANDLER(m_pSendCommandHandlerInstance, m_pSendCommandFunction)(in_sCommand);
      return false;
   }

   bool GWin32UIConsole::Show()
   {
      return (bool)ShowWindow(m_Window, SW_SHOWMINNOACTIVE);
   }

   bool GWin32UIConsole::Hide()
   {
      return (bool)ShowWindow(m_Window, SW_HIDE);
   }

   bool GWin32UIConsole::Print(const GString& in_sString)
   {
      static UINT s_OldnPage = 0;
      LVITEM l_Item;
      l_Item.mask = LVIF_TEXT;
      l_Item.iItem = ListView_GetItemCount(m_LogBox);
      l_Item.iSubItem = 0;
      l_Item.cchTextMax = in_sString.length();
      l_Item.pszText = const_cast<WCHAR*>(in_sString.c_str());
      ListView_InsertItem(m_LogBox, &l_Item);

      SCROLLINFO l_ScrollInfo = {sizeof(l_ScrollInfo), SIF_RANGE | SIF_PAGE | SIF_POS};
      GetScrollInfo(m_LogBox, SB_VERT, &l_ScrollInfo);
      SendMessage(m_LogBox, LB_ADDSTRING, 0, (LPARAM)in_sString.c_str());
      if(s_OldnPage != l_ScrollInfo.nPage ||
         (int)(l_ScrollInfo.nMax - l_ScrollInfo.nPage) < l_ScrollInfo.nPos + 1)
         SendMessage(m_LogBox, WM_VSCROLL, SB_BOTTOM, 0);
      ListView_SetColumnWidth(m_LogBox, 0, LVSCW_AUTOSIZE_USEHEADER);
      s_OldnPage = l_ScrollInfo.nPage;

      while(SendMessage(m_LogBox, LB_GETCOUNT, 0, 0) > 1024)
         SendMessage(m_LogBox, LB_DELETESTRING, 0, 0);
      return true;
   }

   bool GWin32UIConsole::Printf(const WCHAR* in_pFormat, ...)
   {
      va_list l_Arguments;
      va_start(l_Arguments, in_pFormat);
      _vswprintf_c_l(m_pTempStr, 2046, in_pFormat, NULL, l_Arguments);
      va_end(l_Arguments);
      m_pTempStr[2047] = L'\0';
      GString l_sText(m_pTempStr);
      return Print(l_sText);
   }

   GString GWin32UIConsole::GetSentText()
   {
      WCHAR l_pText[512];
      SendMessage(m_EditBox, WM_GETTEXT, 512, (LPARAM)l_pText);
      SendMessage(m_EditBox, WM_SETTEXT, 0, (LPARAM)L"");
      return GString(l_pText);
   }

   LRESULT CALLBACK GWin32UIConsole::WndProcServer(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
   {
      static HBRUSH l_DkGrayBrush = CreateSolidBrush(RGB(48, 48, 48));
      static HBRUSH l_EditDkGrayBrush = CreateSolidBrush(RGB(80, 80, 80));

      switch(message)
      {
      case WM_ACTIVATE:
      case WM_ERASEBKGND:
         {
            HDC l_hDC = (HDC)wParam;
            RECT l_Rect;
            GetClientRect(hWnd, &l_Rect);
            FillRect(l_hDC, &l_Rect, l_DkGrayBrush);
            HGDIOBJ l_OldPen = SelectObject(l_hDC, GetStockObject(WHITE_PEN));
            MoveToEx(l_hDC, 0, 0, NULL);
            LineTo(l_hDC, l_Rect.right - 1, 0);
            LineTo(l_hDC, l_Rect.right - 1, l_Rect.bottom - 1);
            LineTo(l_hDC, 0, l_Rect.bottom - 1);
            LineTo(l_hDC, 0, 0);
            MoveToEx(l_hDC, 3, 20, NULL);
            LineTo(l_hDC, l_Rect.right - 4, 20);
            LineTo(l_hDC, l_Rect.right - 4, l_Rect.bottom - 4);
            LineTo(l_hDC, 3, l_Rect.bottom - 4);
            LineTo(l_hDC, 3, 20);

            SelectObject(l_hDC, CreatePen(PS_SOLID, 2, RGB(255, 255, 255)));
            MoveToEx(l_hDC, l_Rect.right - 7, 6, NULL);
            LineTo(l_hDC, l_Rect.right - 15, 14);
            MoveToEx(l_hDC, l_Rect.right - 15, 6, NULL);
            LineTo(l_hDC, l_Rect.right - 7, 14);
            DeleteObject(SelectObject(l_hDC, l_OldPen));

            WCHAR l_pTitle[100];
            GetWindowText(hWnd, l_pTitle, 100);
            SetTextColor(l_hDC, RGB(240, 255, 240));
            SetBkColor(l_hDC, RGB(48, 48, 48));
            SelectObject(l_hDC, GetStockObject(DEFAULT_GUI_FONT));
            l_Rect.left += 5;
            l_Rect.top += 3;
            DrawText(l_hDC, l_pTitle, -1, &l_Rect, DT_SINGLELINE | DT_END_ELLIPSIS);
            return 1;
         }

      case WM_KEYDOWN:
      case WM_MOUSEWHEEL:
         SendMessage(m_Instance->m_LogBox, message, wParam, lParam);
         break;

      case WM_SIZE:
         {
            RECT l_Rect;
            GetWindowRect(hWnd, &l_Rect);
            int l_iWidth = l_Rect.right - l_Rect.left, l_iHeight = l_Rect.bottom - l_Rect.top;
            SetWindowPos(m_Instance->m_LogBox, NULL, 5, 25, l_iWidth - 18, l_iHeight - 54,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            SetWindowPos(m_Instance->m_EditBox, NULL, 5, l_iHeight - 28, l_iWidth - 18, 16,
                         SWP_NOZORDER | SWP_NOACTIVATE);
         }
         break;

      case WM_CTLCOLOREDIT:
         SetBkColor((HDC)wParam, RGB(96, 96, 96));
         SetTextColor((HDC)wParam, RGB(255, 255, 255));
         return (LRESULT)l_EditDkGrayBrush;

      case WM_LBUTTONDOWN:
         {
            RECT l_Rect;
            GetClientRect(hWnd, &l_Rect);
            int l_iX = LOWORD(lParam);
            int l_iY = HIWORD(lParam);
            if(l_iX >= l_Rect.right - 14 && l_iX <= l_Rect.right - 6 &&
               l_iY >= 6 && l_iY <= 14)
               SendMessage(hWnd, WM_SYSCOMMAND, SC_CLOSE, 0);
            else
            {
               ReleaseCapture();
               SendMessage(hWnd, WM_SYSCOMMAND, SC_MOVE | 1, 0);
            }
            return 0;
         }

      case WM_SYSCOMMAND:
         if(wParam == SC_CLOSE)
            m_Instance->On_Quit();
         break;

      case WM_DESTROY:
         m_Instance->On_Quit();
         PostQuitMessage(0);
         break;
      }
      return DefWindowProc(hWnd, message, wParam, lParam);
   }

   LRESULT CALLBACK GWin32UIConsole::EditWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
   {
      switch(message)
      {
      case WM_CHAR:
         if(wParam == VK_RETURN)
         {
            m_Instance->On_Send(m_Instance->GetSentText());
            SetFocus(m_Instance->m_EditBox);
            SendMessage(m_Instance->m_LogBox, WM_VSCROLL, SB_BOTTOM, 0);
         }
         break;
      }
      return CallWindowProc(m_EditWndProc, hWnd, message, wParam, lParam);
   }

   LRESULT CALLBACK GWin32UIConsole::ListWndProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
   {
      if(message != WM_LBUTTONDOWN)
         return CallWindowProc(m_ListWndProc, hWnd, message, wParam, lParam);
      ReleaseCapture();
      SendMessage(GetParent(hWnd), WM_SYSCOMMAND, SC_MOVE | 1, 0);
      return 0;
   }

   void GWin32UIConsole::GWndThread::Process(void* in_pArgs)
   {
      WORD l_iIcon = 137;
      HICON l_Icon = ExtractAssociatedIconW(NULL, const_cast<WCHAR*>(L"shell32.dll"), &l_iIcon);
      WNDCLASSEX l_WindowClass;
      l_WindowClass.cbSize = sizeof(l_WindowClass);
      l_WindowClass.style = CS_HREDRAW | CS_VREDRAW;
      l_WindowClass.lpfnWndProc = WndProcServer;
      l_WindowClass.cbClsExtra = 0;
      l_WindowClass.cbWndExtra = 0;
      l_WindowClass.hInstance = NULL;
      l_WindowClass.hIcon = l_Icon;
      l_WindowClass.hCursor = LoadCursor(NULL, IDC_ARROW);
      l_WindowClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
      l_WindowClass.lpszMenuName = NULL;
      l_WindowClass.lpszClassName = L"GOLEMCONSOLEWINDOW";
      l_WindowClass.hIconSm = l_Icon;
      int l_iScreenWidth = GetSystemMetrics(SM_CXSCREEN);
      int l_iScreenHeight = GetSystemMetrics(SM_CYSCREEN);
      ATOM l_WindowAtom = RegisterClassEx(&l_WindowClass);

      m_Instance->m_Window = CreateWindowEx(
         0, MAKEINTATOM(l_WindowAtom), L"Console",
         WS_POPUP | WS_MINIMIZE | WS_CLIPSIBLINGS | WS_CLIPCHILDREN |
         WS_SYSMENU | WS_THICKFRAME | WS_MINIMIZEBOX,
         (l_iScreenWidth - 400) / 2, (int)((l_iScreenHeight - 300) * 0.4),
         400, 300, NULL, NULL, NULL, NULL);
      m_Instance->m_LogBox = CreateWindowEx(
         WS_EX_WINDOWEDGE, WC_LISTVIEW, NULL,
         WS_CHILD | WS_VISIBLE | LVS_NOCOLUMNHEADER | LVS_REPORT,
         5, 25, 390, 254, m_Instance->m_Window, NULL, NULL, NULL);
      m_Instance->m_EditBox = CreateWindowEx(
         0, L"EDIT", NULL, WS_CHILD | WS_VISIBLE | WS_TABSTOP,
         5, 280, 390, 16, m_Instance->m_Window, NULL, NULL, NULL);

      m_EditWndProc = (WNDPROC)SetWindowLong(m_Instance->m_EditBox, GWL_WNDPROC, (LONG)EditWndProc);
      m_ListWndProc = (WNDPROC)SetWindowLong(m_Instance->m_LogBox, GWL_WNDPROC, (LONG)ListWndProc);

      LVCOLUMN l_Column = {0};
      ListView_InsertColumn(m_Instance->m_LogBox, 0, &l_Column);
      ListView_SetColumnWidth(m_Instance->m_LogBox, 0, LVSCW_AUTOSIZE_USEHEADER);
      SendMessage(m_Instance->m_Window, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), 0);
      SendMessage(m_Instance->m_LogBox, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), 0);
      SendMessage(m_Instance->m_EditBox, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), 0);
      SendMessage(m_Instance->m_Window, WM_SETICON, ICON_BIG, (LPARAM)l_Icon);
      SendMessage(m_Instance->m_Window, WM_SETICON, ICON_SMALL, (LPARAM)l_Icon);
      ListView_SetTextColor(m_Instance->m_LogBox, RGB(255, 255, 255));
      ListView_SetTextBkColor(m_Instance->m_LogBox, RGB(48, 48, 48));
      ListView_SetBkColor(m_Instance->m_LogBox, RGB(48, 48, 48));
      InvalidateRect(m_Instance->m_LogBox, NULL, TRUE);
      SetWindowPos(m_Instance->m_Window, NULL, 0, 0, 0, 0,
                   SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);

      HANDLE l_Event = OpenEvent(EVENT_MODIFY_STATE, FALSE, L"ConsoleCreationEvent");
      SetEvent(l_Event);
      CloseHandle(l_Event);

      MSG l_Message;
      while(GetMessage(&l_Message, NULL, 0, 0))
      {
         TranslateMessage(&l_Message);
         DispatchMessage(&l_Message);
      }
      while(Status() != e_Thread_Terminating)
         Sleep(1);
      Status(e_Thread_Inactive);
   }
}
