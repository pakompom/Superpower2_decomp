#include "../golem_pch.hpp"
#include "golem_path_finder_2d.h"

namespace SDK
{
   namespace
   {
      const INT32 c_pNeighborOffsets[] =
      {
          0, -1,
          1, -1,
          1,  0,
          1,  1,
          0,  1,
         -1,  1,
         -1,  0,
         -1, -1,
      };
   }

   GWayPoint2D::GWayPoint2D()
   {
      H = 0;
      F = 0;
      G = 0;
      m_pParent = NULL;
   }

   void GWayPoint2D::Update()
   {
      F = G + H;
   }

   GPathFinder2D::GPathFinder2D()
   {
      m_pHeuristicFunc = NULL;
      m_pArea = NULL;
      m_pOpenList = NULL;
      m_iAreaWidth = 0;
      m_iAreaHeight = 0;
      m_pHeuristicInstance = NULL;
      m_pWayPointsPool = NULL;
      m_iNextWayPoint = 0;
   }

   GPathFinder2D::~GPathFinder2D()
   {
      Shutdown();
   }

   bool GPathFinder2D::Initialize(const INT32 in_iWidth, const INT32 in_iHeight,
                                  HEURISTIC_FUNCTION_POINTER in_pFunc, GHeuristic* in_pHeuristicInstance)
   {
      if(!in_pFunc || !in_pHeuristicInstance)
         return false;

      m_iAreaHeight = in_iHeight;
      m_iAreaWidth = in_iWidth;
      m_pArea = new INT32*[in_iWidth];
      for(INT32 i = 0; i < m_iAreaWidth; ++i)
      {
         m_pArea[i] = new INT32[m_iAreaHeight];
         memset(m_pArea[i], NOT_PROCESSED, m_iAreaHeight * sizeof(INT32));
      }

      m_pOpenList = new GBinaryHeap<INT32, GWayPoint2D*>(in_iWidth * in_iHeight, EOrderMethod::OrderIncreasing);
      m_pWayPointsPool = new GWayPoint2D[in_iWidth * in_iHeight];
      m_pHeuristicFunc = in_pFunc;
      m_iNextWayPoint = 0;
      m_pHeuristicInstance = in_pHeuristicInstance;
      return true;
   }

   bool GPathFinder2D::Shutdown()
   {
      SAFE_DELETE(m_pArea);
      SAFE_DELETE(m_pOpenList);
      SAFE_DELETE_ARRAY(m_pWayPointsPool);
      return false;
   }

   void GPathFinder2D::Reset()
   {
      for(INT32 i = 0; i < m_iAreaWidth; ++i)
         memset(m_pArea[i], NOT_PROCESSED, m_iAreaHeight * sizeof(INT32));

      GBinaryHeap<INT32, GWayPoint2D*>* l_pOpenList = m_pOpenList;
      m_Start.Set(0, 0);
      m_End.Set(0, 0);
      l_pOpenList->Clear();
      m_iNextWayPoint = 0;
   }

   inline bool GPathFinder2D::IsValid(const GVector2D<INT32>& in_Point) const
   {
      if(in_Point.x >= 0 && in_Point.x < m_iAreaWidth &&
         in_Point.y >= 0 && in_Point.y < m_iAreaHeight)
         return true;
      return false;
   }

   INT32 GPathFinder2D::WeightEstimatedToEnd(const GVector2D<INT32>& in_Point) const
   {
      return (m_pHeuristicInstance->*m_pHeuristicFunc)(in_Point, m_End, false);
   }

   INT32 GPathFinder2D::WeightReal(const GVector2D<INT32>& in_Start, const GVector2D<INT32>& in_End)
   {
      return (m_pHeuristicInstance->*m_pHeuristicFunc)(in_Start, in_End, true);
   }

   inline GWayPoint2D* GPathFinder2D::NextAvailableWayPoint()
   {
      return &m_pWayPointsPool[m_iNextWayPoint++];
   }

   GWayPoint2D* GPathFinder2D::Path(const GVector2D<INT32>& in_Start, const GVector2D<INT32>& in_End)
   {
      m_Start = in_Start;
      m_End = in_End;
      if(!IsValid(in_Start) || !IsValid(in_End))
         return NULL;

      m_pArea[in_End.x][in_End.y] = END;
      GWayPoint2D* l_pWayPoint = NextAvailableWayPoint();
      l_pWayPoint->H = WeightEstimatedToEnd(in_Start);
      l_pWayPoint->G = 0;
      l_pWayPoint->m_Coord = in_Start;
      l_pWayPoint->Update();
      m_pOpenList->AddNode(l_pWayPoint->F, l_pWayPoint);

      if(l_pWayPoint->H == -1)
         return NULL;
      m_pArea[in_Start.x][in_Start.y] = START;

      for(;;)
      {
         INT32 l_iKey;
         GWayPoint2D* l_pCurrent;
         if(!m_pOpenList->PopTopNode(l_iKey, l_pCurrent))
            return NULL;

         m_pArea[l_pCurrent->m_Coord.x][l_pCurrent->m_Coord.y] = CLOSED;
         GVector2D<INT32> l_Neighbor;
         INT32 l_iOffsetY = 1;
         do
         {
            l_Neighbor.x = c_pNeighborOffsets[l_iOffsetY - 1] + l_pCurrent->m_Coord.x;
            l_Neighbor.y = c_pNeighborOffsets[l_iOffsetY] + l_pCurrent->m_Coord.y;
            l_iOffsetY += 2;
            if(!IsValid(l_Neighbor))
               continue;

            INT32& l_iPoint = m_pArea[l_Neighbor.x][l_Neighbor.y];
            if(l_iPoint == END)
            {
               l_pWayPoint = NextAvailableWayPoint();
               l_pWayPoint->m_Coord = l_Neighbor;
               l_pWayPoint->m_pParent = l_pCurrent;
               l_pWayPoint->H = 0;
               l_pWayPoint->G = l_pWayPoint->m_pParent->G + WeightReal(l_pWayPoint->m_pParent->m_Coord, l_Neighbor);
               l_pWayPoint->Update();
               return l_pWayPoint;
            }
            if(l_iPoint == CLOSED || l_iPoint == CANT_GO || l_iPoint == START)
               continue;

            if(l_iPoint == NOT_PROCESSED)
            {
               l_pWayPoint = NextAvailableWayPoint();
               l_pWayPoint->m_Coord = l_Neighbor;
               l_pWayPoint->m_pParent = l_pCurrent;
               l_pWayPoint->H = WeightEstimatedToEnd(l_Neighbor);
               if(l_pWayPoint->H == -1)
                  m_pArea[l_pWayPoint->m_Coord.x][l_pWayPoint->m_Coord.y] = CANT_GO;
               else
               {
                  l_pWayPoint->G = WeightReal(l_pWayPoint->m_pParent->m_Coord, l_Neighbor) + l_pWayPoint->m_pParent->G;
                  l_pWayPoint->Update();
                  m_pArea[l_Neighbor.x][l_Neighbor.y] = reinterpret_cast<INT32>(m_pOpenList->AddNode(l_pWayPoint->F, l_pWayPoint));
               }
            }
            else
            {
               GBinaryHeap<INT32, GWayPoint2D*>::GHeapNode* l_pNode =
                  reinterpret_cast<GBinaryHeap<INT32, GWayPoint2D*>::GHeapNode*>(l_iPoint);
               INT32 l_iNewG = WeightReal(l_pCurrent->m_Coord, l_Neighbor) + l_pCurrent->G;
               if(l_iNewG < l_pNode->Value()->G)
               {
                  l_pNode->Value()->G = l_iNewG;
                  l_pNode->Value()->Update();
                  l_pNode->Value()->m_pParent = l_pCurrent;
               }
            }
         } while(l_iOffsetY <= (INT32)ARRAYSIZE(c_pNeighborOffsets) - 1);
      }
   }
}
