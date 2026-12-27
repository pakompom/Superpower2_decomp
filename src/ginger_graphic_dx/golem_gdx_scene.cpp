#include "golem_pch.hpp"

#include <d3dx9math.h>

#include "golem_gdx_animation_system.h"
#include "golem_gdx_material.h"
#include "golem_gdx_render_context.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_scene.h"
#include "golem_gdx_scene_factory.h"
#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_action_itf.h"
#include "includes/GFX/golem_gfx_camera_itf.h"
#include "includes/GFX/golem_gfx_default_shader_itf.h"
#include "includes/GFX/golem_gfx_helper_itf.h"
#include "includes/GFX/golem_gfx_light_itf.h"
#include "includes/GFX/golem_gfx_material_itf.h"
#include "includes/GFX/golem_gfx_model_itf.h"
#include "includes/GFX/golem_gfx_renderer_itf.h"
#include "includes/Hector/golem_pixel.h"

using namespace GFX;

GDX::SShaderParameter CGDX_Scene::s_Parameters[] =
{
   {PARAM_GLOBAL_AMBIENT_R, offsetof(CGDX_Scene, m_GlobalAmbient.R)},
   {PARAM_GLOBAL_AMBIENT_G, offsetof(CGDX_Scene, m_GlobalAmbient.G)},
   {PARAM_GLOBAL_AMBIENT_B, offsetof(CGDX_Scene, m_GlobalAmbient.B)},
   {PARAM_GLOBAL_AMBIENT_A, offsetof(CGDX_Scene, m_GlobalAmbient.A)},
   {PARAM_CLEAR_COLOR_R, offsetof(CGDX_Scene, m_ClearColor.R)},
   {PARAM_CLEAR_COLOR_G, offsetof(CGDX_Scene, m_ClearColor.G)},
   {PARAM_CLEAR_COLOR_B, offsetof(CGDX_Scene, m_ClearColor.B)},
   {PARAM_CLEAR_COLOR_A, offsetof(CGDX_Scene, m_ClearColor.A)},
   {PARAM_CLEAR_DEPTH, offsetof(CGDX_Scene, m_ClearDepth)},
};

CGDX_Scene::CGDX_Scene()
   : CGFX_Scene_Itf(TYPE_SCENE)
   , m_Camera(NULL)
{
   m_GlobalAmbient = GColorRGBReal(0.0f, 0.0f, 0.0f, 0.0f);
   m_DefaultAction = GDX::Renderer()->Create_Action();
   m_RootModel = GDX::Renderer()->Create_Model();
   m_RootModel->Prepare(this);

   m_DefaultMaterial = GDX::g_Info.m_Helper->CreateCompleteMaterial(VSTYPE_DEF_LIGHT, PSTYPE_DEF_DIFFUSE);
   static_cast<GDefaultVertexShader*>(m_DefaultMaterial->VertexShader(0))->LightEnable() = 0.0f;
   m_AnimationSystem = new CGDX_Animation_System;
   m_ClearFlags = D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER;
   m_ClearColor = GColorRGBReal(0.0f, 0.0f, 0.0f, 1.0f);
   m_ClearDepth = 1.0f;
}

CGDX_Scene::~CGDX_Scene()
{
   SAFE_RELEASE(m_Camera);
   SAFE_RELEASE(m_DefaultAction);
   SAFE_RELEASE(m_AnimationSystem);
   SAFE_RELEASE(m_DefaultMaterial);
   SAFE_RELEASE(m_RootModel);
}

UINT32 CGDX_Scene::Get_Nb_Parameters() const
{
   return ARRAYSIZE(s_Parameters);
}

EParameter_Type CGDX_Scene::Parameter_Type(UINT32 in_Index) const
{
   return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
}

CGFX_Parameter& CGDX_Scene::Parameter(UINT32 in_Index)
{
   if(in_Index < ARRAYSIZE(s_Parameters))
      return s_Parameters[in_Index].Parameter(this);
   return g_Parameters.Dummy_Parameter();
}

CGFX_Parameter& CGDX_Scene::Parameter(EParameter_Type in_Type)
{
   switch (in_Type)
   {
   case PARAM_GLOBAL_AMBIENT_R: return m_GlobalAmbient.R;
   case PARAM_GLOBAL_AMBIENT_G: return m_GlobalAmbient.G;
   case PARAM_GLOBAL_AMBIENT_B: return m_GlobalAmbient.B;
   case PARAM_GLOBAL_AMBIENT_A: return m_GlobalAmbient.A;
   case PARAM_CLEAR_COLOR_R: return m_ClearColor.R;
   case PARAM_CLEAR_COLOR_G: return m_ClearColor.G;
   case PARAM_CLEAR_COLOR_B: return m_ClearColor.B;
   case PARAM_CLEAR_COLOR_A: return m_ClearColor.A;
   case PARAM_CLEAR_DEPTH: return m_ClearDepth;
   default: return CGFX_Animated_Obj_Itf::Parameter(in_Type);
   }
}

bool CGDX_Scene::Set_Active_Camera(CGFX_Camera_Itf* in_Camera)
{
   SAFE_RELEASE(m_Camera);
   if (in_Camera)
   {
      m_Camera = in_Camera;
      m_Camera->Inc_Ref();
      m_Camera->Prepare(this);
   }
   return true;
}

CGFX_Camera_Itf* CGDX_Scene::Get_Active_Camera()
{
   return m_Camera;
}

CGFX_Model_Itf* CGDX_Scene::Get_Root_Model()
{
   return m_RootModel;
}

GMaterial* CGDX_Scene::DefaultMaterial()
{
   return m_DefaultMaterial;
}

bool CGDX_Scene::DefaultMaterial(GMaterial* in_Material)
{
   if (in_Material)
   {
      SAFE_RELEASE(m_DefaultMaterial);
      m_DefaultMaterial = in_Material;
      m_DefaultMaterial->Inc_Ref();
      return true;
   }
   return false;
}

CGFX_Animation_System_Itf* CGDX_Scene::Get_Animation_System()
{
   return m_AnimationSystem;
}

CGFX_Action_Itf* CGDX_Scene::Get_Default_Action()
{
   return m_DefaultAction;
}

CGFX_Color_Parameter& CGDX_Scene::GlobalAmbient()
{
   return m_GlobalAmbient;
}

CGFX_Color_Parameter& CGDX_Scene::ClearFrameColor()
{
   return m_ClearColor;
}

void CGDX_Scene::ClearFrameBuffer(bool in_Clear)
{
   if (in_Clear)
      m_ClearFlags |= D3DCLEAR_TARGET;
   else
      m_ClearFlags &= ~D3DCLEAR_TARGET;
}

bool CGDX_Scene::ClearFrameBuffer()
{
   return (m_ClearFlags & D3DCLEAR_TARGET) != 0;
}

CGFX_Parameter& CGDX_Scene::ClearDepthValue()
{
   return m_ClearDepth;
}

void CGDX_Scene::ClearDepthBuffer(bool in_Clear)
{
   if (in_Clear)
      m_ClearFlags |= D3DCLEAR_ZBUFFER;
   else
      m_ClearFlags &= ~D3DCLEAR_ZBUFFER;
}

bool CGDX_Scene::ClearDepthBuffer()
{
   return (m_ClearFlags & D3DCLEAR_ZBUFFER) != 0;
}

void CGDX_Scene::Render(REAL32 in_Time)
{
   GRenderContext l_Context;
   memset(&l_Context, 0, sizeof(l_Context));
   GSceneRenderContext l_Scene;
   // Both 1.4 and Steam clear all nine DWORDs, including the empty light vector.
   memset(&l_Scene, 0, sizeof(l_Scene));
   l_Scene.m_Time = in_Time;
   l_Context.m_SceneContext = &l_Scene;
   l_Scene.m_Scene = this;

   GMatrix4x4<REAL32> l_Transform;
   GMatrix4x4<REAL32> l_View;
   GMatrix4x4<REAL32> l_Projection;
   l_Context.m_VertexShaderContext.m_Transform = reinterpret_cast<GMatrix4x4<REAL32>*>(
      D3DXMatrixIdentity(reinterpret_cast<D3DXMATRIX*>(&l_Transform)));
   l_Context.m_VertexShaderContext.m_View = reinterpret_cast<GMatrix4x4<REAL32>*>(
      D3DXMatrixIdentity(reinterpret_cast<D3DXMATRIX*>(&l_View)));
   l_Context.m_VertexShaderContext.m_Projection = reinterpret_cast<GMatrix4x4<REAL32>*>(
      D3DXMatrixIdentity(reinterpret_cast<D3DXMATRIX*>(&l_Projection)));

   D3DVIEWPORT9 l_Viewport;
   GDX::g_Info.m_RenderDevice->GetViewport(&l_Viewport);
   l_Context.m_Viewport = &l_Viewport;
   l_Context.m_Scissor.left = 0;
   l_Context.m_Scissor.top = 0;
   l_Context.m_Scissor.right = GDX::g_Info.m_CurrentMode.m_Resolution.x;
   l_Context.m_Scissor.bottom = GDX::g_Info.m_CurrentMode.m_Resolution.y;
   l_Context.m_ScissorEnabled = false;
   l_Context.m_FVF = 0;

   m_AnimationSystem->Update_Animations(l_Context.m_SceneContext->m_Time);
   m_DefaultAction->Update_Animations(m_AnimationSystem->Get_Animation_Time(l_Context.m_SceneContext->m_Time));

   GColorRGBInt l_AmbientInt;
   l_AmbientInt = static_cast<GColorRGBReal>(m_GlobalAmbient);
   const D3DCOLOR l_Ambient = D3DCOLOR_ARGB(l_AmbientInt.A, l_AmbientInt.R, l_AmbientInt.G, l_AmbientInt.B);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_AMBIENT, l_Ambient);

   l_Context.m_Material = m_DefaultMaterial;
   GDX::MaterialManager()->Context(&l_Context);
   const UINT32 l_PassCount = GDX::MaterialManager()->NbPasses();
   for (UINT32 i = 0; i < l_PassCount; ++i)
      GDX::MaterialManager()->Apply(i);

   if (m_ClearFlags)
   {
      D3DCOLOR l_Color;
      GPixelManager::ConvertFromRGBReal(static_cast<GColorRGBReal>(m_ClearColor), PIXELFMT_A8R8G8B8, &l_Color);
      REAL32 l_Depth = min(max(m_ClearDepth, 0.0f), 1.0f);
      GDX::g_Info.m_RenderDevice->Clear(0, NULL, m_ClearFlags, l_Color, l_Depth, 0);
   }

   m_RootModel->UpdateRenderContext(&l_Context);
   l_Scene.m_Camera->Render(l_Scene.m_CameraContext);
   for (UINT32 i = 0; i < l_Scene.m_Lights.size(); ++i)
      l_Scene.m_Lights[i].first->Render(l_Scene.m_Lights[i].second);
   m_RootModel->Render(&l_Context);
   for (UINT32 i = 0; i < l_Scene.m_Lights.size(); ++i)
      l_Scene.m_Lights[i].first->Render(NULL);
}

CGFX_Scene_Itf* GDX::CreateScene()
{
   return new CGDX_Scene;
}
