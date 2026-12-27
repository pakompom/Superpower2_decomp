#include "golem_pch.hpp"

#include <float.h>
#include "golem_gdx_material.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_light.h"
#include "golem_gdx_render_context.h"
#include "golem_gdx_scene_factory.h"
#include "gfx/golem_gfx_objects.h"

using namespace GFX;

namespace
{
   vector<UINT8> g_LightSlots;

   UINT32 AllocateLightSlot()
   {
      UINT32 i = 0;
      for (; i < g_LightSlots.size(); ++i)
      {
         if (!g_LightSlots[i])
         {
            g_LightSlots[i] = 1;
            return i;
         }
      }

      g_LightSlots.resize(i + 1, 1);
      return i;
   }
}

// BUG: Only ten of the twelve reported parameters have member offsets.
GDX::SShaderParameter CGDX_Light::s_Parameters[] =
{
   {PARAM_COLOR_R, offsetof(CGDX_Light, m_Color.R)},
   {PARAM_COLOR_G, offsetof(CGDX_Light, m_Color.G)},
   {PARAM_COLOR_B, offsetof(CGDX_Light, m_Color.B)},
   {PARAM_COLOR_A, offsetof(CGDX_Light, m_Color.A)},
   {PARAM_FALLOFF, offsetof(CGDX_Light, m_Falloff)},
   {PARAM_RANGE, offsetof(CGDX_Light, m_Range)},
   {PARAM_ATTENUATION_CONSTANT, offsetof(CGDX_Light, m_AttenuationConstant)},
   {PARAM_ATTENUATION_LINEAR, offsetof(CGDX_Light, m_AttenuationLinear)},
   {PARAM_ATTENUATION_SQUARED, offsetof(CGDX_Light, m_AttenuationSquared)},
   {PARAM_ACTIVE, offsetof(CGDX_Light, m_On)},
};

CGDX_Light::CGDX_Light()
   : CGFX_Light_Itf(TYPE_LIGHT)
{
   Prepared(true);
   m_Color = GColorRGBReal(1.0f, 1.0f, 1.0f, 1.0f);
   m_Falloff = 1.0f;
   m_Range = sqrtf(FLT_MAX);
   m_AttenuationConstant = 1.0f;
   m_AttenuationLinear = 0.0f;
   m_AttenuationSquared = 0.0f;
   m_On = 1.0f;
   m_Index = AllocateLightSlot();
}

CGDX_Light::~CGDX_Light()
{
   g_LightSlots[m_Index] = 0;
}

UINT32 CGDX_Light::Get_Nb_Parameters() const
{
   return ARRAYSIZE(s_Parameters);
}

EParameter_Type CGDX_Light::Parameter_Type(UINT32 in_Index) const
{
   return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
}

CGFX_Parameter& CGDX_Light::Parameter(UINT32 in_Index)
{
   if (in_Index < ARRAYSIZE(s_Parameters))
      return s_Parameters[in_Index].Parameter(this);
   return g_Parameters.Dummy_Parameter();
}

CGFX_Parameter& CGDX_Light::Parameter(EParameter_Type in_Type)
{
   switch (in_Type)
   {
   // BUG: Lookup by type rotates the color channels relative to lookup by index.
   case PARAM_COLOR_R: return m_Color.A;
   case PARAM_COLOR_G: return m_Color.R;
   case PARAM_COLOR_B: return m_Color.G;
   case PARAM_COLOR_A: return m_Color.B;
   case PARAM_FALLOFF: return m_Falloff;
   case PARAM_RANGE: return m_Range;
   case PARAM_ATTENUATION_CONSTANT: return m_AttenuationConstant;
   case PARAM_ATTENUATION_LINEAR: return m_AttenuationLinear;
   case PARAM_ATTENUATION_SQUARED: return m_AttenuationSquared;
   case PARAM_ACTIVE: return m_On;
   default: return CGFX_Animated_Obj_Itf::Parameter(in_Type);
   }
}

CGFX_Color_Parameter& CGDX_Light::Color()
{
   return m_Color;
}

CGFX_Parameter& CGDX_Light::Falloff()
{
   return m_Falloff;
}

CGFX_Parameter& CGDX_Light::Range()
{
   return m_Range;
}

CGFX_Parameter& CGDX_Light::Attenuation_Constant()
{
   return m_AttenuationConstant;
}

CGFX_Parameter& CGDX_Light::Attenuation_Linear()
{
   return m_AttenuationLinear;
}

CGFX_Parameter& CGDX_Light::Attenuation_Squared()
{
   return m_AttenuationSquared;
}

CGFX_Parameter& CGDX_Light::On()
{
   return m_On;
}

void CGDX_Light::Render(GRenderContext* in_Context)
{
   if (in_Context)
   {
      D3DLIGHT9 l_Light = {};
      l_Light.Type = D3DLIGHT_POINT;
      l_Light.Range = m_Range;
      GDX::CopyColor(m_Color, l_Light.Diffuse);
      GDX::CopyColor(m_Color, l_Light.Specular);

      const GMatrix4x4<REAL32>& l_Matrix = *in_Context->m_VertexShaderContext.m_Transform;
      l_Light.Position.x = l_Matrix(3, 0);
      l_Light.Position.y = l_Matrix(3, 1);
      l_Light.Position.z = l_Matrix(3, 2);
      l_Light.Attenuation0 = m_AttenuationConstant;
      l_Light.Attenuation1 = m_AttenuationLinear;
      l_Light.Attenuation2 = m_AttenuationSquared;

      GDX::g_Info.m_RenderDevice->SetLight(m_Index, &l_Light);
      GDX::g_Info.m_RenderDevice->LightEnable(m_Index, m_On.Value() != 0.0f);
   }
   else
      GDX::g_Info.m_RenderDevice->LightEnable(m_Index, FALSE);
}

CGFX_Light_Itf* GDX::CreateLight()
{
   return new CGDX_Light;
}
