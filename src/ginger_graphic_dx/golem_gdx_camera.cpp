#include "golem_pch.hpp"

#include <d3dx9math.h>
#include "golem_gdx_material.h"
#include "golem_gdx_camera.h"
#include "golem_gdx_render_context.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_scene_factory.h"
#include "gfx/golem_gfx_objects.h"

using namespace GFX;

GDX::SShaderParameter CGDX_Camera::s_Parameters[] =
{
   {PARAM_FOV, offsetof(CGDX_Camera, m_FOV)},
   {PARAM_ASPECT_RATIO, offsetof(CGDX_Camera, m_AspectRatio)},
   {PARAM_NEAR_PLANE, offsetof(CGDX_Camera, m_NearPlane)},
   {PARAM_FAR_PLANE, offsetof(CGDX_Camera, m_FarPlane)},
   {PARAM_LOOK_AT_X, offsetof(CGDX_Camera, m_LookAt.X)},
   {PARAM_LOOK_AT_Y, offsetof(CGDX_Camera, m_LookAt.Y)},
   {PARAM_LOOK_AT_Z, offsetof(CGDX_Camera, m_LookAt.Z)},
   {PARAM_UP_VECTOR_X, offsetof(CGDX_Camera, m_UpVector.X)},
   {PARAM_UP_VECTOR_Y, offsetof(CGDX_Camera, m_UpVector.Y)},
   {PARAM_UP_VECTOR_Z, offsetof(CGDX_Camera, m_UpVector.Z)},
};

CGDX_Camera::CGDX_Camera()
   : CGFX_Camera_Itf(TYPE_CAMERA)
{
   Prepared(true);
   m_FOV = D3DX_PI / 4.0f;
   const GVector2D<INT32>& l_Resolution = GDX::g_Info.m_CurrentMode.m_Resolution;
   m_AspectRatio = static_cast<REAL32>(static_cast<REAL64>(l_Resolution.x) / l_Resolution.y);
   m_NearPlane = 1.0f;
   m_FarPlane = 1000.0f;
   m_Left = 0.0f;
   m_Right = static_cast<REAL32>(l_Resolution.x);
   m_Top = 0.0f;
   m_Bottom = static_cast<REAL32>(l_Resolution.y);
   m_LookAt = GVector3D<REAL32>(0.0f, 0.0f, 0.0f);
   m_UpVector = GVector3D<REAL32>(0.0f, 1.0f, 0.0f);
   m_ViewType = VIEW_PERSPECTIVE;
}

CGDX_Camera::~CGDX_Camera()
{
}

UINT32 CGDX_Camera::Get_Nb_Parameters() const
{
   return ARRAYSIZE(s_Parameters);
}

EParameter_Type CGDX_Camera::Parameter_Type(UINT32 in_Index) const
{
   return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
}

CGFX_Parameter& CGDX_Camera::Parameter(UINT32 in_Index)
{
   if (in_Index < ARRAYSIZE(s_Parameters))
      return s_Parameters[in_Index].Parameter(this);
   return g_Parameters.Dummy_Parameter();
}

CGFX_Parameter& CGDX_Camera::Parameter(EParameter_Type in_Type)
{
   switch (in_Type)
   {
   case PARAM_FOV: return m_FOV;
   case PARAM_ASPECT_RATIO: return m_AspectRatio;
   case PARAM_NEAR_PLANE: return m_NearPlane;
   case PARAM_FAR_PLANE: return m_FarPlane;
   case PARAM_LOOK_AT_X: return m_LookAt.X;
   case PARAM_LOOK_AT_Y: return m_LookAt.Y;
   case PARAM_LOOK_AT_Z: return m_LookAt.Z;
   case PARAM_UP_VECTOR_X: return m_UpVector.X;
   case PARAM_UP_VECTOR_Y: return m_UpVector.Y;
   case PARAM_UP_VECTOR_Z: return m_UpVector.Z;
   default: return CGFX_Animated_Obj_Itf::Parameter(in_Type);
   }
}

bool CGDX_Camera::View_Type(EView_Type in_Type)
{
   m_ViewType = in_Type;
   return true;
}

EView_Type CGDX_Camera::View_Type()
{
   return m_ViewType;
}

CGFX_Parameter& CGDX_Camera::FOV()
{
   return m_FOV;
}

CGFX_Parameter& CGDX_Camera::Aspect_Ratio()
{
   return m_AspectRatio;
}

CGFX_Parameter& CGDX_Camera::Near_Plane()
{
   return m_NearPlane;
}

CGFX_Parameter& CGDX_Camera::Far_Plane()
{
   return m_FarPlane;
}

CGFX_Parameter& CGDX_Camera::Left()
{
   return m_Left;
}

CGFX_Parameter& CGDX_Camera::Top()
{
   return m_Top;
}

CGFX_Parameter& CGDX_Camera::Right()
{
   return m_Right;
}

CGFX_Parameter& CGDX_Camera::Bottom()
{
   return m_Bottom;
}

CGFX_Vector3_Parameter& CGDX_Camera::Look_At()
{
   return m_LookAt;
}

CGFX_Vector3_Parameter& CGDX_Camera::Up_Vector()
{
   return m_UpVector;
}

GMatrix4x4<REAL32> CGDX_Camera::Get_View_Matrix(GMatrix4x4<REAL32>& in_Transform)
{
   GMatrix4x4<REAL32> l_Matrix;
   if (m_ViewType == VIEW_PERSPECTIVE)
   {
      const D3DXVECTOR3 l_Position(in_Transform(3, 0), in_Transform(3, 1), in_Transform(3, 2));
      const D3DXVECTOR3 l_LookAt(m_LookAt.X, m_LookAt.Y, m_LookAt.Z);
      const D3DXVECTOR3 l_UpVector(m_UpVector.X, m_UpVector.Y, m_UpVector.Z);
      D3DXMatrixLookAtLH(reinterpret_cast<D3DXMATRIX*>(&l_Matrix), &l_Position, &l_LookAt, &l_UpVector);
   }
   else
      l_Matrix = in_Transform;
   return l_Matrix;
}

GMatrix4x4<REAL32> CGDX_Camera::Get_Projection_Matrix()
{
   GMatrix4x4<REAL32> l_Matrix;
   switch (m_ViewType)
   {
   case VIEW_ORTHOGONAL:
      D3DXMatrixOrthoOffCenterLH(reinterpret_cast<D3DXMATRIX*>(&l_Matrix),
                                 m_Left, m_Right, m_Bottom, m_Top, m_NearPlane, m_FarPlane);
      break;
   case VIEW_PERSPECTIVE:
      D3DXMatrixPerspectiveFovLH(reinterpret_cast<D3DXMATRIX*>(&l_Matrix),
                                 m_FOV, m_AspectRatio, m_NearPlane, m_FarPlane);
      break;
   default:
      l_Matrix.LoadIdentity();
      break;
   }
   return l_Matrix;
}

void CGDX_Camera::Render(GRenderContext* in_Context)
{
   SVertexShaderContext& l_Context = in_Context->m_VertexShaderContext;
   if (m_ViewType == VIEW_PERSPECTIVE)
   {
      GMatrix4x4<REAL32>& l_Transform = *l_Context.m_Transform;
      D3DXVECTOR3 l_Position;
      l_Position.x = l_Transform(3, 0);
      l_Position.y = l_Transform(3, 1);
      l_Position.z = l_Transform(3, 2);
      const D3DXVECTOR3 l_LookAt(m_LookAt.X, m_LookAt.Y, m_LookAt.Z);
      const D3DXVECTOR3 l_UpVector(m_UpVector.X, m_UpVector.Y, m_UpVector.Z);
      D3DXMatrixLookAtLH(reinterpret_cast<D3DXMATRIX*>(l_Context.m_View), &l_Position, &l_LookAt, &l_UpVector);
   }
   else
      *l_Context.m_View = *l_Context.m_Transform;
   GDX::g_Info.m_RenderDevice->SetTransform(D3DTS_VIEW, reinterpret_cast<D3DMATRIX*>(l_Context.m_View));

   switch (m_ViewType)
   {
   case VIEW_ORTHOGONAL:
      D3DXMatrixOrthoOffCenterLH(reinterpret_cast<D3DXMATRIX*>(l_Context.m_Projection),
                                 m_Left, m_Right, m_Bottom, m_Top, m_NearPlane, m_FarPlane);
      break;
   case VIEW_PERSPECTIVE:
      D3DXMatrixPerspectiveFovLH(reinterpret_cast<D3DXMATRIX*>(l_Context.m_Projection),
                                 m_FOV, m_AspectRatio, m_NearPlane, m_FarPlane);
      break;
   default:
      D3DXMatrixIdentity(reinterpret_cast<D3DXMATRIX*>(l_Context.m_Projection));
      break;
   }
   GDX::g_Info.m_RenderDevice->SetTransform(D3DTS_PROJECTION, reinterpret_cast<D3DMATRIX*>(l_Context.m_Projection));
}

CGFX_Camera_Itf* GDX::CreateCamera()
{
   return new CGDX_Camera;
}
