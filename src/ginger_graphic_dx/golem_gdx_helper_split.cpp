#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_helper.h"
#include "includes/GFX/golem_gfx_mesh_itf.h"
#include "includes/Hector/golem_list.h"
#include "includes/Hector/golem_quad_tree.h"

namespace
{
   typedef GVector2D<REAL32> GPoint2D;
}

bool CGFX_Helper::PointIsInsideContour(const GContour& in_Contour, const GVector2D<REAL32> in_Point)
{
   UINT32 l_iIntersections = 0;
   const GContourNode* l_pFirst = in_Contour.m_pNodes;
   const GContourNode* l_pCurrent = l_pFirst;
   do
   {
      const GPoint2D& l_Current = l_pCurrent->m_Point;
      if (!(l_Current.y < in_Point.y && l_pCurrent->m_pPrev->m_Point.y < in_Point.y) &&
          !(l_Current.y >= in_Point.y && l_pCurrent->m_pPrev->m_Point.y >= in_Point.y) &&
          !(l_Current.x < in_Point.x && l_pCurrent->m_pPrev->m_Point.x < in_Point.x))
      {
         if (l_Current.x >= in_Point.x && l_pCurrent->m_pPrev->m_Point.x >= in_Point.x)
         {
            ++l_iIntersections;
         }
         else
         {
            const GPoint2D& l_Previous = l_pCurrent->m_pPrev->m_Point;
            if (l_Current.y > l_Previous.y)
            {
               if (Geometry::SignedArea(l_Previous, l_Current, in_Point) >= 0.f)
                  ++l_iIntersections;
            }
            else
            {
               if (Geometry::SignedArea(l_Current, l_Previous, in_Point) >= 0.f)
                  ++l_iIntersections;
            }
         }
      }
      l_pCurrent = l_pCurrent->m_pNext;
   }
   while (l_pCurrent != l_pFirst);
   return (l_iIntersections & 1) != 0;
}

template <typename TPoly>
void CGFX_Helper::BuildContour(const Geometry::GShape& in_ResultShape, UINT32 in_iShapeOffset,
                               const TPoly& in_ContourPoly, GContour& out_Contour)
{
   const GVector3D<REAL32>& l_First = in_ResultShape.Position(in_iShapeOffset + in_ContourPoly.Index(0));
   out_Contour.m_BoundRect.Set(l_First.x, l_First.y, 0.f, 0.f);
   for (UINT32 i = 0; i < in_ContourPoly.NbIndexes(); ++i)
   {
      const GVector3D<REAL32>& l_Point = in_ResultShape.Position(in_iShapeOffset + in_ContourPoly.Index(i));
      out_Contour.m_BoundRect.Union(Geometry::GRectangle<REAL32>(l_Point.x, l_Point.y, 0.f, 0.f));
   }

   out_Contour.Resize(in_ContourPoly.NbIndexes());
   // BUG: Like GList, this forms an out-of-range first predecessor.
   // Closing the ring replaces it before any traversal.
   for (UINT32 i = 0; i < out_Contour.m_iNbNodes; ++i)
   {
      const UINT32 l_iIndex = in_iShapeOffset + in_ContourPoly.Index(i);
      out_Contour.m_pNodes[i].m_Point = in_ResultShape.Position(l_iIndex);
      out_Contour.m_pNodes[i].m_iIndex = l_iIndex;
      out_Contour.m_pNodes[i].m_pPrev = &out_Contour.m_pNodes[i - 1];
      out_Contour.m_pNodes[i].m_pNext = &out_Contour.m_pNodes[i + 1];
   }
   out_Contour.m_pNodes[0].m_pPrev = &out_Contour.m_pNodes[out_Contour.m_iNbNodes - 1];
   out_Contour.m_pNodes[out_Contour.m_iNbNodes - 1].m_pNext = out_Contour.m_pNodes;
}

template <typename TPoly>
void CGFX_Helper::BuildContourList(const Geometry::GShape& in_ContourShape,
                                   const Geometry::GFaceList<TPoly>& in_ContourFaceList,
                                   GContourList& out_Contours, Geometry::GShape& io_ResultShape)
{
   const UINT32 l_iOffset = io_ResultShape.NbPositions();
   io_ResultShape.NbPositions(l_iOffset + in_ContourShape.NbPositions());
   for (UINT32 i = 0; i < in_ContourShape.NbPositions(); ++i)
      io_ResultShape.Position(l_iOffset + i) = in_ContourShape.Position(i);

   for (UINT32 i = 0; i < in_ContourFaceList.NbFaces(); ++i)
   {
      GContour l_Contour;
      BuildContour(io_ResultShape, l_iOffset, in_ContourFaceList.Face(i).Outer(), l_Contour);
      out_Contours.m_Elems.push_back(l_Contour);
      for (UINT32 j = 0; j < in_ContourFaceList.Face(i).NbInners(); ++j)
      {
         GContour l_Inner;
         BuildContour(io_ResultShape, l_iOffset, in_ContourFaceList.Face(i).Inner(j), l_Inner);
         out_Contours.m_Elems.push_back(l_Inner);
      }
   }
}

bool CGFX_Helper::SplitFacetListWithContour(Geometry::GShape& io_SplittedShape,
                                           Geometry::GTriangleListIndexed& io_SplittedTris,
                                           vector<GSplitInfo>& io_vSplitInfo,
                                           GContour& in_Contour, bool in_bInside)
{
   const ESplitPosition l_Result = in_bInside ? SPLIT_OUTSIDE : SPLIT_INSIDE;
   for (UINT32 i = 0; i < io_SplittedTris.NbTriangles(); ++i)
   {
      const Geometry::GTriangleIndex& l_Indexes = io_SplittedTris.Triangle(i);
      UINT32 l_pVertices[6];
      memcpy(l_pVertices, l_Indexes.m_pVertices, sizeof(l_Indexes.m_pVertices));
      memcpy(l_pVertices + 3, l_Indexes.m_pVertices, sizeof(l_Indexes.m_pVertices));
      GPoint2D l_Points[6];
      l_Points[0] = io_SplittedShape.Position(l_pVertices[0]);
      l_Points[1] = io_SplittedShape.Position(l_pVertices[1]);
      l_Points[2] = io_SplittedShape.Position(l_pVertices[2]);
      l_Points[3] = l_Points[0];
      l_Points[4] = l_Points[1];
      l_Points[5] = l_Points[2];

      bool l_bOutside = false;
      if (!io_vSplitInfo[i].m_pStart || !io_vSplitInfo[i].m_pCurrent)
      {
         const Geometry::GRectangle<REAL32>& l_Bounds = in_Contour.m_BoundRect;
         if ((l_Points[0].x < l_Bounds.Left() && l_Points[1].x < l_Bounds.Left() && l_Points[2].x < l_Bounds.Left()) ||
             (l_Points[0].x > l_Bounds.Right() && l_Points[1].x > l_Bounds.Right() && l_Points[2].x > l_Bounds.Right()) ||
             (l_Points[0].y < l_Bounds.Top() && l_Points[1].y < l_Bounds.Top() && l_Points[2].y < l_Bounds.Top()) ||
             (l_Points[0].y > l_Bounds.Bottom() && l_Points[1].y > l_Bounds.Bottom() && l_Points[2].y > l_Bounds.Bottom()))
         {
            io_vSplitInfo[i].m_SplitPos = io_vSplitInfo[i].m_CurPos;
         }
         else
         {
            io_vSplitInfo[i].m_pStart = in_Contour.m_pNodes;
            do
            {
               io_vSplitInfo[i].m_pStart = io_vSplitInfo[i].m_pStart->m_pPrev;
               if (!Geometry::PointIsInsideTriangleCW(l_Points, io_vSplitInfo[i].m_pStart->m_Point))
               {
                  l_bOutside = true;
                  break;
               }
            }
            while (io_vSplitInfo[i].m_pStart != in_Contour.m_pNodes);
            io_vSplitInfo[i].m_pCurrent = io_vSplitInfo[i].m_pStart;

            if (!l_bOutside)
            {
               Geometry::GFace<Geometry::GPolygon> l_Inner;
               l_Inner.Outer().NbIndexes() = in_Contour.m_iNbNodes;
               l_Inner.Outer().Start() = in_Contour.m_pNodes->m_iIndex;
               Geometry::GTriangleListIndexed l_Inside;
               l_Inner.ConvertToTriangleList(io_SplittedShape, l_Inside);

               io_SplittedTris.Triangle(i) = l_Inside.Triangle(0);
               io_vSplitInfo[i].m_SplitPos = l_Result;
               for (UINT32 j = 1; j < l_Inside.NbTriangles(); ++j)
               {
                  io_SplittedTris.AddTriangle(l_Inside.Triangle(j));
                  io_vSplitInfo.push_back(io_vSplitInfo[i]);
               }

               Geometry::GFace<Geometry::GPolygonIndexed> l_Outer;
               Geometry::GPolygonIndexed& l_Polygon = l_Outer.Outer();
               l_Polygon.NbIndexes(4);
               l_Polygon.Index(0) = l_pVertices[0];
               l_Polygon.Index(1) = l_pVertices[2];
               l_Polygon.Index(2) = l_pVertices[1];
               l_Polygon.Index(3) = l_pVertices[0];
               const GContourNode* l_pAnchor = in_Contour.m_pNodes;
               while (true)
               {
                  bool l_bCrosses = false;
                  const GContourNode* l_pEdge = l_pAnchor->m_pNext;
                  while (!l_bCrosses && l_pEdge->m_pNext != l_pAnchor)
                  {
                     if (Geometry::SegmentIsCrossing(l_Points[0], l_pAnchor->m_Point,
                                                      l_pEdge->m_Point, l_pEdge->m_pNext->m_Point))
                        l_bCrosses = true;
                     l_pEdge = l_pEdge->m_pNext;
                  }
                  if (!l_bCrosses)
                     break;
                  l_pAnchor = l_pAnchor->m_pNext;
               }
               UINT32 l_iIndex = 4;
               const GContourNode* l_pInner = l_pAnchor;
               do
               {
                  l_Polygon.NbIndexes(l_iIndex + 1);
                  l_Polygon.Index(l_iIndex) = l_pInner->m_iIndex;
                  ++l_iIndex;
                  l_pInner = l_pInner->m_pPrev;
               }
               while (l_pInner != l_pAnchor);
               l_Polygon.NbIndexes(l_iIndex + 1);
               l_Polygon.Index(l_iIndex) = l_pAnchor->m_iIndex;
               Geometry::GTriangleListIndexed l_Outside;
               l_Outer.ConvertToTriangleList(io_SplittedShape, l_Outside);

               GSplitInfo l_Info = io_vSplitInfo[i];
               l_Info.m_SplitPos = io_vSplitInfo[i].m_CurPos;
               for (UINT32 j = 0; j < l_Outside.NbTriangles(); ++j)
               {
                  io_SplittedTris.AddTriangle(l_Outside.Triangle(j));
                  io_vSplitInfo.push_back(l_Info);
               }
            }
         }
      }
      // A new walk begins at its start node. Only a resumed walk can
      // already have returned there.
      if (!l_bOutside && io_vSplitInfo[i].m_pCurrent == io_vSplitInfo[i].m_pStart)
         continue;

      GSplitInfo& l_SplitInfo = io_vSplitInfo[i];
      GContourNode* l_pEntry = l_SplitInfo.m_pCurrent;
      GContourNode* l_pStart = l_SplitInfo.m_pStart;
      UINT32 l_iEntrySides;
      UINT32 l_iHits;
      UINT32 l_iCrossingSides = 0;
      do
      {
         l_iEntrySides = 0;
         l_iHits = 0;
         GContourNode* const l_pNext = l_pEntry->m_pNext;
         for (UINT32 j = 0; j < 3; ++j)
         {
            const GPoint2D& l_From = l_Points[j];
            const GPoint2D& l_To = l_Points[j + 1];
            if (Geometry::SegmentIsIntersecting(l_From, l_To, l_pEntry->m_Point, l_pNext->m_Point))
            {
               l_iEntrySides |= 1 << j;
               ++l_iHits;
            }
            if (Geometry::SegmentIsCrossing(l_From, l_To, l_pEntry->m_Point, l_pNext->m_Point))
               l_iCrossingSides |= 1 << j;
            if (Geometry::SignedArea(l_From, l_To, l_pEntry->m_Point) == 0.f &&
                Geometry::SignedArea(l_From, l_To, l_pNext->m_Point) == 0.f)
            {
               l_iEntrySides = 0;
               l_iHits = 0;
               l_iCrossingSides = 0;
               break;
            }
         }
         if (l_iCrossingSides == 0 && l_iHits <= 1)
            l_pEntry = l_pNext;
      }
      while (l_pEntry != l_pStart && l_iCrossingSides == 0 && l_iHits <= 1);

      if (l_iEntrySides != 0)
      {
         if (l_iEntrySides == 7)
         {
            UINT32 l_iOnLine = 0;
            while (Geometry::SignedArea(l_pEntry->m_Point, l_pEntry->m_pNext->m_Point, l_Points[l_iOnLine]) != 0.f && l_iOnLine < 3)
               ++l_iOnLine;
            const UINT32 l_iSide = l_iOnLine + 1;
            GPoint2D l_Crossing;
            l_Crossing = Geometry::SegmentIntersection(l_Points[l_iSide], l_Points[l_iSide + 1],
                                                       l_pEntry->m_Point, l_pEntry->m_pNext->m_Point);
            if (Geometry::PointIsInsideTriangleCW(l_Points, l_pEntry->m_pNext->m_Point) && l_pEntry->m_pNext != l_pStart)
               l_pEntry = l_pEntry->m_pNext;
            const UINT32 l_iCrossing = io_SplittedShape.NbPositions();
            const UINT32 l_iVertex = l_pVertices[l_iOnLine];
            const UINT32 l_iFirstSide = l_pVertices[l_iSide];
            const UINT32 l_iSecondSide = l_pVertices[l_iSide + 1];
            io_SplittedShape.AddPosition(GVector3D<REAL32>(l_Crossing));
            const Geometry::GTriangleIndex l_First = {l_iVertex, l_iFirstSide, l_iCrossing};
            io_SplittedTris.Triangle(i) = l_First;
            io_vSplitInfo[i].m_pCurrent = l_pEntry->m_pNext;
            const Geometry::GTriangleIndex l_Second = {l_iVertex, l_iCrossing, l_iSecondSide};
            io_SplittedTris.AddTriangle(l_Second);
            io_vSplitInfo.push_back(io_vSplitInfo[i]);
            if (Geometry::SignedArea(l_pEntry->m_Point, l_pEntry->m_pNext->m_Point, l_Points[l_iSide]) >= 0.f)
            {
               io_vSplitInfo.back().m_SplitPos = io_vSplitInfo[i].m_CurPos;
               io_vSplitInfo[i].m_SplitPos = l_Result;
            }
            else
            {
               io_vSplitInfo[i].m_SplitPos = io_vSplitInfo[i].m_CurPos;
               io_vSplitInfo.back().m_SplitPos = l_Result;
            }
            --i;
         }
         else if ((l_iEntrySides == 3 || l_iEntrySides == 5 || l_iEntrySides == 6) &&
                  !Geometry::PointIsInsideTriangleCWStrict(l_Points, l_pEntry->m_pNext->m_Point))
         {
            UINT32 l_pSides[2] = {INVALID_INDEX, INVALID_INDEX};
            UINT32 l_iShared = INVALID_INDEX;
            switch (l_iEntrySides)
            {
            case 3: l_pSides[0] = 0; l_pSides[1] = l_iShared = 1; break;
            case 5: l_pSides[0] = 2; l_pSides[1] = l_iShared = 3; break;
            case 6: l_pSides[0] = 1; l_pSides[1] = l_iShared = 2; break;
            }
            const UINT32 l_iAfter = l_iShared + 1;
            GPoint2D l_FirstCrossing;
            l_FirstCrossing = Geometry::SegmentIntersection(l_Points[l_pSides[0]], l_Points[l_pSides[0] + 1],
                                                            l_pEntry->m_Point, l_pEntry->m_pNext->m_Point);
            GPoint2D l_SecondCrossing;
            l_SecondCrossing = Geometry::SegmentIntersection(l_Points[l_pSides[1]], l_Points[l_pSides[1] + 1],
                                                             l_pEntry->m_Point, l_pEntry->m_pNext->m_Point);
            if (Geometry::PointIsInsideTriangleCW(l_Points, l_pEntry->m_pNext->m_Point))
               l_pEntry = l_pEntry->m_pNext;
            const UINT32 l_iFirst = io_SplittedShape.NbPositions();
            const UINT32 l_iSharedVertex = l_pVertices[l_iShared];
            io_SplittedShape.AddPosition(GVector3D<REAL32>(l_FirstCrossing));
            io_SplittedShape.AddPosition(GVector3D<REAL32>(l_SecondCrossing));
            const UINT32 l_iSecond = l_iFirst + 1;
            const Geometry::GTriangleIndex l_First = {l_iSharedVertex, l_iSecond, l_iFirst};
            io_SplittedTris.Triangle(i) = l_First;
            io_vSplitInfo[i].m_pCurrent = l_pEntry->m_pNext;
            const Geometry::GTriangleIndex l_Second = {l_pVertices[l_iAfter], l_iFirst, l_iSecond};
            io_SplittedTris.AddTriangle(l_Second);
            io_vSplitInfo.push_back(io_vSplitInfo[i]);
            const Geometry::GTriangleIndex l_Third = {l_pVertices[l_iAfter + 1], l_iFirst, l_pVertices[l_iAfter]};
            io_SplittedTris.AddTriangle(l_Third);
            io_vSplitInfo.push_back(io_vSplitInfo[i]);
            if (Geometry::SignedArea(l_pEntry->m_Point, l_pEntry->m_pNext->m_Point, l_Points[l_iShared]) >= 0.f)
            {
               io_vSplitInfo[i].m_SplitPos = l_Result;
               io_vSplitInfo.back().m_SplitPos = io_vSplitInfo[i].m_CurPos;
               (io_vSplitInfo.end() - 2)->m_SplitPos = io_vSplitInfo[i].m_CurPos;
            }
            else
            {
               io_vSplitInfo[i].m_SplitPos = io_vSplitInfo[i].m_CurPos;
               io_vSplitInfo.back().m_SplitPos = l_Result;
               (io_vSplitInfo.end() - 2)->m_SplitPos = l_Result;
            }
            --i;
         }
         else
         {
            GContourNode* l_pExit = l_pEntry;
            bool l_bExit;
            do
            {
               l_bExit = !Geometry::PointIsInsideTriangleCWStrict(l_Points, l_pExit->m_pNext->m_Point);
               if (!l_bExit)
                  l_pExit = l_pExit->m_pNext;
            }
            while (!l_bExit);
            GContourNode* l_pNextOutside = l_pExit->m_pNext;
            UINT32 l_iExitSides = 0;
            for (UINT32 j = 0; j < 3; ++j)
            {
               if (Geometry::SegmentIsIntersecting(l_Points[j], l_Points[j + 1],
                                                   l_pExit->m_Point, l_pNextOutside->m_Point))
                  l_iExitSides |= 1 << j;
            }
            if (l_pExit == l_pEntry)
            {
               l_SplitInfo.m_pCurrent = l_pNextOutside;
               continue;
            }

            UINT32 l_iEntrySide = INVALID_INDEX;
            UINT32 l_iExitSide = INVALID_INDEX;
            if (l_iEntrySides & 1)
               l_iEntrySide = 0;
            else if (l_iEntrySides & 2)
               l_iEntrySide = 1;
            else if (l_iEntrySides & 4)
               l_iEntrySide = 2;
            if (l_iExitSides & 1)
               l_iExitSide = 0;
            else if (l_iExitSides & 2)
               l_iExitSide = 1;
            else if (l_iExitSides & 4)
               l_iExitSide = 2;
            GPoint2D l_Entry;
            GPoint2D l_Exit;
            l_Entry = Geometry::SegmentIntersection(l_Points[l_iEntrySide], l_Points[l_iEntrySide + 1],
                                                    l_pEntry->m_Point, l_pEntry->m_pNext->m_Point);
            l_Exit = Geometry::SegmentIntersection(l_Points[l_iExitSide], l_Points[l_iExitSide + 1],
                                                   l_pExit->m_Point, l_pNextOutside->m_Point);
            if (l_iExitSide < l_iEntrySide ||
                (l_iExitSide == l_iEntrySide &&
                 l_Exit.DistanceSquared(l_Points[l_iEntrySide]) < l_Entry.DistanceSquared(l_Points[l_iEntrySide])))
               l_iExitSide += 3;

            const UINT32 l_iEntryIndex = io_SplittedShape.NbPositions();
            io_SplittedShape.AddPosition(GVector3D<REAL32>(l_Entry));
            io_SplittedShape.AddPosition(GVector3D<REAL32>(l_Exit));
            const UINT32 l_iExitIndex = l_iEntryIndex + 1;
            Geometry::GFace<Geometry::GPolygonIndexed> l_First;
            Geometry::GPolygonIndexed& l_FirstPolygon = l_First.Outer();
            l_FirstPolygon.NbIndexes(1);
            l_FirstPolygon.Index(0) = l_iEntryIndex;
            UINT32 l_iFirstIndex = 1;
            for (const GContourNode* l_pNode = l_pEntry->m_pNext; l_pNode != l_pExit->m_pNext; l_pNode = l_pNode->m_pNext)
            {
               l_FirstPolygon.NbIndexes(l_iFirstIndex + 1);
               l_FirstPolygon.Index(l_iFirstIndex++) = l_pNode->m_iIndex;
            }
            l_FirstPolygon.NbIndexes(l_iFirstIndex + 1);
            l_FirstPolygon.Index(l_iFirstIndex++) = l_iExitIndex;
            for (UINT32 j = l_iExitSide; j != l_iEntrySide; --j)
            {
               l_FirstPolygon.NbIndexes(l_iFirstIndex + 1);
               l_FirstPolygon.Index(l_iFirstIndex++) = l_pVertices[j];
            }

            Geometry::GTriangleListIndexed l_FirstTris;
            l_First.ConvertToTriangleList(io_SplittedShape, l_FirstTris);
            if (l_FirstTris.NbTriangles() < 1)
               io_vSplitInfo[i].m_pCurrent = l_pExit->m_pNext;
            else
            {
               io_SplittedTris.Triangle(i) = l_FirstTris.Triangle(0);
               io_vSplitInfo[i].m_pCurrent = l_pExit->m_pNext;
               io_vSplitInfo[i].m_SplitPos = l_Result;
               for (UINT32 j = 1; j < l_FirstTris.NbTriangles(); ++j)
               {
                  io_SplittedTris.AddTriangle(l_FirstTris.Triangle(j));
                  io_vSplitInfo.push_back(io_vSplitInfo[i]);
               }
            }

            Geometry::GFace<Geometry::GPolygonIndexed> l_Second;
            Geometry::GPolygonIndexed& l_SecondPolygon = l_Second.Outer();
            l_SecondPolygon.NbIndexes(1);
            l_SecondPolygon.Index(0) = l_iExitIndex;
            UINT32 l_iSecondIndex = 1;
            const GContourNode* l_pNode = l_pExit;
            do
            {
               l_SecondPolygon.NbIndexes(l_iSecondIndex + 1);
               l_SecondPolygon.Index(l_iSecondIndex++) = l_pNode->m_iIndex;
               l_pNode = l_pNode->m_pPrev;
            }
            while (l_pNode != l_pEntry);
            l_SecondPolygon.NbIndexes(l_iSecondIndex + 1);
            l_SecondPolygon.Index(l_iSecondIndex++) = l_iEntryIndex;
            for (UINT32 j = l_iEntrySide + 3; j != l_iExitSide; --j)
            {
               l_SecondPolygon.NbIndexes(l_iSecondIndex + 1);
               l_SecondPolygon.Index(l_iSecondIndex++) = l_pVertices[j];
            }

            Geometry::GTriangleListIndexed l_SecondTris;
            l_Second.ConvertToTriangleList(io_SplittedShape, l_SecondTris);
            GSplitInfo l_Info = io_vSplitInfo[i];
            l_Info.m_SplitPos = io_vSplitInfo[i].m_CurPos;
            for (UINT32 j = 0; j < l_SecondTris.NbTriangles(); ++j)
            {
               io_SplittedTris.AddTriangle(l_SecondTris.Triangle(j));
               io_vSplitInfo.push_back(l_Info);
            }
            --i;
         }
      }
      else
      {
         const GPoint2D l_Center = l_Points[0] + ((l_Points[2] + l_Points[1]) * 0.5f - l_Points[0]) * (2.f / 3.f);
         if (PointIsInsideContour(in_Contour, l_Center))
            l_SplitInfo.m_SplitPos = l_Result;
         else
            l_SplitInfo.m_SplitPos = l_SplitInfo.m_CurPos;
      }
   }

   for (UINT32 i = 0; i < io_vSplitInfo.size(); ++i)
   {
      io_vSplitInfo[i].m_CurPos = io_vSplitInfo[i].m_SplitPos;
      io_vSplitInfo[i].m_SplitPos = SPLIT_UNKNOWN;
      io_vSplitInfo[i].m_pStart = NULL;
      io_vSplitInfo[i].m_pCurrent = NULL;
   }
   return true;
}

template <typename TPoly>
bool CGFX_Helper::SplitFacetListTemplate(Geometry::GShape& io_SplittedShape,
                                        const Geometry::GFacetList& in_SplittedFacetList,
                                        const Geometry::GShape& in_SplittingShape,
                                        const Geometry::GFaceList<TPoly>& in_SplittingFace,
                                        Geometry::GFacetList* out_pOutsideFacetList,
                                        Geometry::GFacetList* out_pInsideFacetList,
                                        Geometry::GFacetList* out_pUnknownFacetList)
{
   if (in_SplittedFacetList.Type() != Geometry::FACETS_TRIANGLE || !in_SplittedFacetList.Indexed())
      return false;

   GContourList l_Contours;
   BuildContourList(in_SplittingShape, in_SplittingFace, l_Contours, io_SplittedShape);
   Geometry::GTriangleListIndexed l_Triangles(in_SplittedFacetList.TriangleListIndexed());
   vector<GSplitInfo> l_SplitInfo;
   l_SplitInfo.resize(l_Triangles.NbTriangles());
   UINT32 l_iContour = 0;
   for (UINT32 i = 0; i < in_SplittingFace.NbFaces(); ++i)
   {
      GContour& l_Outer = l_Contours.m_Elems[l_iContour];
      if (l_Outer.m_BoundRect.Height() != 0.f && l_Outer.m_BoundRect.Width() != 0.f)
         SplitFacetListWithContour(io_SplittedShape, l_Triangles, l_SplitInfo, l_Outer, false);
      ++l_iContour;
      for (UINT32 j = 0; j < in_SplittingFace.Face(i).NbInners(); ++j, ++l_iContour)
         SplitFacetListWithContour(io_SplittedShape, l_Triangles, l_SplitInfo, l_Contours.m_Elems[l_iContour], true);
   }

   if (out_pOutsideFacetList)
   {
      UINT32 l_iSelected = 0;
      for (UINT32 i = 0; i < l_Triangles.NbTriangles(); ++i)
      {
         if (l_SplitInfo[i].m_CurPos == SPLIT_OUTSIDE)
            ++l_iSelected;
      }
      out_pOutsideFacetList->Type(in_SplittedFacetList.Type(), in_SplittedFacetList.Indexed());
      Geometry::GTriangleListIndexed& l_Outside = out_pOutsideFacetList->TriangleListIndexed();
      l_Outside.NbTriangles(l_iSelected);
      UINT32 l_iOutput = 0;
      for (UINT32 i = 0; i < l_Triangles.NbTriangles(); ++i)
      {
         if (l_SplitInfo[i].m_CurPos == SPLIT_OUTSIDE)
            l_Outside.Triangle(l_iOutput++) = l_Triangles.Triangle(i);
      }
   }
   if (out_pInsideFacetList)
   {
      UINT32 l_iSelected = 0;
      for (UINT32 i = 0; i < l_Triangles.NbTriangles(); ++i)
      {
         if (l_SplitInfo[i].m_CurPos == SPLIT_INSIDE)
            ++l_iSelected;
      }
      out_pInsideFacetList->Type(in_SplittedFacetList.Type(), in_SplittedFacetList.Indexed());
      Geometry::GTriangleListIndexed& l_Inside = out_pInsideFacetList->TriangleListIndexed();
      l_Inside.NbTriangles(l_iSelected);
      UINT32 l_iOutput = 0;
      for (UINT32 i = 0; i < l_Triangles.NbTriangles(); ++i)
      {
         if (l_SplitInfo[i].m_CurPos == SPLIT_INSIDE)
            l_Inside.Triangle(l_iOutput++) = l_Triangles.Triangle(i);
      }
   }
   if (out_pUnknownFacetList)
   {
      UINT32 l_iSelected = 0;
      for (UINT32 i = 0; i < l_Triangles.NbTriangles(); ++i)
      {
         if (l_SplitInfo[i].m_CurPos == SPLIT_UNKNOWN)
            ++l_iSelected;
      }
      out_pUnknownFacetList->Type(in_SplittedFacetList.Type(), in_SplittedFacetList.Indexed());
      Geometry::GTriangleListIndexed& l_Unknown = out_pUnknownFacetList->TriangleListIndexed();
      l_Unknown.NbTriangles(l_iSelected);
      UINT32 l_iOutput = 0;
      for (UINT32 i = 0; i < l_Triangles.NbTriangles(); ++i)
      {
         if (l_SplitInfo[i].m_CurPos == SPLIT_UNKNOWN)
            l_Unknown.Triangle(l_iOutput++) = l_Triangles.Triangle(i);
      }
   }
   return true;
}

bool CGFX_Helper::SplitFacetList(Geometry::GShape& io_SplittedShape,
                                const Geometry::GFacetList& in_SplittedFacetList,
                                const Geometry::GShape& in_SplittingShape,
                                const Geometry::GFaceList<Geometry::GPolygon>& in_SplittingFace,
                                Geometry::GFacetList* out_pOutsideFacetList,
                                Geometry::GFacetList* out_pInsideFacetList,
                                Geometry::GFacetList* out_pUnknownFacetList)
{
   return SplitFacetListTemplate(io_SplittedShape, in_SplittedFacetList, in_SplittingShape, in_SplittingFace,
                                 out_pOutsideFacetList, out_pInsideFacetList, out_pUnknownFacetList);
}

bool CGFX_Helper::SplitFacetList(Geometry::GShape& io_SplittedShape,
                                const Geometry::GFacetList& in_SplittedFacetList,
                                const Geometry::GShape& in_SplittingShape,
                                const Geometry::GFaceList<Geometry::GPolygonIndexed>& in_SplittingFace,
                                Geometry::GFacetList* out_pOutsideFacetList,
                                Geometry::GFacetList* out_pInsideFacetList,
                                Geometry::GFacetList* out_pUnknownFacetList)
{
   return SplitFacetListTemplate(io_SplittedShape, in_SplittedFacetList, in_SplittingShape, in_SplittingFace,
                                 out_pOutsideFacetList, out_pInsideFacetList, out_pUnknownFacetList);
}

template <typename TPoly>
bool CGFX_Helper::SplitMeshTemplate(GFX::GMesh* io_SplitedMesh, const Geometry::GShape& in_SplittingShape,
                                    const Geometry::GFaceList<TPoly>& in_SplittingFace)
{
   GContourList l_Contours;
   BuildContourList(in_SplittingShape, in_SplittingFace, l_Contours, io_SplitedMesh->Shape());
   const UINT32 l_iGroups = io_SplitedMesh->NbFacetGroups();
   io_SplitedMesh->NbFacetGroups(l_iGroups * 3);
   for (UINT32 i = 0; i < l_iGroups; ++i)
   {
      Geometry::GFacetList& l_Facets = io_SplitedMesh->FacetGroup(i).Facets();
      if (l_Facets.Type() == Geometry::FACETS_TRIANGLE && l_Facets.Indexed())
      {
         Geometry::GTriangleListIndexed l_Triangles(l_Facets.TriangleListIndexed());
         vector<GSplitInfo> l_SplitInfo;
         l_SplitInfo.resize(l_Triangles.NbTriangles());
         UINT32 l_iContour = 0;
         for (UINT32 j = 0; j < in_SplittingFace.NbFaces(); ++j)
         {
            GContour& l_Outer = l_Contours.m_Elems[l_iContour];
            if (l_Outer.m_BoundRect.Height() != 0.f && l_Outer.m_BoundRect.Width() != 0.f)
               SplitFacetListWithContour(io_SplitedMesh->Shape(), l_Triangles, l_SplitInfo, l_Outer, false);
            ++l_iContour;
            for (UINT32 k = 0; k < in_SplittingFace.Face(j).NbInners(); ++k, ++l_iContour)
               SplitFacetListWithContour(io_SplitedMesh->Shape(), l_Triangles, l_SplitInfo, l_Contours.m_Elems[l_iContour], true);
         }

         {
            UINT32 l_iSelected = 0;
            for (UINT32 j = 0; j < l_Triangles.NbTriangles(); ++j)
            {
               if (l_SplitInfo[j].m_CurPos == SPLIT_OUTSIDE)
                  ++l_iSelected;
            }
            GFX::GFacetGroup& l_Group = io_SplitedMesh->FacetGroup(i);
            l_Group.Facets().Type(l_Facets.Type(), l_Facets.Indexed());
            Geometry::GTriangleListIndexed& l_Outside = io_SplitedMesh->FacetGroup(i).Facets().TriangleListIndexed();
            l_Outside.NbTriangles(l_iSelected);
            UINT32 l_iOutput = 0;
            for (UINT32 j = 0; j < l_Triangles.NbTriangles(); ++j)
            {
               if (l_SplitInfo[j].m_CurPos == SPLIT_OUTSIDE)
                  l_Outside.Triangle(l_iOutput++) = l_Triangles.Triangle(j);
            }
         }
         {
            UINT32 l_iSelected = 0;
            for (UINT32 j = 0; j < l_Triangles.NbTriangles(); ++j)
            {
               if (l_SplitInfo[j].m_CurPos == SPLIT_INSIDE)
                  ++l_iSelected;
            }
            GFX::GFacetGroup& l_Group = io_SplitedMesh->FacetGroup(i + l_iGroups);
            l_Group.Facets().Type(l_Facets.Type(), l_Facets.Indexed());
            Geometry::GTriangleListIndexed& l_Inside = io_SplitedMesh->FacetGroup(i + l_iGroups).Facets().TriangleListIndexed();
            l_Inside.NbTriangles(l_iSelected);
            UINT32 l_iOutput = 0;
            for (UINT32 j = 0; j < l_Triangles.NbTriangles(); ++j)
            {
               if (l_SplitInfo[j].m_CurPos == SPLIT_INSIDE)
                  l_Inside.Triangle(l_iOutput++) = l_Triangles.Triangle(j);
            }
         }
         {
            UINT32 l_iSelected = 0;
            for (UINT32 j = 0; j < l_Triangles.NbTriangles(); ++j)
            {
               if (l_SplitInfo[j].m_CurPos == SPLIT_UNKNOWN)
                  ++l_iSelected;
            }
            GFX::GFacetGroup& l_Group = io_SplitedMesh->FacetGroup(i + 2 * l_iGroups);
            l_Group.Facets().Type(l_Facets.Type(), l_Facets.Indexed());
            Geometry::GTriangleListIndexed& l_Unknown = io_SplitedMesh->FacetGroup(i + 2 * l_iGroups).Facets().TriangleListIndexed();
            l_Unknown.NbTriangles(l_iSelected);
            UINT32 l_iOutput = 0;
            for (UINT32 j = 0; j < l_Triangles.NbTriangles(); ++j)
            {
               if (l_SplitInfo[j].m_CurPos == SPLIT_UNKNOWN)
                  l_Unknown.Triangle(l_iOutput++) = l_Triangles.Triangle(j);
            }
         }
      }
   }
   return true;
}

bool CGFX_Helper::SplitMesh(GFX::GMesh* io_SplitedMesh, const Geometry::GShape& in_SplittingShape,
                            const Geometry::GFaceList<Geometry::GPolygon>& in_SplittingFace)
{
   return SplitMeshTemplate(io_SplitedMesh, in_SplittingShape, in_SplittingFace);
}

bool CGFX_Helper::SplitMesh(GFX::GMesh* io_SplitedMesh, const Geometry::GShape& in_SplittingShape,
                            const Geometry::GFaceList<Geometry::GPolygonIndexed>& in_SplittingFace)
{
   return SplitMeshTemplate(io_SplitedMesh, in_SplittingShape, in_SplittingFace);
}

namespace
{
   typedef GVector2D<REAL64> GDoublePoint2D;

   struct GMeshSplitTriangle;
   struct GMeshTriangleSplit;

   struct GTriangleQuadNode
   {
      Geometry::GRectangle<REAL32> m_Bounds;
      vector<GMeshSplitTriangle*> m_Triangles;
   };

   typedef GQuadTree<GTriangleQuadNode> GTriangleQuadTree;

   struct GMeshSplitEdge
   {
      GMeshSplitTriangle* m_pTriangle;
      UINT32 m_iSide;
   };

   struct GMeshSplitTriangle
   {
      GPoint2D m_Points[4];
      UINT32 m_pVertices[4];
      GMeshSplitEdge m_Neighbors[3];
      GTriangleQuadTree::GNode m_Node;
      GMeshTriangleSplit* m_pSplit;

      GMeshSplitTriangle()
      {
         for (UINT32 i = 0; i < 3; ++i)
            m_Neighbors[i].m_pTriangle = NULL;
         m_pSplit = NULL;
      }
   };

   typedef pair<UINT32, UINT32> GMeshEdgeKey;
   typedef map<GMeshEdgeKey, GMeshSplitEdge, greater<GMeshEdgeKey> > GMeshEdges;

   void DivideTriangleBounds(GTriangleQuadTree::GNode in_Node, INT32 in_iDepth)
   {
      const GPoint2D l_Center = in_Node.Data().m_Bounds.Center();
      in_Node.AddQuadChildren();
      GTriangleQuadNode l_Child;
      Geometry::GRectangle<REAL32>& l_Bounds = l_Child.m_Bounds;
      l_Bounds.Left(in_Node.Data().m_Bounds.Left());
      l_Bounds.Right(l_Center.x);
      l_Bounds.Top(in_Node.Data().m_Bounds.Top());
      l_Bounds.Bottom(l_Center.y);
      in_Node.Child(0).Data() = l_Child;

      l_Bounds.Left(l_Center.x);
      l_Bounds.Right(in_Node.Data().m_Bounds.Right());
      in_Node.Child(1).Data() = l_Child;

      l_Bounds.Left(in_Node.Data().m_Bounds.Left());
      l_Bounds.Right(l_Center.x);
      l_Bounds.Top(l_Center.y);
      l_Bounds.Bottom(in_Node.Data().m_Bounds.Bottom());
      in_Node.Child(2).Data() = l_Child;

      l_Bounds.Left(l_Center.x);
      l_Bounds.Right(in_Node.Data().m_Bounds.Right());
      in_Node.Child(3).Data() = l_Child;
      if (in_iDepth != 0)
      {
         for (UINT32 i = 0; i < in_Node.NbChildren(); ++i)
            DivideTriangleBounds(in_Node.Child(i), in_iDepth - 1);
      }
   }

   GTriangleQuadTree::GNode FindTriangleNode(const GPoint2D& in_A, const GPoint2D& in_B,
                                             const GPoint2D& in_C, GTriangleQuadTree::GNode in_Node)
   {
      const UINT32 l_iChildren = in_Node.NbChildren();
      for (UINT32 i = 0; i < l_iChildren; ++i)
      {
         const Geometry::GRectangle<REAL32>& l_Bounds = in_Node.Child(i).Data().m_Bounds;
         if (l_Bounds.PointInRect(in_A) && l_Bounds.PointInRect(in_B) && l_Bounds.PointInRect(in_C))
            return FindTriangleNode(in_A, in_B, in_C, in_Node.Child(i));
      }
      return in_Node;
   }

   GMeshEdgeKey MeshEdgeKey(const GMeshSplitTriangle& in_Triangle, UINT32 in_iSide)
   {
      const UINT32 l_iFirst = in_Triangle.m_pVertices[in_iSide];
      const UINT32 l_iSecond = in_Triangle.m_pVertices[in_iSide + 1];
      if (l_iFirst < l_iSecond)
         return make_pair(l_iFirst, l_iSecond);
      return make_pair(l_iSecond, l_iFirst);
   }

   void PairNodeEdges(GTriangleQuadTree::GNode in_Node, void* in_pEdges)
   {
      GMeshEdges& l_Edges = *static_cast<GMeshEdges*>(in_pEdges);
      for (UINT32 i = 0; i < in_Node.Data().m_Triangles.size(); ++i)
      {
         GMeshSplitTriangle* l_pTriangle = in_Node.Data().m_Triangles[i];
         for (UINT32 j = 0; j < 3; ++j)
         {
            const GMeshEdgeKey l_Key = MeshEdgeKey(*l_pTriangle, j);
            GMeshEdges::iterator l_Other = l_Edges.find(l_Key);
            if (l_Other != l_Edges.end())
            {
               const GMeshSplitEdge& l_Neighbor = l_Other->second;
               l_Neighbor.m_pTriangle->m_Neighbors[l_Neighbor.m_iSide].m_pTriangle = l_pTriangle;
               l_Neighbor.m_pTriangle->m_Neighbors[l_Neighbor.m_iSide].m_iSide = j;
               l_pTriangle->m_Neighbors[j] = l_Neighbor;
               l_Edges.erase(l_Other);
            }
            else
            {
               const GMeshSplitEdge l_Edge = {l_pTriangle, j};
               l_Edges.insert(make_pair(l_Key, l_Edge));
            }
         }
      }
   }

   GMeshSplitTriangle* FindMeshTriangleInNode(const GPoint2D& in_Point, GTriangleQuadTree::GNode in_Node)
   {
      for (UINT32 i = 0; i < in_Node.Data().m_Triangles.size(); ++i)
      {
         GMeshSplitTriangle* l_pTriangle = in_Node.Data().m_Triangles[i];
         const GPoint2D* l_pPoints = l_pTriangle->m_Points;
         const GDoublePoint2D l_Points[] = {l_pPoints[0], l_pPoints[1], l_pPoints[2]};
         if (Geometry::PointIsInsideTriangleCW(l_Points, GDoublePoint2D(in_Point)))
            return l_pTriangle;
      }
      const UINT32 l_iChildren = in_Node.NbChildren();
      for (UINT32 i = 0; i < l_iChildren; ++i)
      {
         if (in_Node.Child(i).Data().m_Bounds.PointInRect(in_Point))
            return FindMeshTriangleInNode(in_Point, in_Node.Child(i));
      }
      return NULL;
   }

   GMeshSplitTriangle* FindMeshTriangle(const GPoint2D& in_Point, GTriangleQuadTree::GNode in_Node)
   {
      if (in_Node.Data().m_Bounds.PointInRect(in_Point))
         return FindMeshTriangleInNode(in_Point, in_Node);
      return NULL;
   }

   struct GMeshPathEnd
   {
      UINT32 m_iPath;
      bool m_bStart;
   };

   typedef GList<UINT32> GMeshPathIndexes;
   typedef GList<GMeshPathEnd> GMeshPathEnds;

   struct GMeshContourPath
   {
      GMeshPathIndexes m_Indexes;
      bool m_bUsed;
      UINT32 m_iStartSide;
      UINT32 m_iEndSide;
      GMeshPathEnds::GIterator m_Start;
      GMeshPathEnds::GIterator m_End;

      GMeshContourPath()
         : m_bUsed(false), m_iStartSide(INVALID_INDEX), m_iEndSide(INVALID_INDEX)
      {
      }

      void Reverse();
   };

   struct GMeshTriangleSplit
   {
      vector<GMeshContourPath> m_Paths;
      GMeshPathEnds m_Sides[3];
      GMeshSplitTriangle* m_pTriangle;
      bool m_bPending;
      UINT32 m_iPath;

      GMeshTriangleSplit(GMeshSplitTriangle* in_pTriangle)
         : m_pTriangle(in_pTriangle), m_bPending(false), m_iPath(INVALID_INDEX)
      {
      }

      void StartPath(UINT32 in_iSide, UINT32 in_iIndex, bool in_bPending);

      void EndPath(UINT32 in_iSide, UINT32 in_iIndex)
      {
         GMeshContourPath& l_Path = m_Paths[m_iPath];
         l_Path.m_Indexes.PushBack(in_iIndex);
         const GMeshPathEnd l_End = {m_iPath, false};
         const GMeshPathEnds::GIterator l_EndPoint = m_Sides[in_iSide].PushBack(l_End);
         l_Path.m_iEndSide = in_iSide;
         l_Path.m_End = l_EndPoint;
         m_bPending = false;
      }

      void Finalize(const Geometry::GShape& in_Shape);
   };

   typedef stdext::hash_set<GMeshTriangleSplit*> GMeshSplits;

   UINT32 g_pMeshSideFromMask[] = {INVALID_INDEX, 0, 1, INVALID_INDEX, 2, INVALID_INDEX, INVALID_INDEX, INVALID_INDEX};
   UINT32 g_pMeshVertexFromMask[] = {INVALID_INDEX, INVALID_INDEX, INVALID_INDEX, 1, INVALID_INDEX, 0, 2, INVALID_INDEX};
   UINT32 g_pMeshSidesAtVertex[] = {5, 3, 6};
   UINT32 g_pMeshPreviousSide[] = {2, 0, 1};
   UINT32 g_pMeshNextSide[] = {1, 2, 0};

   void RemovePathEnd(GMeshPathEnds::GIterator in_EndPoint)
   {
      if (in_EndPoint.IsValid())
         in_EndPoint.Container()->Remove(in_EndPoint);
   }

   void GMeshTriangleSplit::StartPath(UINT32 in_iSide, UINT32 in_iIndex, bool in_bPending)
   {
      if (!m_bPending)
      {
         ++m_iPath;
         m_Paths.resize(m_iPath + 1);
      }
      else
      {
         RemovePathEnd(m_Paths[m_iPath].m_Start);
         RemovePathEnd(m_Paths[m_iPath].m_End);
         m_Paths[m_iPath].m_Indexes.Size(0);
         m_Paths[m_iPath].m_iStartSide = INVALID_INDEX;
         m_Paths[m_iPath].m_Start = GMeshPathEnds::GIterator();
         m_Paths[m_iPath].m_iEndSide = INVALID_INDEX;
         m_Paths[m_iPath].m_End = GMeshPathEnds::GIterator();
      }

      GMeshContourPath& l_Path = m_Paths[m_iPath];
      l_Path.m_Indexes.PushBack(in_iIndex);
      if (in_iSide != INVALID_INDEX)
      {
         const GMeshPathEnd l_Start = {m_iPath, true};
         const GMeshPathEnds::GIterator l_EndPoint = m_Sides[in_iSide].PushBack(l_Start);
         l_Path.m_iStartSide = in_iSide;
         l_Path.m_Start = l_EndPoint;
      }
      m_bPending = in_bPending;
   }

   void GMeshContourPath::Reverse()
   {
      swap(m_iStartSide, m_iEndSide);
      // BUG: The original swaps the start iterator with itself.
      swap(m_Start, m_Start);
      if (m_Start.IsValid())
         m_Start().m_bStart = true;
      if (m_End.IsValid())
         m_End().m_bStart = false;

      GMeshPathIndexes::GIterator l_First = m_Indexes.Begin();
      GMeshPathIndexes::GIterator l_Last = m_Indexes.End();
      if (l_First != l_Last)
      {
         for (--l_Last; l_First != l_Last && l_Last.Next() != l_First; --l_Last, ++l_First)
            m_Indexes.Swap(l_First, l_Last);
      }
   }

   inline UINT32 MeshPointSides(const REAL64 in_Areas[3], UINT32& out_iSides)
   {
      out_iSides = 0;
      UINT32 l_iCount = 0;
      if (in_Areas[0] == 0.0)
      {
         out_iSides = 1;
         l_iCount = 1;
      }
      if (in_Areas[1] == 0.0)
      {
         out_iSides |= 2;
         ++l_iCount;
      }
      if (in_Areas[2] == 0.0)
      {
         out_iSides |= 4;
         ++l_iCount;
      }
      return l_iCount;
   }

   UINT32 MeshVertexAtIndex(const GMeshSplitTriangle& in_Triangle, UINT32 in_iIndex)
   {
      UINT32 i = 0;
      while (in_Triangle.m_pVertices[i] != in_iIndex && i < 3)
         ++i;
      return i;
   }

   void SortMeshBoundary(const Geometry::GShape& in_Shape, GMeshTriangleSplit& io_Split, UINT32 in_iSide)
   {
      GMeshPathEnds& l_Side = io_Split.m_Sides[in_iSide];
      if (l_Side.Begin() == l_Side.End())
         return;
      const UINT32 l_iCount = l_Side.Size();
      if (l_iCount <= 1)
         return;
      const GPoint2D& l_Vertex = io_Split.m_pTriangle->m_Points[in_iSide];
      for (UINT32 i = 0; i < l_iCount; ++i)
      {
         GMeshPathEnds::GIterator l_First = l_Side.Begin();
         const GMeshContourPath& l_Path = io_Split.m_Paths[l_First().m_iPath];
         UINT32 l_iIndex;
         UINT32 l_iOther;
         if (l_First().m_bStart)
         {
            l_iIndex = l_Path.m_Indexes.Begin()();
            l_iOther = l_Path.m_Indexes.End().Prev()();
         }
         else
         {
            l_iIndex = l_Path.m_Indexes.End().Prev()();
            l_iOther = l_Path.m_Indexes.Begin()();
         }
         REAL32 l_Distance = l_Vertex.DistanceSquared(GPoint2D(in_Shape.Position(l_iIndex)));
         for (UINT32 j = 0; j < l_iCount - i - 1; ++j)
         {
            GMeshPathEnds::GIterator l_Second = l_First.Next();
            UINT32 l_iNext;
            UINT32 l_iOpposite;
            if (l_Second().m_bStart)
            {
               l_iNext = io_Split.m_Paths[l_Second().m_iPath].m_Indexes.Begin()();
               l_iOpposite = io_Split.m_Paths[l_Second().m_iPath].m_Indexes.End().Prev()();
            }
            else
            {
               l_iNext = io_Split.m_Paths[l_Second().m_iPath].m_Indexes.End().Prev()();
               l_iOpposite = io_Split.m_Paths[l_Second().m_iPath].m_Indexes.Begin()();
            }
            const REAL32 l_NextDistance = l_Vertex.DistanceSquared(GPoint2D(in_Shape.Position(l_iNext)));
            if (l_Distance > l_NextDistance)
            {
               l_Side.Swap(l_First, l_Second);
               continue;
            }
            if (l_Distance == l_NextDistance &&
                Geometry::SignedArea<REAL64>(in_Shape.Position(l_iIndex), in_Shape.Position(l_iOther),
                                               in_Shape.Position(l_iOpposite)) <= 0.0)
            {
               l_Side.Swap(l_First, l_Second);
               continue;
            }
            l_First = l_Second;
            l_iIndex = l_iNext;
            l_iOther = l_iOpposite;
            l_Distance = l_NextDistance;
         }
      }
   }

   void GMeshTriangleSplit::Finalize(const Geometry::GShape& in_Shape)
   {
      if (m_bPending)
      {
         RemovePathEnd(m_Paths[m_iPath].m_Start);
         RemovePathEnd(m_Paths[m_iPath].m_End);
         m_Paths.resize(m_iPath);
         m_bPending = false;
      }

      for (UINT32 i = 0; i < m_Paths.size(); ++i)
      {
         GMeshContourPath& l_Path = m_Paths[i];
         if (!l_Path.m_Start.IsValid())
         {
            for (UINT32 j = (UINT32)m_Paths.size() - 1; j > i; --j)
            {
               if (!m_Paths[j].m_End.IsValid() &&
                   l_Path.m_Indexes.Begin()() == m_Paths[j].m_Indexes.End().Prev()())
               {
                  m_Paths[j].m_Indexes.Remove(m_Paths[j].m_Indexes.End().Prev());
                  m_Paths[i].m_Indexes.Insert(m_Paths[j].m_Indexes, m_Paths[i].m_Indexes.Begin());
                  m_Paths[i].m_iStartSide = m_Paths[j].m_iStartSide;
                  m_Paths[i].m_Start = m_Paths[j].m_Start;
                  m_Paths[i].m_Start().m_iPath = i;
                  m_Paths[j].m_bUsed = true;
                  break;
               }
            }
         }
         else if (!l_Path.m_End.IsValid())
         {
            for (UINT32 j = (UINT32)m_Paths.size() - 1; j > i; --j)
            {
               if (!m_Paths[j].m_Start.IsValid() &&
                   l_Path.m_Indexes.End().Prev()() == m_Paths[j].m_Indexes.Begin()())
               {
                  m_Paths[j].m_Indexes.Remove(m_Paths[j].m_Indexes.Begin());
                  m_Paths[i].m_Indexes.Insert(m_Paths[j].m_Indexes, m_Paths[i].m_Indexes.End());
                  m_Paths[i].m_iEndSide = m_Paths[j].m_iEndSide;
                  m_Paths[i].m_End = m_Paths[j].m_End;
                  m_Paths[i].m_End().m_iPath = i;
                  m_Paths[j].m_bUsed = true;
                  break;
               }
            }
         }
      }

      for (UINT32 i = 0; i < 3; ++i)
         SortMeshBoundary(in_Shape, *this, i);
   }

   typedef pair<UINT32, GMeshPathEnds::GIterator> GMeshPolygonStart;

   void SplitMeshContour(GTriangleQuadTree& io_Tree, UINT32 in_iOffset,
                         Geometry::GShape& io_Shape, const Geometry::GPolygon& in_Contour)
   {
      UINT32 l_iPrevious = in_Contour.NbIndexes() - 1;
      GPoint2D l_Source = io_Shape.Position(in_iOffset + in_Contour.Index(l_iPrevious));
      bool l_bReverse = false;
      GMeshSplitTriangle* l_pTriangle = FindMeshTriangle(l_Source, io_Tree.Root());
      GMeshTriangleSplit* l_pFirstSplit = NULL;
      GMeshTriangleSplit* l_pSplit = NULL;
      GMeshSplits l_Splits;
      for (UINT32 i = 0; i < in_Contour.NbIndexes(); ++i)
      {
         GPoint2D l_Target = io_Shape.Position(in_iOffset + in_Contour.Index(i));
         bool l_bStartOnSide = false;
         if (!l_pTriangle)
         {
            l_pTriangle = FindMeshTriangle(l_Target, io_Tree.Root());
            l_pFirstSplit = NULL;
            if (l_pTriangle)
            {
               swap(l_Source, l_Target);
               swap(l_iPrevious, i);
               l_bReverse = true;
            }
         }

         if (l_pTriangle)
         {
            REAL64 l_Areas[3];
            l_Areas[0] = Geometry::SignedArea<REAL64>(l_pTriangle->m_Points[0], l_pTriangle->m_Points[1], l_Source);
            l_Areas[1] = Geometry::SignedArea<REAL64>(l_pTriangle->m_Points[1], l_pTriangle->m_Points[2], l_Source);
            l_Areas[2] = Geometry::SignedArea<REAL64>(l_pTriangle->m_Points[2], l_pTriangle->m_Points[0], l_Source);
            UINT32 l_iStartSides;
            const UINT32 l_iStartSideCount = MeshPointSides(l_Areas, l_iStartSides);
            UINT32 l_iVertex = g_pMeshVertexFromMask[l_iStartSides];
            if (!l_pFirstSplit)
            {
               if (!l_pTriangle->m_pSplit)
                  l_pTriangle->m_pSplit = new GMeshTriangleSplit(l_pTriangle);
               GMeshTriangleSplit* l_pStartSplit = l_pTriangle->m_pSplit;
               l_Splits.insert(l_pStartSplit);
               if (l_iStartSideCount == 2)
               {
                  l_pStartSplit->StartPath(l_iVertex, l_pTriangle->m_pVertices[l_iVertex], true);
                  l_bStartOnSide = true;
               }
               else if (l_iStartSideCount == 1)
               {
                  l_pStartSplit->StartPath(g_pMeshSideFromMask[l_iStartSides], in_iOffset + in_Contour.Index(l_iPrevious), false);
                  l_bStartOnSide = true;
               }
               else
               {
                  l_pStartSplit->StartPath(INVALID_INDEX, in_iOffset + in_Contour.Index(l_iPrevious), false);
               }
               l_pFirstSplit = l_pStartSplit;
               l_pSplit = l_pStartSplit;
            }

            bool l_bAtStart = true;
            bool l_bComplete = false;
            do
            {
               l_Areas[0] = Geometry::SignedArea<REAL64>(l_pTriangle->m_Points[0], l_pTriangle->m_Points[1], l_Target);
               l_Areas[1] = Geometry::SignedArea<REAL64>(l_pTriangle->m_Points[1], l_pTriangle->m_Points[2], l_Target);
               l_Areas[2] = Geometry::SignedArea<REAL64>(l_pTriangle->m_Points[2], l_pTriangle->m_Points[0], l_Target);
               UINT32 l_iTargetSides;
               const UINT32 l_iTargetSideCount = MeshPointSides(l_Areas, l_iTargetSides);
               if (l_Areas[0] <= 0.0 && l_Areas[1] <= 0.0 && l_Areas[2] <= 0.0)
               {
                  if (l_iTargetSides)
                  {
                     if (l_iTargetSideCount == 2)
                     {
                        const UINT32 l_iTargetVertex = g_pMeshVertexFromMask[l_iTargetSides];
                        if (!(l_iTargetSides & l_iStartSides))
                        {
                           l_pSplit->EndPath(l_iTargetVertex, l_pTriangle->m_pVertices[l_iTargetVertex]);
                        }
                        l_iVertex = l_iTargetVertex;
                        l_iStartSides = (1 << g_pMeshPreviousSide[l_iVertex]) | (1 << l_iVertex);
                        l_pSplit->StartPath(l_iVertex, l_pTriangle->m_pVertices[l_iVertex], true);
                     }
                     else
                     {
                        const UINT32 l_iSide = g_pMeshSideFromMask[l_iTargetSides];
                        if (!(l_iTargetSides & l_iStartSides))
                        {
                           l_pSplit->EndPath(l_iSide, in_iOffset + in_Contour.Index(i));
                        }
                        else
                           l_pSplit->StartPath(l_iSide, in_iOffset + in_Contour.Index(i), false);
                        const GMeshSplitEdge l_Edge = l_pTriangle->m_Neighbors[l_iSide];
                        if (l_Edge.m_pTriangle)
                        {
                           if (!l_Edge.m_pTriangle->m_pSplit)
                              l_Edge.m_pTriangle->m_pSplit = new GMeshTriangleSplit(l_Edge.m_pTriangle);
                           l_pSplit = l_Edge.m_pTriangle->m_pSplit;
                           l_Splits.insert(l_pSplit);
                           l_pSplit->StartPath(l_Edge.m_iSide, in_iOffset + in_Contour.Index(i), false);
                           l_pTriangle = l_Edge.m_pTriangle;
                        }
                        else
                        {
                           l_pSplit->StartPath(l_iSide, in_iOffset + in_Contour.Index(i), true);
                        }
                     }
                  }
                  else
                  {
                     l_pSplit->m_Paths[l_pSplit->m_iPath].m_Indexes.PushBack(in_iOffset + in_Contour.Index(i));
                     l_pSplit->m_bPending = false;
                  }
                  l_bComplete = true;
               }
               else
               {
                  UINT32 l_iHits = 0;
                  // BUG: An intermediate vertex skips the intersection test, so the zero-hit
                  // cleanup below abandons this contour.
                  if (l_bAtStart || l_iVertex == INVALID_INDEX)
                  {
                     const GPoint2D* l_pPoints = l_pTriangle->m_Points;
                     for (UINT32 j = 0; j < 3; ++j)
                     {
                        if (Geometry::SegmentIsIntersecting<REAL64>(l_pPoints[j], l_pPoints[j + 1], l_Source, l_Target))
                           l_iHits |= 1 << j;
                     }
                  }
                  if (!l_iHits)
                  {
                     for (GMeshSplits::iterator l_It = l_Splits.begin(); l_It != l_Splits.end(); ++l_It)
                     {
                        GMeshSplitTriangle* l_pSplitTriangle = (*l_It)->m_pTriangle;
                        SAFE_DELETE(l_pSplitTriangle->m_pSplit);
                     }
                     return;
                  }
                  const UINT32 l_iExit = l_iHits & ~l_iStartSides;
                  if (!l_iExit)
                  {
                     if (l_iVertex != INVALID_INDEX)
                     {
                        UINT32 l_iSide = g_pMeshPreviousSide[l_iVertex];
                        bool l_bFound = false;
                        GMeshSplitEdge l_Edge;
                        bool l_bFirst = true;
                        while (!l_bFound && !l_bComplete)
                        {
                           l_Edge = l_pTriangle->m_Neighbors[l_iSide];
                           while (!l_bFound && l_Edge.m_pTriangle && l_Edge.m_pTriangle != l_pTriangle)
                           {
                              GMeshSplitTriangle* l_pNeighbor = l_Edge.m_pTriangle;
                              const GPoint2D* l_pPoints = l_pNeighbor->m_Points;
                              UINT32 l_iExit = 0;
                              UINT32 l_iHitCount = 0;
                              for (UINT32 j = 0; j < 3; ++j)
                              {
                                 if (Geometry::SegmentIsIntersecting<REAL64>(l_pPoints[j], l_pPoints[j + 1], l_Source, l_Target))
                                 {
                                    l_iExit |= 1 << j;
                                    ++l_iHitCount;
                                 }
                              }
                              if (l_iHitCount == 3)
                              {
                                 if (l_bFirst && l_Areas[l_iSide] == 0.0)
                                 {
                                    // Follow the fan when the segment lies on the entry edge.
                                    const UINT32 l_iCandidate = MeshVertexAtIndex(*l_pNeighbor, l_pTriangle->m_pVertices[l_iVertex]);
                                    l_iExit = g_pMeshSidesAtVertex[l_iCandidate];
                                 }
                                 else
                                 {
                                    l_bFound = true;
                                    l_iVertex = MeshVertexAtIndex(*l_pNeighbor, l_pTriangle->m_pVertices[l_iVertex]);
                                    l_iStartSides = g_pMeshSidesAtVertex[l_iVertex];
                                 }
                              }
                              if (!l_bFound)
                              {
                                 l_iExit &= ~(1 << l_Edge.m_iSide);
                                 l_Edge = l_pNeighbor->m_Neighbors[g_pMeshSideFromMask[l_iExit]];
                              }
                              l_bFirst = false;
                           }
                           if (!l_bFound)
                           {
                              if (l_iSide == l_iVertex || l_Edge.m_pTriangle == l_pTriangle)
                                 l_bComplete = true;
                              else
                              {
                                 l_iSide = g_pMeshNextSide[l_iSide];
                                 l_bFirst = true;
                              }
                           }
                        }

                        if (l_bFound)
                        {
                           GMeshSplitTriangle* l_pNeighbor = l_Edge.m_pTriangle;
                           if (!l_pNeighbor->m_pSplit)
                              l_pNeighbor->m_pSplit = new GMeshTriangleSplit(l_pNeighbor);
                           l_pSplit = l_pNeighbor->m_pSplit;
                           l_Splits.insert(l_pSplit);
                           l_pSplit->StartPath(l_iVertex, l_pNeighbor->m_pVertices[l_iVertex], true);
                           l_pTriangle = l_pNeighbor;
                        }
                        else
                           l_pTriangle = NULL;
                     }
                     else if (l_bAtStart)
                     {
                        const UINT32 l_iSide = g_pMeshSideFromMask[l_iStartSides];
                        const GMeshSplitEdge l_Edge = l_pTriangle->m_Neighbors[l_iSide];
                        if (l_Edge.m_pTriangle)
                        {
                           l_iStartSides = 1 << l_Edge.m_iSide;
                           if (!l_Edge.m_pTriangle->m_pSplit)
                              l_Edge.m_pTriangle->m_pSplit = new GMeshTriangleSplit(l_Edge.m_pTriangle);
                           l_pSplit = l_Edge.m_pTriangle->m_pSplit;
                           l_Splits.insert(l_pSplit);
                           l_pSplit->StartPath(l_Edge.m_iSide, in_iOffset + in_Contour.Index(l_iPrevious), false);
                        }
                        l_pTriangle = l_Edge.m_pTriangle;
                     }
                     else
                        l_bComplete = true;
                     l_iVertex = INVALID_INDEX;
                  }
                  else
                  {
                     const UINT32 l_iSide = g_pMeshSideFromMask[l_iExit];
                     if (l_iSide != INVALID_INDEX)
                     {
                        const UINT32 l_iNextSide = g_pMeshNextSide[l_iSide];
                        bool l_bAtVertex = false;
                        if (l_Areas[l_iNextSide] == 0.0 || l_Areas[l_iSide] == 0.0)
                        {
                           // BUG: The exit mask has already excluded every starting side.
                           if (l_Areas[l_iSide] == 0.0 && (l_iStartSides & (1 << l_iSide)))
                           {
                              l_iVertex = l_iSide;
                              l_iStartSides = g_pMeshSidesAtVertex[l_iVertex];
                              l_bAtVertex = true;
                           }
                           else if (l_Areas[l_iNextSide] == 0.0 && (l_iStartSides & (1 << l_iNextSide)))
                           {
                              l_iVertex = l_iNextSide;
                              l_iStartSides = g_pMeshSidesAtVertex[l_iVertex];
                              l_bAtVertex = true;
                           }
                        }
                        if (!l_bAtVertex)
                        {
                           const GPoint2D* l_pPoints = l_pTriangle->m_Points;
                           const UINT32 l_iCrossing = io_Shape.NbPositions();
                           const GPoint2D l_Crossing = Geometry::SegmentIntersection(l_pPoints[l_iSide], l_pPoints[l_iSide + 1], l_Source, l_Target);
                           io_Shape.AddPosition(GVector3D<REAL32>(l_Crossing));
                           l_pSplit->EndPath(l_iSide, l_iCrossing);
                           const GMeshSplitEdge l_Edge = l_pTriangle->m_Neighbors[l_iSide];
                           if (l_Edge.m_pTriangle)
                           {
                              l_iStartSides = 1 << l_Edge.m_iSide;
                              if (!l_Edge.m_pTriangle->m_pSplit)
                                 l_Edge.m_pTriangle->m_pSplit = new GMeshTriangleSplit(l_Edge.m_pTriangle);
                              l_pSplit = l_Edge.m_pTriangle->m_pSplit;
                              l_Splits.insert(l_pSplit);
                              l_pSplit->StartPath(l_Edge.m_iSide, l_iCrossing, false);
                           }
                           l_pTriangle = l_Edge.m_pTriangle;
                           l_iVertex = INVALID_INDEX;
                        }
                     }
                     else
                     {
                        l_iVertex = g_pMeshVertexFromMask[l_iExit];
                        l_pSplit->EndPath(l_iVertex, l_pTriangle->m_pVertices[l_iVertex]);
                        l_iStartSides = g_pMeshSidesAtVertex[l_iVertex];
                     }
                  }
               }
               l_bAtStart = false;
            }
            while (!l_bComplete && l_pTriangle);
         }

         if (l_bReverse)
         {
            l_pTriangle = FindMeshTriangle(l_Source, io_Tree.Root());
            l_pSplit = l_pFirstSplit;
            i = l_iPrevious;
            l_bReverse = false;
            if (!l_bStartOnSide)
               l_pSplit->m_Paths[l_pSplit->m_iPath].Reverse();
         }
         else
         {
            l_iPrevious = i;
            l_Source = l_Target;
         }
      }

      vector<Geometry::GTriangleIndex> l_Replacements;
      if (l_pFirstSplit && l_pFirstSplit == l_pSplit &&
          !l_pFirstSplit->m_Paths[0].m_Start.IsValid() && !l_pFirstSplit->m_Paths[0].m_End.IsValid())
      {
         const GMeshSplitTriangle& l_Triangle = *l_pFirstSplit->m_pTriangle;
         Geometry::GFace<Geometry::GPolygonIndexed> l_Inside;
         l_Inside.Outer().NbIndexes(in_Contour.NbIndexes());
         for (UINT32 i = 0; i < in_Contour.NbIndexes(); ++i)
            l_Inside.Outer().Index(i) = in_Contour.Index(i) + in_iOffset;
         Geometry::GTriangleListIndexed l_InsideTriangles;
         l_Inside.ConvertToTriangleList(io_Shape, l_InsideTriangles);
         for (UINT32 i = 0; i < l_InsideTriangles.NbTriangles(); ++i)
            l_Replacements.push_back(l_InsideTriangles.Triangle(i));

         const UINT32* l_pVertices = l_Triangle.m_pVertices;
         Geometry::GFace<Geometry::GPolygonIndexed> l_Outside;
         l_Outside.Outer().NbIndexes(4);
         l_Outside.Outer().Index(0) = l_pVertices[0];
         l_Outside.Outer().Index(1) = l_pVertices[2];
         l_Outside.Outer().Index(2) = l_pVertices[1];
         l_Outside.Outer().Index(3) = l_pVertices[0];

         const GPoint2D& l_Vertex = l_Triangle.m_Points[0];
         bool l_bBridgeFound = false;
         UINT32 l_iBridge = 0;
         for (; l_iBridge < in_Contour.NbIndexes() && !l_bBridgeFound; ++l_iBridge)
         {
            const GVector3D<REAL32>* l_pCandidate = &io_Shape.Position(in_iOffset + in_Contour.Index(l_iBridge));
            const GVector3D<REAL32>* l_pNext = &io_Shape.Position(in_iOffset + in_Contour.Start());
            const GVector3D<REAL32>* l_pPrevious = l_pNext + in_Contour.NbIndexes() - 1;
            bool l_bIntersecting = false;
            for (UINT32 j = 0; j < in_Contour.NbIndexes() && !l_bIntersecting; ++j, ++l_pNext)
            {
               if (l_pNext != l_pCandidate && l_pPrevious != l_pCandidate &&
                   Geometry::SegmentIsIntersecting<REAL64>(l_Vertex, *l_pCandidate, *l_pPrevious, *l_pNext))
                  l_bIntersecting = true;
               l_pPrevious = l_pNext;
            }
            if (!l_bIntersecting)
               l_bBridgeFound = true;
         }
         --l_iBridge;
         UINT32 l_iNode = l_iBridge;
         UINT32 l_iOutsideSize = 4;
         do
         {
            l_Outside.Outer().NbIndexes(l_iOutsideSize + 1);
            l_Outside.Outer().Index(l_iOutsideSize++) = in_Contour.Index(l_iNode) + in_iOffset;
            if (--l_iNode == INVALID_INDEX)
               l_iNode = in_Contour.NbIndexes() - 1;
         }
         while (l_iNode != l_iBridge);
         l_Outside.Outer().NbIndexes(l_iOutsideSize + 1);
         l_Outside.Outer().Index(l_iOutsideSize) = in_Contour.Index(l_iNode) + in_iOffset;
         Geometry::GTriangleListIndexed l_OutsideTriangles;
         l_Outside.ConvertToTriangleList(io_Shape, l_OutsideTriangles);
         for (UINT32 i = 0; i < l_OutsideTriangles.NbTriangles(); ++i)
            l_Replacements.push_back(l_OutsideTriangles.Triangle(i));
      }
      else
      {
         GMeshSplits::iterator l_It = l_Splits.begin();
         while (l_It != l_Splits.end())
         {
            GMeshTriangleSplit* l_pCurrent = *l_It;
            GMeshSplitTriangle* l_pSplitTriangle = l_pCurrent->m_pTriangle;
            if (!l_pCurrent->m_Paths.empty())
            {
               l_pCurrent->Finalize(io_Shape);
               Geometry::GFace<Geometry::GPolygonIndexed> l_Polygon;
               // BUG: When retracing an open path, the original reads back() without testing for an empty stack.
               vector<GMeshPolygonStart> l_Seeds;
               l_Seeds.push_back(make_pair(0u, GMeshPathEnds::GIterator()));
               while (!l_Seeds.empty())
               {
                  const GMeshPolygonStart l_Seed = l_Seeds.back();
                  l_Seeds.pop_back();
                  UINT32 l_iSide = l_Seed.first;
                  UINT32 l_iCloseSide = l_iSide;
                  GMeshPathEnds* l_pSide = &l_pCurrent->m_Sides[l_iSide];
                  GMeshPathEnds::GIterator l_End = l_Seed.second;
                  GMeshPathIndexes::GIterator l_Index;
                  GMeshContourPath* l_pPath = NULL;
                  if (l_End.IsValid())
                  {
                     l_pPath = &l_pCurrent->m_Paths[l_End().m_iPath];
                     if (l_End().m_bStart)
                     {
                        l_Index = l_pPath->m_Indexes.Begin();
                        l_iCloseSide = l_pPath->m_iEndSide;
                     }
                     else
                     {
                        l_Index = l_pPath->m_Indexes.End().Prev();
                        l_iCloseSide = l_pPath->m_iStartSide;
                     }
                  }

                  const GMeshPathIndexes::GIterator l_Close = l_Index;
                  UINT32 l_iPolygonSize = 0;
                  do
                  {
                     l_Polygon.Outer().NbIndexes(l_iPolygonSize + 1);
                     if (l_Index.IsValid())
                        l_Polygon.Outer().Index(l_iPolygonSize) = l_Index();
                     else
                        l_Polygon.Outer().Index(l_iPolygonSize) = l_pSplitTriangle->m_pVertices[l_iSide];
                     ++l_iPolygonSize;
                     if (l_Index == l_Close)
                     {
                        l_Index = GMeshPathIndexes::GIterator();
                     }
                     else if (l_Index.IsValid())
                     {
                        GMeshPathIndexes& l_Indexes = l_pPath->m_Indexes;
                        if (l_End().m_bStart)
                        {
                           ++l_Index;
                           if (l_Index == l_Indexes.End())
                           {
                              if (l_pPath->m_End.IsValid())
                              {
                                 l_iSide = l_pPath->m_iEndSide;
                                 l_pSide = &l_pCurrent->m_Sides[l_iSide];
                                 l_End = l_pPath->m_End;
                              }
                              else
                              {
                                 --l_Index;
                                 while (l_Index != l_Indexes.Begin())
                                 {
                                    --l_Index;
                                    l_Polygon.Outer().NbIndexes(l_iPolygonSize + 1);
                                    l_Polygon.Outer().Index(l_iPolygonSize++) = l_Index();
                                 }
                                 if (l_Seeds.back() == make_pair(l_iSide, l_End))
                                    l_Seeds.pop_back();
                              }
                              l_Index = GMeshPathIndexes::GIterator();
                           }
                        }
                        else
                        {
                           --l_Index;
                           if (l_Index == l_Indexes.Head())
                           {
                              if (l_pPath->m_Start.IsValid())
                              {
                                 l_iSide = l_pPath->m_iStartSide;
                                 l_pSide = &l_pCurrent->m_Sides[l_iSide];
                                 l_End = l_pPath->m_Start;
                              }
                              else
                              {
                                 ++l_Index;
                                 while (l_Index != l_Indexes.End().Prev())
                                 {
                                    ++l_Index;
                                    l_Polygon.Outer().NbIndexes(l_iPolygonSize + 1);
                                    l_Polygon.Outer().Index(l_iPolygonSize++) = l_Index();
                                 }
                                 if (l_Seeds.back() == make_pair(l_iSide, l_End))
                                    l_Seeds.pop_back();
                              }
                              l_Index = GMeshPathIndexes::GIterator();
                           }
                        }
                     }

                     if (!l_Index.IsValid())
                     {
                        if (!l_End.IsValid())
                           l_End = l_pSide->Begin();
                        else
                           ++l_End;
                        if (l_End == l_pSide->End())
                        {
                           l_End = GMeshPathEnds::GIterator();
                           l_iSide = (l_iSide + 1) % 3;
                           l_pSide = &l_pCurrent->m_Sides[l_iSide];
                        }
                        else
                        {
                           l_pPath = &l_pCurrent->m_Paths[l_End().m_iPath];
                           if (l_End().m_bStart)
                              l_Index = l_pPath->m_Indexes.Begin();
                           else
                              l_Index = l_pPath->m_Indexes.End().Prev();
                           if (!l_pPath->m_bUsed)
                           {
                              l_Seeds.push_back(make_pair(l_iSide, l_End));
                              l_pPath->m_bUsed = true;
                           }
                        }
                     }
                  }
                  while (l_iSide != l_iCloseSide || l_Index != l_Close);

                  Geometry::GTriangleListIndexed l_Triangles;
                  l_Polygon.ConvertToTriangleList(io_Shape, l_Triangles, true);
                  for (UINT32 i = 0; i < l_Triangles.NbTriangles(); ++i)
                     l_Replacements.push_back(l_Triangles.Triangle(i));
               }
               ++l_It;
            }
            else
            {
               l_It = l_Splits.erase(l_It);
               SAFE_DELETE(l_pSplitTriangle->m_pSplit);
            }
         }
      }

      GMeshEdges l_Edges;
      for (GMeshSplits::const_iterator l_It = l_Splits.begin(); l_It != l_Splits.end(); ++l_It)
      {
         GMeshSplitTriangle& l_Triangle = *(*l_It)->m_pTriangle;
         SAFE_DELETE(l_Triangle.m_pSplit);
         for (UINT32 j = 0; j < 3; ++j)
         {
            const GMeshSplitEdge& l_Edge = l_Triangle.m_Neighbors[j];
            if (l_Edge.m_pTriangle)
            {
               l_Edge.m_pTriangle->m_Neighbors[l_Edge.m_iSide].m_pTriangle = NULL;
               l_Edge.m_pTriangle->m_Neighbors[l_Edge.m_iSide].m_iSide = INVALID_INDEX;
               if (!l_Edge.m_pTriangle->m_pSplit)
                  l_Edges.insert(make_pair(MeshEdgeKey(l_Triangle, j), l_Edge));
            }
         }
         vector<GMeshSplitTriangle*>& l_Triangles = l_Triangle.m_Node.Data().m_Triangles;
         vector<GMeshSplitTriangle*>::iterator l_TriangleIt = l_Triangles.begin();
         while (*l_TriangleIt != &l_Triangle)
            ++l_TriangleIt;
         l_Triangles.erase(l_TriangleIt);
         delete &l_Triangle;
      }
      for (UINT32 i = 0; i < l_Replacements.size(); ++i)
      {
         const Geometry::GTriangleIndex& l_Indexes = l_Replacements[i];
         const GPoint2D& l_A = reinterpret_cast<const GPoint2D&>(io_Shape.Position(l_Indexes.m_pVertices[0]));
         const GPoint2D& l_B = reinterpret_cast<const GPoint2D&>(io_Shape.Position(l_Indexes.m_pVertices[1]));
         const GPoint2D& l_C = reinterpret_cast<const GPoint2D&>(io_Shape.Position(l_Indexes.m_pVertices[2]));
         GMeshSplitTriangle* l_pNewTriangle = new GMeshSplitTriangle;
         l_pNewTriangle->m_Points[0] = l_A;
         l_pNewTriangle->m_Points[1] = l_B;
         l_pNewTriangle->m_Points[2] = l_C;
         l_pNewTriangle->m_Points[3] = l_pNewTriangle->m_Points[0];
         l_pNewTriangle->m_pVertices[0] = l_Indexes.m_pVertices[0];
         l_pNewTriangle->m_pVertices[1] = l_Indexes.m_pVertices[1];
         l_pNewTriangle->m_pVertices[2] = l_Indexes.m_pVertices[2];
         l_pNewTriangle->m_pVertices[3] = l_pNewTriangle->m_pVertices[0];
         GTriangleQuadTree::GNode l_Node = FindTriangleNode(l_A, l_B, l_C, io_Tree.Root());
         l_Node.Data().m_Triangles.push_back(l_pNewTriangle);
         l_pNewTriangle->m_Node = l_Node;

         for (UINT32 j = 0; j < 3; ++j)
         {
            const GMeshEdgeKey l_Key = MeshEdgeKey(*l_pNewTriangle, j);
            GMeshEdges::iterator l_Other = l_Edges.find(l_Key);
            if (l_Other != l_Edges.end())
            {
               const GMeshSplitEdge& l_Neighbor = l_Other->second;
               l_Neighbor.m_pTriangle->m_Neighbors[l_Neighbor.m_iSide].m_pTriangle = l_pNewTriangle;
               l_Neighbor.m_pTriangle->m_Neighbors[l_Neighbor.m_iSide].m_iSide = j;
               l_pNewTriangle->m_Neighbors[j] = l_Neighbor;
               l_Edges.erase(l_Other);
            }
            else
            {
               const GMeshSplitEdge l_Edge = {l_pNewTriangle, j};
               l_Edges.insert(make_pair(l_Key, l_Edge));
            }
         }
      }
   }

   struct GEmitSplitTriangles
   {
      const Geometry::GShape* m_pContoursShape;
      const Geometry::GFaceList<Geometry::GPolygon>* m_pFaces;
      const vector<Geometry::GRectangle<REAL32> >* m_pFaceBounds;
      Geometry::GTriangleListIndexed* m_pOutput;
      vector<UINT32>* m_pLocations;
   };

   void EmitSplitTriangles(GTriangleQuadTree::GNode in_Node, void* in_pData)
   {
      GEmitSplitTriangles& l_Data = *static_cast<GEmitSplitTriangles*>(in_pData);
      for (UINT32 i = 0; i < in_Node.Data().m_Triangles.size(); ++i)
      {
         const GMeshSplitTriangle* l_pTriangle = in_Node.Data().m_Triangles[i];
         const UINT32* l_pVertices = l_pTriangle->m_pVertices;
         const Geometry::GTriangleIndex l_Indexes = {l_pVertices[0], l_pVertices[1], l_pVertices[2]};
         l_Data.m_pOutput->AddTriangle(l_Indexes);
         const GPoint2D* l_pPoints = l_pTriangle->m_Points;
         GPoint2D l_Center = l_pPoints[0] + l_pPoints[1] + l_pPoints[2];
         l_Center *= 1.f / 3.f;
         UINT32 l_iFace = INVALID_INDEX;
         for (UINT32 j = 0; j < l_Data.m_pFaces->NbFaces(); ++j)
         {
            const Geometry::GFace<Geometry::GPolygon>& l_Face = l_Data.m_pFaces->Face(j);
            if ((*l_Data.m_pFaceBounds)[j].PointInRect(l_Center) &&
                Geometry::PointIsInsideFace(*l_Data.m_pContoursShape, l_Face, l_Center))
            {
               l_iFace = j;
               break;
            }
         }
         l_Data.m_pLocations->push_back(l_iFace);
         delete l_pTriangle;
      }
   }
}

bool CGFX_Helper::SplitTriangleList(const Geometry::GShape& in_SourceShape,
                                   const Geometry::GFacetList& in_SourceTriList,
                                   const Geometry::GShape& in_ContoursShape,
                                   const Geometry::GFaceList<Geometry::GPolygon>& in_ContoursFaces,
                                   Geometry::GShape& out_ResultShape,
                                   Geometry::GFacetList& out_ResultTriList,
                                   vector<UINT32>& out_ResultTriLocation)
{
   if (in_SourceTriList.Type() != Geometry::FACETS_TRIANGLE || !in_SourceTriList.Indexed())
      return false;

   if (&out_ResultShape != &in_SourceShape)
      out_ResultShape = in_SourceShape;

   const UINT32 l_iContourOffset = in_SourceShape.NbPositions();
   out_ResultShape.NbPositions(l_iContourOffset + in_ContoursShape.NbPositions());
   for (UINT32 i = 0; i < in_ContoursShape.NbPositions(); ++i)
      out_ResultShape.Position(l_iContourOffset + i) = in_ContoursShape.Position(i);

   GTriangleQuadTree l_Tree;
   const GPoint2D l_First = in_SourceShape.Position(0);
   Geometry::GRectangle<REAL32>& l_Bounds = l_Tree.Root().Data().m_Bounds;
   l_Bounds.Set(l_First.x, l_First.y, 0.f, 0.f);
   for (UINT32 i = 0; i < in_SourceShape.NbPositions(); ++i)
   {
      const GPoint2D l_Point = in_SourceShape.Position(i);
      l_Bounds.Union(Geometry::GRectangle<REAL32>(l_Point.x, l_Point.y, 0.f, 0.f));
   }

   const Geometry::GTriangleListIndexed& l_Triangles = in_SourceTriList.TriangleListIndexed();
   const REAL32 l_fLogCount = log((REAL32)l_Triangles.NbTriangles());
   // BUG: For one to three triangles the depth becomes -1 and subdivision never reaches zero.
   const UINT32 l_iDepth = (UINT32)(l_fLogCount / log(4.f)) - 1;
   DivideTriangleBounds(l_Tree.Root(), (INT32)l_iDepth);

   for (UINT32 i = 0; i < l_Triangles.NbTriangles(); ++i)
   {
      const Geometry::GTriangleIndex& l_Indexes = l_Triangles.Triangle(i);
      const GPoint2D& l_A = reinterpret_cast<const GPoint2D&>(in_SourceShape.Position(l_Indexes.m_pVertices[0]));
      const GPoint2D& l_B = reinterpret_cast<const GPoint2D&>(in_SourceShape.Position(l_Indexes.m_pVertices[1]));
      const GPoint2D& l_C = reinterpret_cast<const GPoint2D&>(in_SourceShape.Position(l_Indexes.m_pVertices[2]));
      GMeshSplitTriangle* l_pTriangle = new GMeshSplitTriangle;
      l_pTriangle->m_Points[0] = l_A;
      l_pTriangle->m_Points[1] = l_B;
      l_pTriangle->m_Points[2] = l_C;
      l_pTriangle->m_Points[3] = l_pTriangle->m_Points[0];
      l_pTriangle->m_pVertices[0] = l_Indexes.m_pVertices[0];
      l_pTriangle->m_pVertices[1] = l_Indexes.m_pVertices[1];
      l_pTriangle->m_pVertices[2] = l_Indexes.m_pVertices[2];
      l_pTriangle->m_pVertices[3] = l_pTriangle->m_pVertices[0];
      GTriangleQuadTree::GNode l_Node = FindTriangleNode(l_A, l_B, l_C, l_Tree.Root());
      l_Node.Data().m_Triangles.push_back(l_pTriangle);
      l_pTriangle->m_Node = l_Node;
   }
   {
      GMeshEdges l_Edges;
      l_Tree.PreorderTraversal(PairNodeEdges, &l_Edges);
   }

   for (UINT32 i = 0; i < in_ContoursFaces.NbFaces(); ++i)
   {
      const Geometry::GFace<Geometry::GPolygon>& l_Face = in_ContoursFaces.Face(i);
      SplitMeshContour(l_Tree, l_iContourOffset, out_ResultShape, l_Face.Outer());
      for (UINT32 j = 0; j < l_Face.NbInners(); ++j)
         SplitMeshContour(l_Tree, l_iContourOffset, out_ResultShape, l_Face.Inner(j));
   }

   vector<Geometry::GRectangle<REAL32> > l_FaceBounds;
   Geometry::GRectangle<REAL32> l_FaceRect;
   for (UINT32 i = 0; i < in_ContoursFaces.NbFaces(); ++i)
   {
      const Geometry::GPolygon& l_Outer = in_ContoursFaces.Face(i).Outer();
      const GVector3D<REAL32>& l_FirstPoint = in_ContoursShape.Position(l_Outer.Index(0));
      l_FaceRect.Set(l_FirstPoint.x, l_FirstPoint.y, 0.f, 0.f);
      for (UINT32 j = 1; j < l_Outer.NbIndexes(); ++j)
      {
         const GVector3D<REAL32>& l_Point = in_ContoursShape.Position(l_Outer.Index(j));
         l_FaceRect.Union(Geometry::GRectangle<REAL32>(l_Point.x, l_Point.y, 0.f, 0.f));
      }
      l_FaceBounds.push_back(l_FaceRect);
   }

   out_ResultTriList.Type(Geometry::FACETS_TRIANGLE, true);
   GEmitSplitTriangles l_OutputData;
   l_OutputData.m_pContoursShape = &in_ContoursShape;
   l_OutputData.m_pFaces = &in_ContoursFaces;
   l_OutputData.m_pFaceBounds = &l_FaceBounds;
   Geometry::GTriangleListIndexed& l_Output = out_ResultTriList.TriangleListIndexed();
   l_Output.NbTriangles(0);
   l_OutputData.m_pOutput = &l_Output;
   l_OutputData.m_pLocations = &out_ResultTriLocation;
   l_Tree.PreorderTraversal(EmitSplitTriangles, &l_OutputData);
   return true;
}
