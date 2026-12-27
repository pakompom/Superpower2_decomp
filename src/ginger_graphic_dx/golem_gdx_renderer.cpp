#include "golem_pch.hpp"

#include <d3dx9.h>

#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_helper.h"
#include "includes/Hector/golem_engine_info.h"
#include "includes/Hector/golem_geometry.h"
#include "includes/Hector/golem_pixel.h"
#include "golem_gdx_material.h"
#include "golem_gdx_render_tree.h"
#include "golem_gdx_renderer.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_resource_factory.h"
#include "golem_gdx_texture_manager.h"

namespace
{
   const WCHAR g_WindowClassName[] = L"GDX_Main_Window";
}

using GDX::g_Info;

namespace GDX
{
   static_assert(offsetof(CGDX_Info, m_DeviceResources) == 0x34, "GDX device resource map layout");
   static_assert(offsetof(CGDX_Info, m_RenderDevice) == 0x64, "GDX Direct3D device layout");
   static_assert(offsetof(CGDX_Info, m_CurrentMode) == 0xb0, "GDX display mode layout");
   static_assert(offsetof(CGDX_Info, m_Clock) == 0x120, "GDX renderer timer layout");
   static_assert(sizeof(CGDX_Info) == 0x138, "GDX renderer state size");

   CGDX_Info g_Info;

   CGDX_Info::CGDX_Info()
   {
      m_Initialized = false;
      m_Direct3D = NULL;
      m_RenderDevice = NULL;
      m_Renderer = NULL;
      m_Engine = NULL;
      m_Device = NULL;
      m_RenderTree = NULL;
      m_TextureManager = NULL;
      m_MaterialManager = NULL;
      m_Helper = NULL;
      m_DeviceType = D3DDEVTYPE_REF;
   }

   bool CGDX_Info::Init(CGDX_Renderer* in_Renderer, GEngineInfo* in_Engine)
   {
      if (!in_Engine || !in_Renderer)
         return false;

      m_Engine = in_Engine;
      m_Renderer = in_Renderer;
      m_Direct3D = Direct3DCreate9(D3D_SDK_VERSION);
      if (!m_Direct3D)
      {
         GString l_Error("CGDX_Info::Init -> Can't create DirectX 9\n");
         return false;
      }

      GString l_Error;
      m_WindowClass.cbSize = sizeof(m_WindowClass);
      m_WindowClass.style = CS_HREDRAW | CS_VREDRAW | CS_OWNDC;
      m_WindowClass.lpfnWndProc = m_Engine->m_WndProc;
      m_WindowClass.cbClsExtra = 0;
      m_WindowClass.cbWndExtra = 0;
      m_WindowClass.hInstance = GetModuleHandleW(NULL);
      m_WindowClass.hIcon = NULL;
      m_WindowClass.hCursor = NULL;
      m_WindowClass.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
      m_WindowClass.lpszMenuName = NULL;
      m_WindowClass.lpszClassName = g_WindowClassName;
      m_WindowClass.hIconSm = (HICON)LoadImageW(NULL, L"sp2.ico", IMAGE_ICON, 64, 64, LR_LOADFROMFILE);
      if (!RegisterClassExW(&m_WindowClass))
      {
         GString("CGDX_Info::Init -> Can't register class\n");
         return false;
      }

      m_Initialized = true;
      return true;
   }

   bool CGDX_Info::Init_Main_Window(const Geometry::GRectangle<INT32>& in_Rect, bool in_Fullscreen)
   {
      m_Engine->m_HWnd = CreateWindowExW(in_Fullscreen ? WS_EX_TOPMOST : 0, g_WindowClassName,
                                         in_Fullscreen ? L"Renderer Fullscreen" : L"Renderer Window",
                                         in_Fullscreen ? WS_POPUP : WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                         in_Rect.Left(), in_Rect.Top(), in_Rect.Width(), in_Rect.Height(),
                                         NULL, NULL, NULL, NULL);
      if (!m_Engine->m_HWnd)
      {
         GString l_Error("CGDX_Info::Init_Main_Window -> Can't create window\n");
         return false;
      }

      HMENU l_SystemMenu = GetSystemMenu(m_Engine->m_HWnd, FALSE);
      EnableMenuItem(l_SystemMenu, SC_CLOSE, MF_GRAYED);
      SendMessageW(m_Engine->m_HWnd, WM_SETICON, ICON_SMALL, (LPARAM)LoadIconW(NULL, IDI_INFORMATION));
      SendMessageW(m_Engine->m_HWnd, WM_SETICON, ICON_BIG, (LPARAM)LoadIconW(NULL, IDI_INFORMATION));
      SetCursor(LoadCursorW(NULL, IDC_ARROW));
      ShowWindow(m_Engine->m_HWnd, SW_SHOWNORMAL);
      UpdateWindow(m_Engine->m_HWnd);
      return true;
   }

   bool CGDX_Info::Shutdown()
   {
      SAFE_DELETE(m_Device);
      SAFE_RELEASE(m_RenderTree);
      SAFE_RELEASE(m_TextureManager);
      SAFE_RELEASE(m_MaterialManager);
      SAFE_DELETE(m_Helper);
      SAFE_RELEASE(m_RenderDevice);
      SAFE_RELEASE(m_Direct3D);
      if (!UnregisterClassW(g_WindowClassName, GetModuleHandleW(NULL)))
      {
         GString("CGDX_Info::Shutdown -> Can't unregister class\n");
      }
      m_Engine = NULL;
      m_Initialized = false;
      return true;
   }

   bool CGDX_Info::GetLastError(GString& out_Error)
   {
      LPWSTR l_Message = NULL;
      if(FormatMessageW(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_ALLOCATE_BUFFER |
                        FORMAT_MESSAGE_IGNORE_INSERTS, NULL, ::GetLastError(),
                        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&l_Message, 100, NULL))
      {
         {
            const GString l_Error(l_Message);
            out_Error = l_Error;
         }
         LocalFree(l_Message);
         return true;
      }
      return false;
   }
}

namespace
{
   bool SetupPresentationParameters(D3DPRESENT_PARAMETERS& out_Parameters,
                                    const CGFX_Renderer_Init_Mode& in_Mode)
   {
      out_Parameters.BackBufferWidth = in_Mode.m_Resolution.x;
      out_Parameters.BackBufferHeight = in_Mode.m_Resolution.y;
      if (in_Mode.m_Fullscreen)
      {
         if (in_Mode.m_FrameBufferBitDepth == 16)
            out_Parameters.BackBufferFormat = D3DFMT_R5G6B5;
         else if (in_Mode.m_FrameBufferBitDepth == 32)
            out_Parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
      }
      else
         out_Parameters.BackBufferFormat = D3DFMT_UNKNOWN;

      out_Parameters.BackBufferCount = 1;
      out_Parameters.MultiSampleType = D3DMULTISAMPLE_NONE;
      out_Parameters.MultiSampleQuality = 0;
      out_Parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
      out_Parameters.hDeviceWindow = g_Info.m_Engine->m_HWnd;
      out_Parameters.Windowed = !in_Mode.m_Fullscreen;
      out_Parameters.EnableAutoDepthStencil = TRUE;
      if (in_Mode.m_DepthBufferBitDepth == 16)
         out_Parameters.AutoDepthStencilFormat = D3DFMT_D16;
      else if (in_Mode.m_DepthBufferBitDepth == 24)
         out_Parameters.AutoDepthStencilFormat = D3DFMT_D24X8;
      else if (in_Mode.m_DepthBufferBitDepth == 32)
         out_Parameters.AutoDepthStencilFormat = D3DFMT_D32;

      out_Parameters.Flags = 0;
      out_Parameters.FullScreen_RefreshRateInHz = 0;
      out_Parameters.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
      return true;
   }
}

Hector::GEngineInfo* GDX::EngineInfo()
{
   return g_Info.m_Engine;
}

CGFX_Renderer_Itf* GDX::Renderer()
{
   return g_Info.m_Renderer;
}

const D3DCAPS9& GDX::DeviceCaps()
{
   return g_Info.m_Device->Caps();
}

REAL32 GDX::RenderTime()
{
   return g_Info.m_Clock.GetTime();
}

UINT32 GDX::BackBufferWidth()
{
   return g_Info.m_CurrentMode.m_Resolution.x;
}

UINT32 GDX::BackBufferHeight()
{
   return g_Info.m_CurrentMode.m_Resolution.y;
}

bool GDX::UseDepthBuffer()
{
   return g_Info.m_PresentationParameters.EnableAutoDepthStencil != FALSE;
}

D3DFORMAT GDX::DepthBufferFormat()
{
   return g_Info.m_PresentationParameters.AutoDepthStencilFormat;
}

GDX::GMaterialManager* GDX::MaterialManager()
{
   return g_Info.m_MaterialManager;
}

CGDX_Renderer_Device::CGDX_Renderer_Device()
{
   // The original initializes only the adapter identifier and capabilities here.
   memset(&m_Identifier, 0, sizeof(m_Identifier));
   memset(&m_Caps, 0, sizeof(m_Caps));
}

bool CGDX_Renderer_Device::Release()
{
   delete this;
   return true;
}

bool CGDX_Renderer_Device::Get_Name(GString& out_Name)
{
   out_Name = m_Identifier.Description;
   return true;
}

bool CGDX_Renderer_Device::Get_GDI_Name(GString& out_GDIName)
{
   out_GDIName = m_Identifier.DeviceName;
   return true;
}

UINT32 CGDX_Renderer_Device::Get_Device_Index()
{
   return m_DeviceIndex;
}

bool CGDX_Renderer::Startup(GEngineInfo* in_EngineInfo, bool in_SafeMode)
{
   if (!g_Info.m_Initialized)
   {
      if (!g_Info.Init(this, in_EngineInfo))
         return false;
   }

   g_Info.m_DeviceType = in_SafeMode ? D3DDEVTYPE_REF : D3DDEVTYPE_HAL;
   return true;
}

GEngineInfo& CGDX_Renderer::Get_Engine()
{
   return *g_Info.m_Engine;
}

bool CGDX_Renderer::Get_Last_Error(GString& out_ErrorString)
{
   return g_Info.GetLastError(out_ErrorString);
}

bool CGDX_Renderer::Init(CGFX_Renderer_Init_Mode* in_InitMode)
{
   g_Info.m_Device = static_cast<CGDX_Renderer_Device*>(Get_Device(in_InitMode->m_DeviceIdx));
   if (!g_Info.m_Device)
      return false;
   g_Info.m_Direct3D->GetAdapterMonitor(in_InitMode->m_DeviceIdx);

   RECT l_Rect;
   l_Rect.left = 0;
   l_Rect.top = 0;
   l_Rect.right = in_InitMode->m_Resolution.x;
   l_Rect.bottom = in_InitMode->m_Resolution.y;
   if (!in_InitMode->m_Fullscreen)
   {
      AdjustWindowRect(&l_Rect, WS_CAPTION, FALSE);
      OffsetRect(&l_Rect, 0, -(l_Rect.top + GetSystemMetrics(SM_CYFIXEDFRAME)));
   }
   const Geometry::GRectangle<INT32> l_WindowBounds(l_Rect.left, l_Rect.top,
                                                    l_Rect.right - l_Rect.left, l_Rect.bottom - l_Rect.top);
   if (!g_Info.Init_Main_Window(l_WindowBounds, in_InitMode->m_Fullscreen))
      return false;

   if (!in_InitMode->m_Fullscreen)
   {
      RECT l_WindowRect;
      GetWindowRect(g_Info.m_Engine->m_HWnd, &l_WindowRect);
      const INT32 l_WidthChange = l_WindowRect.right - l_WindowRect.left - l_Rect.right + l_Rect.left;
      const INT32 l_HeightChange = l_WindowRect.bottom - l_WindowRect.top - l_Rect.bottom + l_Rect.top;
      in_InitMode->m_Resolution.x += l_WidthChange;
      in_InitMode->m_Resolution.y += l_HeightChange;
   }
   D3DPRESENT_PARAMETERS l_Parameters;
   if (!SetupPresentationParameters(l_Parameters, *in_InitMode))
      return false;

   const DWORD l_BehaviorFlags = ((GDX::DeviceCaps().DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT) ?
                                 D3DCREATE_MIXED_VERTEXPROCESSING : D3DCREATE_SOFTWARE_VERTEXPROCESSING) |
                                 D3DCREATE_FPU_PRESERVE | D3DCREATE_MULTITHREADED;
   if (g_Info.m_Direct3D->CreateDevice(in_InitMode->m_DeviceIdx, g_Info.m_DeviceType, g_Info.m_Engine->m_HWnd,
                                       l_BehaviorFlags, &l_Parameters, &GDX::g_Info.m_RenderDevice) != D3D_OK)
   {
      MessageBoxW(NULL, L"Unable to Init DirectX Device", L"Renderer DLL", MB_OK);
      return false;
   }
   if (GDX::DeviceCaps().DevCaps & D3DDEVCAPS_HWTRANSFORMANDLIGHT)
      GDX::g_Info.m_RenderDevice->SetSoftwareVertexProcessing(FALSE);

   GDX::g_Info.m_RenderDevice->Clear(0, NULL, D3DCLEAR_TARGET, 0, 0.0f, 0);
   g_Info.m_CurrentMode = *in_InitMode;
   g_Info.m_PresentationParameters = l_Parameters;
   g_Info.m_TextureManager = new CGDX_Texture_Manager;
   if (!g_Info.m_TextureManager || !g_Info.m_TextureManager->Init())
      return false;
   g_Info.m_RenderTree = new CGDX_Render_Tree;
   if (!g_Info.m_RenderTree)
      return false;
   g_Info.m_MaterialManager = new GDX::GMaterialManager;
   if (!g_Info.m_MaterialManager)
      return false;
   g_Info.m_Helper = new CGFX_Helper(this);
   if (!g_Info.m_Helper)
      return false;

   m_FPS = 0.0f;
   m_AverageFPS = -1.0f;
   m_NbFrames = 0.0f;
   m_PreviousFrameTime = GDX::RenderTime();
   m_ShowFPS = false;
   D3DXCreateFontW(GDX::g_Info.m_RenderDevice, 16, 0, 0, 1, FALSE, DEFAULT_CHARSET,
                  OUT_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, L"Arial", &m_FPSFont);
   return true;
}

bool CGDX_Renderer::Close()
{
   if (GDX::g_Info.m_RenderDevice)
   {
      GDX::g_Info.m_RenderDevice->Release();
      GDX::g_Info.m_RenderDevice = NULL;
   }
   DestroyWindow(g_Info.m_Engine->m_HWnd);
   g_Info.m_Engine->m_HWnd = NULL;
   return true;
}

CGDX_Renderer::~CGDX_Renderer()
{
}

bool CGDX_Renderer::Release()
{
   g_Info.Shutdown();
   delete this;
   return true;
}

UINT32 CGDX_Renderer::Get_Nb_Devices()
{
   return g_Info.m_Direct3D->GetAdapterCount();
}

CGFX_Renderer_Device* CGDX_Renderer::Get_Device(UINT32 in_DeviceNumber)
{
   if (in_DeviceNumber >= g_Info.m_Direct3D->GetAdapterCount())
      return NULL;

   CGDX_Renderer_Device* l_Device = new CGDX_Renderer_Device;
   if (!l_Device)
      return NULL;
   if (g_Info.m_Direct3D->GetAdapterIdentifier(in_DeviceNumber, 0, &l_Device->m_Identifier) != D3D_OK)
   {
      l_Device->Release();
      return NULL;
   }
   if (g_Info.m_Direct3D->GetDeviceCaps(in_DeviceNumber, g_Info.m_DeviceType, &l_Device->m_Caps) != D3D_OK)
   {
      l_Device->Release();
      return NULL;
   }
   return l_Device;
}

UINT32 CGDX_Renderer::Get_Nb_Init_Modes(CGFX_Renderer_Device* in_Device, UINT32 in_ColorBitDepth)
{
   if (in_Device->Get_Device_Index() >= g_Info.m_Direct3D->GetAdapterCount())
      return 0;

   UINT32 l_Count = 0;
   switch (in_ColorBitDepth)
   {
   case 16:
      l_Count = g_Info.m_Direct3D->GetAdapterModeCount(in_Device->Get_Device_Index(), D3DFMT_R5G6B5);
      break;
   case 32:
      l_Count = g_Info.m_Direct3D->GetAdapterModeCount(in_Device->Get_Device_Index(), D3DFMT_X8R8G8B8);
      break;
   }
   return l_Count;
}

bool CGDX_Renderer::Get_Init_Mode(CGFX_Renderer_Device* in_Device, UINT32 in_ModeNumber,
                                 CGFX_Renderer_Init_Mode* out_Mode, UINT32 in_ColorBitDepth)
{
   if (in_Device->Get_Device_Index() >= g_Info.m_Direct3D->GetAdapterCount())
      return false;

   D3DDISPLAYMODE l_Mode;
   switch (in_ColorBitDepth)
   {
   case 16:
      if (g_Info.m_Direct3D->EnumAdapterModes(in_Device->Get_Device_Index(), D3DFMT_R5G6B5,
                                             in_ModeNumber, &l_Mode) != D3D_OK)
         return false;
      break;
   case 32:
      if (g_Info.m_Direct3D->EnumAdapterModes(in_Device->Get_Device_Index(), D3DFMT_X8R8G8B8,
                                             in_ModeNumber, &l_Mode) != D3D_OK)
         return false;
      break;
   default:
      return false;
   }

   out_Mode->m_UseMultiHead = false;
   out_Mode->m_UseStencilBuffer = false;
   out_Mode->m_DepthBufferBitDepth = 0;
   out_Mode->m_StencilBufferBitDepth = 0;
   const UINT32 l_DeviceIndex = in_Device->Get_Device_Index();
   out_Mode->m_NumBackBuffer = 0;
   out_Mode->m_DeviceIdx = l_DeviceIndex;
   out_Mode->m_RefreshRate = l_Mode.RefreshRate;
   out_Mode->m_Resolution.Set(l_Mode.Width, l_Mode.Height);
   out_Mode->m_FrameBufferBitDepth = (INT16)in_ColorBitDepth;
   return true;
}

bool CGDX_Renderer::Get_Current_Mode(CGFX_Renderer_Init_Mode* out_Mode)
{
   *out_Mode = g_Info.m_CurrentMode;
   return true;
}

CGFX_Renderer_Device* CGDX_Renderer::Get_Current_Device()
{
   return g_Info.m_Device;
}

bool CGDX_Renderer::Mode_Supported(CGFX_Renderer_Device*, CGFX_Renderer_Init_Mode*)
{
   return false;
}

bool CGDX_Renderer::In_Full_Screen()
{
   return g_Info.m_CurrentMode.m_Fullscreen;
}

CGFX_Render_Tree_Itf* CGDX_Renderer::RenderTree()
{
   return g_Info.m_RenderTree;
}

CGFX_Texture_Manager_Itf* CGDX_Renderer::TextureManager()
{
   return g_Info.m_TextureManager;
}

CGFX_Obj_Manager* CGDX_Renderer::ObjectManager()
{
   return &GFX::g_Objects;
}

CGFX_Helper_Itf* CGDX_Renderer::Helper()
{
   return g_Info.m_Helper;
}

bool CGDX_Renderer::Render()
{
   const HRESULT l_DeviceStatus = GDX::g_Info.m_RenderDevice->TestCooperativeLevel();
   if(l_DeviceStatus != D3D_OK)
   {
      if(l_DeviceStatus == D3DERR_DEVICELOST)
      {
         const GString l_Message("Device Lost\n");
         g_Info.m_Engine->m_ConsoleOut->Print(l_Message);
         return false;
      }

      {
         const GString l_Message("Device Reseting...\n");
         g_Info.m_Engine->m_ConsoleOut->Print(l_Message);
      }
      m_FPSFont->OnLostDevice();
      g_Info.ReleaseDeviceResources();
      {
         const GString l_Message("Device Reseted (?)\n");
         g_Info.m_Engine->m_ConsoleOut->Print(l_Message);
      }
      const HRESULT l_ResetStatus = GDX::g_Info.m_RenderDevice->Reset(&g_Info.m_PresentationParameters);
      g_Info.RestoreDeviceResources();
      {
         const GString l_Message("Device Reseted (!)\n");
         g_Info.m_Engine->m_ConsoleOut->Print(l_Message);
      }
      if(l_ResetStatus != D3D_OK)
         return false;

      m_FPSFont->OnResetDevice();
      GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
      GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
      GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
   }

   g_Info.m_TextureManager->UpdateRenderers();
   GDX::g_Info.m_RenderDevice->BeginScene();
   g_Info.m_RenderTree->Render();
   if (m_ShowFPS)
   {
      WCHAR l_Text[100];
      swprintf(l_Text, L"FPS = %f", m_AverageFPS);
      RECT l_Rect;
      SetRect(&l_Rect, 0, 0, 0, 0);
      m_FPSFont->DrawTextW(NULL, l_Text, -1, &l_Rect, DT_CALCRECT | DT_SINGLELINE, 0);
      m_FPSFont->DrawTextW(NULL, l_Text, -1, &l_Rect, DT_SINGLELINE, D3DCOLOR_XRGB(255, 255, 255));
   }
   GDX::g_Info.m_RenderDevice->EndScene();
   GDX::g_Info.m_RenderDevice->Present(NULL, NULL, NULL, NULL);

   m_NbFrames += 1.0f;
   REAL32 l_Time = GDX::RenderTime();
   m_FPS = 1.0f / (l_Time - m_PreviousFrameTime);
   m_PreviousFrameTime = l_Time;
   if (m_AverageFPS < 0.0f)
      m_AverageFPS = m_FPS;
   const REAL64 l_WeightedFPS = static_cast<REAL64>(m_FPS) * 0.05f;
   m_AverageFPS = static_cast<REAL32>(l_WeightedFPS + static_cast<REAL64>(m_AverageFPS) * 0.95f);
   return true;
}

REAL32 CGDX_Renderer::Get_Nb_Frames()
{
   return m_NbFrames;
}

REAL32 CGDX_Renderer::Get_FPS()
{
   return m_FPS;
}

bool CGDX_Renderer::Display_FPS(bool in_Show)
{
   m_ShowFPS = in_Show;
   return true;
}

bool CGDX_Renderer::Display_FPS()
{
   return m_ShowFPS;
}

bool CGDX_Renderer::CreateScreenShot(const GString& in_sFileName)
{
   D3DDISPLAYMODE l_Mode;
   if (GDX::g_Info.m_RenderDevice->GetDisplayMode(0, &l_Mode) != D3D_OK)
      return false;
   IDirect3DSurface9* l_Surface;
   if (GDX::g_Info.m_RenderDevice->CreateOffscreenPlainSurface(l_Mode.Width, l_Mode.Height, D3DFMT_A8R8G8B8,
                                                        D3DPOOL_SYSTEMMEM, &l_Surface, NULL) != D3D_OK)
      return false;

   GDX::g_Info.m_RenderDevice->GetFrontBufferData(0, l_Surface);
   RECT l_WindowRect, l_ClientRect;
   GetWindowRect(g_Info.m_Engine->m_HWnd, &l_WindowRect);
   GetClientRect(g_Info.m_Engine->m_HWnd, &l_ClientRect);
   HRESULT l_Result = D3DXSaveSurfaceToFileW(in_sFileName.c_str(), D3DXIFF_BMP, l_Surface, NULL, NULL);
   if (l_Surface)
      l_Surface->Release();
   return l_Result == D3D_OK;
}

void CGDX_Renderer::ClearFrameBuffer(const GColorRGBReal& in_Color)
{
   D3DCOLOR l_Color;
   GPixelManager::ConvertFromRGBReal(in_Color, PIXELFMT_A8R8G8B8, &l_Color);
   GDX::g_Info.m_RenderDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, l_Color, 0.0f, 0);
}
