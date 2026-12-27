#include "golem_pch.hpp"

#include "golem_gdx_render_context.h"
#include "golem_gdx_renderer.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_material.h"
#include "includes/GFX/golem_gfx_2d_multiple_line_list_itf.h"

class CGDX_2D_Multiple_Line_List : public CGFX_2D_Multiple_Line_List_Itf
{
public:
   CGDX_2D_Multiple_Line_List()
      : CGFX_2D_Multiple_Line_List_Itf(GFX::TYPE_2D_MULTIPLE_LINE_LIST)
   {
      Prepared(false);
      m_VertexBuffer = NULL;
   }
   ~CGDX_2D_Multiple_Line_List();

   void Render(GFX::GRenderContext* in_Context);

   bool ClearAll();
   UINT32 Get_Nb_Points();
   bool Clear_Points();
   bool Setup_Points(GVector2D<REAL32>* in_Points, UINT32 in_Count);
   bool Add_Point(const GVector2D<REAL32>& in_Position);
   bool Fill_Point_Array(GVector2D<REAL32>* out_Points);
   bool Get_Point(UINT32 in_Index, GVector2D<REAL32>& out_Point);
   bool Set_Point(UINT32 in_Index, const GVector2D<REAL32>& in_Point);

   UINT32 Get_Nb_Colors();
   bool Clear_Colors();
   bool SetupColors(GColorRGBReal* in_Colors, UINT32 in_Count);
   bool SetupColors(GColorRGBInt* in_Colors, UINT32 in_Count);
   bool AddColor(const GColorRGBReal& in_Color);
   bool AddColor(const GColorRGBInt& in_Color);
   bool FillColorArray(GColorRGBReal* out_Colors);
   bool FillColorArray(GColorRGBInt* out_Colors);
   bool Get_Color(UINT32 in_Index, GColorRGBReal& out_Color);
   bool Get_Color(UINT32 in_Index, GColorRGBInt& out_Color);
   bool Set_Color(UINT32 in_Index, const GColorRGBReal& in_Color);
   bool Set_Color(UINT32 in_Index, const GColorRGBInt& in_Color);

   UINT32 Get_Nb_Lines();
   bool Set_Nb_Lines(UINT32 in_Count);
   bool Clear_Lines();
   bool Setup_Lines(UINT32* in_Starts, UINT32* in_Counts, UINT32 in_LineCount);
   bool Add_Line(UINT32 in_Start, UINT32 in_Count);
   bool Get_Line(UINT32 in_Index, UINT32& out_Start, UINT32& out_Count);
   bool Set_Line(UINT32 in_Index, UINT32 in_Start, UINT32 in_Count);

protected:
   void PrepareInternal(CGFX_Obj_Itf* in_Container);

private:
   struct GLine
   {
      UINT32 m_Start;
      UINT32 m_Count;
   };

   vector<GVector2D<REAL32> > m_Points;
   vector<GColorRGBInt> m_Colors;
   vector<GLine> m_Lines;
   IDirect3DVertexBuffer9* m_VertexBuffer;
};

static_assert(sizeof(CGDX_2D_Multiple_Line_List) == 0x78, "GDX line list layout");

namespace
{
   const UINT32 LINE_LIST_FVF = D3DFVF_XYZ | D3DFVF_DIFFUSE;

   struct GLineVertex
   {
      REAL32 m_X, m_Y, m_Z;
      D3DCOLOR m_Color;
   };
}

CGDX_2D_Multiple_Line_List::~CGDX_2D_Multiple_Line_List()
{
   SAFE_RELEASE(m_VertexBuffer);
}

void CGDX_2D_Multiple_Line_List::PrepareInternal(CGFX_Obj_Itf*)
{
   if (m_Points.size() < 1)
      return;

   SAFE_RELEASE(m_VertexBuffer);
   if (GDX::g_Info.m_RenderDevice->CreateVertexBuffer(m_Points.size() * sizeof(GLineVertex),
         D3DUSAGE_WRITEONLY, LINE_LIST_FVF, D3DPOOL_MANAGED, &m_VertexBuffer, NULL) != D3D_OK)
      return;

   void* l_Data;
   if (m_VertexBuffer->Lock(0, 0, &l_Data, D3DLOCK_NOSYSLOCK) != D3D_OK)
      return;

   for (UINT32 i = 0; i < m_Points.size(); ++i)
   {
      static_cast<GLineVertex*>(l_Data)[i].m_X = m_Points[i].x;
      static_cast<GLineVertex*>(l_Data)[i].m_Y = m_Points[i].y;
      static_cast<GLineVertex*>(l_Data)[i].m_Z = 0.f;
      const GColorRGBInt& l_Color = m_Colors[i];
      static_cast<GLineVertex*>(l_Data)[i].m_Color =
         D3DCOLOR_ARGB(l_Color.A, l_Color.R, l_Color.G, l_Color.B);
   }
   m_VertexBuffer->Unlock();
   Prepared(true);
}

void CGDX_2D_Multiple_Line_List::Render(GFX::GRenderContext* in_Context)
{
   Prepare(NULL);
   if (!m_VertexBuffer)
      return;

   in_Context->m_FVF = LINE_LIST_FVF;
   GDX::g_Info.m_RenderDevice->SetFVF(LINE_LIST_FVF);
   GDX::MaterialManager()->Context(in_Context);
   GDX::g_Info.m_RenderDevice->SetFVF(LINE_LIST_FVF);
   if (GDX::g_Info.m_RenderDevice->SetStreamSource(0, m_VertexBuffer, 0, sizeof(GLineVertex)) != D3D_OK)
      return;

   const UINT32 l_Passes = GDX::MaterialManager()->NbPasses();
   for (UINT32 i = 0; i < l_Passes; ++i)
   {
      GDX::MaterialManager()->Apply(i);
      for (vector<GLine>::const_iterator l_Line = m_Lines.begin(); l_Line != m_Lines.end(); ++l_Line)
      {
         const UINT32 l_MaxCount = GDX::DeviceCaps().MaxPrimitiveCount;
         UINT32 l_Count = l_Line->m_Count;
         if (l_Count >= l_MaxCount)
         {
            UINT32 l_Start = l_Line->m_Start;
            while (l_Count)
            {
               if (l_Count <= l_MaxCount)
               {
                  GDX::g_Info.m_RenderDevice->DrawPrimitive(D3DPT_LINESTRIP, l_Start, l_Count - 1);
                  break;
               }
               GDX::g_Info.m_RenderDevice->DrawPrimitive(D3DPT_LINESTRIP, l_Start, l_MaxCount - 1);
               l_Count -= l_MaxCount;
               l_Start += l_MaxCount - 1;
            }
         }
         else
         {
            GDX::g_Info.m_RenderDevice->DrawPrimitive(D3DPT_LINESTRIP, l_Line->m_Start, l_Count - 1);
         }
      }
   }
}

bool CGDX_2D_Multiple_Line_List::ClearAll()
{
   m_Points.clear();
   m_Colors.clear();
   m_Lines.clear();
   return true;
}

UINT32 CGDX_2D_Multiple_Line_List::Get_Nb_Points()
{
   return m_Points.size();
}

bool CGDX_2D_Multiple_Line_List::Clear_Points()
{
   m_Points.clear();
   return true;
}

bool CGDX_2D_Multiple_Line_List::Setup_Points(GVector2D<REAL32>* in_Points, UINT32 in_Count)
{
   if (!in_Points || !in_Count)
      return false;
   m_Points.clear();
   do
   {
      --in_Count;
      m_Points.push_back(*in_Points);
      ++in_Points;
   }
   while (in_Count);
   return true;
}

bool CGDX_2D_Multiple_Line_List::Add_Point(const GVector2D<REAL32>& in_Position)
{
   m_Points.push_back(in_Position);
   return true;
}

bool CGDX_2D_Multiple_Line_List::Fill_Point_Array(GVector2D<REAL32>* out_Points)
{
   if (!out_Points || !m_Points.size())
      return false;
   for (UINT32 i = 0; i < m_Points.size(); ++i)
      out_Points[i] = m_Points[i];
   return true;
}

bool CGDX_2D_Multiple_Line_List::Get_Point(UINT32 in_Index, GVector2D<REAL32>& out_Point)
{
   out_Point = m_Points[in_Index];
   return true;
}

bool CGDX_2D_Multiple_Line_List::Set_Point(UINT32 in_Index, const GVector2D<REAL32>& in_Point)
{
   if (in_Index >= m_Points.size())
      return false;
   m_Points[in_Index] = in_Point;
   return true;
}

UINT32 CGDX_2D_Multiple_Line_List::Get_Nb_Colors()
{
   return m_Colors.size();
}

bool CGDX_2D_Multiple_Line_List::Clear_Colors()
{
   m_Colors.clear();
   return true;
}

bool CGDX_2D_Multiple_Line_List::SetupColors(GColorRGBReal* in_Colors, UINT32 in_Count)
{
   if (!in_Colors || !in_Count)
      return false;
   m_Colors.clear();
   do
   {
      --in_Count;
      m_Colors.push_back(*in_Colors);
      ++in_Colors;
   }
   while (in_Count);
   return true;
}

bool CGDX_2D_Multiple_Line_List::SetupColors(GColorRGBInt* in_Colors, UINT32 in_Count)
{
   if (!in_Colors || !in_Count)
      return false;
   m_Colors.clear();
   do
   {
      --in_Count;
      m_Colors.push_back(*in_Colors);
      ++in_Colors;
   }
   while (in_Count);
   return true;
}

bool CGDX_2D_Multiple_Line_List::AddColor(const GColorRGBReal& in_Color)
{
   m_Colors.push_back(in_Color);
   return true;
}

bool CGDX_2D_Multiple_Line_List::AddColor(const GColorRGBInt& in_Color)
{
   m_Colors.push_back(in_Color);
   return true;
}

bool CGDX_2D_Multiple_Line_List::FillColorArray(GColorRGBReal* out_Colors)
{
   if (!out_Colors || !m_Colors.size())
      return false;
   for (UINT32 i = 0; i < m_Colors.size(); ++i, ++out_Colors)
   {
      GColorRGBReal l_Color(m_Colors[i]);
      *out_Colors = l_Color;
   }
   return true;
}

bool CGDX_2D_Multiple_Line_List::FillColorArray(GColorRGBInt* out_Colors)
{
   if (!out_Colors || !m_Colors.size())
      return false;
   for (UINT32 i = 0; i < m_Colors.size(); ++i)
      out_Colors[i] = m_Colors[i];
   return true;
}

bool CGDX_2D_Multiple_Line_List::Get_Color(UINT32 in_Index, GColorRGBReal& out_Color)
{
   if (in_Index >= m_Colors.size())
      return false;
   out_Color = m_Colors[in_Index];
   return true;
}

bool CGDX_2D_Multiple_Line_List::Get_Color(UINT32 in_Index, GColorRGBInt& out_Color)
{
   if (in_Index >= m_Colors.size())
      return false;
   out_Color = m_Colors[in_Index];
   return true;
}

bool CGDX_2D_Multiple_Line_List::Set_Color(UINT32 in_Index, const GColorRGBReal& in_Color)
{
   if (in_Index >= m_Colors.size())
      return false;
   m_Colors[in_Index] = in_Color;
   return true;
}

bool CGDX_2D_Multiple_Line_List::Set_Color(UINT32 in_Index, const GColorRGBInt& in_Color)
{
   if (in_Index >= m_Colors.size())
      return false;
   m_Colors[in_Index] = in_Color;
   return true;
}

UINT32 CGDX_2D_Multiple_Line_List::Get_Nb_Lines()
{
   return m_Lines.size();
}

bool CGDX_2D_Multiple_Line_List::Set_Nb_Lines(UINT32 in_Count)
{
   m_Lines.resize(in_Count);
   return true;
}

bool CGDX_2D_Multiple_Line_List::Clear_Lines()
{
   m_Lines.clear();
   return true;
}

bool CGDX_2D_Multiple_Line_List::Setup_Lines(UINT32* in_Starts, UINT32* in_Counts, UINT32 in_LineCount)
{
   if (!in_Starts || !in_Counts || !in_LineCount)
      return false;
   m_Lines.clear();
   for (UINT32 i = 0; i < in_LineCount; ++i)
   {
      const GLine l_Line = { in_Starts[i], in_Counts[i] };
      m_Lines.push_back(l_Line);
   }
   return true;
}

bool CGDX_2D_Multiple_Line_List::Add_Line(UINT32 in_Start, UINT32 in_Count)
{
   const GLine l_Line = { in_Start, in_Count };
   m_Lines.push_back(l_Line);
   return true;
}

bool CGDX_2D_Multiple_Line_List::Get_Line(UINT32 in_Index, UINT32& out_Start, UINT32& out_Count)
{
   if (in_Index >= m_Lines.size())
      return false;
   const GLine& l_Line = m_Lines[in_Index];
   out_Start = l_Line.m_Start;
   out_Count = l_Line.m_Count;
   return true;
}

bool CGDX_2D_Multiple_Line_List::Set_Line(UINT32 in_Index, UINT32 in_Start, UINT32 in_Count)
{
   if (in_Index >= m_Lines.size())
      return false;
   const GLine l_Line = { in_Start, in_Count };
   m_Lines[in_Index] = l_Line;
   return true;
}

CGFX_2D_Multiple_Line_List_Itf* CGDX_Renderer::Create_2D_Multiple_Line_List()
{
   return new CGDX_2D_Multiple_Line_List;
}
