#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_helper.h"
#include "includes/GFX/golem_gfx_mesh_itf.h"
#include "includes/GFX/golem_gfx_texture_itf.h"

namespace
{
   GVector3D<REAL32> g_SpritePositions[] = {
      GVector3D<REAL32>(0.f, 0.f, 0.f), GVector3D<REAL32>(0.f, 1.f, 0.f),
      GVector3D<REAL32>(1.f, 0.f, 0.f), GVector3D<REAL32>(1.f, 1.f, 0.f)
   };
   UINT32 g_SpriteTriangles[] = {0, 3, 1, 0, 2, 3};
}

bool CGFX_Helper::CreateSpherePart(GFX::GMesh* in_Mesh, REAL32 in_Radius,
                                    REAL32 in_LongitudeIn, REAL32 in_LongitudeOut,
                                    REAL32 in_LatitudeIn, REAL32 in_LatitudeOut,
                                    UINT32 in_LongitudeTesselationFactor, UINT32 in_LatitudeTesselationFactor,
                                    UINT32 in_MeshCreationFlags)
{
   const REAL64 l_HalfPi = Math::PI * 0.5;
   const REAL64 l_TwoPi = Math::PI * 2.0;
   const REAL64 l_Epsilon = 0.000001;

   if (in_LatitudeIn > in_LatitudeOut)
      swap(in_LatitudeIn, in_LatitudeOut);
   if (in_LongitudeIn > in_LongitudeOut)
      swap(in_LongitudeIn, in_LongitudeOut);
   if (in_LatitudeIn < -l_HalfPi)
      in_LatitudeIn = (REAL32)-l_HalfPi;
   if (in_LatitudeOut > l_HalfPi)
      in_LatitudeOut = (REAL32)l_HalfPi;
   if (in_LongitudeOut - in_LongitudeIn > l_TwoPi)
      in_LongitudeOut = (REAL32)(in_LongitudeIn + l_TwoPi);

   if (in_LatitudeTesselationFactor == 0xffffffff)
      in_LatitudeTesselationFactor = (UINT32)((in_LatitudeOut - in_LatitudeIn) * in_LongitudeTesselationFactor /
                                            (in_LongitudeOut - in_LongitudeIn) + 0.5);

   if (CreateSphereSurfacePart(in_Mesh, in_Radius, in_LongitudeIn, in_LongitudeOut,
                                in_LatitudeIn, in_LatitudeOut, in_LongitudeTesselationFactor,
                                in_LatitudeTesselationFactor, 0))
   {
      Geometry::GTriangleListIndexed& l_Triangles =
         in_Mesh->FacetGroup(in_Mesh->NbFacetGroups() - 1).Facets().TriangleListIndexed();
      const bool l_bFullLongitude = fabs(in_LongitudeOut - in_LongitudeIn) >= l_TwoPi - l_Epsilon;
      const bool l_bFullLatitude = fabs(in_LatitudeIn - in_LatitudeOut) >= Math::PI - l_Epsilon;
      if (l_bFullLatitude && l_bFullLongitude)
         return true;

      const UINT32 l_iCenter = in_Mesh->Shape().NbPositions();
      UINT32 l_iLowerCenter = l_iCenter;
      in_Mesh->Shape().AddPosition(GVector3D<REAL32>(0.f, 0.f, 0.f));

      if (!l_bFullLongitude)
      {
         const UINT32 l_iRowWidth = in_LongitudeTesselationFactor + 1;
         for (UINT32 i = 0; i < in_LatitudeTesselationFactor; ++i)
         {
            const UINT32 l_iEnd = i * l_iRowWidth + in_LongitudeTesselationFactor;
            Geometry::GTriangleIndex l_Triangle;
            l_Triangle.m_pVertices[0] = l_iEnd;
            l_Triangle.m_pVertices[1] = l_iRowWidth + l_iEnd;
            l_Triangle.m_pVertices[2] = l_iCenter;
            l_Triangles.AddTriangle(l_Triangle);
         }

         for (UINT32 i = 0; i < in_LatitudeTesselationFactor; ++i)
         {
            const UINT32 l_iStart = i * l_iRowWidth;
            Geometry::GTriangleIndex l_Triangle;
            l_Triangle.m_pVertices[0] = l_iRowWidth + l_iStart;
            l_Triangle.m_pVertices[1] = l_iStart;
            l_Triangle.m_pVertices[2] = l_iCenter;
            l_Triangles.AddTriangle(l_Triangle);
         }
      }
      else
      {
         GVector3D<REAL32>& l_UpperCenter = in_Mesh->Shape().Position(l_iCenter);
         l_UpperCenter.y = sin(in_LatitudeOut) * in_Radius;
         l_iLowerCenter = l_iCenter + 1;
         const REAL32 l_LowerSin = sin(in_LatitudeIn);
         in_Mesh->Shape().AddPosition(GVector3D<REAL32>(0.f, l_LowerSin * in_Radius, 0.f));
      }

      if (!l_bFullLatitude)
      {
         if (in_LatitudeIn > -l_HalfPi + l_Epsilon)
         {
            for (UINT32 i = 0; i < in_LongitudeTesselationFactor; ++i)
            {
               Geometry::GTriangleIndex l_Triangle;
               l_Triangle.m_pVertices[0] = i;
               l_Triangle.m_pVertices[1] = i + 1;
               l_Triangle.m_pVertices[2] = l_iLowerCenter;
               l_Triangles.AddTriangle(l_Triangle);
            }
         }

         if (in_LatitudeOut < l_HalfPi - l_Epsilon)
         {
            for (UINT32 i = 0; i < in_LongitudeTesselationFactor; ++i)
            {
               const UINT32 l_iVertex = in_LatitudeTesselationFactor * (in_LongitudeTesselationFactor + 1) + i;
               Geometry::GTriangleIndex l_Triangle;
               l_Triangle.m_pVertices[0] = l_iVertex + 1;
               l_Triangle.m_pVertices[1] = l_iVertex;
               l_Triangle.m_pVertices[2] = l_iCenter;
               l_Triangles.AddTriangle(l_Triangle);
            }
         }
      }
      return true;
   }
   return false;
}

bool CGFX_Helper::CreateCone(GFX::GMesh* in_Mesh, REAL32 in_fRadiusBottom, REAL32 in_fRadiusTop,
                              REAL32 in_fHeight, UINT32 in_iNbCapDivs, UINT32 in_iNbHeightDivs,
                              UINT32 in_iNbSides, UINT32 in_MeshCreationFlags)
{
   if ((in_fRadiusBottom == 0.f && in_fRadiusTop == 0.f) || in_fHeight == 0.f ||
       in_iNbSides < 3 || in_iNbCapDivs < 1 || in_iNbHeightDivs < 1)
      return false;

   Geometry::GShape& l_Shape = in_Mesh->Shape();
   GVector3D<REAL32> l_Bottom(0.f, 0.f, 0.f);
   GVector3D<REAL32> l_Top(0.f, 0.f, in_fHeight);
   if (in_fHeight < 0.f)
   {
      l_Bottom.z = in_fHeight;
      l_Top.z = 0.f;
   }
   l_Shape.AddPosition(l_Bottom);
   l_Shape.AddPosition(l_Top);

   const REAL64 l_TwoPi = 2.0 * Math::PI;
   for (UINT32 i = 0; i < in_iNbSides; ++i)
   {
      const REAL32 l_Angle = (REAL32)((REAL32)i * l_TwoPi / (REAL32)in_iNbSides);
      if (in_fRadiusBottom > 0.f)
      {
         const REAL32 l_Cos = (REAL32)cos((REAL64)l_Angle);
         l_Bottom.x = l_Cos * in_fRadiusBottom;
         const REAL32 l_Sin = (REAL32)sin((REAL64)l_Angle);
         l_Bottom.y = l_Sin * in_fRadiusBottom;
         l_Shape.AddPosition(l_Bottom);
         for (UINT32 j = 1; j < in_iNbCapDivs - 1; ++j)
         {
            l_Shape.AddPosition(l_Bottom * (j / (REAL32)in_iNbCapDivs));
         }

         l_Top.x = l_Cos * in_fRadiusTop;
         l_Top.y = l_Sin * in_fRadiusTop;
         // BUG: The top rim repeats the bottom point.
         l_Shape.AddPosition(l_Bottom);
         for (UINT32 j = 1; j < in_iNbCapDivs - 1; ++j)
         {
            l_Shape.AddPosition(l_Top * (j / (REAL32)in_iNbCapDivs));
         }
      }

      const GVector3D<REAL32> l_Direction = l_Top - l_Bottom;
      for (UINT32 j = 1; j < in_iNbHeightDivs - 1; ++j)
      {
         const GVector3D<REAL32> l_Position = l_Bottom + l_Direction * (j / (REAL32)in_iNbHeightDivs);
         l_Shape.AddPosition(l_Position);
      }
   }

   in_Mesh->NbFacetGroups(1);
   return true;
}

void CGFX_Helper::SetupSpriteMesh(GFX::GMesh* io_pMesh)
{
   io_pMesh->Shape().SetupPositions(g_SpritePositions, ARRAYSIZE(g_SpritePositions));
   io_pMesh->NbFacetGroups(1);
   io_pMesh->FacetGroup(0).Facets().SetupIndexes(g_SpriteTriangles, ARRAYSIZE(g_SpriteTriangles));
}

void CGFX_Helper::SetupSpriteMesh(GFX::GMesh* io_pMesh, GColorRGBInt in_Color)
{
   SetupSpriteMesh(io_pMesh);
   io_pMesh->Shape().NbColors(ARRAYSIZE(g_SpritePositions));
   for (UINT32 i = 0; i < ARRAYSIZE(g_SpritePositions); ++i)
      io_pMesh->Shape().Color(i) = in_Color;
}

void CGFX_Helper::SetupSpriteMesh(GFX::GMesh* io_pMesh, const CGFX_Texture_Itf* in_pTxtr)
{
   SetupSpriteMesh(io_pMesh);
   if (in_pTxtr)
   {
      GVector2D<REAL32> l_InvSize;
      l_InvSize.x = 1.f / in_pTxtr->Width();
      l_InvSize.y = 1.f / in_pTxtr->Height();
      const REAL32 l_MinU = 0.f;
      const REAL32 l_MinV = 0.f;
      GVector2D<REAL32> l_UVMax;
      l_UVMax.x = (REAL32)(in_pTxtr->PartialWidth() * l_InvSize.x + l_MinU);
      l_UVMax.y = (REAL32)(in_pTxtr->PartialHeight() * l_InvSize.y + l_MinV);
      const GVector2D<REAL32> l_Coords[] = {
         GVector2D<REAL32>(l_MinU, l_MinV), GVector2D<REAL32>(l_MinU, l_UVMax.y),
         GVector2D<REAL32>(l_UVMax.x, l_MinV), GVector2D<REAL32>(l_UVMax.x, l_UVMax.y)
      };
      io_pMesh->Shape().NbTxtrs(1);
      io_pMesh->Shape().SetupUVCoords(0, l_Coords, ARRAYSIZE(l_Coords));
   }
}
