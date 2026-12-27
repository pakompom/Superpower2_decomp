#include "../golem_pch.hpp"
#include "golem_path_finder.h"

namespace SDK
{
   GPathFinder::GPathFinder()
   {
      m_iNbPoints = 0;
      m_pPoints = NULL;
      m_pOpenList = NULL;
      m_pDesc = NULL;
      m_pWayPointsPool = NULL;
      m_iNextWayPoint = 0;
   }

   GPathFinder::~GPathFinder()
   {
      Shutdown();
   }

   bool GPathFinder::Initialize(UINT32 in_iNbPoints, GPathFinderDescriptor* in_pDesc)
   {
      if(!in_pDesc || !in_iNbPoints)
         return false;

      m_iNbPoints = in_iNbPoints;
      m_pPoints = new INT32[in_iNbPoints];
      m_pOpenList = new GBinaryHeap<REAL32, GWayPoint*>(in_iNbPoints, EOrderMethod::OrderIncreasing);
      m_pWayPointsPool = new GWayPoint[in_iNbPoints];
      m_pDesc = in_pDesc;
      Reset();
      return true;
   }

   bool GPathFinder::Shutdown()
   {
      // BUG: Initialize allocates an array, but the original uses scalar delete here.
      SAFE_DELETE(m_pPoints);
      SAFE_DELETE(m_pOpenList);
      SAFE_DELETE_ARRAY(m_pWayPointsPool);
      return true;
   }

   void GPathFinder::Reset()
   {
      memset(m_pPoints, NOT_PROCESSED, m_iNbPoints * sizeof(INT32));
      m_pOpenList->Clear();
      m_iNextWayPoint = 0;
   }

   GWayPoint* GPathFinder::NextAvailableWayPoint()
   {
      return &m_pWayPointsPool[m_iNextWayPoint++];
   }

   GWayPoint* GPathFinder::Path(UINT32 in_iStart, UINT32 in_iEnd)
   {
      if(in_iStart >= m_iNbPoints || in_iEnd >= m_iNbPoints)
         return NULL;

      m_pPoints[in_iEnd] = END;
      GWayPoint* l_pWayPoint = NextAvailableWayPoint();
      l_pWayPoint->H = m_pDesc->Heuristic(in_iStart, in_iEnd);
      l_pWayPoint->G = 0.f;
      l_pWayPoint->m_iPointID = in_iStart;
      m_pOpenList->AddNode(l_pWayPoint->F(), l_pWayPoint);

      if(l_pWayPoint->H < 0.f)
         return NULL;
      if(m_pPoints[in_iStart] == END)
         return l_pWayPoint;
      m_pPoints[in_iStart] = START;

      for(;;)
      {
         REAL32 l_fKey = 0.f;
         GWayPoint* l_pCurrent;
         if(!m_pOpenList->PopTopNode(l_fKey, l_pCurrent))
            return NULL;

         UINT32 l_iCurrent = l_pCurrent->m_iPointID;
         m_pPoints[l_iCurrent] = CLOSED;
         m_pDesc->ResetNeighbors(l_iCurrent);
         REAL32 l_fCost;
         for(UINT32 l_iNeighbor = m_pDesc->NextNeighbor(l_fCost); l_iNeighbor != UINT32(-1);
             l_iNeighbor = m_pDesc->NextNeighbor(l_fCost))
         {
            INT32 l_iPoint = m_pPoints[l_iNeighbor];
            if(l_iPoint == END)
            {
               GWayPoint* l_pEnd = NextAvailableWayPoint();
               l_pEnd->H = 0.f;
               l_pEnd->m_iPointID = l_iNeighbor;
               l_pEnd->m_pParent = l_pCurrent;
               l_pEnd->G = l_pCurrent->G + l_fCost;
               return l_pEnd;
            }
            if(l_iPoint == CLOSED || l_iPoint == CANT_GO || l_iPoint == START)
               continue;

            if(l_iPoint == NOT_PROCESSED)
            {
               GWayPoint* l_pNeighbor = NextAvailableWayPoint();
               l_pNeighbor->m_iPointID = l_iNeighbor;
               l_pNeighbor->m_pParent = l_pCurrent;
               l_pNeighbor->H = m_pDesc->Heuristic(l_iNeighbor, in_iEnd);
               // BUG: Marks the first point instead of the inaccessible neighbor.
               if(l_pNeighbor->H == -1.f)
                  *m_pPoints = CANT_GO;
               else
               {
                  l_pNeighbor->G = l_pNeighbor->m_pParent->G + l_fCost;
                  m_pPoints[l_iNeighbor] = reinterpret_cast<INT32>(m_pOpenList->AddNode(l_pNeighbor->F(), l_pNeighbor));
               }
            }
            else
            {
               GBinaryHeap<REAL32, GWayPoint*>::GHeapNode* l_pNode =
                  reinterpret_cast<GBinaryHeap<REAL32, GWayPoint*>::GHeapNode*>(l_iPoint);
               GWayPoint* l_pNeighbor = l_pNode->Value();
               REAL32 l_fNewG = l_pCurrent->G + l_fCost;
               if(l_fNewG < l_pNeighbor->G)
               {
                  l_pNeighbor->G = l_fNewG;
                  l_pNeighbor->m_pParent = l_pCurrent;
                  m_pOpenList->UpdateNode(l_pNode, l_pNeighbor->F(), l_pNeighbor);
               }
            }
         }
      }
   }
}
