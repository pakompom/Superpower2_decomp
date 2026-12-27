#include "golem_pch.hpp"

namespace SP2
{
GRegionConnectGraph::GRegionConnectGraph()
{
    Memory::Clear(this);
}

GRegionConnectGraph::~GRegionConnectGraph()
{
    SAFE_DELETE_ARRAY(m_pGraph);
    SAFE_DELETE_ARRAY(m_pNeighbors);
}

bool GRegionConnectGraph::Init()
{
    m_iNbRegions = GDALInterface::Instance->Admin().NbFeatures() + 1;
    m_pGraph = new GRegionGraphNode[m_iNbRegions];
    m_pGraph[0].m_Position = GVector2D<REAL32>(0.0f, 0.0f);
    m_pGraph[0].m_iNbNeighbors = m_iNbRegions;

    UINT32 l_iTotalNeighbors = m_iNbRegions;
    vector<const Map::GMultiface*> l_vNeighbors;
    l_vNeighbors.reserve(m_iNbRegions);
    for(UINT32 i = 1; i < m_iNbRegions; ++i)
    {
        m_pGraph[i].m_Position = FindRegionCenter(GDALInterface::Instance->CountryView()->Multiface(i));
        GDALInterface::Instance->CountryView()->Multiface(i)->Neighbors(l_vNeighbors);
        m_pGraph[i].m_iNbNeighbors = l_vNeighbors.size() + 1;
        l_iTotalNeighbors += m_pGraph[i].m_iNbNeighbors;
    }

    m_pNeighbors = new UINT32[l_iTotalNeighbors];
    m_pGraph[0].m_pNeighborIDs = m_pNeighbors;
    m_pGraph[0].m_iNbNeighbors = 0;
    UINT32 l_iCurIndex = m_iNbRegions;
    for(UINT32 i = 1; i < m_iNbRegions; ++i)
    {
        GDALInterface::Instance->CountryView()->Multiface(i)->Neighbors(l_vNeighbors);
        m_pGraph[i].m_pNeighborIDs = m_pNeighbors + l_iCurIndex;
        l_iCurIndex += m_pGraph[i].m_iNbNeighbors;
        for(UINT32 j = 0; j < l_vNeighbors.size(); ++j)
            m_pGraph[i].m_pNeighborIDs[j] = l_vNeighbors[j]->Id();

        if(GDALInterface::Instance->FindWaterAccess(GDALInterface::Instance->CountryView()->Multiface(i)))
        {
            m_pGraph[i].m_pNeighborIDs[m_pGraph[i].m_iNbNeighbors - 1] = 0;
            m_pGraph[0].m_pNeighborIDs[m_pGraph[0].m_iNbNeighbors] = i;
            m_pGraph[0].m_iNbNeighbors++;
        }
        else
        {
            --m_pGraph[i].m_iNbNeighbors;
        }
    }
    return true;
}

GVector2D<REAL32> GRegionConnectGraph::FindRegionCenter(const Map::GMultiface* in_pMultiface) const
{
    REAL32 l_fLargestArea = 0.0f;
    REAL32 l_fLargestWorkingArea = 0.0f;
    UINT32 l_iLargestAreaFace = static_cast<UINT32>(-1);
    UINT32 l_iWorkingCenterFace = static_cast<UINT32>(-1);
    GVector2D<REAL32> l_WorkingCenter;
    for(UINT32 i = 0; i < in_pMultiface->NbFaces(); ++i)
    {
        const Map::GFace* l_pFace = in_pMultiface->Face(i);
        GVector2D<REAL32> l_Centroid;
        REAL32 l_fArea = FaceCentroidAndArea(l_pFace, l_Centroid);
        if(l_fArea > l_fLargestArea)
        {
            l_fLargestArea = l_fArea;
            l_iLargestAreaFace = i;
        }
        if(l_fArea > l_fLargestWorkingArea && l_pFace->Contains(l_Centroid))
        {
            l_fLargestWorkingArea = l_fArea;
            l_iWorkingCenterFace = i;
            l_WorkingCenter = l_Centroid;
        }
    }

    if(l_iWorkingCenterFace != static_cast<UINT32>(-1) && l_fLargestWorkingArea >= l_fLargestArea * 0.25f)
        return l_WorkingCenter;

    const Map::GFace* l_pFace = in_pMultiface->Face(l_iLargestAreaFace);
    const Map::GBox& l_Box = l_pFace->BoundingBox();
    Map::GPoint l_Point((l_Box.Xmin + l_Box.Xmax) * 0.5f, (l_Box.Ymin + l_Box.Ymax) * 0.5f);
    if(l_pFace->Contains(l_Point))
        return l_Point;

    Hector::Random::GQuick l_Randomizer;
    l_Randomizer.Seed(static_cast<UINT32>(g_Joshua.TimeCounter().GetTime() * 10000.0));
    do
    {
        l_Point.X = l_Box.Xmin + l_Randomizer.RandomReal(l_Box.Width());
        l_Point.Y = l_Box.Ymin + l_Randomizer.RandomReal(l_Box.Height());
    }
    while(!l_pFace->Contains(l_Point));
    return l_Point;
}

REAL32 GRegionConnectGraph::FaceCentroidAndArea(const Map::GFace* in_pFace, GVector2D<REAL32>& out_Centroid) const
{
    REAL32 l_fArea = 0.0f;
    out_Centroid.x = 0.0f;
    out_Centroid.y = 0.0f;

    {
        const Map::GPolygon* l_pPolygon = in_pFace->Outer();
        Map::GPolygon::GVertexIterator l_It = l_pPolygon->FirstVertex();
        const Map::GPoint* l_pPrevious = l_It.Value();
        do
        {
            ++l_It;
            const Map::GPoint* l_pCurrent = l_It.Value();
            REAL32 l_fCurArea = l_pPrevious->X * l_pCurrent->Y - l_pPrevious->Y * l_pCurrent->X;
            REAL32 l_fCurX = (REAL32)((l_pPrevious->X + l_pCurrent->X) / 3.0);
            REAL32 l_fCurY = (REAL32)((l_pPrevious->Y + l_pCurrent->Y) / 3.0);
            l_fArea += l_fCurArea;
            out_Centroid.x += l_fCurX * l_fCurArea;
            out_Centroid.y += l_fCurY * l_fCurArea;
            l_pPrevious = l_pCurrent;
        }
        while(l_It != l_pPolygon->FirstVertex());
    }

    for(UINT32 i = 0; i < in_pFace->NbInners(); ++i)
    {
        const Map::GPolygon* l_pPolygon = in_pFace->Inner(i);
        Map::GPolygon::GVertexIterator l_It = l_pPolygon->FirstVertex();
        const Map::GPoint* l_pPrevious = l_It.Value();
        do
        {
            ++l_It;
            const Map::GPoint* l_pCurrent = l_It.Value();
            REAL32 l_fCurArea = l_pPrevious->X * l_pCurrent->Y - l_pPrevious->Y * l_pCurrent->X;
            REAL32 l_fCurX = (REAL32)((l_pPrevious->X + l_pCurrent->X) / 3.0);
            REAL32 l_fCurY = (REAL32)((l_pPrevious->Y + l_pCurrent->Y) / 3.0);
            l_fArea -= l_fCurArea;
            out_Centroid.x -= l_fCurX * l_fCurArea;
            out_Centroid.y -= l_fCurY * l_fCurArea;
            l_pPrevious = l_pCurrent;
        }
        while(l_It != l_pPolygon->FirstVertex());
    }

    out_Centroid.x /= l_fArea;
    out_Centroid.y /= l_fArea;
    return l_fArea;
}
}
