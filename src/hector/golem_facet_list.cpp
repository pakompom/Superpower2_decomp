#include "golem_pch.hpp"

using namespace Hector;
using namespace Hector::Geometry;

struct SPoint_Node
{
   UINT32 m_iIndex;
   SPoint_Node* m_pPrevious;
   SPoint_Node* m_pNext;
};

bool Compare_Point_Node(const GShape& in_Shape, const SPoint_Node& in_A, const SPoint_Node& in_B)
{
   const GVector3D<REAL32>& l_A = in_Shape.Position(in_A.m_iIndex);
   const GVector3D<REAL32>& l_B = in_Shape.Position(in_B.m_iIndex);
   if(l_A.x > l_B.x)
      return true;
   if(l_A.x == l_B.x && l_A.y >= l_B.y)
      return true;
   return false;
}

void Swap_Point_Nodes(SPoint_Node* io_PointArray, int in_LeftIndex, int in_RightIndex)
{
   SPoint_Node l_PointA = io_PointArray[in_LeftIndex];
   SPoint_Node l_PointB = io_PointArray[in_RightIndex];

   if(l_PointA.m_pNext == &io_PointArray[in_RightIndex])
   {
      l_PointB.m_pNext->m_pPrevious = &io_PointArray[in_LeftIndex];
      l_PointA.m_pNext = &io_PointArray[in_LeftIndex];
      l_PointB.m_pPrevious = &io_PointArray[in_RightIndex];
      l_PointA.m_pPrevious->m_pNext = &io_PointArray[in_RightIndex];
   }
   else if(l_PointA.m_pPrevious == &io_PointArray[in_RightIndex])
   {
      l_PointB.m_pPrevious->m_pNext = &io_PointArray[in_LeftIndex];
      l_PointA.m_pPrevious = &io_PointArray[in_LeftIndex];
      l_PointA.m_pNext->m_pPrevious = &io_PointArray[in_RightIndex];
      l_PointB.m_pNext = &io_PointArray[in_RightIndex];
   }
   else
   {
      l_PointB.m_pNext->m_pPrevious = &io_PointArray[in_LeftIndex];
      l_PointB.m_pPrevious->m_pNext = &io_PointArray[in_LeftIndex];
      l_PointA.m_pNext->m_pPrevious = &io_PointArray[in_RightIndex];
      l_PointA.m_pPrevious->m_pNext = &io_PointArray[in_RightIndex];
   }

   io_PointArray[in_LeftIndex] = l_PointB;
   io_PointArray[in_RightIndex] = l_PointA;
}

void Quick_Sort_Point_Nodes(const GShape& in_Shape, SPoint_Node* io_PointArray, int in_Left, int in_Right)
{
   if(in_Left >= in_Right)
      return;

   const SPoint_Node& l_Pivot = io_PointArray[in_Right];
   int i = in_Left;
   int j = in_Right - 1;
   while(i <= j)
   {
      while(i <= j && !Compare_Point_Node(in_Shape, io_PointArray[i], l_Pivot))
         ++i;

      while(j >= i && Compare_Point_Node(in_Shape, io_PointArray[j], l_Pivot))
         --j;

      if(i < j)
         Swap_Point_Nodes(io_PointArray, i, j);
   }

   Swap_Point_Nodes(io_PointArray, i, in_Right);
   Quick_Sort_Point_Nodes(in_Shape, io_PointArray, in_Left, i - 1);
   Quick_Sort_Point_Nodes(in_Shape, io_PointArray, i + 1, in_Right);
}

void Down_Heap_Point_Nodes(const GShape& in_Shape, SPoint_Node* io_PointArray,
                           int in_Start, int in_iCount)
{
   int l_Root = in_Start;
   while(l_Root <= in_iCount / 2)
   {
      int l_Child = 2 * l_Root;
      if(l_Child < in_iCount)
      {
         if(!Compare_Point_Node(in_Shape, io_PointArray[l_Child], io_PointArray[l_Child + 1]))
            ++l_Child;
      }

      if(Compare_Point_Node(in_Shape, io_PointArray[l_Root], io_PointArray[l_Child]))
         return;

      Swap_Point_Nodes(io_PointArray, l_Root, l_Child);
      l_Root = l_Child;
   }
}

void Heap_Sort_Point_Nodes(const GShape& in_Shape, SPoint_Node* io_PointArray, int in_iCount)
{
   int i;
   for(i = in_iCount / 2; i >= 1; --i)
      Down_Heap_Point_Nodes(in_Shape, io_PointArray, i, in_iCount);

   for(i = in_iCount; i > 1; --i)
   {
      Swap_Point_Nodes(io_PointArray, i, 1);
      Down_Heap_Point_Nodes(in_Shape, io_PointArray, 1, i - 1);
   }
}

template<class TPoly>
class GPolygonScanConverter
{
public:
   GPolygonScanConverter(TPoly* in_pPoly, const Geometry::GShape* in_pShape)
   {
      m_pPolygon = in_pPoly;
      m_pShape = in_pShape;
      m_Edges.reserve(m_pPolygon->NbIndexes());
   }

   void Process(const Geometry::GRectangle<INT32>& in_Window,
                void (*in_SpanProc)(void*, INT32, INT32, INT32), void* in_pSpanParam)
   {
      if(m_pPolygon->NbIndexes() < 2)
         return;

      const UINT32 l_iNbIndexes = m_pPolygon->NbIndexes();
      INT32* l_pIndices = new INT32[l_iNbIndexes];
      for(UINT32 i = 0; i < l_iNbIndexes; ++i)
         l_pIndices[i] = i;
      Sort::Quick<INT32, CompareIndices>(l_pIndices, l_iNbIndexes, this);

      UINT32 l_iCurrent = 0;
      const INT32 l_iYMin = static_cast<INT32>(max(in_Window.Top(),
         ceil(m_pShape->Position(m_pPolygon->Index(l_pIndices[0])).y)));
      const INT32 l_iYMax = static_cast<INT32>(min(in_Window.Bottom(),
         floor(m_pShape->Position(m_pPolygon->Index(l_pIndices[l_iNbIndexes - 1])).y - Math::EPSILON)));

      for(INT32 y = l_iYMin; y <= l_iYMax; ++y)
      {
         for(; l_iCurrent < l_iNbIndexes &&
               m_pShape->Position(m_pPolygon->Index(l_pIndices[l_iCurrent])).y <= y; ++l_iCurrent)
         {
            const UINT32 i = l_pIndices[l_iCurrent];
            UINT32 j = i ? i - 1 : l_iNbIndexes - 1;
            if(m_pShape->Position(m_pPolygon->Index(j)).y <= y - 1)
               EdgeDelete(j);
            else if(m_pShape->Position(m_pPolygon->Index(j)).y > y)
               EdgeInsert(j, y);

            j = i < l_iNbIndexes - 1 ? i + 1 : 0;
            if(m_pShape->Position(m_pPolygon->Index(j)).y <= y - 1)
               EdgeDelete(i);
            else if(m_pShape->Position(m_pPolygon->Index(j)).y > y)
               EdgeInsert(i, y);
         }

         // BUG: The edge list can be empty on a scanline.
         Sort::Quick<GEdge, CompareActiveEdges>(&m_Edges[0], m_Edges.size(), this);
         for(UINT32 j = 0; j < m_Edges.size(); j += 2)
         {
            INT32 xl = static_cast<INT32>(ceil(m_Edges[j].m_fX));
            if(xl < in_Window.Left())
               xl = in_Window.Left();
            INT32 xr = static_cast<INT32>(floor(m_Edges[j + 1].m_fX - Math::EPSILON));
            if(xr > in_Window.Right())
               xr = in_Window.Right();
            if(xl <= xr)
               in_SpanProc(in_pSpanParam, y, xl, xr);

            m_Edges[j].m_fX += m_Edges[j].m_fSlope;
            m_Edges[j + 1].m_fX += m_Edges[j + 1].m_fSlope;
         }
      }
      delete [] l_pIndices;
   }

protected:
   struct GEdge
   {
      REAL64 m_fX;
      REAL64 m_fSlope;
      UINT32 m_iIndex;
   };

   static INT32 CompareIndices(INT32* in_pA, INT32* in_pB, void* in_pConverter)
   {
      const GPolygonScanConverter* l_pConverter = static_cast<GPolygonScanConverter*>(in_pConverter);
      return l_pConverter->m_pShape->Position(l_pConverter->m_pPolygon->Index(*in_pA)).y <=
             l_pConverter->m_pShape->Position(l_pConverter->m_pPolygon->Index(*in_pB)).y ? -1 : 1;
   }

   static INT32 CompareActiveEdges(GEdge* in_pA, GEdge* in_pB, void*)
   {
      return in_pA->m_fX <= in_pB->m_fX ? -1 : 1;
   }

   void EdgeInsert(UINT32 in_iIndex, INT32 y)
   {
      const GVector3D<REAL32>* l_pStart;
      const GVector3D<REAL32>* l_pEnd;
      const UINT32 l_iNext = in_iIndex < m_pPolygon->NbIndexes() - 1 ? in_iIndex + 1 : 0;

      if(m_pShape->Position(m_pPolygon->Index(in_iIndex)).y < m_pShape->Position(m_pPolygon->Index(l_iNext)).y)
      {
         l_pStart = &m_pShape->Position(m_pPolygon->Index(in_iIndex));
         l_pEnd = &m_pShape->Position(m_pPolygon->Index(l_iNext));
      }
      else
      {
         l_pStart = &m_pShape->Position(m_pPolygon->Index(l_iNext));
         l_pEnd = &m_pShape->Position(m_pPolygon->Index(in_iIndex));
      }

      GEdge l_NewEdge;
      l_NewEdge.m_fSlope = (l_pEnd->x - l_pStart->x) / (l_pEnd->y - l_pStart->y);
      l_NewEdge.m_fX = l_NewEdge.m_fSlope * (y - l_pStart->y) + l_pStart->x;
      l_NewEdge.m_iIndex = in_iIndex;
      m_Edges.push_back(l_NewEdge);
   }

   void EdgeDelete(UINT32 in_iIndex)
   {
      typename vector<GEdge>::iterator l_It = m_Edges.begin();
      // BUG: The original tests the edge index before checking for the end of the list.
      while(l_It->m_iIndex != in_iIndex && l_It != m_Edges.end())
         ++l_It;
      if(l_It != m_Edges.end())
         m_Edges.erase(l_It);
   }

private:
   const Geometry::GShape* m_pShape;
   vector<GEdge> m_Edges;
   TPoly* m_pPolygon;
};

namespace Hector
{
   namespace Geometry
   {
      template<class TPoly>
      void GFace<TPoly>::ConvertToTriangleList(const GShape& in_Shape,
                                              GTriangleListIndexed& out_TriList, bool in_bCW)
      {
         if(m_Outer.NbIndexes() < 3)
            return;

         if(m_Outer.NbIndexes() == 3)
         {
            GTriangleIndex l_NewTri;
            if(in_bCW)
            {
               l_NewTri.m_pVertices[0] = m_Outer.Index(0);
               l_NewTri.m_pVertices[1] = m_Outer.Index(1);
               l_NewTri.m_pVertices[2] = m_Outer.Index(2);
            }
            else
            {
               l_NewTri.m_pVertices[0] = m_Outer.Index(2);
               l_NewTri.m_pVertices[1] = m_Outer.Index(1);
               l_NewTri.m_pVertices[2] = m_Outer.Index(0);
            }
            out_TriList.AddTriangle(l_NewTri);
            return;
         }

         SPoint_Node* l_Nodes = new SPoint_Node[m_Outer.NbIndexes()];
         SPoint_Node* l_Head = l_Nodes;
         SPoint_Node* l_Tail = l_Nodes + m_Outer.NbIndexes() - 1;

         if(!in_bCW)
         {
            for(UINT32 i = 0; i < m_Outer.NbIndexes(); ++i)
            {
               l_Nodes[i].m_iIndex = m_Outer.Index(i);
               l_Nodes[i].m_pPrevious = &l_Nodes[i] - 1;
               l_Nodes[i].m_pNext = &l_Nodes[i] + 1;
            }
         }
         else
         {
            for(UINT32 i = 0; i < m_Outer.NbIndexes(); ++i)
            {
               l_Nodes[i].m_iIndex = m_Outer.Index(m_Outer.NbIndexes() - i - 1);
               l_Nodes[i].m_pPrevious = &l_Nodes[i] - 1;
               l_Nodes[i].m_pNext = &l_Nodes[i] + 1;
            }
         }

         l_Head->m_pPrevious = l_Tail;
         l_Tail->m_pNext = l_Head;
         // The heap uses one-based indexes over the node array.
         Heap_Sort_Point_Nodes(in_Shape, l_Nodes - 1, m_Outer.NbIndexes());

         l_Tail = l_Head->m_pPrevious;
         UINT32 l_MaxTriCount = m_Outer.NbIndexes();
         out_TriList.NbTriangles(l_MaxTriCount - 2);
         UINT32 l_CurrentTriCount = 0;
         UINT32 l_SafeCount = 2 * l_MaxTriCount;

         while(l_Head->m_pNext != l_Tail && l_SafeCount > 0)
         {
            const UINT32 l_First = l_Head - l_Nodes;
            const UINT32 l_Second = l_Head->m_pNext - l_Nodes;
            const GVector2D<REAL64> l_A = in_Shape.Position(l_Nodes[l_First].m_iIndex);
            const GVector2D<REAL64> l_B = in_Shape.Position(l_Nodes[l_Second].m_iIndex);
            const UINT32 l_Third = l_Head->m_pNext->m_pNext - l_Nodes;
            const GVector2D<REAL64> l_C = in_Shape.Position(l_Nodes[l_Third].m_iIndex);
            const REAL64 l_Area = (l_B - l_A).CrossProduct(l_C - l_A);

            if(l_Area > 0.0)
            {
               const UINT32 l_StartCompare = min(min(l_First, l_Second), l_Third);
               const UINT32 l_EndCompare = max(max(l_First, l_Second), l_Third);
               bool l_PointInside = false;
               for(UINT32 i = l_StartCompare + 1; i < l_EndCompare && !l_PointInside; ++i)
               {
                  if(i != l_First && i != l_Second && i != l_Third && l_Nodes[i].m_pNext)
                  {
                     const GVector2D<REAL64> l_Point = in_Shape.Position(l_Nodes[i].m_iIndex);
                     if((l_Point - l_A).CrossProduct(l_B - l_A) < 0.0 &&
                        (l_Point - l_B).CrossProduct(l_C - l_B) < 0.0 &&
                        (l_Point - l_C).CrossProduct(l_A - l_C) < 0.0)
                     {
                        l_PointInside = true;
                     }
                  }
               }

               if(!l_PointInside)
               {
                  if(l_CurrentTriCount >= l_MaxTriCount)
                  {
                     l_MaxTriCount *= 2;
                     out_TriList.NbTriangles(l_MaxTriCount);
                  }

                  GTriangleIndex l_Tri = {l_Nodes[l_First].m_iIndex, l_Nodes[l_Third].m_iIndex, l_Nodes[l_Second].m_iIndex};
                  out_TriList.Triangle(l_CurrentTriCount++) = l_Tri;

                  l_Nodes[l_First].m_pNext = &l_Nodes[l_Third];
                  l_Nodes[l_Third].m_pPrevious = &l_Nodes[l_First];
                  l_Nodes[l_Second].m_pNext = NULL;
                  l_Nodes[l_Second].m_pPrevious = NULL;
                  l_SafeCount = 2 * l_MaxTriCount;
                  l_Tail = l_Head;
                  l_Head = l_Head->m_pNext;
               }
               else
               {
                  l_Tail = l_Head;
                  l_Head = l_Head->m_pNext;
                  --l_SafeCount;
               }
            }
            else if(l_Area == 0.0)
            {
               if(l_Nodes[l_First].m_iIndex != l_Nodes[l_Third].m_iIndex)
               {
                  l_Nodes[l_First].m_pNext = &l_Nodes[l_Third];
                  l_Nodes[l_Third].m_pPrevious = &l_Nodes[l_First];
                  l_Nodes[l_Second].m_pNext = NULL;
                  l_Nodes[l_Second].m_pPrevious = NULL;
                  l_SafeCount = 2 * l_MaxTriCount;
               }
               else
               {
                  l_Tail = l_Head;
                  l_Head = l_Head->m_pNext;
                  --l_SafeCount;
               }
            }
            else
            {
               l_Tail = l_Head;
               l_Head = l_Head->m_pNext;
               --l_SafeCount;
            }
         }

         out_TriList.NbTriangles(l_CurrentTriCount);
         delete [] l_Nodes;
      }

      template<class TPoly>
      void GFace<TPoly>::ScanConvertUniform(const GShape& in_Shape, const GRectangle<INT32>& in_Window,
                                            void (*in_SpanProc)(void*, INT32, INT32, INT32),
                                            void* in_pSpanParam)
      {
         GPolygonScanConverter<TPoly> l_ScanConverter(&m_Outer, &in_Shape);
         l_ScanConverter.Process(in_Window, in_SpanProc, in_pSpanParam);
      }

      template class GFace<GPolygon>;
      template class GFace<GPolygonIndexed>;
   }
}
