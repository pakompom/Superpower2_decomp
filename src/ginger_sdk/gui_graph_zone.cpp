#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_helper_itf.h"
#include "../includes/GFX/golem_gfx_material_itf.h"
#include "../includes/GFX/golem_gfx_mesh_itf.h"
#include "../includes/GFX/golem_gfx_transform_2d_itf.h"

namespace SDK
{
namespace GUI
{
   namespace
   {
      template<typename T>
      vector<T> SinglePointVector(const T& in_Value)
      {
         vector<T> l_Values;
         l_Values.push_back(in_Value);
         return l_Values;
      }
   }

   const GString GGraphZone::TypeName(L"g_def_graph");

   GGraphZone::GGraphZone()
      : m_GraphType(GRAPH_DISCRETE), m_XInterval(10), m_XRange(11), m_YRange(11),
        m_YMax(100), m_XMin(0), m_YMin(0), m_XShowAxis(true), m_YShowAxis(false),
        m_XAxisSpecialEffect(true), m_YAutoScaleMax(false), m_YAutoScaleMin(false),
        m_XBandsGap(1), m_NbFacetLists(0), m_FontName(DEFAULT_FONT_NAME),
        m_FontColorNormal(255, 255, 255, 255), m_AxisColor(255, 255, 255, 255), m_FontSize(10)
   {
      m_Values.clear();
   }

   GGraphZone::~GGraphZone()
   {
   }

   GBaseObject* GGraphZone::New()
   {
      return new GGraphZone;
   }

   bool GGraphZone::OnCreate()
   {
      if(!GFrame::OnCreate())
         return false;

      ColorNormal(GColorRGBInt(0, 0, 0, 255));
      m_GraphModel = g_Joshua.Renderer()->Create_Model();
      m_XAxisModel = g_Joshua.Renderer()->Create_Model();
      m_YAxisModel = g_Joshua.Renderer()->Create_Model();
      m_GraphMesh = g_Joshua.Renderer()->CreateMesh();
      m_XAxisMesh = g_Joshua.Renderer()->CreateMesh();
      m_YAxisMesh = g_Joshua.Renderer()->CreateMesh();

      m_GraphMaterial = g_Joshua.Renderer()->Helper()->CreateCompleteMaterial(GFX::VSTYPE_DEF_NO_LIGHT);
      m_XAxisMaterial = g_Joshua.GUIManager()->Scene()->DefaultMaterial();
      m_YAxisMaterial = g_Joshua.GUIManager()->Scene()->DefaultMaterial();
      m_GraphMaterial->RenderStates(0)->Value(GFX::RSTATE_CULL_MODE) = GFX::CULL_NONE;
      m_GraphModel->Set_Primitive(m_GraphMesh);
      m_XAxisModel->Set_Primitive(m_XAxisMesh);
      m_YAxisModel->Set_Primitive(m_YAxisMesh);
      m_GraphModel->Set_Material(m_GraphMaterial);
      m_XAxisModel->Set_Material(m_XAxisMaterial);
      m_YAxisModel->Set_Material(m_YAxisMaterial);

      m_pGraphTransform = g_Joshua.Renderer()->Create_Transform_2D();
      m_pGraphTransform->Position().X = 0.f;
      m_pGraphTransform->Position().Y = 0.f;
      m_pGraphTransform->Size().X = static_cast<REAL32>(Width());
      m_pGraphTransform->Size().Y = static_cast<REAL32>(Height());
      m_GraphModel->Set_Transform(m_pGraphTransform);
      m_XAxisModel->Set_Transform(m_pGraphTransform);
      m_YAxisModel->Set_Transform(m_pGraphTransform);

      m_XAxisMesh->NbFacetGroups(1);
      m_YAxisMesh->NbFacetGroups(1);
      m_YAxisModel->Visibility() = static_cast<REAL32>(m_YShowAxis);
      m_XAxisModel->Visibility() = static_cast<REAL32>(m_XShowAxis);
      m_YAxisMesh->FacetGroup(0).Facets().Type(Geometry::FACETS_LINE, false);
      m_XAxisMesh->FacetGroup(0).Facets().Type(Geometry::FACETS_LINE, false);
      m_YAxisMesh->Shape().NbPositions(2);
      m_YAxisMesh->Shape().NbColors(2);
      m_YAxisMesh->FacetGroup(0).Facets().Start() = 0;
      m_YAxisMesh->FacetGroup(0).Facets().Count() = 2;

      m_pModel->Add_Child(m_GraphModel);
      m_pModel->Add_Child(m_XAxisModel);
      m_pModel->Add_Child(m_YAxisModel);
      m_GraphModel->Release();
      m_pGraphTransform->Release();
      m_GraphMesh->Release();
      return true;
   }

   void GGraphZone::OnResize()
   {
      m_pGraphTransform->Size().X = static_cast<REAL32>(Width());
      m_pGraphTransform->Size().Y = static_cast<REAL32>(Height());
   }

   void GGraphZone::GraphType(EGraphType in_Type)
   {
      if(m_Values.empty())
         m_GraphType = in_Type;
   }

   void GGraphZone::XMin(INT32 in_iMin)
   {
      if(m_Values.empty())
         m_XMin = in_iMin;
   }

   void GGraphZone::XRange(UINT32 in_iRange)
   {
      if(m_Values.empty())
         m_XRange = in_iRange;
   }

   void GGraphZone::XInterval(UINT32 in_iInterval)
   {
      if(m_Values.empty())
         m_XInterval = in_iInterval;
   }

   void GGraphZone::XAxisSpecialEffect(bool in_bEnabled)
   {
      if(m_Values.empty())
         m_XAxisSpecialEffect = in_bEnabled;
   }

   void GGraphZone::XBandsGap(UINT32 in_iGap)
   {
      m_XBandsGap = in_iGap;
      Refresh();
   }

   void GGraphZone::XShowAxis(bool in_bShow)
   {
      m_XShowAxis = in_bShow;
      m_XAxisModel->Visibility() = static_cast<REAL32>(in_bShow);
      Refresh();
   }

   void GGraphZone::YShowAxis(bool in_bShow)
   {
      m_YShowAxis = in_bShow;
      m_YAxisModel->Visibility() = static_cast<REAL32>(in_bShow);
      Refresh();
   }

   void GGraphZone::YMin(INT32 in_iMin)
   {
      m_YMin = in_iMin;
      m_YAutoScaleMin = false;
      Refresh();
   }

   void GGraphZone::YMax(INT32 in_iMax)
   {
      m_YMax = in_iMax;
      m_YAutoScaleMax = false;
      if(!m_Values.empty())
         Refresh();
   }

   void GGraphZone::YRange(UINT32 in_iRange)
   {
      m_YRange = in_iRange;
      Refresh();
   }

   void GGraphZone::YAutoScaleMax(bool in_bEnabled)
   {
      m_YAutoScaleMax = in_bEnabled;
      if(!m_Values.empty())
         Refresh();
   }

   void GGraphZone::YAutoScaleMin(bool in_bEnabled)
   {
      m_YAutoScaleMin = in_bEnabled;
      if(!m_Values.empty())
         Refresh();
   }

   void GGraphZone::AxisColor(const GColorRGBInt& in_Color)
   {
      m_AxisColor = in_Color;
      m_YAxisMesh->Shape().Color(0) = m_AxisColor;
      Refresh();
   }

   void GGraphZone::Font(GString in_sFont, UINT32 in_iSize, const GColorRGBInt& in_Color)
   {
      m_FontName = in_sFont;
      m_FontSize = in_iSize;
      m_FontColorNormal = in_Color;
      Refresh();
   }

   GGraphZone::PointVector GGraphZone::GraphPointVector(const vector<INT32>& in_Y, const ColorVector& in_Color)
   {
      PointVector l_Points;
      for(UINT32 i = 0; i < in_Y.size(); ++i)
         l_Points.push_back(GGraphPoint(in_Y[i], in_Color[i]));
      return l_Points;
   }

   void GGraphZone::Point(INT32 in_X, vector<INT32> in_Y, ColorVector in_Color)
   {
      if(in_X < m_XMin)
         return;
      const UINT32 l_iOffset = in_X - m_XMin;
      if(l_iOffset > m_XInterval * m_XRange)
         return;

      UINT32 l_iIndex = 0;
      while(l_iOffset > l_iIndex * m_XInterval)
         ++l_iIndex;
      if(l_iOffset != l_iIndex * m_XInterval &&
         abs(static_cast<INT32>(l_iOffset - (l_iIndex - 1) * m_XInterval)) <
         abs(static_cast<INT32>(l_iOffset - l_iIndex * m_XInterval)))
         --l_iIndex;

      const PointVector l_Points = GraphPointVector(in_Y, in_Color);
      m_LastColor = in_Color;
      if(m_Values.size() < l_iIndex)
      {
         for(UINT32 i = 0; i < l_iIndex; ++i)
            m_Values.push_back(l_Points);
      }
      else
      {
         // BUG: An index equal to the current size dereferences end().
         GraphDataList::iterator l_It = m_Values.begin();
         while(l_iIndex--)
            ++l_It;
         *l_It = l_Points;
      }
      Refresh();
   }

   void GGraphZone::Point(INT32 in_X, INT32 in_Y, const GColorRGBInt& in_Color)
   {
      Point(in_X, SinglePointVector(in_Y), SinglePointVector(in_Color));
   }

   void GGraphZone::Point(INT32 in_X, vector<INT32> in_Y)
   {
      if(!m_Values.empty())
         Point(in_X, in_Y, m_LastColor);
   }

   void GGraphZone::Point(INT32 in_X, INT32 in_Y)
   {
      Point(in_X, SinglePointVector(in_Y));
   }

   void GGraphZone::AddPoint(vector<INT32> in_Y, ColorVector in_Color)
   {
      if(in_Y.size() == 0)
         return;
      if(m_Values.size() >= m_XRange)
      {
         m_Values.pop_front();
         m_XMin += m_XInterval;
      }

      if(!m_Values.empty())
      {
         const PointVector l_FirstGroup = m_Values.front();
         while(in_Y.size() < l_FirstGroup.size())
         {
            in_Y.push_back(0);
            in_Color.push_back(GColorRGBInt(0, 0, 0, 255));
         }
      }
      m_LastColor = in_Color;
      m_Values.push_back(GraphPointVector(in_Y, in_Color));
      Refresh();
   }

   void GGraphZone::AddPoint(INT32 in_Y, const GColorRGBInt& in_Color)
   {
      AddPoint(SinglePointVector(in_Y), SinglePointVector(in_Color));
   }

   void GGraphZone::AddPoint(vector<INT32> in_Y)
   {
      if(!m_Values.empty())
         AddPoint(in_Y, m_LastColor);
   }

   void GGraphZone::AddPoint(INT32 in_Y)
   {
      AddPoint(SinglePointVector(in_Y));
   }

   void GGraphZone::Clear()
   {
      m_Values.clear();
      Refresh();
   }

   void GGraphZone::Refresh()
   {
      REAL32 l_fMax = -(numeric_limits<REAL32>::infinity)();
      REAL32 l_fMin = (numeric_limits<REAL32>::infinity)();
      if(m_Values.empty())
      {
         if(m_NbFacetLists)
         {
            m_NbFacetLists = 0;
            m_GraphMesh->NbFacetGroups(0);
         }
         m_GraphMesh->Shape().NbPositions(0);
         m_GraphMesh->Shape().NbColors(0);
         return;
      }

      if(m_YAutoScaleMax || m_YAutoScaleMin)
      {
         for(GraphDataList::const_iterator l_Sample = m_Values.begin(); l_Sample != m_Values.end(); ++l_Sample)
         {
            for(PointVector::const_iterator l_Point = l_Sample->begin(); l_Point != l_Sample->end(); ++l_Point)
            {
               const REAL32 l_fValue = static_cast<REAL32>(l_Point->Y);
               if(l_fValue > l_fMax)
                  l_fMax = l_fValue;
               if(l_fValue < l_fMin)
                  l_fMin = l_fValue;
            }
         }
         const REAL32 l_fMargin = (l_fMax - l_fMin) / 10.0;
         l_fMax += l_fMargin;
         if((l_fMin > 0.f && l_fMin - l_fMargin > 0.f) || (l_fMin < 0.f && l_fMin - l_fMargin < 0.f))
            l_fMin -= l_fMargin;
      }
      if(!m_YAutoScaleMax)
         l_fMax = static_cast<REAL32>(m_YMax);
      if(!m_YAutoScaleMin)
         l_fMin = static_cast<REAL32>(m_YMin);

      const REAL32 l_fOrigin = l_fMin > 0.f ? l_fMin : (l_fMax < 0.f ? l_fMax : 0.f);
      const REAL64 l_fRange = static_cast<REAL64>(l_fMax) - l_fMin;
      const REAL32 l_fOriginOffset = l_fOrigin - l_fMin;
      const REAL32 l_fBaseline = 1.0 - l_fOriginOffset / l_fRange;
      const REAL32 l_fPixel = 1.0 / Height();
      if(m_XShowAxis && (m_GraphType == GRAPH_CONTINUE || !m_XAxisSpecialEffect))
      {
         m_XAxisMesh->Shape().NbColors(2);
         m_XAxisMesh->Shape().Color(0) = m_XAxisMesh->Shape().Color(1) = m_AxisColor;
         m_XAxisMesh->Shape().NbPositions(2);
         m_XAxisMesh->Shape().Position(0).x = 0.f;
         m_XAxisMesh->Shape().Position(1).x = 1.f;
         m_XAxisMesh->Shape().Position(0).y = m_XAxisMesh->Shape().Position(1).y = l_fBaseline - l_fPixel;
         m_XAxisMesh->Shape().Position(0).z = m_XAxisMesh->Shape().Position(1).z = 0.f;
         m_XAxisMesh->FacetGroup(0).Facets().Start() = 0;
         m_XAxisMesh->FacetGroup(0).Facets().Count() = 2;
      }
      if(m_YShowAxis)
      {
         const REAL32 l_fX = m_XMin > 0 ? 0.f : -static_cast<REAL32>(m_XMin) / (m_XRange - 1);
         m_YAxisMesh->Shape().Position(0).x = m_YAxisMesh->Shape().Position(1).x = l_fX;
         m_YAxisMesh->Shape().Position(0).z = m_YAxisMesh->Shape().Position(1).z = 0.f;
         m_YAxisMesh->Shape().Position(0).y = 0.f;
         m_YAxisMesh->Shape().Position(1).y = 1.f;
         m_YAxisMesh->Shape().Color(0) = m_YAxisMesh->Shape().Color(1) = m_AxisColor;
      }

      if(m_GraphType == GRAPH_CONTINUE)
      {
         const UINT32 l_iSeries = static_cast<UINT32>(m_Values.front().size());
         if(l_iSeries != m_NbFacetLists)
         {
            m_NbFacetLists = l_iSeries;
            m_GraphMesh->NbFacetGroups(l_iSeries);
         }
         m_GraphMesh->Shape().NbPositions(m_Values.size() * l_iSeries);
         m_GraphMesh->Shape().NbColors(m_Values.size() * l_iSeries);
         INT32 l_iSample = 0;
         for(GraphDataList::const_iterator l_Sample = m_Values.begin(); l_Sample != m_Values.end(); ++l_Sample, ++l_iSample)
         {
            for(UINT32 i = 0; i < l_iSeries; ++i)
            {
               const GGraphPoint& l_Point = (*l_Sample)[i];
               const UINT32 l_iIndex = l_iSample + i * m_Values.size();
               m_GraphMesh->Shape().Position(l_iIndex).x = static_cast<REAL32>(l_iSample) / (m_XRange - 1);
               m_GraphMesh->Shape().Position(l_iIndex).y = 1.0 - (static_cast<REAL64>(l_Point.Y) - l_fMin) / l_fRange;
               m_GraphMesh->Shape().Position(l_iIndex).z = 0.f;
               m_GraphMesh->Shape().Color(l_iIndex) = l_Point.Color;
            }
         }

         for(UINT32 i = 0; i < l_iSeries; ++i)
         {
            m_GraphMesh->FacetGroup(i).Facets().Type(Geometry::FACETS_LINE_STRIP, false);
            m_GraphMesh->FacetGroup(i).Facets().Start() = i * m_Values.size();
            m_GraphMesh->FacetGroup(i).Facets().LineStrip().NbLines(m_Values.size() - 1);
         }
         return;
      }

      if(m_NbFacetLists != 1)
      {
         m_NbFacetLists = 1;
         m_GraphMesh->NbFacetGroups(1);
      }
      m_GraphMesh->Shape().NbPositions(4 * m_Values.size());
      m_GraphMesh->Shape().NbColors(4 * m_Values.size());
      if(m_YShowAxis && m_XAxisSpecialEffect)
      {
         m_XAxisMesh->Shape().NbPositions(2 * m_Values.size());
         m_XAxisMesh->FacetGroup(0).Facets().Start() = 0;
         m_XAxisMesh->FacetGroup(0).Facets().LineList().NbLines(m_Values.size());
         m_XAxisMesh->Shape().NbColors(2 * m_Values.size());
      }
      INT32 l_iSample = 0;
      const REAL32 l_fBandWidth = 1.f / m_XRange;
      m_GraphMesh->FacetGroup(0).Facets().Type(Geometry::FACETS_TRIANGLE, true);
      m_GraphMesh->FacetGroup(0).Facets().TriangleListIndexed().NbTriangles(2 * m_Values.size());
      const INT32 l_Width = Width();
      const REAL32 l_fGap = static_cast<REAL32>(m_XBandsGap) / l_Width;
      for(GraphDataList::const_iterator l_Sample = m_Values.begin(); l_Sample != m_Values.end(); ++l_Sample, ++l_iSample)
      {
         const GGraphPoint& l_Point = l_Sample->front();
         const REAL32 l_fX = static_cast<REAL32>(l_iSample) / m_XRange;
         const REAL32 l_fLeft = l_fX + l_fGap;
         const UINT32 l_iVertex = l_iSample * 4;
         m_GraphMesh->Shape().Position(l_iVertex).x = m_GraphMesh->Shape().Position(l_iVertex + 3).x = l_fLeft;
         const REAL32 l_fRight = l_fX + l_fBandWidth - l_fGap;
         m_GraphMesh->Shape().Position(l_iVertex + 1).x = m_GraphMesh->Shape().Position(l_iVertex + 2).x = l_fRight;
         m_GraphMesh->Shape().Position(l_iVertex).y = m_GraphMesh->Shape().Position(l_iVertex + 1).y =
            l_fBaseline - (static_cast<REAL64>(l_Point.Y) < l_fOrigin ? l_fPixel : 0.f);
         const REAL32 l_fValue = static_cast<REAL32>(l_Point.Y);
         m_GraphMesh->Shape().Position(l_iVertex + 2).y = m_GraphMesh->Shape().Position(l_iVertex + 3).y =
            1.0 - (l_fValue - l_fMin) / l_fRange - (l_fValue == l_fOrigin ? l_fPixel : 0.f);
         m_GraphMesh->Shape().Position(l_iVertex).z = m_GraphMesh->Shape().Position(l_iVertex + 1).z =
            m_GraphMesh->Shape().Position(l_iVertex + 2).z = m_GraphMesh->Shape().Position(l_iVertex + 3).z = 0.f;
         m_GraphMesh->Shape().Color(l_iVertex) = m_GraphMesh->Shape().Color(l_iVertex + 1) =
            m_GraphMesh->Shape().Color(l_iVertex + 2) = m_GraphMesh->Shape().Color(l_iVertex + 3) = l_Point.Color;

         if(m_XAxisSpecialEffect)
         {
            m_XAxisMesh->Shape().Position(2 * l_iSample).x = l_fLeft;
            m_XAxisMesh->Shape().Position(2 * l_iSample + 1).x = l_fRight;
            m_XAxisMesh->Shape().Position(2 * l_iSample).y = m_XAxisMesh->Shape().Position(2 * l_iSample + 1).y =
               l_fBaseline - l_fPixel;
            m_XAxisMesh->Shape().Position(2 * l_iSample).z = m_XAxisMesh->Shape().Position(2 * l_iSample + 1).z = 0.f;
            m_XAxisMesh->Shape().Color(2 * l_iSample) = m_XAxisMesh->Shape().Color(2 * l_iSample + 1) =
               l_Point.Color + GColorRGBInt(40, 40, 40, 255);
         }

         Geometry::GTriangleIndex& l_First = m_GraphMesh->FacetGroup(0).Facets().TriangleListIndexed().Triangle(2 * l_iSample);
         Geometry::GTriangleIndex& l_Second = m_GraphMesh->FacetGroup(0).Facets().TriangleListIndexed().Triangle(2 * l_iSample + 1);
         l_First.m_pVertices[0] = l_iVertex + 2;
         l_First.m_pVertices[1] = l_iVertex + 1;
         l_First.m_pVertices[2] = l_iVertex;
         l_Second.m_pVertices[0] = l_iVertex;
         l_Second.m_pVertices[1] = l_iVertex + 3;
         l_Second.m_pVertices[2] = l_iVertex + 2;
      }
   }
}
}
