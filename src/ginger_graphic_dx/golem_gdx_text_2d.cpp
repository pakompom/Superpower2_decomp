#include "golem_pch.hpp"

#include <d3dx9.h>

#include "golem_gdx_material.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_display_factory.h"
#include "golem_gdx_render_context.h"
#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_text_2d_itf.h"

namespace
{
   typedef stdext::hash_map<GString, ID3DXFont*> GFontCache;
   GFontCache g_FontCache;
   bool g_FontsLost = false;
}

class CGDX_Text_2D : public CGFX_Text_2D_Itf
{
public:
   CGDX_Text_2D();
   ~CGDX_Text_2D();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);
   CGFX_Parameter& Parameter(UINT32 in_Index);
   void Render(GFX::GRenderContext* in_Context);
   CGFX_Color_Parameter& Color();
   bool Init(const GString& in_FontName, UINT32 in_Height, bool in_Multiline);
   bool Text(const GString& in_Text, UINT32 in_Width);
   UINT32 Text_Height();
   UINT32 Height();
   UINT32 Width();
   UINT32 WidthMax();

private:
   static GDX::SShaderParameter s_Parameters[4];
   static void ReleaseFontDeviceObjects(CGFX_Obj_Itf* in_Object);
   static void RestoreFontDeviceObjects(CGFX_Obj_Itf* in_Object);

   ID3DXFont* m_Font;
   GString m_Text;
   CGFX_Color_Parameter m_Color;
   UINT32 m_TextHeight;
   bool m_Multiline;
   UINT32 m_Height;
   UINT32 m_Width;
   UINT32 m_WidthMax;
};

static_assert(sizeof(CGDX_Text_2D) == 0x88, "GDX text layout");
static_assert(sizeof(CGFX_Color_Parameter) == sizeof(GColorRGBReal), "GDX text color layout");

GDX::SShaderParameter CGDX_Text_2D::s_Parameters[] = {
   {GFX::PARAM_COLOR_R, offsetof(CGDX_Text_2D, m_Color.R)},
   {GFX::PARAM_COLOR_G, offsetof(CGDX_Text_2D, m_Color.G)},
   {GFX::PARAM_COLOR_B, offsetof(CGDX_Text_2D, m_Color.B)},
   {GFX::PARAM_COLOR_A, offsetof(CGDX_Text_2D, m_Color.A)},
};

CGDX_Text_2D::CGDX_Text_2D()
   : CGFX_Text_2D_Itf(GFX::TYPE_TEXT_2D)
{
   Prepared(true);
   m_Font = NULL;
   {
      const GString l_EmptyText("");
      m_Text = l_EmptyText;
   }
   m_TextHeight = 0;
   m_Multiline = false;
   m_Height = 0;
   m_Width = 0;
   m_WidthMax = 0;
   GDX::g_Info.RegisterDeviceResource(this, ReleaseFontDeviceObjects, RestoreFontDeviceObjects);
}

CGDX_Text_2D::~CGDX_Text_2D()
{
   GDX::UnregisterDeviceResource(this);
}

void CGDX_Text_2D::ReleaseFontDeviceObjects(CGFX_Obj_Itf* in_Object)
{
   if (static_cast<CGDX_Text_2D*>(in_Object)->m_Font && !g_FontsLost)
   {
      g_FontsLost = true;
      for (GFontCache::iterator i = g_FontCache.begin(); i != g_FontCache.end(); ++i)
         i->second->OnLostDevice();
   }
}

void CGDX_Text_2D::RestoreFontDeviceObjects(CGFX_Obj_Itf* in_Object)
{
   if (static_cast<CGDX_Text_2D*>(in_Object)->m_Font && g_FontsLost)
   {
      g_FontsLost = false;
      for (GFontCache::iterator i = g_FontCache.begin(); i != g_FontCache.end(); ++i)
         i->second->OnResetDevice();
   }
}

UINT32 CGDX_Text_2D::Get_Nb_Parameters() const
{
   return ARRAYSIZE(s_Parameters);
}

GFX::EParameter_Type CGDX_Text_2D::Parameter_Type(UINT32 in_Index) const
{
   return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : GFX::PARAM_NONE;
}

CGFX_Parameter& CGDX_Text_2D::Parameter(GFX::EParameter_Type in_Type)
{
   switch (in_Type)
   {
   case GFX::PARAM_COLOR_R: return m_Color.R;
   case GFX::PARAM_COLOR_G: return m_Color.G;
   case GFX::PARAM_COLOR_B: return m_Color.B;
   case GFX::PARAM_COLOR_A: return m_Color.A;
   default: return GFX::g_Parameters.Dummy_Parameter();
   }
}

CGFX_Parameter& CGDX_Text_2D::Parameter(UINT32 in_Index)
{
   if(in_Index < ARRAYSIZE(s_Parameters))
      return s_Parameters[in_Index].Parameter(this);
   return GFX::g_Parameters.Dummy_Parameter();
}

CGFX_Color_Parameter& CGDX_Text_2D::Color()
{
   return m_Color;
}

bool CGDX_Text_2D::Init(const GString& in_FontName, UINT32 in_Height, bool in_Multiline)
{
   m_Multiline = in_Multiline;
   GString l_Key = GString(in_Height) + in_FontName;
   GFontCache::iterator l_Font = g_FontCache.find(l_Key);
   if (l_Font == g_FontCache.end())
   {
      if (D3DXCreateFontW(GDX::g_Info.m_RenderDevice, -static_cast<INT32>(in_Height), 0, 0, 1,
                          FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, DEFAULT_QUALITY,
                          DEFAULT_PITCH, in_FontName.c_str(), &m_Font) != D3D_OK)
      {
         m_Font = NULL;
         return false;
      }
      g_FontCache.insert(make_pair(l_Key, m_Font));
   }
   else
   {
      m_Font = l_Font->second;
   }
   m_TextHeight = in_Height;
   return true;
}

bool CGDX_Text_2D::Text(const GString& in_Text, UINT32 in_Width)
{
   m_Text = in_Text;
   RECT l_Rect;
   SetRect(&l_Rect, 0, 0, 0, 0);
   DWORD l_Format = DT_SINGLELINE;
   if (m_Multiline)
   {
      l_Rect.right = in_Width;
      l_Format = DT_WORDBREAK;
   }
   m_Font->DrawTextW(NULL, m_Text.c_str(), -1, &l_Rect,
                     l_Format | DT_CALCRECT, 0);
   m_WidthMax = l_Rect.right;
   if(m_Multiline)
   {
      m_Width = in_Width;
      m_Height = l_Rect.bottom;
   }
   else
   {
      m_Width = l_Rect.right;
      m_Height = l_Rect.bottom;
   }
   return true;
}

void CGDX_Text_2D::Render(GFX::GRenderContext* in_Context)
{
   if (!m_Font || m_Text.empty())
      return;

   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

   const GMatrix4x4<REAL32>& l_Transform = *in_Context->m_VertexShaderContext.m_Transform;
   RECT l_Rect;
   SetRect(&l_Rect, RoundToInt(l_Transform(3, 0)), RoundToInt(l_Transform(3, 1)), 0, 0);
   DWORD l_Format = DT_SINGLELINE;
   if(m_Multiline)
      l_Format = DT_WORDBREAK;
   l_Rect.right = l_Rect.left + RoundToInt(l_Transform(0, 0));
   l_Rect.bottom = l_Rect.top + RoundToInt(l_Transform(1, 1));
   const GColorRGBInt l_Color = reinterpret_cast<const GColorRGBReal&>(m_Color);
   m_Font->DrawTextW(NULL, m_Text.c_str(), -1, &l_Rect, l_Format,
                     D3DCOLOR_ARGB(l_Color.A, l_Color.R, l_Color.G, l_Color.B));
}

UINT32 CGDX_Text_2D::Text_Height()
{
   return m_TextHeight;
}

UINT32 CGDX_Text_2D::Height()
{
   return m_Height;
}

UINT32 CGDX_Text_2D::Width()
{
   return m_Width;
}

UINT32 CGDX_Text_2D::WidthMax()
{
   return m_WidthMax;
}

CGFX_Text_2D_Itf* GDX::CreateText2D()
{
   return new CGDX_Text_2D;
}
