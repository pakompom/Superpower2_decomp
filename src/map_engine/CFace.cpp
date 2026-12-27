#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/CFace.h"
#include "../includes/MapEngine/CEdge.h"

namespace Map
{

GFace::GFace(ID in_iID)
{
    m_iId = in_iID;
    m_pMultiface = NULL;
    m_pOuterPolygon = NULL;
}

const GMultiface* GFace::Multiface() const
{
    return m_pMultiface;
}

UINT32 GFace::NbVertices() const
{
    UINT32 l_iVertices = m_pOuterPolygon->NbVertices();
    for (UINT32 i = 0; i < m_InnerPolygons.NbItems; ++i)
        l_iVertices += m_InnerPolygons[i]->NbVertices();
    return l_iVertices;
}

bool GFace::Contains(const GPoint& in_Point) const
{
    if (!m_pOuterPolygon->Contains(in_Point))
        return false;

    for (UINT32 i = 0; i < m_InnerPolygons.NbItems; ++i)
        if (m_InnerPolygons[i]->Contains(in_Point))
            return false;
    return true;
}

const GBox& GFace::BoundingBox() const
{
    return m_pOuterPolygon->BoundingBox();
}

const GPolygon* GFace::Outer() const
{
    return m_pOuterPolygon;
}

UINT32 GFace::NbInners() const
{
    return m_InnerPolygons.NbItems;
}

const GPolygon* GFace::Inner(UINT32 in_iIndex) const
{
    if (in_iIndex < m_InnerPolygons.NbItems)
        return m_InnerPolygons[in_iIndex];
    return NULL;
}

void GFace::Neighbors(vector<const GFace*>& out_Faces) const
{
    hash_set<const GFace*> Faces;
    for (UINT32 i = 0; i < m_pOuterPolygon->NbEdges(); ++i)
    {
        if (m_pOuterPolygon->Edge(i)->LeftFace() == this && m_pOuterPolygon->Edge(i)->RightFace())
            Faces.insert(m_pOuterPolygon->Edge(i)->RightFace());
        else if (m_pOuterPolygon->Edge(i)->RightFace() == this && m_pOuterPolygon->Edge(i)->LeftFace())
            Faces.insert(m_pOuterPolygon->Edge(i)->LeftFace());
    }

    for (UINT32 i = 0; i < m_InnerPolygons.NbItems; ++i)
    {
        for (UINT32 j = 0; j < m_InnerPolygons[i]->NbEdges(); ++j)
        {
            if (m_InnerPolygons[i]->Edge(j)->LeftFace() == this && m_InnerPolygons[i]->Edge(j)->RightFace())
                Faces.insert(m_InnerPolygons[i]->Edge(j)->RightFace());
            else if (m_InnerPolygons[i]->Edge(j)->RightFace() == this && m_InnerPolygons[i]->Edge(j)->LeftFace())
                Faces.insert(m_InnerPolygons[i]->Edge(j)->LeftFace());
        }
    }

    out_Faces.clear();
    out_Faces.insert(out_Faces.end(), Faces.begin(), Faces.end());
}

}
