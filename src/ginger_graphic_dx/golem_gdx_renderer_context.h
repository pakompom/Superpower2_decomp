#ifndef GOLEM_GDX_RENDERER_CONTEXT_H
#define GOLEM_GDX_RENDERER_CONTEXT_H

#include <d3d9.h>
#include "golem_gdx_device_resources.h"
#include "includes/GFX/golem_gfx_renderer_itf.h"
#include "includes/Hector/golem_time.h"

class CGDX_Renderer;
class CGDX_Renderer_Device;
class CGDX_Texture_Manager;
class CGDX_Render_Tree;

namespace Hector { namespace Geometry { template<typename T> class GRectangle; } }

namespace GDX
{
   class GMaterialManager;

   class CGDX_Info
   {
   public:
      CGDX_Info();
      bool Init(CGDX_Renderer* in_Renderer, Hector::GEngineInfo* in_Engine);
      bool Init_Main_Window(const Hector::Geometry::GRectangle<INT32>& in_Rect, bool in_Fullscreen);
      bool Shutdown();
      bool GetLastError(Hector::GString& out_Error);
      bool RegisterDeviceResource(CGFX_Obj_Itf* in_Object, GReleaseDeviceResource in_Release,
                                  GRestoreDeviceResource in_Restore);
      bool ReleaseDeviceResources();
      bool RestoreDeviceResources();

      WNDCLASSEXW m_WindowClass;
      bool m_Initialized;
      GDeviceResourceTypeMap m_DeviceResources;
      IDirect3D9* m_Direct3D;
      IDirect3DDevice9* m_RenderDevice;
      CGDX_Renderer* m_Renderer;
      Hector::GEngineInfo* m_Engine;
      D3DDEVTYPE m_DeviceType;
      D3DPRESENT_PARAMETERS m_PresentationParameters;
      CGDX_Renderer_Device* m_Device;
      CGFX_Renderer_Init_Mode m_CurrentMode;
      CGDX_Render_Tree* m_RenderTree;
      CGDX_Texture_Manager* m_TextureManager;
      GMaterialManager* m_MaterialManager;
      CGFX_Helper_Itf* m_Helper;
      // The shipped layout reserves this span between the managers and timer.
      BYTE m_Reserved[0x44];
      Hector::GTimeCounter m_Clock;
   };

   extern CGDX_Info g_Info;

   Hector::GEngineInfo* EngineInfo();
   CGFX_Renderer_Itf* Renderer();
   const D3DCAPS9& DeviceCaps();
   REAL32 RenderTime();
   UINT32 BackBufferWidth();
   UINT32 BackBufferHeight();
   bool UseDepthBuffer();
   D3DFORMAT DepthBufferFormat();
   GMaterialManager* MaterialManager();
}

#endif
