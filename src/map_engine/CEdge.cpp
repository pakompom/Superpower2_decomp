#include "golem_pch.hpp"
#include "../includes/MapEngine/CEdge.h"

namespace Map
{

GEdge::GEdge(ID in_iID)
    : GCurve(in_iID)
{
    m_pLeftPolygon = NULL;
    m_pRightPolygon = NULL;
}

const GPolygon* GEdge::RightPolygon() const
{
    return m_pRightPolygon;
}

const GPolygon* GEdge::LeftPolygon() const
{
    return m_pLeftPolygon;
}

const GFace* GEdge::RightFace() const
{
    return m_pRightPolygon ? m_pRightPolygon->InnerFace() : NULL;
}

const GFace* GEdge::LeftFace() const
{
    return m_pLeftPolygon ? m_pLeftPolygon->InnerFace() : NULL;
}

}
