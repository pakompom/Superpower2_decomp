#ifndef GOLEM_GDX_CAMERA_H
#define GOLEM_GDX_CAMERA_H

#include "includes/GFX/golem_gfx_camera_itf.h"

namespace GDX
{
   struct SShaderParameter;
}

class CGDX_Camera : public CGFX_Camera_Itf
{
public:
   CGDX_Camera();
   ~CGDX_Camera();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(UINT32 in_Index);
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);

   void Render(GFX::GRenderContext* in_Context);
   bool View_Type(GFX::EView_Type in_Type);
   GFX::EView_Type View_Type();
   CGFX_Parameter& FOV();
   CGFX_Parameter& Aspect_Ratio();
   CGFX_Parameter& Near_Plane();
   CGFX_Parameter& Far_Plane();
   CGFX_Parameter& Left();
   CGFX_Parameter& Top();
   CGFX_Parameter& Right();
   CGFX_Parameter& Bottom();
   CGFX_Vector3_Parameter& Look_At();
   CGFX_Vector3_Parameter& Up_Vector();
   GMatrix4x4<REAL32> Get_View_Matrix(GMatrix4x4<REAL32>& in_Transform);
   GMatrix4x4<REAL32> Get_Projection_Matrix();

private:
   static GDX::SShaderParameter s_Parameters[10];

   GFX::EView_Type m_ViewType;
   CGFX_Parameter m_AspectRatio;
   CGFX_Parameter m_FOV;
   CGFX_Parameter m_NearPlane;
   CGFX_Parameter m_FarPlane;
   CGFX_Parameter m_Left;
   CGFX_Parameter m_Top;
   CGFX_Parameter m_Right;
   CGFX_Parameter m_Bottom;
   CGFX_Vector3_Parameter m_LookAt;
   CGFX_Vector3_Parameter m_UpVector;
};

#endif
