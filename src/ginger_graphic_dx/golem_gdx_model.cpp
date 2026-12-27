#include "golem_pch.hpp"

#include <algorithm>
#include "golem_gdx_camera.h"
#include "golem_gdx_light.h"
#include "golem_gdx_model.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_scene_factory.h"
#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_material_itf.h"
#include "includes/GFX/golem_gfx_override_itf.h"
#include "includes/GFX/golem_gfx_transform_itf.h"

using namespace GFX;

CGDX_Model::CGDX_Model()
   : CGFX_Model_Itf(TYPE_MODEL)
{
   m_Visibility = 1.0f;
   Prepared(true);
   m_Parent = NULL;
   m_Transform = NULL;
   m_Primitive = NULL;
   m_Material = NULL;
   m_Matrix.LoadIdentity();
}

CGDX_Model::~CGDX_Model()
{
   SAFE_RELEASE(m_Material);
   SAFE_RELEASE(m_Transform);
   SAFE_RELEASE(m_Primitive);
   Clear_Children();

   for(UINT32 i = 0; i < m_Overrides.size(); ++i)
      m_Overrides[i]->Release();
}

UINT32 CGDX_Model::Get_Nb_Parameters() const
{
   return 1;
}

EParameter_Type CGDX_Model::Parameter_Type(UINT32 in_Index) const
{
   return in_Index == 0 ? PARAM_VISIBILITY : PARAM_NONE;
}

CGFX_Parameter& CGDX_Model::Parameter(UINT32 in_Index)
{
   return in_Index != 0 ? g_Parameters.Dummy_Parameter() : m_Visibility;
}

CGFX_Parameter& CGDX_Model::Parameter(EParameter_Type in_Type)
{
   switch(in_Type)
   {
   case PARAM_VISIBILITY:
      return m_Visibility;
   default:
      return g_Parameters.Dummy_Parameter();
   }
}

CGFX_Parameter& CGDX_Model::Visibility()
{
   return m_Visibility;
}

CGFX_Transform_Itf* CGDX_Model::Get_Transform()
{
   return m_Transform;
}

bool CGDX_Model::Set_Transform(CGFX_Transform_Itf* in_Transform)
{
   SAFE_RELEASE(m_Transform);
   if(in_Transform)
   {
      m_Transform = in_Transform;
      m_Transform->Inc_Ref();
   }
   return true;
}

CGFX_Primitive_Itf* CGDX_Model::Get_Primitive()
{
   return m_Primitive;
}

bool CGDX_Model::Set_Primitive(CGFX_Primitive_Itf* in_Primitive)
{
   SAFE_RELEASE(m_Primitive);
   if(in_Primitive)
   {
      m_Primitive = in_Primitive;
      m_Primitive->Inc_Ref();
      m_Primitive->Prepare(this);
   }
   return true;
}

GMaterial* CGDX_Model::Get_Material()
{
   return m_Material;
}

bool CGDX_Model::Set_Material(GMaterial* in_Material)
{
   SAFE_RELEASE(m_Material);
   if(in_Material)
   {
      m_Material = in_Material;
      m_Material->Inc_Ref();
   }
   return true;
}

CGFX_Model_Itf* CGDX_Model::Get_Parent()
{
   return m_Parent;
}

bool CGDX_Model::Set_Parent(CGFX_Model_Itf* in_Parent)
{
   m_Parent = in_Parent;
   return true;
}

bool CGDX_Model::Add_Child(CGFX_Model_Itf* in_Child)
{
   if(!in_Child)
      return false;
   for(CGFX_Model_Itf* l_Parent = this; l_Parent; l_Parent = l_Parent->Get_Parent())
      if(in_Child == l_Parent)
         return false;

   CGFX_Model_Itf* l_OldParent = in_Child->Get_Parent();
   const bool l_ParentSet = CGFX_Model_Itf::Set_Parent(in_Child, this);
   if(!l_ParentSet)
      return l_ParentSet;

   if(l_OldParent)
      l_OldParent->Remove_Child(in_Child);
   in_Child->Inc_Ref();
   in_Child->Prepare(this);
   m_Children.push_back(in_Child);
   return true;
}

bool CGDX_Model::Insert_Child(CGFX_Model_Itf* in_Child, UINT32 in_Index)
{
   if(!in_Child)
      return false;
   if(in_Index > m_Children.size())
      return Add_Child(in_Child);

   CGFX_Model_Itf* l_Parent = this;
   do
   {
      if(in_Child == l_Parent)
         return false;
      l_Parent = l_Parent->Get_Parent();
   } while(l_Parent);

   CGFX_Model_Itf* l_OldParent = in_Child->Get_Parent();
   const bool l_ParentSet = CGFX_Model_Itf::Set_Parent(in_Child, this);
   if(!l_ParentSet)
      return l_ParentSet;

   if(l_OldParent)
      l_OldParent->Remove_Child(in_Child);
   in_Child->Inc_Ref();
   in_Child->Prepare(this);
   m_Children.insert(m_Children.begin() + in_Index, in_Child);
   return true;
}

UINT32 CGDX_Model::Get_Nb_Children()
{
   return static_cast<UINT32>(m_Children.size());
}

CGFX_Model_Itf* CGDX_Model::Get_Child(UINT32 in_Index)
{
   if(in_Index >= m_Children.size())
      return NULL;
   return m_Children[in_Index];
}

UINT32 CGDX_Model::Get_Child_Index(CGFX_Model_Itf* in_Child)
{
   if(!in_Child)
      return INVALID_INDEX;

   const UINT32 l_iCount = static_cast<UINT32>(m_Children.size());
   for(UINT32 i = 0; i < l_iCount; ++i)
   {
      if(m_Children[i] == in_Child)
         return i;
   }
   return INVALID_INDEX;
}

bool CGDX_Model::Remove_Child(CGFX_Model_Itf* in_Child)
{
   if(!in_Child)
      return false;

   vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin();
   while(l_Child != m_Children.end() && in_Child != *l_Child)
      ++l_Child;
   if(l_Child == m_Children.end())
      return false;

   SAFE_RELEASE(*l_Child);
   m_Children.erase(l_Child);
   return true;
}

bool CGDX_Model::Remove_Child_At(UINT32 in_Index)
{
   if(in_Index >= m_Children.size())
      return false;

   vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin() + in_Index;
   SAFE_RELEASE(*l_Child);
   m_Children.erase(l_Child);
   return true;
}

bool CGDX_Model::Clear_Children()
{
   for(vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin(); l_Child != m_Children.end(); ++l_Child)
   {
      CGFX_Model_Itf::Set_Parent(*l_Child, NULL);
      SAFE_RELEASE(*l_Child);
   }
   m_Children.clear();
   return true;
}

bool CGDX_Model::Bring_To_Front(CGFX_Model_Itf* in_Child)
{
   if(!in_Child)
      return false;

   vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin();
   while(l_Child != m_Children.end() && in_Child != *l_Child)
      ++l_Child;
   if(l_Child == m_Children.end())
      return false;

   in_Child = *l_Child;
   m_Children.erase(l_Child);
   m_Children.push_back(in_Child);
   return true;
}

bool CGDX_Model::Send_To_Back(CGFX_Model_Itf* in_Child)
{
   if(!in_Child)
      return false;

   vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin();
   while(l_Child != m_Children.end() && in_Child != *l_Child)
      ++l_Child;
   if(l_Child == m_Children.end())
      return false;

   in_Child = *l_Child;
   m_Children.erase(l_Child);
   m_Children.insert(m_Children.begin(), in_Child);
   return true;
}

bool CGDX_Model::Move_Front(CGFX_Model_Itf* in_Child)
{
   if(!in_Child)
      return false;

   vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin();
   while(l_Child != m_Children.end() && in_Child != *l_Child)
      ++l_Child;
   if(l_Child == m_Children.end())
      return false;

   const vector<CGFX_Model_Itf*>::iterator l_Next = l_Child + 1;
   if(l_Next != m_Children.end())
   {
      CGFX_Model_Itf* l_Model = *l_Child;
      *l_Child = *l_Next;
      *l_Next = l_Model;
   }
   return true;
}

bool CGDX_Model::Move_Back(CGFX_Model_Itf* in_Child)
{
   if(!in_Child)
      return false;

   vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin();
   while(l_Child != m_Children.end() && in_Child != *l_Child)
      ++l_Child;
   if(l_Child == m_Children.end())
      return false;

   if(l_Child != m_Children.begin())
   {
      CGFX_Model_Itf* l_Model = *l_Child;
      *l_Child = *(l_Child - 1);
      *(l_Child - 1) = l_Model;
   }
   return true;
}

UINT32 CGDX_Model::NbOverrides()
{
   return static_cast<UINT32>(m_Overrides.size());
}

bool CGDX_Model::AddOverride(GOverride* in_Override)
{
   if(!in_Override)
      return false;
   m_Overrides.push_back(in_Override);
   in_Override->Inc_Ref();
   return true;
}

bool CGDX_Model::RemoveOverride(GOverride* in_Override)
{
   vector<GOverride*>::iterator l_Override = m_Overrides.begin();
   while(l_Override != m_Overrides.end() && *l_Override != in_Override)
      ++l_Override;
   if(l_Override != m_Overrides.end())
   {
      (*l_Override)->Release();
      m_Overrides.erase(l_Override);
      return true;
   }
   return false;
}

bool CGDX_Model::RemoveOverrideAt(UINT32 in_Index)
{
   if(in_Index < m_Overrides.size())
   {
      vector<GOverride*>::iterator l_Override = m_Overrides.begin() + in_Index;
      (*l_Override)->Release();
      m_Overrides.erase(l_Override);
      return true;
   }
   return false;
}

void CGDX_Model::ClearOverrides()
{
   for(UINT32 i = 0; i < m_Overrides.size(); ++i)
      m_Overrides[i]->Release();
   m_Overrides.clear();
}

GOverride* CGDX_Model::Override(UINT32 in_Index)
{
   return in_Index < m_Overrides.size() ? m_Overrides[in_Index] : NULL;
}

void CGDX_Model::UpdateRenderContext(const GRenderContext* in_Context)
{
   if(m_Visibility.Value() != 0.0f)
   {
      GRenderContext* l_Context = &m_Context;
      m_Context = *in_Context;
      m_Context.m_Parent = in_Context;
      m_Context.m_Model = this;
      if(m_Transform)
      {
         m_Matrix = *m_Context.m_VertexShaderContext.m_Transform;
         m_Transform->Update();
         m_Transform->Update_Matrix(m_Matrix);
         m_Context.m_VertexShaderContext.m_Transform = &m_Matrix;
      }
      if(m_Material)
         m_Context.m_Material = m_Material;
      if(m_Primitive)
      {
         GSceneRenderContext* l_Scene = l_Context->m_SceneContext;
         if(m_Primitive->Type() == TYPE_LIGHT)
         {
            CGFX_Light_Itf* l_Light = static_cast<CGFX_Light_Itf*>(m_Primitive);
            const pair<CGFX_Light_Itf*, GRenderContext*> l_LightContext(l_Light, l_Context);
            l_Scene->m_Lights.push_back(l_LightContext);
         }
         else if(m_Primitive->Type() == TYPE_CAMERA)
         {
            CGFX_Camera_Itf* l_Camera = static_cast<CGFX_Camera_Itf*>(m_Primitive);
            if(l_Scene->m_Camera)
            {
               if(l_Scene->m_Camera == l_Camera)
                  l_Scene->m_CameraContext = l_Context;
            }
            else
            {
               l_Scene->m_Camera = l_Camera;
               l_Scene->m_CameraContext = l_Context;
            }
         }
      }

      for(vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin(); l_Child != m_Children.end(); ++l_Child)
         (*l_Child)->UpdateRenderContext(l_Context);
      m_ContextInUse = 1;
   }
   else
      m_ContextInUse = 0;
}

void CGDX_Model::Render(GRenderContext* in_Context)
{
   if(!m_ContextInUse)
      return;

   m_Context.m_Scissor = in_Context->m_Scissor;
   const bool l_WasScissored = m_Context.m_ScissorEnabled;
   m_Context.m_ScissorEnabled = in_Context->m_ScissorEnabled;
   if(m_Primitive)
      m_Primitive->Render(&m_Context);
   for(vector<CGFX_Model_Itf*>::iterator l_Child = m_Children.begin(); l_Child != m_Children.end(); ++l_Child)
      (*l_Child)->Render(&m_Context);

   if(GDX::DeviceCaps().RasterCaps & D3DPRASTERCAPS_SCISSORTEST)
   {
      if(in_Context->m_ScissorEnabled)
      {
         GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
         GDX::g_Info.m_RenderDevice->SetScissorRect(&in_Context->m_Scissor);
      }
      else if(m_Context.m_ScissorEnabled && !l_WasScissored)
         GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
   }
}

CGFX_Model_Itf* GDX::CreateModel()
{
   return new CGDX_Model;
}
