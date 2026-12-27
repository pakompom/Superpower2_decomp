#include "golem_pch.hpp"

#include <d3dx9math.h>
#include "golem_gdx_material.h"
#include "golem_gdx_scene_factory.h"
#include "golem_gdx_transform.h"
#include "gfx/golem_gfx_objects.h"

using namespace GFX;

CGDX_Transform::CGDX_Transform()
   : CGFX_Transform_Itf(TYPE_TRANSFORM)
{
   m_Matrix.LoadIdentity();
}

CGDX_Transform::~CGDX_Transform()
{
}

bool CGDX_Transform::Update()
{
   return true;
}

bool CGDX_Transform::Update_Matrix(GMatrix4x4<REAL32>& in_Matrix)
{
   D3DXMATRIX* l_Matrix = reinterpret_cast<D3DXMATRIX*>(&in_Matrix);
   D3DXMatrixMultiply(l_Matrix, reinterpret_cast<D3DXMATRIX*>(&m_Matrix), l_Matrix);
   return true;
}

GMatrix4x4<REAL32>& CGDX_Transform::Get_Matrix()
{
   return m_Matrix;
}

bool CGDX_Transform::Set_Matrix(const GMatrix4x4<REAL32>& in_Matrix)
{
   m_Matrix = in_Matrix;
   return true;
}

GDX::SShaderParameter CGDX_Transform_2D::s_Parameters[] =
{
   {PARAM_POSITION_X, offsetof(CGDX_Transform_2D, m_Position.X)},
   {PARAM_POSITION_Y, offsetof(CGDX_Transform_2D, m_Position.Y)},
   {PARAM_SIZE_X, offsetof(CGDX_Transform_2D, m_Size.X)},
   {PARAM_SIZE_Y, offsetof(CGDX_Transform_2D, m_Size.Y)},
};

CGDX_Transform_2D::CGDX_Transform_2D()
   : CGFX_Transform_2D_Itf(TYPE_TRANSFORM_2D)
{
   m_Position.X = 0.f;
   m_Position.Y = 0.f;
   m_Size.X = 0.f;
   m_Size.Y = 0.f;
   Update();
}

CGDX_Transform_2D::~CGDX_Transform_2D()
{
}

UINT32 CGDX_Transform_2D::Get_Nb_Parameters() const
{
   return ARRAYSIZE(s_Parameters);
}

EParameter_Type CGDX_Transform_2D::Parameter_Type(UINT32 in_Index) const
{
   return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
}

CGFX_Parameter& CGDX_Transform_2D::Parameter(UINT32 in_Index)
{
   if (in_Index < ARRAYSIZE(s_Parameters))
      return s_Parameters[in_Index].Parameter(this);
   return g_Parameters.Dummy_Parameter();
}

CGFX_Parameter& CGDX_Transform_2D::Parameter(EParameter_Type in_Type)
{
   switch (in_Type)
   {
   case PARAM_POSITION_X: return m_Position.X;
   case PARAM_POSITION_Y: return m_Position.Y;
   case PARAM_SIZE_X: return m_Size.X;
   case PARAM_SIZE_Y: return m_Size.Y;
   default: return CGFX_Animated_Obj_Itf::Parameter(in_Type);
   }
}

bool CGDX_Transform_2D::Update()
{
   m_Matrix(0, 0) = m_Size.X;
   m_Matrix(0, 1) = 0.f;
   m_Matrix(0, 2) = 0.f;
   m_Matrix(0, 3) = 0.f;
   m_Matrix(1, 0) = 0.f;
   m_Matrix(1, 1) = m_Size.Y;
   m_Matrix(1, 2) = 0.f;
   m_Matrix(1, 3) = 0.f;
   m_Matrix(2, 0) = 0.f;
   m_Matrix(2, 1) = 0.f;
   m_Matrix(2, 2) = 1.f;
   m_Matrix(2, 3) = 0.f;
   m_Matrix(3, 0) = m_Position.X;
   m_Matrix(3, 1) = m_Position.Y;
   m_Matrix(3, 2) = 0.f;
   m_Matrix(3, 3) = 1.f;
   return true;
}

bool CGDX_Transform_2D::Update_Matrix(GMatrix4x4<REAL32>& in_Matrix)
{
   in_Matrix(0, 0) = m_Size.X;
   in_Matrix(1, 1) = m_Size.Y;
   in_Matrix(3, 0) += m_Position.X;
   in_Matrix(3, 1) += m_Position.Y;
   return true;
}

GMatrix4x4<REAL32>& CGDX_Transform_2D::Get_Matrix()
{
   return m_Matrix;
}

bool CGDX_Transform_2D::Set_Matrix(const GMatrix4x4<REAL32>& in_Matrix)
{
   m_Matrix = in_Matrix;
   return true;
}

CGFX_Vector2_Parameter& CGDX_Transform_2D::Position()
{
   return m_Position;
}

CGFX_Vector2_Parameter& CGDX_Transform_2D::Size()
{
   return m_Size;
}

GDX::SShaderParameter CGDX_Transform_SRT::s_Parameters[] =
{
   {PARAM_TRANSLATION_X, offsetof(CGDX_Transform_SRT, m_Translation.X)},
   {PARAM_TRANSLATION_Y, offsetof(CGDX_Transform_SRT, m_Translation.Y)},
   {PARAM_TRANSLATION_Z, offsetof(CGDX_Transform_SRT, m_Translation.Z)},
   {PARAM_ROTATION_X, offsetof(CGDX_Transform_SRT, m_Rotation.X)},
   {PARAM_ROTATION_Y, offsetof(CGDX_Transform_SRT, m_Rotation.Y)},
   {PARAM_ROTATION_Z, offsetof(CGDX_Transform_SRT, m_Rotation.Z)},
   {PARAM_SCALE_X, offsetof(CGDX_Transform_SRT, m_Scale.X)},
   {PARAM_SCALE_Y, offsetof(CGDX_Transform_SRT, m_Scale.Y)},
   {PARAM_SCALE_Z, offsetof(CGDX_Transform_SRT, m_Scale.Z)},
};

CGDX_Transform_SRT::CGDX_Transform_SRT()
   : CGFX_Transform_SRT_Itf(TYPE_TRANSFORM_SRT)
{
   m_Translation.X = 0.0f;
   m_Translation.Y = 0.0f;
   m_Translation.Z = 0.0f;
   m_Rotation.X = 0.0f;
   m_Rotation.Y = 0.0f;
   m_Rotation.Z = 0.0f;
   m_Scale.X = 1.0f;
   m_Scale.Y = 1.0f;
   m_Scale.Z = 1.0f;
   Update();
}

CGDX_Transform_SRT::~CGDX_Transform_SRT()
{
}

UINT32 CGDX_Transform_SRT::Get_Nb_Parameters() const
{
   return ARRAYSIZE(s_Parameters);
}

EParameter_Type CGDX_Transform_SRT::Parameter_Type(UINT32 in_Index) const
{
   return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
}

CGFX_Parameter& CGDX_Transform_SRT::Parameter(UINT32 in_Index)
{
   if (in_Index < ARRAYSIZE(s_Parameters))
      return s_Parameters[in_Index].Parameter(this);
   return g_Parameters.Dummy_Parameter();
}

CGFX_Parameter& CGDX_Transform_SRT::Parameter(EParameter_Type in_Type)
{
   switch (in_Type)
   {
   case PARAM_TRANSLATION_X: return m_Translation.X;
   case PARAM_TRANSLATION_Y: return m_Translation.Y;
   case PARAM_TRANSLATION_Z: return m_Translation.Z;
   case PARAM_ROTATION_X: return m_Rotation.X;
   case PARAM_ROTATION_Y: return m_Rotation.Y;
   case PARAM_ROTATION_Z: return m_Rotation.Z;
   case PARAM_SCALE_X: return m_Scale.X;
   case PARAM_SCALE_Y: return m_Scale.Y;
   case PARAM_SCALE_Z: return m_Scale.Z;
   default: return CGFX_Animated_Obj_Itf::Parameter(in_Type);
   }
}

bool CGDX_Transform_SRT::Update()
{
   D3DXMATRIX* l_Matrix = reinterpret_cast<D3DXMATRIX*>(&m_Matrix);
   D3DXMATRIX l_Part;

   D3DXMatrixScaling(l_Matrix, m_Scale.X, m_Scale.Y, m_Scale.Z);
   D3DXMatrixRotationX(&l_Part, m_Rotation.X);
   D3DXMatrixMultiply(l_Matrix, l_Matrix, &l_Part);
   D3DXMatrixRotationY(&l_Part, m_Rotation.Y);
   D3DXMatrixMultiply(l_Matrix, l_Matrix, &l_Part);
   D3DXMatrixRotationZ(&l_Part, m_Rotation.Z);
   D3DXMatrixMultiply(l_Matrix, l_Matrix, &l_Part);
   D3DXMatrixTranslation(&l_Part, m_Translation.X, m_Translation.Y, m_Translation.Z);
   D3DXMatrixMultiply(l_Matrix, l_Matrix, &l_Part);
   return true;
}

bool CGDX_Transform_SRT::Update_Matrix(GMatrix4x4<REAL32>& in_Matrix)
{
   D3DXMATRIX* l_Matrix = reinterpret_cast<D3DXMATRIX*>(&in_Matrix);
   D3DXMatrixMultiply(l_Matrix, reinterpret_cast<D3DXMATRIX*>(&m_Matrix), l_Matrix);
   return true;
}

GMatrix4x4<REAL32>& CGDX_Transform_SRT::Get_Matrix()
{
   return m_Matrix;
}

bool CGDX_Transform_SRT::Set_Matrix(const GMatrix4x4<REAL32>& in_Matrix)
{
   m_Matrix = in_Matrix;
   return true;
}

CGFX_Vector3_Parameter& CGDX_Transform_SRT::Translation()
{
   return m_Translation;
}

CGFX_Vector3_Parameter& CGDX_Transform_SRT::Rotation()
{
   return m_Rotation;
}

CGFX_Vector3_Parameter& CGDX_Transform_SRT::Scale()
{
   return m_Scale;
}

CGFX_Transform_Itf* GDX::CreateTransform()
{
   return new CGDX_Transform;
}

CGFX_Transform_2D_Itf* GDX::CreateTransform2D()
{
   return new CGDX_Transform_2D;
}

CGFX_Transform_SRT_Itf* GDX::CreateTransformSRT()
{
   return new CGDX_Transform_SRT;
}
