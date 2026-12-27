#ifndef GOLEM_GDX_LIGHT_H
#define GOLEM_GDX_LIGHT_H

#include "includes/GFX/golem_gfx_light_itf.h"

namespace GDX
{
   struct SShaderParameter;
}

class CGDX_Light : public CGFX_Light_Itf
{
public:
   CGDX_Light();
   ~CGDX_Light();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(UINT32 in_Index);
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);

   void Render(GFX::GRenderContext* in_Context);
   CGFX_Color_Parameter& Color();
   CGFX_Parameter& Falloff();
   CGFX_Parameter& Range();
   CGFX_Parameter& Attenuation_Constant();
   CGFX_Parameter& Attenuation_Linear();
   CGFX_Parameter& Attenuation_Squared();
   CGFX_Parameter& On();

private:
   static GDX::SShaderParameter s_Parameters[12];

   CGFX_Color_Parameter m_Color;
   CGFX_Parameter m_Falloff;
   CGFX_Parameter m_Range;
   CGFX_Parameter m_AttenuationConstant;
   CGFX_Parameter m_AttenuationLinear;
   CGFX_Parameter m_AttenuationSquared;
   CGFX_Parameter m_On;
   UINT32 m_Index;
};

#endif
