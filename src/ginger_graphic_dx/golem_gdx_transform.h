#ifndef GOLEM_GDX_TRANSFORM_H
#define GOLEM_GDX_TRANSFORM_H

#include "includes/GFX/golem_gfx_transform_2d_itf.h"
#include "includes/GFX/golem_gfx_transform_srt_itf.h"

namespace GDX
{
   struct SShaderParameter;
}

class CGDX_Transform : public CGFX_Transform_Itf
{
public:
   CGDX_Transform();
   ~CGDX_Transform();

   bool Update();
   bool Update_Matrix(GMatrix4x4<REAL32>& in_Matrix);
   GMatrix4x4<REAL32>& Get_Matrix();
   bool Set_Matrix(const GMatrix4x4<REAL32>& in_Matrix);

private:
   GMatrix4x4<REAL32> m_Matrix;
};

class CGDX_Transform_2D : public CGFX_Transform_2D_Itf
{
public:
   CGDX_Transform_2D();
   ~CGDX_Transform_2D();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(UINT32 in_Index);
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);

   bool Update();
   bool Update_Matrix(GMatrix4x4<REAL32>& in_Matrix);
   GMatrix4x4<REAL32>& Get_Matrix();
   bool Set_Matrix(const GMatrix4x4<REAL32>& in_Matrix);
   CGFX_Vector2_Parameter& Position();
   CGFX_Vector2_Parameter& Size();

private:
   static GDX::SShaderParameter s_Parameters[4];

   CGFX_Vector2_Parameter m_Position;
   CGFX_Vector2_Parameter m_Size;
   GMatrix4x4<REAL32> m_Matrix;
};

class CGDX_Transform_SRT : public CGFX_Transform_SRT_Itf
{
public:
   CGDX_Transform_SRT();
   ~CGDX_Transform_SRT();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(UINT32 in_Index);
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);

   bool Update();
   bool Update_Matrix(GMatrix4x4<REAL32>& in_Matrix);
   GMatrix4x4<REAL32>& Get_Matrix();
   bool Set_Matrix(const GMatrix4x4<REAL32>& in_Matrix);
   CGFX_Vector3_Parameter& Translation();
   CGFX_Vector3_Parameter& Rotation();
   CGFX_Vector3_Parameter& Scale();

private:
   static GDX::SShaderParameter s_Parameters[12];

   CGFX_Vector3_Parameter m_Translation;
   CGFX_Vector3_Parameter m_Rotation;
   CGFX_Vector3_Parameter m_Scale;
   GMatrix4x4<REAL32> m_Matrix;
};

#endif
