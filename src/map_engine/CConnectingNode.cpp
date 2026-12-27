#include "golem_pch.hpp"
#include "../includes/MapEngine/CConnectingNode.h"

namespace Map
{

GConnectingNode::GConnectingNode(ID in_iID)
{
    m_iId = in_iID;
}

const GPoint& GConnectingNode::Position() const
{
    return m_Position;
}

UINT32 GConnectingNode::NbConnectedCurves() const
{
    return ConnectedCurves.NbItems;
}

const GCurve* GConnectingNode::ConnectedCurve(UINT32 in_iIndex) const
{
    if (in_iIndex < ConnectedCurves.NbItems)
        return ConnectedCurves[in_iIndex];
    return NULL;
}

}
