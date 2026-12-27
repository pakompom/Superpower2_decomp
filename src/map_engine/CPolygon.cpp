#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/CPolygon.h"
#include "../includes/MapEngine/CEdge.h"

namespace Map
{

GPolygon::GPolygon(ID in_iID)
{
    m_iId = in_iID;
    m_pOuterFace = NULL;
    m_pInnerFace = NULL;
}

UINT32 GPolygon::NbVertices() const
{
    UINT32 l_iCount = 0;
    for (UINT32 i = 0; i < m_Edges.NbItems; ++i)
        l_iCount += m_Edges[i]->NbVertices();
    return l_iCount;
}

bool GPolygon::Contains(const GPoint& in_Point) const
{
    if (!m_BoundingBox.Contains(in_Point))
        return false;

    UINT32 intersection_count = 0;
    for (UINT32 i = 0; i < m_Edges.NbItems; ++i)
    {
        const GEdge* l_pEdge = m_Edges[i];
        for (UINT32 j = 0; j < l_pEdge->m_Vertices.NbItems - 1; ++j)
        {
            const GPoint& l_First = l_pEdge->m_Vertices[j];
            const GPoint& l_Second = l_pEdge->m_Vertices[j + 1];
            if (GLineSegment(l_First, l_Second).Contains(in_Point))
                return true;

            if (l_First.Y < in_Point.Y && l_Second.Y < in_Point.Y)
                continue;
            if (l_First.Y >= in_Point.Y && l_Second.Y >= in_Point.Y)
                continue;
            if (GLine(l_First, l_Second).GetX(in_Point.Y) > in_Point.X)
                ++intersection_count;
        }
    }
    return (bool)(intersection_count % 2);
}

const GBox& GPolygon::BoundingBox() const
{
    return m_BoundingBox;
}

UINT32 GPolygon::NbEdges() const
{
    return m_Edges.NbItems;
}

const GEdge* GPolygon::Edge(UINT32 in_iIndex) const
{
    if (in_iIndex < m_Edges.NbItems)
        return m_Edges[in_iIndex];
    return NULL;
}

const GFace* GPolygon::InnerFace() const
{
    return m_pInnerFace;
}

const GFace* GPolygon::OuterFace() const
{
    return m_pOuterFace;
}

GPolygon::GVertexIterator GPolygon::FirstVertex() const
{
    return GVertexIterator(this);
}

GPolygon::GVertexIterator::GVertexIterator()
{
    m_pPolygon = NULL;
    m_iCurrentEdge = 0;
    m_iCurrentVertex = 0;
}

GPolygon::GVertexIterator::GVertexIterator(const GPolygon* in_pPolygon)
{
    m_pPolygon = in_pPolygon;
    m_iCurrentEdge = 0;
    m_iCurrentVertex = 0;
}

GPolygon::GVertexIterator::GVertexIterator(const GVertexIterator& in_OtherIterator)
{
    *this = in_OtherIterator;
}

const GPoint* GPolygon::GVertexIterator::Value() const
{
    return &m_pPolygon->m_Edges[m_iCurrentEdge]->m_Vertices[m_iCurrentVertex];
}

GPolygon::GVertexIterator GPolygon::GVertexIterator::Next() const
{
    GVertexIterator ReturnIter(*this);
    return ++ReturnIter;
}

GPolygon::GVertexIterator GPolygon::GVertexIterator::Previous() const
{
    GVertexIterator ReturnIter(*this);
    return --ReturnIter;
}

GPolygon::GVertexIterator GPolygon::GVertexIterator::operator++()
{
    const GEdge* l_pEdge = m_pPolygon->m_Edges[m_iCurrentEdge];
    const ETraverseDirection l_Direction = l_pEdge->m_pLeftPolygon == m_pPolygon ? FORWARD : REVERSE;
    if ((l_Direction == FORWARD && m_iCurrentVertex == l_pEdge->m_Vertices.NbItems - 1) ||
        (l_Direction == REVERSE && m_iCurrentVertex == 0))
    {
        if (m_iCurrentEdge == m_pPolygon->m_Edges.NbItems - 1)
            m_iCurrentEdge = 0;
        else
            ++m_iCurrentEdge;

        l_pEdge = m_pPolygon->m_Edges[m_iCurrentEdge];
        m_iCurrentVertex = l_pEdge->m_pLeftPolygon == m_pPolygon ? 0 : l_pEdge->m_Vertices.NbItems - 1;
    }
    else if (l_Direction == FORWARD)
    {
        ++m_iCurrentVertex;
    }
    else
    {
        --m_iCurrentVertex;
    }
    return *this;
}

GPolygon::GVertexIterator GPolygon::GVertexIterator::operator++(INT32)
{
    GVertexIterator l_Original(*this);
    ++(*this);
    return l_Original;
}

GPolygon::GVertexIterator GPolygon::GVertexIterator::operator--()
{
    const GEdge* l_pEdge = m_pPolygon->m_Edges[m_iCurrentEdge];
    const bool l_bForward = l_pEdge->m_pLeftPolygon == m_pPolygon;
    if (l_bForward ? m_iCurrentVertex == 0 : m_iCurrentVertex == l_pEdge->m_Vertices.NbItems - 1)
    {
        if (m_iCurrentEdge == 0)
            m_iCurrentEdge = m_pPolygon->m_Edges.NbItems - 1;
        else
            --m_iCurrentEdge;

        l_pEdge = m_pPolygon->m_Edges[m_iCurrentEdge];
        m_iCurrentVertex = l_pEdge->m_pLeftPolygon == m_pPolygon ? l_pEdge->m_Vertices.NbItems - 1 : 0;
    }
    else if (l_bForward)
    {
        --m_iCurrentVertex;
    }
    else
    {
        ++m_iCurrentVertex;
    }
    return *this;
}

GPolygon::GVertexIterator GPolygon::GVertexIterator::operator--(INT32)
{
    GVertexIterator l_Original(*this);
    --(*this);
    return l_Original;
}

const GPoint& GPolygon::GVertexIterator::operator*() const
{
    return *Value();
}

const GPoint* GPolygon::GVertexIterator::operator->() const
{
    return Value();
}

bool GPolygon::GVertexIterator::operator==(const GVertexIterator& in_Other) const
{
    return m_pPolygon == in_Other.m_pPolygon
        && m_iCurrentEdge == in_Other.m_iCurrentEdge
        && m_iCurrentVertex == in_Other.m_iCurrentVertex;
}

bool GPolygon::GVertexIterator::operator!=(const GVertexIterator& in_Other) const
{
    return !(*this == in_Other);
}

}
