#ifndef GOLEM_GDX_RENDER_CONTEXT_H
#define GOLEM_GDX_RENDER_CONTEXT_H

#include <d3d9.h>
#include <cstddef>
#include <utility>
#include <vector>
#include "includes/Hector/golem_matrix.h"

class CGFX_Camera_Itf;
class CGFX_Light_Itf;
class CGFX_Model_Itf;
class CGFX_Scene_Itf;

namespace GFX
{
   class GMaterial;
   class GRenderContext;

   struct GSceneRenderContext
   {
      CGFX_Scene_Itf* m_Scene;
      REAL32 m_Time;
      CGFX_Camera_Itf* m_Camera;
      GRenderContext* m_CameraContext;
      std::vector<std::pair<CGFX_Light_Itf*, GRenderContext*> > m_Lights;
      UINT32 m_Reserved;
   };

   struct SVertexShaderContext
   {
      Hector::GMatrix4x4<REAL32>* m_Transform;
      Hector::GMatrix4x4<REAL32>* m_View;
      Hector::GMatrix4x4<REAL32>* m_Projection;
   };

   class GRenderContext
   {
   public:
      GSceneRenderContext* m_SceneContext;
      const GRenderContext* m_Parent;
      CGFX_Model_Itf* m_Model;
      GMaterial* m_Material;
      SVertexShaderContext m_VertexShaderContext;
      D3DVIEWPORT9* m_Viewport;
      DWORD m_FVF;
      RECT m_Scissor;
      bool m_ScissorEnabled;
   };

   static_assert(sizeof(SVertexShaderContext) == 0xc, "GDX vertex shader context layout");
   static_assert(sizeof(GSceneRenderContext) == 0x24, "GDX scene render context layout");
   static_assert(offsetof(GRenderContext, m_VertexShaderContext) == 0x10, "GDX render context matrix offsets");
   static_assert(offsetof(GRenderContext, m_Viewport) == 0x1c, "GDX render context viewport offset");
   static_assert(sizeof(GRenderContext) == 0x38, "GDX render context layout");
}

#endif
