#include "golem_pch.hpp"

#include <d3d9.h>
#include <limits.h>

#include "golem_gdx_material.h"
#include "golem_gdx_mesh.h"
#include "golem_gdx_render_context.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_resource_factory.h"
#include "includes/GFX/golem_gfx_mesh_complex_itf.h"
#include "includes/GFX/golem_gfx_override_itf.h"

namespace GDX
{
   using namespace GFX;
   using namespace Geometry;

   namespace
   {
      const UINT32 g_MaxTextureCoordinates = 8;

      UINT32 FacetCount(const GFacetList& in_Facets)
      {
         return in_Facets.Indexed() ? in_Facets.NbIndexes() : in_Facets.Count();
      }

      UINT32 FacetIndex(const GFacetList& in_Facets, UINT32 in_Index)
      {
         return in_Facets.Indexed() ? in_Facets.Index(in_Index) : in_Facets.Start() + in_Index;
      }

      D3DPRIMITIVETYPE PrimitiveType(EFacetListType in_Type)
      {
         static const D3DPRIMITIVETYPE l_Types[] = {
            D3DPT_FORCE_DWORD, D3DPT_LINELIST, D3DPT_LINESTRIP,
            D3DPT_TRIANGLELIST, D3DPT_TRIANGLESTRIP, D3DPT_TRIANGLEFAN, D3DPT_FORCE_DWORD
         };
         return l_Types[in_Type];
      }

      UINT32 PrimitiveCount(const GFacetList& in_Facets)
      {
         const EFacetListType l_Type = in_Facets.Type();
         UINT32 l_Count = 0;
         if(!in_Facets.Indexed())
         {
            switch(l_Type)
            {
            case FACETS_LINE:
               l_Count = in_Facets.LineList().NbLines();
               break;
            case FACETS_LINE_STRIP:
               l_Count = in_Facets.LineStrip().NbLines();
               break;
            case FACETS_TRIANGLE:
               l_Count = in_Facets.TriangleList().NbTriangles();
               break;
            case FACETS_TRIANGLE_STRIP:
               l_Count = in_Facets.TriangleStrip().NbTriangles();
               break;
            case FACETS_TRIANGLE_FAN:
               l_Count = in_Facets.TriangleFan().NbTriangles();
               break;
            }
         }
         else
         {
            switch(l_Type)
            {
            case FACETS_LINE:
               l_Count = in_Facets.LineListIndexed().NbLines();
               break;
            case FACETS_LINE_STRIP:
               l_Count = in_Facets.LineStripIndexed().NbLines();
               break;
            case FACETS_TRIANGLE:
               return in_Facets.TriangleListIndexed().NbTriangles();
            case FACETS_TRIANGLE_STRIP:
               l_Count = in_Facets.TriangleStripIndexed().NbTriangles();
               break;
            case FACETS_TRIANGLE_FAN:
               l_Count = in_Facets.TriangleFanIndexed().NbTriangles();
               break;
            }
         }
         return l_Count;
      }

      struct GDraw
      {
         D3DPRIMITIVETYPE m_Type;
         UINT32 m_Start;
         UINT32 m_PrimitiveCount;
      };
   }

   struct GIndexedDraw
   {
      D3DPRIMITIVETYPE m_Type;
      INT32 m_BaseVertex;
      UINT32 m_MinVertex;
      UINT32 m_NumVertices;
      UINT32 m_Start;
      UINT32 m_PrimitiveCount;

      void Render() const
      {
         if(m_BaseVertex == -1)
            g_Info.m_RenderDevice->DrawPrimitive(m_Type, m_Start, m_PrimitiveCount);
         else
            g_Info.m_RenderDevice->DrawIndexedPrimitive(m_Type, m_BaseVertex, m_MinVertex, m_NumVertices, m_Start, m_PrimitiveCount);
      }
   };

   struct GFacetGroupState
   {
      GFacetGroupState() { m_Visibility = 1.f; }
      GFacetGroupState& operator=(const GFacetGroupState& in_Group)
      {
         // Both group copy constructors assign into a freshly initialized state.
         m_Visibility = in_Group.m_Visibility;
         m_Overrides = in_Group.m_Overrides;
         for(UINT32 i = 0; i < m_Overrides.size(); ++i)
            m_Overrides[i]->Inc_Ref();
         return *this;
      }
      ~GFacetGroupState()
      {
         for(UINT32 i = 0; i < m_Overrides.size(); ++i)
            m_Overrides[i]->Release();
      }
      bool AddOverride(GFX::GOverride* in_Override);

      bool RemoveOverride(GFX::GOverride* in_Override)
      {
         vector<GFX::GOverride*>::iterator l_It = m_Overrides.begin();
         while(l_It != m_Overrides.end() && *l_It != in_Override)
            ++l_It;
         if(l_It != m_Overrides.end())
         {
            (*l_It)->Release();
            m_Overrides.erase(l_It);
            return true;
         }
         return false;
      }
      bool RemoveOverrideAt(UINT32 in_Index)
      {
         if(in_Index < m_Overrides.size())
         {
            const vector<GFX::GOverride*>::iterator l_Override = m_Overrides.begin() + in_Index;
            (*l_Override)->Release();
            m_Overrides.erase(l_Override);
            return true;
         }
         return false;
      }
      GFX::GOverride* Override(UINT32 in_Index) const
      {
         return in_Index < m_Overrides.size() ? m_Overrides[in_Index] : NULL;
      }

      void ApplyOverrides() const
      {
         GFX::SOverrideContext& l_Context = MaterialManager()->OverrideContext();
         for(UINT32 i = 0; i < m_Overrides.size(); ++i)
            m_Overrides[i]->Apply(&l_Context);
      }

      CGFX_Parameter m_Visibility;
      vector<GFX::GOverride*> m_Overrides;
   };

   bool GFacetGroupState::AddOverride(GFX::GOverride* in_Override)
   {
      if(!in_Override)
         return false;
      m_Overrides.push_back(in_Override);
      in_Override->Inc_Ref();
      return true;
   }

   class GFacetGroup : public GFX::GFacetGroup
   {
   public:
      GFacetGroup();
      GFacetGroup(const GFacetGroup& in_Group);
      GFacetGroup& operator=(const GFacetGroup& in_Group);
      ~GFacetGroup();
      virtual CGFX_Parameter& Visibility() { return m_State.m_Visibility; }
      virtual UINT32 NbOverrides() const { return static_cast<UINT32>(m_State.m_Overrides.size()); }
      virtual bool AddOverride(GFX::GOverride* in_Override) { return m_State.AddOverride(in_Override); }
      virtual bool RemoveOverride(GFX::GOverride* in_Override) { return m_State.RemoveOverride(in_Override); }
      virtual bool RemoveOverrideAt(UINT32 in_Index) { return m_State.RemoveOverrideAt(in_Index); }
      virtual GFX::GOverride* Override(UINT32 in_Index) const { return m_State.Override(in_Index); }

      void ApplyOverrides() const { m_State.ApplyOverrides(); }

      virtual const GFacetList& Facets() const { return m_Facets; }
      virtual GFacetList& Facets() { return m_Facets; }

      UINT32 DrawCount() const { return m_DrawCount; }
      void DrawCount(UINT32 in_Count) { m_DrawCount = in_Count; }

   private:
      GFacetGroupState m_State;
      GFacetList m_Facets;
      // PrepareBuffer computes this for the current draw list.
      UINT32 m_DrawCount;
   };

   GFacetGroup::GFacetGroup()
   {
      m_Facets.Type(FACETS_TRIANGLE, true);
   }

   GFacetGroup::GFacetGroup(const GFacetGroup& in_Group)
   {
      *this = in_Group;
   }

   GFacetGroup& GFacetGroup::operator=(const GFacetGroup& in_Group)
   {
      m_State = in_Group.m_State;
      m_Facets = in_Group.m_Facets;
      return *this;
   }

   GFacetGroup::~GFacetGroup()
   {
   }

   class GFacetGroupComplex : public GFX::GFacetGroupComplex
   {
      enum EComponent
      {
         COMPONENT_POSITION,
         COMPONENT_NORMAL,
         COMPONENT_COLOR,
         COMPONENT_UV = 4,
         COMPONENT_COUNT = COMPONENT_UV + g_MaxTextureCoordinates
      };

   public:
      GFacetGroupComplex();
      GFacetGroupComplex(const GFacetGroupComplex& in_Group);
      GFacetGroupComplex& operator=(const GFacetGroupComplex& in_Group);
      ~GFacetGroupComplex();
      virtual CGFX_Parameter& Visibility() { return m_State.m_Visibility; }
      virtual UINT32 NbOverrides() const { return static_cast<UINT32>(m_State.m_Overrides.size()); }
      virtual bool AddOverride(GFX::GOverride* in_Override) { return m_State.AddOverride(in_Override); }
      virtual bool RemoveOverride(GFX::GOverride* in_Override) { return m_State.RemoveOverride(in_Override); }
      virtual bool RemoveOverrideAt(UINT32 in_Index) { return m_State.RemoveOverrideAt(in_Index); }
      virtual GFX::GOverride* Override(UINT32 in_Index) const { return m_State.Override(in_Index); }

      void ApplyOverrides() const { m_State.ApplyOverrides(); }

      virtual const GFacetList& Facets() const { return Positions(); }
      virtual GFacetList& Facets() { return Positions(); }
      virtual UINT32 NbIndexes() const { return FacetCount(m_Facets[COMPONENT_POSITION]); }
      virtual UINT32 IndexPosition(UINT32 in_Index) const { return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index); }
      virtual UINT32 IndexNormal(UINT32 in_Index) const
      {
         if(m_UsePositionIndices)
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         if(m_Facets[COMPONENT_NORMAL].Type() != m_Facets[COMPONENT_POSITION].Type())
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         if(in_Index >= FacetCount(m_Facets[COMPONENT_NORMAL]))
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         return FacetIndex(m_Facets[COMPONENT_NORMAL], in_Index);
      }
      virtual UINT32 IndexColor(UINT32 in_Index) const
      {
         if(m_UsePositionIndices)
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         if(m_Facets[COMPONENT_COLOR].Type() != m_Facets[COMPONENT_POSITION].Type())
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         if(in_Index >= FacetCount(m_Facets[COMPONENT_COLOR]))
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         return FacetIndex(m_Facets[COMPONENT_COLOR], in_Index);
      }
      // BUG: The UV accessors accept texture 8, one past the eight UV slots.
      virtual UINT32 IndexUVCoord(UINT32 in_Texture, UINT32 in_Index) const
      {
         if(in_Texture > g_MaxTextureCoordinates)
            in_Texture = 0;
         if(m_UsePositionIndices)
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         if(m_Facets[COMPONENT_UV + in_Texture].Type() != m_Facets[COMPONENT_POSITION].Type())
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         if(in_Index >= FacetCount(m_Facets[COMPONENT_UV + in_Texture]))
            return FacetIndex(m_Facets[COMPONENT_POSITION], in_Index);
         return FacetIndex(m_Facets[COMPONENT_UV + in_Texture], in_Index);
      }
      virtual const GFacetList& Positions() const { return m_Facets[COMPONENT_POSITION]; }
      virtual GFacetList& Positions() { return m_Facets[COMPONENT_POSITION]; }
      virtual const GFacetList& Normals() const { return m_Facets[COMPONENT_NORMAL]; }
      virtual GFacetList& Normals() { return m_Facets[COMPONENT_NORMAL]; }
      virtual const GFacetList& Colors() const { return m_Facets[COMPONENT_COLOR]; }
      virtual GFacetList& Colors() { return m_Facets[COMPONENT_COLOR]; }
      virtual const GFacetList& UVCoords(UINT32 in_Texture) const
      {
         if(in_Texture > g_MaxTextureCoordinates)
            in_Texture = 0;
         return m_Facets[COMPONENT_UV + in_Texture];
      }
      virtual GFacetList& UVCoords(UINT32 in_Texture)
      {
         if(in_Texture > g_MaxTextureCoordinates)
            in_Texture = 0;
         return m_Facets[COMPONENT_UV + in_Texture];
      }

   private:
      GFacetGroupState m_State;
      GFacetList m_Facets[COMPONENT_COUNT];
      UINT32 m_UsePositionIndices;
   };

   GFacetGroupComplex::GFacetGroupComplex()
   {
      for(UINT32 i = 0; i < ARRAYSIZE(m_Facets); ++i)
         m_Facets[i].Type(FACETS_TRIANGLE, true);
      m_UsePositionIndices = 0;
   }

   GFacetGroupComplex::GFacetGroupComplex(const GFacetGroupComplex& in_Group)
   {
      *this = in_Group;
   }

   GFacetGroupComplex& GFacetGroupComplex::operator=(const GFacetGroupComplex& in_Group)
   {
      m_State = in_Group.m_State;
      for(UINT32 i = 0; i < ARRAYSIZE(m_Facets); ++i)
         m_Facets[i] = in_Group.m_Facets[i];
      m_UsePositionIndices = in_Group.m_UsePositionIndices;
      return *this;
   }

   GFacetGroupComplex::~GFacetGroupComplex()
   {
   }

   GMesh::GMesh() : GFX::GMesh(TYPE_MESH)
   {
      Prepared(false);
      m_VertexBuffer = NULL;
      m_IndexBuffer = NULL;
      m_Stride = 0;
      m_Format = D3DFVF_XYZ;
   }
   const GShape& GMesh::Shape() const { return m_Shape; }
   GShape& GMesh::Shape()
   {
      Prepared(false);
      return m_Shape;
   }
   UINT32 GMesh::NbFacetGroups() const { return static_cast<UINT32>(m_Groups.size()); }
   void GMesh::NbFacetGroups(UINT32 in_Count)
   {
      Prepared(false);
      m_Groups.resize(in_Count);
   }
   const GFX::GFacetGroup& GMesh::FacetGroup(UINT32 in_Index) const
   {
      if(in_Index >= m_Groups.size())
         in_Index = 0;
      return m_Groups[in_Index];
   }
   GFX::GFacetGroup& GMesh::FacetGroup(UINT32 in_Index)
   {
      Prepared(false);
      if(in_Index >= m_Groups.size())
         in_Index = 0;
      return m_Groups[in_Index];
   }
   void GMesh::Render(GRenderContext* in_Context)
   {
      if(!IsPrepared())
         PrepareBuffer(D3DUSAGE_WRITEONLY, D3DPOOL_MANAGED);
      if(!m_VertexBuffer)
         return;
      in_Context->m_FVF = m_Format;
      g_Info.m_RenderDevice->SetFVF(in_Context->m_FVF);
      MaterialManager()->Context(in_Context);
      g_Info.m_RenderDevice->SetStreamSource(0, m_VertexBuffer, 0, m_Stride);
      g_Info.m_RenderDevice->SetIndices(m_IndexBuffer);
      const UINT32 l_Passes = MaterialManager()->NbPasses();
      for(UINT32 l_Pass = 0; l_Pass < l_Passes; ++l_Pass)
      {
         MaterialManager()->Apply(l_Pass);
         UINT32 l_Draw = 0;
         for(UINT32 i = 0; i < m_Groups.size(); ++i)
         {
            GFacetGroup& l_Group = m_Groups[i];
            if(l_Group.Visibility().Value() != 0.f)
            {
               l_Group.ApplyOverrides();
               for(UINT32 j = 0; j < l_Group.DrawCount(); ++j, ++l_Draw)
                  m_Draws[l_Draw].Render();
            }
            else
            {
               l_Draw += l_Group.DrawCount();
            }
         }
      }
   }
   bool GMesh::PrepareBuffer(DWORD in_Usage, D3DPOOL in_Pool)
   {
      m_Draws.clear();
      SAFE_RELEASE(m_VertexBuffer);
      SAFE_RELEASE(m_IndexBuffer);
      if(!m_Groups.size() || !m_Shape.NbPositions())
         return true;

      UINT32 l_NormalOffset = 0;
      UINT32 l_UVOffset = 0;
      UINT32 l_ColorOffset = 0;
      m_Stride = sizeof(GVector3D<REAL32>);
      m_Format = D3DFVF_XYZ;
      if(m_Shape.NbNormals())
      {
         l_NormalOffset = m_Stride;
         m_Stride += sizeof(GVector3D<REAL32>);
         m_Format |= D3DFVF_NORMAL;
      }
      if(m_Shape.NbColors() > 0)
      {
         l_ColorOffset = m_Stride;
         m_Stride += sizeof(DWORD);
         m_Format |= D3DFVF_DIFFUSE;
      }
      if(m_Shape.NbTxtrs())
      {
         l_UVOffset = m_Stride;
         if(m_Shape.NbTxtrs() < g_MaxTextureCoordinates)
            m_Stride += m_Shape.NbTxtrs() * sizeof(GVector2D<REAL32>);
         else
            m_Stride += g_MaxTextureCoordinates * sizeof(GVector2D<REAL32>);
         switch(m_Shape.NbTxtrs())
         {
         case 1: m_Format |= D3DFVF_TEX1; break;
         case 2: m_Format |= D3DFVF_TEX2; break;
         case 3: m_Format |= D3DFVF_TEX3; break;
         case 4: m_Format |= D3DFVF_TEX4; break;
         case 5: m_Format |= D3DFVF_TEX5; break;
         case 6: m_Format |= D3DFVF_TEX6; break;
         case 7: m_Format |= D3DFVF_TEX7; break;
         default: m_Format |= D3DFVF_TEX8; break;
         }
      }
      if(g_Info.m_RenderDevice->CreateVertexBuffer(m_Shape.NbPositions() * m_Stride, in_Usage, m_Format,
                                                    in_Pool, &m_VertexBuffer, NULL) != D3D_OK)
      {
         m_VertexBuffer = NULL;
         return false;
      }
      UINT8* l_Vertices;
      if(m_VertexBuffer->Lock(0, 0, reinterpret_cast<void**>(&l_Vertices), D3DLOCK_NOSYSLOCK) != D3D_OK)
      {
         SAFE_RELEASE(m_VertexBuffer);
         return false;
      }
      for(UINT32 i = 0; i < m_Shape.NbPositions(); ++i, l_Vertices += m_Stride)
      {
         *reinterpret_cast<GVector3D<REAL32>*>(l_Vertices) = m_Shape.Position(i);
         if(l_NormalOffset)
            *reinterpret_cast<GVector3D<REAL32>*>(l_Vertices + l_NormalOffset) = m_Shape.Normal(i);
         if(l_ColorOffset > 0)
         {
            const GColorRGBInt l_Color = m_Shape.Color(i);
            *reinterpret_cast<DWORD*>(l_Vertices + l_ColorOffset) =
               D3DCOLOR_ARGB(l_Color.A, l_Color.R, l_Color.G, l_Color.B);
         }
         if(l_UVOffset > 0)
         {
            for(UINT32 j = 0; j < min(m_Shape.NbTxtrs(), g_MaxTextureCoordinates); ++j)
               reinterpret_cast<GVector2D<REAL32>*>(l_Vertices + l_UVOffset)[j] =
                  m_Shape.UVCoord(j, i);
         }
      }
      m_VertexBuffer->Unlock();
      m_Draws.reserve(m_Groups.size());
      const UINT32 l_Limit = DeviceCaps().MaxPrimitiveCount;
      if(m_Shape.NbPositions() <= USHRT_MAX)
      {
         vector<UINT16> l_Indices;
         l_Indices.reserve(3 * m_Shape.NbPositions());
         UINT32 l_IndexStart = 0;
         for(UINT32 i = 0; i < m_Groups.size(); ++i)
         {
            GIndexedDraw l_Draw = {};
            m_Groups[i].DrawCount(0);
            const GFacetList& l_Facets = m_Groups[i].Facets();
            l_Draw.m_Type = PrimitiveType(l_Facets.Type());
            if(l_Draw.m_Type == D3DPT_FORCE_DWORD)
               continue;

            const UINT32 l_FacetCount = FacetCount(l_Facets);
            if(l_Facets.Indexed())
            {
               if(!l_FacetCount)
                  continue;

               l_Draw.m_MinVertex = m_Shape.NbPositions();
               l_Draw.m_NumVertices = 0;
               l_Indices.resize(l_IndexStart + l_FacetCount);
               for(UINT32 j = 0; j < l_Facets.NbIndexes(); ++j)
               {
                  l_Indices[l_IndexStart + j] = static_cast<UINT16>(l_Facets.Index(j));
                  if(l_Indices[l_IndexStart + j] < l_Draw.m_MinVertex)
                     l_Draw.m_MinVertex = l_Indices[l_IndexStart + j];
                  if(l_Indices[l_IndexStart + j] > l_Draw.m_NumVertices)
                     l_Draw.m_NumVertices = l_Indices[l_IndexStart + j];
               }
               l_Draw.m_NumVertices += 1 - l_Draw.m_MinVertex;
               UINT32 l_Count = l_Facets.NbIndexes();
               const EFacetListType l_Type = l_Facets.Type();
               if(l_Count < l_Limit)
               {
                  l_Draw.m_BaseVertex = 0;
                  l_Draw.m_Start = l_IndexStart;
                  UINT32 l_PrimitiveCount = 0;
                  switch(l_Type)
                  {
                  case FACETS_LINE:
                     l_PrimitiveCount = l_Count / 2;
                     break;
                  case FACETS_LINE_STRIP:
                     l_PrimitiveCount = l_Count > 1 ? l_Count - 1 : 0;
                     break;
                  case FACETS_TRIANGLE:
                     l_PrimitiveCount = l_Count / 3;
                     break;
                  case FACETS_TRIANGLE_STRIP:
                  case FACETS_TRIANGLE_FAN:
                     l_PrimitiveCount = l_Count > 2 ? l_Count - 2 : 0;
                     break;
                  }
                  l_Draw.m_PrimitiveCount = l_PrimitiveCount;
                  m_Draws.push_back(l_Draw);
                  m_Groups[i].DrawCount(1);
               }
               else
               {
                  UINT32 l_Offset = 0;
                  if(l_Type == FACETS_TRIANGLE || l_Type == FACETS_LINE)
                  {
                     const UINT32 l_FacetSize = l_Type == FACETS_TRIANGLE ? 3 : 2;
                     do
                     {
                        l_Draw.m_BaseVertex = 0;
                        l_Draw.m_Start = l_IndexStart + l_Offset;
                        l_Draw.m_PrimitiveCount = min(l_Count, l_Limit) / l_FacetSize;
                        l_Offset += l_Draw.m_PrimitiveCount * l_FacetSize;
                        l_Count -= l_Draw.m_PrimitiveCount * l_FacetSize;
                        m_Draws.push_back(l_Draw);
                        m_Groups[i].DrawCount(m_Groups[i].DrawCount() + 1);
                     }
                     while(l_Count);
                  }
                  else if(l_Type == FACETS_TRIANGLE_STRIP || l_Type == FACETS_LINE_STRIP)
                  {
                     do
                     {
                        l_Draw.m_BaseVertex = 0;
                        l_Draw.m_Start = l_IndexStart + l_Offset;
                        l_Draw.m_PrimitiveCount = l_Count - 1;
                        // BUG: Subtracting count - 1 leaves one index. The next iteration never advances.
                        if(l_Count > l_Limit)
                           l_Draw.m_PrimitiveCount = l_Count - 1;
                        l_Offset += l_Draw.m_PrimitiveCount;
                        l_Count -= l_Draw.m_PrimitiveCount;
                        m_Draws.push_back(l_Draw);
                        m_Groups[i].DrawCount(m_Groups[i].DrawCount() + 1);
                     }
                     while(l_Count);
                  }
                  else if(l_Type == FACETS_TRIANGLE_FAN)
                  {
                     do
                     {
                        l_Draw.m_BaseVertex = 0;
                        l_Draw.m_Start = l_IndexStart + l_Offset;
                        l_Draw.m_PrimitiveCount = l_Count - l_Offset - 2;
                        if(l_Count - l_Offset > l_Limit)
                        {
                           l_Draw.m_PrimitiveCount = l_Limit - 2;
                           l_Indices.insert(l_Indices.begin() + l_IndexStart + l_Limit, l_Indices[l_IndexStart]);
                           ++l_Count;
                        }
                        // BUG: The fan advances the offset without reducing l_Count.
                        l_Offset += l_Draw.m_PrimitiveCount + 1;
                        m_Draws.push_back(l_Draw);
                        m_Groups[i].DrawCount(m_Groups[i].DrawCount() + 1);
                     }
                     while(l_Count);
                  }
               }
               l_IndexStart = static_cast<UINT32>(l_Indices.size());
            }
            else if(l_FacetCount)
            {
               l_Draw.m_BaseVertex = -1;
               UINT32 l_Count = l_FacetCount;
               UINT32 l_Offset = 0;
               do
               {
                  l_Draw.m_Start = l_Facets.Start() + l_Offset;
                  UINT32 l_Points = min(l_Count, l_Limit);
                  UINT32 l_PrimitiveCount = 0;
                  switch(l_Facets.Type())
                  {
                  case FACETS_LINE:
                     l_PrimitiveCount = l_Points / 2;
                     l_Points = 2 * l_PrimitiveCount;
                     break;
                  case FACETS_LINE_STRIP:
                     l_PrimitiveCount = l_Points > 1 ? l_Points - 1 : 0;
                     break;
                  case FACETS_TRIANGLE:
                     l_PrimitiveCount = l_Points / 3;
                     l_Points = 3 * l_PrimitiveCount;
                     break;
                  case FACETS_TRIANGLE_STRIP:
                  case FACETS_TRIANGLE_FAN:
                     l_PrimitiveCount = l_Points > 2 ? l_Points - 2 : 0;
                     break;
                  }
                  l_Offset += l_Points;
                  l_Draw.m_PrimitiveCount = l_PrimitiveCount;
                  l_Count -= l_Points;
                  m_Draws.push_back(l_Draw);
                  m_Groups[i].DrawCount(m_Groups[i].DrawCount() + 1);
               }
               while(l_Count);
            }
         }
         if(l_Indices.size())
         {
            const UINT32 l_IndexBytes = static_cast<UINT32>(l_Indices.size() * sizeof(UINT16));
            if(g_Info.m_RenderDevice->CreateIndexBuffer(l_IndexBytes, in_Usage, D3DFMT_INDEX16, in_Pool,
                                                        &m_IndexBuffer, NULL) != D3D_OK)
            {
               SAFE_RELEASE(m_VertexBuffer);
               return false;
            }
            void* l_IndexData = NULL;
            if(m_IndexBuffer->Lock(0, 0, &l_IndexData, D3DLOCK_NOSYSLOCK) != D3D_OK)
            {
               SAFE_RELEASE(m_VertexBuffer);
               SAFE_RELEASE(m_IndexBuffer);
               return false;
            }
            memcpy(l_IndexData, &l_Indices[0], l_IndexBytes);
            m_IndexBuffer->Unlock();
         }
      }
      else
      {
         SAFE_RELEASE(m_VertexBuffer);
         SAFE_RELEASE(m_IndexBuffer);
         return false;
      }
      Prepared(true);
      return true;
   }
   GMesh::~GMesh()
   {
      SAFE_RELEASE(m_VertexBuffer);
      SAFE_RELEASE(m_IndexBuffer);
   }
   void GMesh::PrepareInternal(CGFX_Obj_Itf*) { PrepareBuffer(D3DUSAGE_WRITEONLY, D3DPOOL_MANAGED); }

   class GMeshComplex : public GFX::GMeshComplex
   {
   public:
      GMeshComplex() : GFX::GMeshComplex(TYPE_MESH_COMPLEX)
      {
         Prepared(false);
         m_VertexBuffer = NULL;
         m_Stride = 0;
         m_DrawCount = 0;
         m_Draws = NULL;
         m_Format = D3DFVF_XYZ;
      }
      virtual const GShape& Shape() const { return m_Shape; }
      virtual GShape& Shape()
      {
         Prepared(false);
         return m_Shape;
      }
      virtual UINT32 NbFacetGroups() const { return static_cast<UINT32>(m_Groups.size()); }
      virtual void NbFacetGroups(UINT32 in_Count)
      {
         Prepared(false);
         m_Groups.resize(in_Count);
      }
      virtual const GFX::GFacetGroup& FacetGroup(UINT32 in_Index) const
      {
         if(in_Index >= m_Groups.size())
            in_Index = 0;
         return m_Groups[in_Index];
      }
      virtual GFX::GFacetGroup& FacetGroup(UINT32 in_Index)
      {
         Prepared(false);
         if(in_Index >= m_Groups.size())
            in_Index = 0;
         return m_Groups[in_Index];
      }
      virtual const GFX::GFacetGroupComplex& FacetGroupComplex(UINT32 in_Index) const
      {
         if(in_Index >= m_Groups.size())
            in_Index = 0;
         return m_Groups[in_Index];
      }
      virtual GFX::GFacetGroupComplex& FacetGroupComplex(UINT32 in_Index)
      {
         Prepared(false);
         if(in_Index >= m_Groups.size())
            in_Index = 0;
         return m_Groups[in_Index];
      }
      virtual void Render(GRenderContext* in_Context)
      {
         if(!IsPrepared())
            PrepareBuffer();
         if(!m_VertexBuffer)
            return;
         in_Context->m_FVF = m_Format;
         g_Info.m_RenderDevice->SetFVF(in_Context->m_FVF);
         MaterialManager()->Context(in_Context);
         g_Info.m_RenderDevice->SetStreamSource(0, m_VertexBuffer, 0, m_Stride);
         const UINT32 l_Passes = MaterialManager()->NbPasses();
         for(UINT32 l_Pass = 0; l_Pass < l_Passes; ++l_Pass)
         {
            MaterialManager()->Apply(l_Pass);
            for(UINT32 i = 0; i < m_DrawCount; ++i)
            {
               if(m_Draws[i].m_PrimitiveCount > 0 && m_Groups[i].Visibility().Value() != 0.f)
               {
                  m_Groups[i].ApplyOverrides();
                  g_Info.m_RenderDevice->DrawPrimitive(m_Draws[i].m_Type, m_Draws[i].m_Start, m_Draws[i].m_PrimitiveCount);
                  if(i + 1 < m_Groups.size() && m_Groups[i].NbOverrides())
                     MaterialManager()->Apply(l_Pass);
               }
            }
         }
      }

   protected:
      ~GMeshComplex()
      {
         SAFE_DELETE_ARRAY(m_Draws);
         SAFE_RELEASE(m_VertexBuffer);
      }
      virtual void PrepareInternal(CGFX_Obj_Itf*) { PrepareBuffer(); }

   private:
      bool PrepareBuffer()
      {
         if(!m_Groups.size())
         {
            SAFE_RELEASE(m_VertexBuffer);
            SAFE_DELETE_ARRAY(m_Draws);
            return true;
         }
         m_Stride = sizeof(GVector3D<REAL32>);
         m_Format = D3DFVF_XYZ;
         UINT32 l_NormalOffset = 0;
         UINT32 l_UVOffset = 0;
         UINT32 l_ColorOffset = 0;
         if(m_Shape.NbNormals())
         {
            l_NormalOffset = m_Stride;
            m_Stride += sizeof(GVector3D<REAL32>);
            m_Format |= D3DFVF_NORMAL;
         }
         if(m_Shape.NbColors() > 0)
         {
            l_ColorOffset = m_Stride;
            m_Stride += sizeof(DWORD);
            m_Format |= D3DFVF_DIFFUSE;
         }
         if(m_Shape.NbTxtrs() > 0)
         {
            l_UVOffset = m_Stride;
            if(m_Shape.NbTxtrs() < g_MaxTextureCoordinates)
               m_Stride += m_Shape.NbTxtrs() * sizeof(GVector2D<REAL32>);
            else
               m_Stride += g_MaxTextureCoordinates * sizeof(GVector2D<REAL32>);
            switch(m_Shape.NbTxtrs())
            {
            case 1: m_Format |= D3DFVF_TEX1; break;
            case 2: m_Format |= D3DFVF_TEX2; break;
            case 3: m_Format |= D3DFVF_TEX3; break;
            case 4: m_Format |= D3DFVF_TEX4; break;
            case 5: m_Format |= D3DFVF_TEX5; break;
            case 6: m_Format |= D3DFVF_TEX6; break;
            case 7: m_Format |= D3DFVF_TEX7; break;
            default: m_Format |= D3DFVF_TEX8; break;
            }
         }
         SAFE_DELETE_ARRAY(m_Draws);
         m_Draws = new GDraw[m_Groups.size()];
         m_DrawCount = static_cast<UINT32>(m_Groups.size());
         UINT32 l_VertexCount = 0;
         for(UINT32 i = 0; i < m_DrawCount; ++i)
            l_VertexCount += m_Groups[i].NbIndexes();
         SAFE_RELEASE(m_VertexBuffer);
         if(!l_VertexCount)
            return true;
         if(g_Info.m_RenderDevice->CreateVertexBuffer(l_VertexCount * m_Stride, D3DUSAGE_WRITEONLY, m_Format,
                                                       D3DPOOL_MANAGED, &m_VertexBuffer, NULL) != D3D_OK)
         {
            m_VertexBuffer = NULL;
            return false;
         }
         UINT8* l_VertexData;
         if(m_VertexBuffer->Lock(0, 0, reinterpret_cast<void**>(&l_VertexData), D3DLOCK_NOSYSLOCK) != D3D_OK)
            return false;

         UINT32 l_StartVertex = 0;
         for(UINT32 i = 0; i < m_DrawCount; ++i)
         {
            const GDraw l_EmptyDraw = {};
            m_Draws[i] = l_EmptyDraw;

            D3DPRIMITIVETYPE l_Type;
            switch(m_Groups[i].Positions().Type())
            {
            case FACETS_LINE:           l_Type = D3DPT_LINELIST; break;
            case FACETS_LINE_STRIP:     l_Type = D3DPT_LINESTRIP; break;
            case FACETS_TRIANGLE:       l_Type = D3DPT_TRIANGLELIST; break;
            case FACETS_TRIANGLE_STRIP: l_Type = D3DPT_TRIANGLESTRIP; break;
            case FACETS_TRIANGLE_FAN:   l_Type = D3DPT_TRIANGLEFAN; break;
            default: continue;
            }

            m_Draws[i].m_Type = l_Type;
            m_Draws[i].m_Start = l_StartVertex;
            m_Draws[i].m_PrimitiveCount = PrimitiveCount(m_Groups[i].Positions());
            UINT8* l_Vertex = l_VertexData + l_StartVertex * m_Stride;
            for(UINT32 j = 0; j < m_Groups[i].NbIndexes(); ++j, l_Vertex += m_Stride)
            {
               *reinterpret_cast<GVector3D<REAL32>*>(l_Vertex) =
                  m_Shape.Position(m_Groups[i].IndexPosition(j));
               if(l_NormalOffset > 0)
                  *reinterpret_cast<GVector3D<REAL32>*>(l_Vertex + l_NormalOffset) =
                     m_Shape.Normal(m_Groups[i].IndexNormal(j));
               if(l_ColorOffset > 0)
               {
                  const GColorRGBInt l_Color = m_Shape.Color(m_Groups[i].IndexColor(j));
                  *reinterpret_cast<DWORD*>(l_Vertex + l_ColorOffset) =
                     D3DCOLOR_ARGB(l_Color.A, l_Color.R, l_Color.G, l_Color.B);
               }
               if(l_UVOffset > 0)
               {
                  // BUG: The stride allows at most eight UV pairs, but this loop writes every set.
                  for(UINT32 k = 0; k < m_Shape.NbTxtrs(); ++k)
                     reinterpret_cast<GVector2D<REAL32>*>(l_Vertex + l_UVOffset)[k] =
                        m_Shape.UVCoord(k, m_Groups[i].IndexUVCoord(k, j));
               }
            }
            l_StartVertex += m_Groups[i].NbIndexes();
         }
         m_VertexBuffer->Unlock();
         Prepared(true);
         return true;
      }

      IDirect3DVertexBuffer9* m_VertexBuffer;
      DWORD m_Format;
      UINT32 m_Stride;
      UINT32 m_DrawCount;
      GDraw* m_Draws;
      GShape m_Shape;
      vector<GFacetGroupComplex> m_Groups;
   };

   static_assert(sizeof(GFacetGroup) == 0x2c, "GDX facet group layout");
   static_assert(sizeof(GFacetGroupComplex) == 0xdc, "GDX complex facet group layout");
   static_assert(sizeof(GMesh) == 0xb4, "GDX mesh layout");
   static_assert(sizeof(GMeshComplex) == 0xa8, "GDX complex mesh layout");

   GFX::GMesh* CreateMesh() { return new GMesh; }
   GFX::GMeshComplex* CreateMeshComplex() { return new GMeshComplex; }
}
