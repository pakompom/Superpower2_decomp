#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_movie_controller_fs.h"

namespace SDK
{
   GMovieControllerFS::GMovieControllerFS(GFile& in_MovieFile)
      : m_pGB(NULL),
        m_pMC(NULL),
        m_pVW(NULL),
        m_pME(NULL),
        m_hWnd(NULL),
        m_hThreadHandle(NULL),
        m_Status(MOVSTAT_STOPED),
        m_bAllOk(false),
        m_bClose(false)
   {
      GString l_sPath;
      in_MovieFile.Extract(l_sPath);
      if(FAILED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED)))
         return;

      if(FAILED(CoCreateInstance(CLSID_FilterGraph, NULL, CLSCTX_INPROC,
                                 IID_IGraphBuilder, (void**)&m_pGB)))
      {
         CoUninitialize();
         return;
      }

      if(FAILED(m_pGB->QueryInterface(IID_IMediaControl, (void**)&m_pMC)))
      {
         SAFE_RELEASE(m_pGB);
         CoUninitialize();
         return;
      }

      if(FAILED(m_pGB->QueryInterface(IID_IVideoWindow, (void**)&m_pVW)))
      {
         SAFE_RELEASE(m_pGB);
         SAFE_RELEASE(m_pMC);
         CoUninitialize();
         return;
      }

      if(FAILED(m_pGB->QueryInterface(IID_IMediaEventEx, (void**)&m_pME)))
      {
         SAFE_RELEASE(m_pGB);
         SAFE_RELEASE(m_pMC);
         SAFE_RELEASE(m_pVW);
         CoUninitialize();
         return;
      }

      if(FAILED(m_pGB->RenderFile(l_sPath.c_str(), NULL)))
      {
         SAFE_RELEASE(m_pGB);
         SAFE_RELEASE(m_pMC);
         SAFE_RELEASE(m_pVW);
         SAFE_RELEASE(m_pME);
         CoUninitialize();
         return;
      }

      CGFX_Renderer_Init_Mode l_Mode;
      g_Joshua.Renderer()->Get_Current_Mode(&l_Mode);
      if(l_Mode.m_Fullscreen)
         m_pVW->put_FullScreenMode(OATRUE);

      m_bThreadActive = true;
      m_hThreadHandle = CreateThread(NULL, 0, MovieLoopFunc, this, 0, NULL);
      while(!m_hWnd)
         Sleep(0);
      m_bAllOk = true;
   }

   GMovieControllerFS::~GMovieControllerFS()
   {
      if(!m_bAllOk)
         return;

      ShowWindow(g_Joshua.Renderer()->Get_Engine().m_HWnd, SW_SHOWNORMAL);
      SetForegroundWindow(g_Joshua.Renderer()->Get_Engine().m_HWnd);
      g_Joshua.Renderer()->Render();
      m_bClose = true;
      while(m_bThreadActive)
         Sleep(0);
      CloseHandle(m_hThreadHandle);
      SAFE_RELEASE(m_pGB);
      SAFE_RELEASE(m_pMC);
      SAFE_RELEASE(m_pVW);
      SAFE_RELEASE(m_pME);
      CoUninitialize();
   }

   bool GMovieControllerFS::Play()
   {
      if(!m_bAllOk)
         return false;
      if(FAILED(m_pMC->Pause()))
         return false;
      if(FAILED(m_pMC->Run()))
         return false;
      m_Status = MOVSTAT_PLAYING;
      return true;
   }

   bool GMovieControllerFS::Stop()
   {
      if(!m_bAllOk)
         return false;
      m_pMC->Stop();
      m_Status = MOVSTAT_STOPED;
      return true;
   }

   bool GMovieControllerFS::Pause()
   {
      if(!m_bAllOk)
         return false;
      m_pMC->Pause();
      m_Status = MOVSTAT_PAUSED;
      return true;
   }

   EMovieStatus GMovieControllerFS::Status()
   {
      return m_Status;
   }

   bool GMovieControllerFS::Loop(bool)
   {
      return false;
   }

   bool GMovieControllerFS::IsLooping()
   {
      return false;
   }

   REAL32 GMovieControllerFS::Length()
   {
      return -1.0f;
   }

   REAL32 GMovieControllerFS::Position()
   {
      return -1.0f;
   }

   bool GMovieControllerFS::Seek(REAL32)
   {
      return false;
   }

   DWORD WINAPI GMovieControllerFS::MovieLoopFunc(void* in_pArg)
   {
      GMovieControllerFS* l_pMovie = static_cast<GMovieControllerFS*>(in_pArg);
      const wchar_t* const l_sWindowClass = L"JoshuaFSMovie";
      WNDCLASSW l_Class = {0};
      l_Class.style = 0;
      l_Class.lpfnWndProc = WindowProc;
      l_Class.hInstance = NULL;
      l_Class.lpszClassName = l_sWindowClass;
      RegisterClassW(&l_Class);

      l_pMovie->m_hWnd = CreateWindowExW(0, l_sWindowClass, L"Joshua Movie", 0,
                                         0, 0, 0, 0, NULL, NULL, NULL, l_pMovie);
      l_pMovie->m_pVW->put_MessageDrain(reinterpret_cast<OAHWND>(l_pMovie->m_hWnd));
      while(!l_pMovie->m_bClose)
      {
         long l_iEvent;
         LONG_PTR l_Param1;
         LONG_PTR l_Param2;
         if(l_pMovie->m_pME->GetEvent(&l_iEvent, &l_Param1, &l_Param2, 0) != E_ABORT)
         {
            if(l_iEvent == EC_COMPLETE || l_iEvent == EC_USERABORT)
               l_pMovie->m_Status = MOVSTAT_STOPED;
            l_pMovie->m_pME->FreeEventParams(l_iEvent, l_Param1, l_Param2);
         }

         Sleep(100);
         MSG l_Message;
         while(PeekMessageW(&l_Message, l_pMovie->m_hWnd, 0, 0, PM_REMOVE))
         {
            TranslateMessage(&l_Message);
            DispatchMessageW(&l_Message);
         }
      }
      DestroyWindow(l_pMovie->m_hWnd);
      l_pMovie->m_bThreadActive = false;
      return 0;
   }

   LONG WINAPI GMovieControllerFS::WindowProc(HWND in_hWnd, UINT in_iMessage,
                                              WPARAM in_wParam, LPARAM in_lParam)
   {
      GMovieControllerFS* l_pMovie;
      if(in_iMessage == WM_CREATE)
      {
         const CREATESTRUCTW* l_pCreate = reinterpret_cast<const CREATESTRUCTW*>(in_lParam);
         l_pMovie = static_cast<GMovieControllerFS*>(l_pCreate->lpCreateParams);
         SetWindowLongPtrW(in_hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(l_pMovie));
      }
      else
      {
         l_pMovie = reinterpret_cast<GMovieControllerFS*>(GetWindowLongPtrW(in_hWnd, GWLP_USERDATA));
         if(in_iMessage == WM_KEYDOWN &&
            (in_wParam == VK_RETURN || in_wParam == VK_ESCAPE || in_wParam == VK_SPACE) &&
            l_pMovie->m_pMC)
         {
            l_pMovie->m_pMC->Stop();
            l_pMovie->m_Status = MOVSTAT_STOPED;
         }
      }

      if(l_pMovie)
      {
         IVideoWindow* l_pVideo = l_pMovie->m_pVW;
         if(l_pVideo)
            l_pVideo->NotifyOwnerMessage(reinterpret_cast<OAHWND>(in_hWnd), in_iMessage,
                                         in_wParam, in_lParam);
      }
      return DefWindowProcW(in_hWnd, in_iMessage, in_wParam, in_lParam);
   }

   GMovieController* GJoshua::CreateMovieFullScreen(GFile& in_MovieFile)
   {
      return new GMovieControllerFS(in_MovieFile);
   }

   bool GJoshua::DeleteMovieFullScreen(GMovieController* in_pMovieControl)
   {
      delete in_pMovieControl;
      return true;
   }
}
