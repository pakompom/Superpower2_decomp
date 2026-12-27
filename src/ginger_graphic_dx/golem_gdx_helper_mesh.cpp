#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_helper.h"
#include "includes/GFX/golem_gfx_mesh_itf.h"

Geometry::GTriangleIndex g_CubePositionIndexes[] = {
   {0, 2, 1}, {0, 3, 2},
   {4, 3, 0}, {4, 7, 3},
   {5, 0, 1}, {5, 4, 0},
   {6, 1, 2}, {6, 5, 1},
   {7, 2, 3}, {7, 6, 2},
   {7, 5, 6}, {7, 4, 5}
};

Geometry::GTriangleIndex g_CubeNormalIndexes[] = {
   {1, 1, 1}, {1, 1, 1},
   {5, 5, 5}, {5, 5, 5},
   {0, 0, 0}, {0, 0, 0},
   {2, 2, 2}, {2, 2, 2},
   {3, 3, 3}, {3, 3, 3},
   {4, 4, 4}, {4, 4, 4}
};

Geometry::GTriangleIndex g_CubeUVIndexes[] = {
   {0, 2, 1}, {0, 3, 2},
   {0, 2, 1}, {0, 3, 2},
   {0, 2, 1}, {0, 3, 2},
   {0, 2, 1}, {0, 3, 2},
   {0, 2, 1}, {0, 3, 2},
   {0, 2, 1}, {0, 3, 2}
};

bool CGFX_Helper::CreateFace(GFX::GMesh* in_Mesh, REAL32 in_Length,
                             UINT32 in_TesselationFactor, UINT32 in_MeshCreationFlags)
{
   if (!in_TesselationFactor)
      return false;

   const UINT32 l_iGroup = in_Mesh->NbFacetGroups();
   in_Mesh->NbFacetGroups(l_iGroup + 1);
   if (in_MeshCreationFlags & HELPER_MESH_CREATE_UV)
      in_Mesh->Shape().NbTxtrs(1);

   UINT32 y = 0;
   const REAL32 l_TesselationFactor = (REAL32)in_TesselationFactor;
   GVector3D<REAL32> l_Position;
   l_Position.z = 0.f;
   for (; y <= in_TesselationFactor; ++y)
   {
      const REAL32 l_V = y / l_TesselationFactor;
      l_Position.y = (REAL32)((l_V - 0.5) * in_Length);
      for (UINT32 x = 0; x <= in_TesselationFactor; ++x)
      {
         const REAL32 l_U = x / l_TesselationFactor;
         l_Position.x = (REAL32)((l_U - 0.5) * in_Length);
         in_Mesh->Shape().AddPosition(l_Position);

         if (in_MeshCreationFlags & HELPER_MESH_CREATE_UV)
            in_Mesh->Shape().AddUVCoord(0, GVector2D<REAL32>(l_U, l_V));

         if (in_MeshCreationFlags & HELPER_MESH_CREATE_NORMAL)
            in_Mesh->Shape().AddNormal(GVector3D<REAL32>(0.f, 0.f, -1.f));
      }
   }

   Geometry::GTriangleListIndexed& l_Triangles = in_Mesh->FacetGroup(l_iGroup).Facets().TriangleListIndexed();
   for (UINT32 y = 0; y < in_TesselationFactor; ++y)
   {
      const UINT32 l_iRowWidth = in_TesselationFactor + 1;
      const UINT32 l_iRowStart = y * l_iRowWidth;
      for (UINT32 x = 0; x < in_TesselationFactor; ++x)
      {
         const UINT32 l_iVertex = l_iRowStart + x;
         Geometry::GTriangleIndex l_Triangle;
         l_Triangle.m_pVertices[0] = l_iVertex;
         l_Triangle.m_pVertices[1] = l_iVertex + 1 + l_iRowWidth;
         l_Triangle.m_pVertices[2] = l_iVertex + 1;
         l_Triangles.AddTriangle(l_Triangle);
         l_Triangle.m_pVertices[1] = l_iVertex + l_iRowWidth;
         l_Triangle.m_pVertices[2] = l_iVertex + 1 + l_iRowWidth;
         l_Triangles.AddTriangle(l_Triangle);
      }
   }
   return true;
}

bool CGFX_Helper::CreateCube(GFX::GMesh* in_Mesh, REAL32 in_Length,
                             UINT32 in_TesselationFactor, UINT32 in_MeshCreationFlags)
{
   const UINT32 l_iGroup = in_Mesh->NbFacetGroups();
   in_Mesh->NbFacetGroups(l_iGroup + 1);

   Geometry::GShape l_Source;
   const REAL32 l_Half = in_Length * 0.5f;
   l_Source.AddPosition(GVector3D<REAL32>( l_Half,  l_Half, -l_Half));
   l_Source.AddPosition(GVector3D<REAL32>( l_Half,  l_Half,  l_Half));
   l_Source.AddPosition(GVector3D<REAL32>(-l_Half,  l_Half,  l_Half));
   l_Source.AddPosition(GVector3D<REAL32>(-l_Half,  l_Half, -l_Half));
   l_Source.AddPosition(GVector3D<REAL32>( l_Half, -l_Half, -l_Half));
   l_Source.AddPosition(GVector3D<REAL32>( l_Half, -l_Half,  l_Half));
   l_Source.AddPosition(GVector3D<REAL32>(-l_Half, -l_Half,  l_Half));
   l_Source.AddPosition(GVector3D<REAL32>(-l_Half, -l_Half, -l_Half));

   if (in_MeshCreationFlags & HELPER_MESH_CREATE_NORMAL)
   {
      l_Source.AddNormal(GVector3D<REAL32>( 1.f,  0.f,  0.f));
      l_Source.AddNormal(GVector3D<REAL32>( 0.f,  1.f,  0.f));
      l_Source.AddNormal(GVector3D<REAL32>( 0.f,  0.f,  1.f));
      l_Source.AddNormal(GVector3D<REAL32>(-1.f,  0.f,  0.f));
      l_Source.AddNormal(GVector3D<REAL32>( 0.f, -1.f,  0.f));
      l_Source.AddNormal(GVector3D<REAL32>( 0.f,  0.f, -1.f));
   }

   if (in_MeshCreationFlags & HELPER_MESH_CREATE_UV)
   {
      l_Source.NbTxtrs(1);
      l_Source.AddUVCoord(0, GVector2D<REAL32>(1.f, 1.f));
      l_Source.AddUVCoord(0, GVector2D<REAL32>(1.f, 0.f));
      l_Source.AddUVCoord(0, GVector2D<REAL32>(0.f, 0.f));
      l_Source.AddUVCoord(0, GVector2D<REAL32>(0.f, 1.f));
   }

   const UINT32 l_iVertexCount = ARRAYSIZE(g_CubePositionIndexes) * 3;
   Geometry::GShape& l_Shape = in_Mesh->Shape();
   l_Shape.NbPositions(l_iVertexCount);
   for (UINT32 i = 0; i < ARRAYSIZE(g_CubePositionIndexes); ++i)
   {
      const Geometry::GTriangleIndex l_Indexes = g_CubePositionIndexes[i];
      for (UINT32 j = 0; j < 3; ++j)
         l_Shape.Position(i * 3 + j) = l_Source.Position(l_Indexes.m_pVertices[j]);
   }

   if (in_MeshCreationFlags & HELPER_MESH_CREATE_NORMAL)
   {
      l_Shape.NbNormals(l_iVertexCount);
      for (UINT32 i = 0; i < ARRAYSIZE(g_CubeNormalIndexes); ++i)
      {
         const Geometry::GTriangleIndex l_Indexes = g_CubeNormalIndexes[i];
         for (UINT32 j = 0; j < 3; ++j)
            l_Shape.Normal(i * 3 + j) = l_Source.Normal(l_Indexes.m_pVertices[j]);
      }
   }

   if (in_MeshCreationFlags & HELPER_MESH_CREATE_UV)
   {
      l_Shape.NbTxtrs(1);
      l_Shape.NbUVCoords(0, l_iVertexCount);
      for (UINT32 i = 0; i < ARRAYSIZE(g_CubeUVIndexes); ++i)
      {
         const Geometry::GTriangleIndex l_Indexes = g_CubeUVIndexes[i];
         for (UINT32 j = 0; j < 3; ++j)
            l_Shape.UVCoord(0, i * 3 + j) = l_Source.UVCoord(0, l_Indexes.m_pVertices[j]);
      }
   }

   in_Mesh->FacetGroup(l_iGroup).Facets().Type(Geometry::FACETS_TRIANGLE, false);
   in_Mesh->FacetGroup(l_iGroup).Facets().Start() = 0;
   in_Mesh->FacetGroup(l_iGroup).Facets().Count() = l_iVertexCount;
   return true;
}

bool CGFX_Helper::CreateSphere(GFX::GMesh* in_Mesh, REAL32 in_Radius,
                               UINT32 in_LongitudeTesselationFactor, UINT32 in_LatitudeTesselationFactor,
                               UINT32 in_MeshCreationFlags)
{
   return CreateSphereSurfacePart(in_Mesh, in_Radius,
                                  (REAL32)-Math::PI, (REAL32)Math::PI,
                                  (REAL32)(-Math::PI * 0.5), (REAL32)(Math::PI * 0.5),
                                  in_LongitudeTesselationFactor, in_LatitudeTesselationFactor,
                                  in_MeshCreationFlags);
}

bool CGFX_Helper::CreateSphereSurfacePart(GFX::GMesh* in_Mesh, REAL32 in_Radius,
                                          REAL32 in_LongitudeIn, REAL32 in_LongitudeOut,
                                          REAL32 in_LatitudeIn, REAL32 in_LatitudeOut,
                                          UINT32 in_LongitudeTesselationFactor, UINT32 in_LatitudeTesselationFactor,
                                          UINT32 in_MeshCreationFlags)
{
   const REAL64 l_HalfPi = Math::PI * 0.5;
   const REAL64 l_TwoPi = Math::PI * 2.0;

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

   const UINT32 l_iGroup = in_Mesh->NbFacetGroups();
   in_Mesh->NbFacetGroups(l_iGroup + 1);
   if (in_MeshCreationFlags & HELPER_MESH_CREATE_UV)
      in_Mesh->Shape().NbTxtrs(1);

   UINT32 y = 0;
   const REAL32 l_LatitudeSteps = (REAL32)in_LatitudeTesselationFactor;
   const REAL64 l_LatitudeRange = (REAL64)in_LatitudeOut - in_LatitudeIn;
   const REAL32 l_LongitudeSteps = (REAL32)in_LongitudeTesselationFactor;
   const REAL64 l_LongitudeRange = (REAL64)in_LongitudeOut - in_LongitudeIn;

   GVector3D<REAL32> l_Position;
   for (; y <= in_LatitudeTesselationFactor; ++y)
   {
      const REAL32 l_V = y / l_LatitudeSteps;
      UINT32 x = 0;
      const REAL32 l_Latitude = (REAL32)(l_V * l_LatitudeRange + in_LatitudeIn);
      const REAL32 l_LatitudeCos = cos(l_Latitude);
      const REAL32 l_LatitudeSin = sin(l_Latitude);
      l_Position.y = l_LatitudeSin * in_Radius;
      for (; x <= in_LongitudeTesselationFactor; ++x)
      {
         const REAL32 l_U = x / l_LongitudeSteps;
         REAL32 l_Longitude = (REAL32)(l_U * l_LongitudeRange + in_LongitudeIn);
         if (l_Longitude - 0.001 > l_TwoPi)
            l_Longitude = 0.f;

         const REAL32 l_LongitudeCos = cos(l_Longitude);
         const REAL32 l_NormalX = l_LongitudeCos * l_LatitudeCos;
         const REAL32 l_LongitudeSin = sin(l_Longitude);
         const REAL32 l_NormalZ = l_LongitudeSin * l_LatitudeCos;
         l_Position.x = l_NormalX * in_Radius;
         l_Position.z = l_NormalZ * in_Radius;
         in_Mesh->Shape().AddPosition(l_Position);

         if (in_MeshCreationFlags & HELPER_MESH_CREATE_NORMAL)
            in_Mesh->Shape().AddNormal(GVector3D<REAL32>(l_NormalX, l_LatitudeSin, l_NormalZ));

         if (in_MeshCreationFlags & HELPER_MESH_CREATE_UV)
            in_Mesh->Shape().AddUVCoord(0, GVector2D<REAL32>(l_U, (REAL32)(1.0 - l_V)));
      }
   }

   Geometry::GTriangleListIndexed& l_Triangles = in_Mesh->FacetGroup(l_iGroup).Facets().TriangleListIndexed();
   for (UINT32 y = 0; y < in_LatitudeTesselationFactor; ++y)
   {
      const UINT32 l_iRowWidth = in_LongitudeTesselationFactor + 1;
      const UINT32 l_iRowWidthPlus1 = in_LongitudeTesselationFactor + 2;
      for (UINT32 x = 0; x < in_LongitudeTesselationFactor; ++x)
      {
         const UINT32 l_iVertex = y * l_iRowWidth + x;
         Geometry::GTriangleIndex l_Triangle;
         l_Triangle.m_pVertices[0] = l_iVertex;
         l_Triangle.m_pVertices[1] = l_iVertex + 1 + l_iRowWidth;
         l_Triangle.m_pVertices[2] = l_iVertex + 1;
         l_Triangles.AddTriangle(l_Triangle);
         l_Triangle.m_pVertices[1] = l_iVertex + l_iRowWidth;
         l_Triangle.m_pVertices[2] = l_iVertex + l_iRowWidthPlus1;
         l_Triangles.AddTriangle(l_Triangle);
      }
   }
   return true;
}
