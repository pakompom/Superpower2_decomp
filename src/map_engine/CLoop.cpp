#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/CLoop.h"

namespace Map
{

UINT32 GLoop::NbVertices() const
{
    return m_Vertices.NbItems;
}

bool GLoop::Contains(const GPoint& in_Point) const
{
    if (!m_BoundingBox.Contains(in_Point))
        return false;

    UINT8 l_iCrossings = 0;
    for (UINT32 i = 0; i < m_Vertices.NbItems; ++i)
    {
        const GPoint& l_First = m_Vertices[i];
        const GPoint& l_Second = m_Vertices[i + 1 < m_Vertices.NbItems ? i + 1 : 0];

        if (GLineSegment(l_First, l_Second).Contains(in_Point))
            return true;

        if ((l_First.Y >= in_Point.Y || l_Second.Y >= in_Point.Y)
            && (l_First.Y < in_Point.Y || l_Second.Y < in_Point.Y)
            && GLine(l_First, l_Second).GetX(in_Point.Y) > in_Point.X)
        {
            ++l_iCrossings;
        }
    }
    return (l_iCrossings & 1) != 0;
}

void GLoop::ToPointList(GPointList& out_PointList) const
{
    out_PointList.resize(m_Vertices.NbItems);
    for (UINT32 i = 0; i < m_Vertices.NbItems; ++i)
        out_PointList[i] = m_Vertices[i];
}

void GLoop::Load(GFile& in_File)
{
    UINT32 l_iVertices;
    in_File.Read(&m_BoundingBox, sizeof(m_BoundingBox));
    in_File.Read(&l_iVertices, sizeof(l_iVertices));
    m_Vertices.Init(l_iVertices);
    in_File.Read(m_Vertices.Items, sizeof(GPoint) * l_iVertices);
}

}
