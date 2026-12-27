#include "golem_pch.hpp"

namespace Map
{

ID GLoneArea::Id() const
{
    return m_iId;
}

UINT32 GLoneArea::NbVertices() const
{
    UINT32 l_iVertices = m_OuterLoop.NbVertices();
    for (UINT32 i = 0; i < m_InnerLoops.NbItems; ++i)
        l_iVertices += m_InnerLoops[i].NbVertices();
    return l_iVertices;
}

const GBox& GLoneArea::BoundingBox() const
{
    return m_OuterLoop.m_BoundingBox;
}

bool GLoneArea::Contains(const GPoint& in_Point) const
{
    if (!m_OuterLoop.Contains(in_Point))
        return false;

    for (UINT32 i = 0; i < m_InnerLoops.NbItems; ++i)
    {
        if (m_InnerLoops[i].Contains(in_Point))
            return false;
    }
    return true;
}

const GLoop* GLoneArea::Outer() const
{
    return &m_OuterLoop;
}

UINT32 GLoneArea::NbInners() const
{
    return m_InnerLoops.NbItems;
}

const GLoop* GLoneArea::Inner(UINT32 in_iIndex) const
{
    if (in_iIndex < m_InnerLoops.NbItems)
        return &m_InnerLoops[in_iIndex];
    return NULL;
}

void GLoneArea::Load(GFile& in_File)
{
    in_File.Read(&m_iId, sizeof(m_iId));
    m_OuterLoop.Load(in_File);

    UINT32 l_iInners;
    in_File.Read(&l_iInners, sizeof(l_iInners));
    m_InnerLoops.Init(l_iInners);
    for (UINT32 i = 0; i < l_iInners; ++i)
        m_InnerLoops[i].Load(in_File);
}

}
