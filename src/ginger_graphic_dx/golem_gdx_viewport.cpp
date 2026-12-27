#include "golem_pch.hpp"

#include "golem_gdx_render_context.h"
#include "golem_gdx_render_tree.h"
#include "golem_gdx_renderer.h"
#include "golem_gdx_renderer_context.h"
#include "includes/GFX/golem_gfx_viewport_itf.h"

class CGDX_Viewport : public CGFX_Viewport_Itf
{
public:
   CGDX_Viewport();
   ~CGDX_Viewport();

   void Render(GFX::GRenderContext* in_Context);
   bool Set_Scene(CGFX_Scene_Itf* in_Scene);
   CGFX_Scene_Itf* Get_Scene();

private:
   CGFX_Scene_Itf* m_Scene;
   CGDX_Render_Tree* m_RenderTree;
};

static_assert(sizeof(CGDX_Viewport) == 0x4c, "GDX viewport layout");

CGDX_Viewport::CGDX_Viewport()
   : CGFX_Viewport_Itf(GFX::TYPE_VIEWPORT)
{
   Prepared(true);
   m_Scene = NULL;
   m_RenderTree = new CGDX_Render_Tree;
}

CGDX_Viewport::~CGDX_Viewport()
{
   SAFE_RELEASE(m_Scene);
   SAFE_RELEASE(m_RenderTree);
}

bool CGDX_Viewport::Set_Scene(CGFX_Scene_Itf* in_Scene)
{
   SAFE_RELEASE(m_Scene);
   // The original clears the scene pointer before asking the render tree to remove it.
   m_RenderTree->RemoveScene(m_Scene);
   m_Scene = in_Scene;
   if (m_Scene)
   {
      m_Scene->Inc_Ref();
      m_RenderTree->AddScene(m_Scene);
   }
   return true;
}

CGFX_Scene_Itf* CGDX_Viewport::Get_Scene()
{
   return m_Scene;
}

void CGDX_Viewport::Render(GFX::GRenderContext* in_Context)
{
   if (m_Scene)
   {
      if (!((*in_Context->m_VertexShaderContext.m_Transform)(3, 0) < 0.f ||
            (*in_Context->m_VertexShaderContext.m_Transform)(3, 1) < 0.f ||
            (*in_Context->m_VertexShaderContext.m_Transform)(3, 0) + (*in_Context->m_VertexShaderContext.m_Transform)(0, 0) >= GDX::g_Info.m_CurrentMode.m_Resolution.x ||
            (*in_Context->m_VertexShaderContext.m_Transform)(3, 1) + (*in_Context->m_VertexShaderContext.m_Transform)(1, 1) >= GDX::g_Info.m_CurrentMode.m_Resolution.y))
      {
         D3DVIEWPORT9 l_Viewport;
         l_Viewport.X = static_cast<DWORD>((*in_Context->m_VertexShaderContext.m_Transform)(3, 0));
         l_Viewport.Y = static_cast<DWORD>((*in_Context->m_VertexShaderContext.m_Transform)(3, 1));
         l_Viewport.Width = static_cast<DWORD>((*in_Context->m_VertexShaderContext.m_Transform)(0, 0));
         l_Viewport.Height = static_cast<DWORD>((*in_Context->m_VertexShaderContext.m_Transform)(1, 1));
         l_Viewport.MinZ = 0.f;
         l_Viewport.MaxZ = 1.f;
         GDX::g_Info.m_RenderDevice->SetViewport(&l_Viewport);
         GDX::g_Info.m_RenderDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, D3DCOLOR_XRGB(0, 0, 0), 1.f, 0);
         m_RenderTree->Render(in_Context->m_SceneContext->m_Time);
         GDX::g_Info.m_RenderDevice->Clear(0, NULL, D3DCLEAR_ZBUFFER, 0, 1.f, 0);
         GDX::g_Info.m_RenderDevice->SetViewport(in_Context->m_Viewport);
         GDX::g_Info.m_RenderDevice->SetTransform(D3DTS_VIEW, reinterpret_cast<const D3DMATRIX*>(in_Context->m_VertexShaderContext.m_View));
         GDX::g_Info.m_RenderDevice->SetTransform(D3DTS_PROJECTION, reinterpret_cast<const D3DMATRIX*>(in_Context->m_VertexShaderContext.m_Projection));
      }
   }
}

CGFX_Viewport_Itf* CGDX_Renderer::Create_Viewport()
{
   return new CGDX_Viewport;
}
