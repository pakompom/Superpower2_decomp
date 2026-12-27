#include "golem_pch.hpp"

namespace Map
{

GCurve::GCurve(ID in_iID)
{
    m_iId = in_iID;
    m_pFromNode = NULL;
    m_pToNode = NULL;
}

ID GCurve::Id() const
{
    return m_iId;
}

UINT32 GCurve::NbVertices() const
{
    return m_Vertices.NbItems;
}

const GPoint* GCurve::Vertex(UINT32 in_iIndex) const
{
    if (in_iIndex < m_Vertices.NbItems)
        return &m_Vertices[in_iIndex];
    return NULL;
}

const GPoint* GCurve::VertexReverse(UINT32 in_iIndex) const
{
    if (in_iIndex < m_Vertices.NbItems)
        return &m_Vertices[m_Vertices.NbItems - in_iIndex - 1];
    return NULL;
}

const GBox& GCurve::BoundingBox() const
{
    return m_BoundingBox;
}

const GConnectingNode* GCurve::FromNode() const
{
    return m_pFromNode;
}

const GConnectingNode* GCurve::ToNode() const
{
    return m_pToNode;
}

void GCurve::AddToPointList(GPointList& io_PointList, ETraverseDirection in_TraverseDirection) const
{
    UINT32 l_iPosition = (UINT32)io_PointList.size();
    io_PointList.resize(io_PointList.size() + m_Vertices.NbItems);
    if (in_TraverseDirection == FORWARD)
    {
        for (UINT32 i = 0; i < m_Vertices.NbItems; ++i)
            io_PointList[l_iPosition++] = m_Vertices[i];
    }
    else
    {
        for (INT32 i = m_Vertices.NbItems - 1; i >= 0; --i)
            io_PointList[l_iPosition++] = m_Vertices[i];
    }
}

}
