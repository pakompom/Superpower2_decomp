#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_helper.h"
#include "includes/GFX/golem_gfx_mesh_complex_itf.h"
#include "includes/GFX/golem_gfx_renderer_itf.h"

namespace
{
   struct GVertexIndexes
   {
      UINT32 m_iPosition;
      UINT32 m_iNormal;
      UINT32 m_iColor;
      UINT32 m_UVCoords[8];
   };

   static_assert(sizeof(GVertexIndexes) == 44, "Mesh conversion vertex-index layout");

   typedef multimap<UINT32, UINT32> GPositionMap;
}

GFX::GMesh* CGFX_Helper::ConvertMesh(const GFX::GMeshComplex* in_pMeshComplex)
{
   if(!in_pMeshComplex)
      return NULL;

   GFX::GMesh* l_pMesh = m_pRenderer->CreateMesh();
   Geometry::GShape& l_Shape = l_pMesh->Shape();
   l_pMesh->NbFacetGroups(in_pMeshComplex->NbFacetGroups());
   const Geometry::GShape& l_SourceShape = in_pMeshComplex->Shape();
   const UINT32 l_iVertexSize =
      sizeof(GVector3D<REAL32>) +
      (l_SourceShape.NbColors() > 0 ? sizeof(GColorRGBInt) : 0) +
      (l_SourceShape.NbNormals() > 0 ? sizeof(GVector3D<REAL32>) : 0) +
      l_SourceShape.NbTxtrs() * sizeof(GVector2D<REAL32>);

   UINT32 l_iIndexCount = 0;
   for(UINT32 i = 0; i < in_pMeshComplex->NbFacetGroups(); ++i)
      l_iIndexCount += in_pMeshComplex->FacetGroupComplex(i).NbIndexes();

   GVertexIndexes* l_pVertices = new GVertexIndexes[l_iIndexCount];
   Memory::Set(l_pVertices, 0xff, l_iIndexCount);
   GPositionMap l_Positions;
   UINT32 l_iVertexCount = 0;

   for(UINT32 i = 0; i < in_pMeshComplex->NbFacetGroups(); ++i)
   {
      const GFX::GFacetGroupComplex& l_SourceGroup = in_pMeshComplex->FacetGroupComplex(i);
      GFX::GFacetGroup& l_Group = l_pMesh->FacetGroup(i);
      l_Group.Facets().Type(l_SourceGroup.Facets().Type(), l_SourceGroup.Facets().Indexed());

      if(l_Group.Facets().Indexed())
      {
         const UINT32 l_iFirst = l_iVertexCount;
         l_Group.Facets().NbIndexes(l_SourceGroup.NbIndexes());
         for(UINT32 j = 0; j < l_SourceGroup.NbIndexes(); ++j)
         {
            const UINT32 l_iPosition = l_SourceGroup.IndexPosition(j);
            UINT32& l_iVertex = l_Group.Facets().Index(j);
            GPositionMap::const_iterator l_First = l_Positions.find(l_iPosition);
            if(l_First == l_Positions.end())
            {
               l_iVertex = l_iVertexCount;
               l_First = l_Positions.insert(make_pair(l_iPosition, l_iVertexCount));
               l_pVertices[l_iVertex].m_iPosition = l_iPosition;
               ++l_iVertexCount;
            }
            else
            {
               l_iVertex = l_First->second;
            }

            if(l_SourceShape.NbNormals())
            {
               const UINT32 l_iNormal = l_SourceGroup.IndexNormal(j);
               GPositionMap::const_iterator it = l_First;
               bool l_bFound = false;
               for(; it != l_Positions.end() && it->first == l_iPosition && !l_bFound; ++it)
               {
                  if(l_pVertices[it->second].m_iNormal == INVALID_INDEX)
                  {
                     l_pVertices[it->second].m_iNormal = l_iNormal;
                     l_bFound = true;
                     l_iVertex = it->second;
                  }
                  else if(l_pVertices[it->second].m_iNormal == l_iNormal)
                  {
                     l_iVertex = it->second;
                     l_bFound = true;
                  }
               }
               if(!l_bFound)
               {
                  l_Positions.insert(make_pair(l_iPosition, l_iVertexCount));
                  l_pVertices[l_iVertexCount] = l_pVertices[l_iVertex];
                  l_pVertices[l_iVertexCount].m_iNormal = l_iNormal;
                  l_iVertex = l_iVertexCount;
                  l_First = l_Positions.find(l_iPosition);
                  ++l_iVertexCount;
               }
            }
            // BUG: Each attribute searches the whole position range again. A later match
            // can select a vertex with a different normal or color.
            if(l_SourceShape.NbColors())
            {
               const UINT32 l_iColor = l_SourceGroup.IndexColor(j);
               GPositionMap::const_iterator it = l_First;
               bool l_bFound = false;
               for(; it != l_Positions.end() && it->first == l_iPosition && !l_bFound; ++it)
               {
                  if(l_pVertices[it->second].m_iColor == INVALID_INDEX)
                  {
                     l_pVertices[it->second].m_iColor = l_iColor;
                     l_bFound = true;
                     l_iVertex = it->second;
                  }
                  else if(l_pVertices[it->second].m_iColor == l_iColor)
                  {
                     l_iVertex = it->second;
                     l_bFound = true;
                  }
               }
               if(!l_bFound)
               {
                  l_Positions.insert(make_pair(l_iPosition, l_iVertexCount));
                  l_pVertices[l_iVertexCount] = l_pVertices[l_iVertex];
                  l_pVertices[l_iVertexCount].m_iColor = l_iColor;
                  l_iVertex = l_iVertexCount;
                  l_First = l_Positions.find(l_iPosition);
                  ++l_iVertexCount;
               }
            }
            // BUG: The shape can have more texture sets than the eight stored indexes.
            for(UINT32 k = 0; k < l_SourceShape.NbTxtrs(); ++k)
            {
               const UINT32 l_iUV = l_SourceGroup.IndexUVCoord(k, j);
               GPositionMap::const_iterator it = l_First;
               bool l_bFound = false;
               for(; it != l_Positions.end() && it->first == l_iPosition && !l_bFound; ++it)
               {
                  if(l_pVertices[it->second].m_UVCoords[k] == INVALID_INDEX)
                  {
                     l_pVertices[it->second].m_UVCoords[k] = l_iUV;
                     l_bFound = true;
                     l_iVertex = it->second;
                  }
                  else if(l_pVertices[it->second].m_UVCoords[k] == l_iUV)
                  {
                     l_iVertex = it->second;
                     l_bFound = true;
                  }
               }
               if(!l_bFound)
               {
                  l_Positions.insert(make_pair(l_iPosition, l_iVertexCount));
                  l_pVertices[l_iVertexCount] = l_pVertices[l_iVertex];
                  l_pVertices[l_iVertexCount].m_UVCoords[k] = l_iUV;
                  l_iVertex = l_iVertexCount;
                  l_First = l_Positions.find(l_iPosition);
                  ++l_iVertexCount;
               }
            }
         }

         // Compare index-buffer and vertex-buffer storage with a sequential group.
         const UINT32 l_iIndexedSize = l_iVertexSize * (l_iVertexCount - l_iFirst) +
                                      sizeof(UINT16) * l_SourceGroup.NbIndexes();
         if(l_iIndexedSize > l_iVertexSize * l_SourceGroup.NbIndexes())
         {
            // BUG: The position map keeps the discarded indexed vertices when the group is rebuilt.
            l_iVertexCount = l_iFirst;
            l_Group.Facets().Indexed(false);
            l_Group.Facets().Start() = l_iFirst;
            l_Group.Facets().Count() = l_SourceGroup.NbIndexes();

            for(UINT32 j = 0; j < l_SourceGroup.NbIndexes(); ++j)
            {
               GVertexIndexes& l_Vertex = l_pVertices[l_iVertexCount];
               const UINT32 l_iPosition = l_SourceGroup.IndexPosition(j);
               l_Positions.insert(make_pair(l_iPosition, l_iVertexCount));
               l_Vertex.m_iPosition = l_iPosition;
               if(l_SourceShape.NbNormals())
                  l_Vertex.m_iNormal = l_SourceGroup.IndexNormal(j);
               if(l_SourceShape.NbColors())
                  l_Vertex.m_iColor = l_SourceGroup.IndexColor(j);
               for(UINT32 k = 0; k < l_SourceShape.NbTxtrs(); ++k)
                  l_Vertex.m_UVCoords[k] = l_SourceGroup.IndexUVCoord(k, j);
               ++l_iVertexCount;
            }
         }
      }
      else
      {
         l_Group.Facets().Start() = l_iVertexCount;
         l_Group.Facets().Count() = l_SourceGroup.Facets().Count();
         UINT32 l_iPosition = l_SourceGroup.Facets().Start();
         for(UINT32 j = 0; j < l_SourceGroup.Facets().Count(); ++j)
         {
            l_Positions.insert(make_pair(l_iPosition, l_iVertexCount));
            l_pVertices[l_iVertexCount++].m_iPosition = l_iPosition++;
         }

         // BUG: Index() reads a pointer from the same union slot as the ordered group's start index.
         if(l_SourceShape.NbNormals())
         {
            for(UINT32 j = 0; j < l_SourceGroup.Facets().Count(); ++j)
            {
               const UINT32 l_iNormal = l_SourceGroup.IndexNormal(j);
               const UINT32& l_iVertex = l_Group.Facets().Index(j);
               l_pVertices[l_iVertex].m_iNormal = l_iNormal;
            }
         }
         if(l_SourceShape.NbColors())
         {
            for(UINT32 j = 0; j < l_SourceGroup.Facets().Count(); ++j)
            {
               const UINT32 l_iColor = l_SourceGroup.IndexColor(j);
               const UINT32& l_iVertex = l_Group.Facets().Index(j);
               l_pVertices[l_iVertex].m_iColor = l_iColor;
            }
         }
         for(UINT32 k = 0; k < l_SourceShape.NbTxtrs(); ++k)
         {
            for(UINT32 j = 0; j < l_SourceGroup.Facets().Count(); ++j)
            {
               const UINT32 l_iUV = l_SourceGroup.IndexUVCoord(k, j);
               const UINT32& l_iVertex = l_Group.Facets().Index(j);
               l_pVertices[l_iVertex].m_UVCoords[k] = l_iUV;
            }
         }
      }

      l_Group.Visibility() = const_cast<GFX::GFacetGroupComplex&>(l_SourceGroup).Visibility();
      for(UINT32 j = 0; j < l_SourceGroup.NbOverrides(); ++j)
         l_Group.AddOverride(l_SourceGroup.Override(j));
   }

   l_Shape.NbPositions(l_iVertexCount);
   for(UINT32 i = 0; i < l_iVertexCount; ++i)
      l_Shape.Position(i) = l_SourceShape.Position(l_pVertices[i].m_iPosition);

   if(l_SourceShape.NbNormals())
   {
      l_Shape.NbNormals(l_iVertexCount);
      for(UINT32 i = 0; i < l_iVertexCount; ++i)
         l_Shape.Normal(i) = l_SourceShape.Normal(l_pVertices[i].m_iNormal);
   }

   if(l_SourceShape.NbColors())
   {
      l_Shape.NbColors(l_iVertexCount);
      for(UINT32 i = 0; i < l_iVertexCount; ++i)
         l_Shape.Color(i) = l_SourceShape.Color(l_pVertices[i].m_iColor);
   }

   l_Shape.NbTxtrs(l_SourceShape.NbTxtrs());
   for(UINT32 i = 0; i < l_SourceShape.NbTxtrs(); ++i)
   {
      l_Shape.NbUVCoords(i, l_iVertexCount);
      for(UINT32 j = 0; j < l_iVertexCount; ++j)
         l_Shape.UVCoord(i, j) = l_SourceShape.UVCoord(i, l_pVertices[j].m_UVCoords[i]);
   }
   SAFE_DELETE_ARRAY(l_pVertices);
   return l_pMesh;
}
