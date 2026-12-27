#include "golem_pch.hpp"

namespace SP2
{
GUnitPath::GUnitPath()
    : m_iId(0)
{
}

void GUnitPath::Reset(UINT32 in_iProjetedNbElems)
{
    m_vPoints.clear();
    m_vPoints.reserve(in_iProjetedNbElems);
    m_vPointDeltas.clear();
    m_vPointDeltas.reserve(in_iProjetedNbElems);

    ++m_iId;
    m_fProtectionStart = -1.0f;
    m_fProtectionEnd = -1.0f;
    m_iIndex = -1;
    m_fSpeedInv = 0.0f;
    m_fSpeed = 0.0f;
    m_fStartTime = 0.0f;
    m_fStartDist = 0.0f;
}

void GUnitPath::AddPoint(REAL32 in_fDistance, const GVector2D<REAL32>& in_Position, UINT32 in_iRegionID)
{
    static GPointDelta l_DefaultDelta = { GVector2D<REAL32>(0.0f, 0.0f), 1.0 };
    // BUG: The first call takes back() on empty vectors. Only later calls use these references.
    const GUnitPathPoint& l_PrevPoint = m_vPoints.back();
    GPointDelta& l_PrevDelta = m_vPointDeltas.back();
    UINT32 l_iIndex = m_vPoints.size();
    m_vPoints.resize(l_iIndex + 1);
    GUnitPathPoint& l_Point = m_vPoints.back();
    l_Point.m_fDistance = in_fDistance;
    l_Point.m_Position = in_Position;
    l_Point.m_iRegionID = in_iRegionID;
    m_vPointDeltas.push_back(l_DefaultDelta);

    if(l_iIndex)
    {
        l_PrevDelta.m_fDeltaPos = l_Point.m_Position - l_PrevPoint.m_Position;
        l_PrevDelta.m_fDeltaDistInv = 1.0 / (l_Point.m_fDistance - l_PrevPoint.m_fDistance);
    }
    else
    {
        m_fProtectionStart = in_fDistance;
    }
    m_fProtectionEnd = in_fDistance;
}

const vector<GUnitPathPoint>& GUnitPath::Points() const
{
    return m_vPoints;
}

void GUnitPath::Speed(REAL32 in_fNewSpeed, REAL32 in_fCurrentTime)
{
    gassert(in_fNewSpeed >= 0.f, "Invalid path speed");
    m_fStartDist = Distance(in_fCurrentTime);
    m_fStartTime = in_fCurrentTime;
    m_fSpeed = in_fNewSpeed;
    m_fSpeedInv = 1.0f / in_fNewSpeed;
}

INT32 GUnitPath::PointIndex() const
{
    return m_iIndex;
}

bool GUnitPath::Update(REAL32 in_fTime, GVector2D<REAL32>& out_Position)
{
    const REAL32 l_fDist = Distance(in_fTime);
    if(m_iIndex >= 0 && m_vPoints[m_iIndex].m_fDistance > l_fDist)
        m_iIndex = -1;

    const INT32 l_iLast = (INT32)m_vPoints.size() - 1;
    while(m_iIndex < l_iLast && m_vPoints[m_iIndex + 1].m_fDistance < l_fDist)
        ++m_iIndex;

    if(m_iIndex >= 0)
    {
        const GUnitPathPoint& l_Point = m_vPoints[m_iIndex];
        const GPointDelta& l_Delta = m_vPointDeltas[m_iIndex];
        const REAL32 l_fPos = (REAL32)((l_fDist - l_Point.m_fDistance) * l_Delta.m_fDeltaDistInv);
        out_Position = l_Point.m_Position + l_Delta.m_fDeltaPos * l_fPos;
    }
    else
    {
        out_Position = m_vPoints.front().m_Position;
    }
    return m_iIndex == l_iLast;
}

void GUnitPath::SetupProtection(REAL32 in_fStart, REAL32 in_fEnd)
{
    m_fProtectionStart = in_fStart;
    m_fProtectionEnd = in_fEnd;
}

void GUnitPath::UpdateProtection(REAL32 in_fEnd)
{
    m_fProtectionEnd = in_fEnd;
}

bool GUnitPath::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_iId << (UINT32)m_vPoints.size();
    if(m_vPoints.size() > 0)
    {
        for(UINT32 i = 0; i < m_vPoints.size(); ++i)
        {
            const GUnitPathPoint& l_Point = m_vPoints[i];
            out_Buffer << l_Point.m_fDistance << l_Point.m_Position << l_Point.m_iRegionID;
        }
        out_Buffer << m_fSpeedInv << m_fSpeed << m_fStartTime << m_fStartDist
                   << m_fProtectionStart << m_fProtectionEnd;
    }
    return true;
}

bool GUnitPath::Unserialize(GOBuffer& in_Buffer)
{
    UINT32 l_iPathID;
    UINT32 l_iPointCount;
    in_Buffer >> l_iPathID >> l_iPointCount;
    Reset(l_iPointCount);
    m_iId = l_iPathID;
    if(l_iPointCount)
    {
        for(UINT32 i = 0; i < l_iPointCount; ++i)
        {
            REAL32 l_fDistance;
            GVector2D<REAL32> l_Position;
            UINT32 l_iRegionID;
            in_Buffer >> l_fDistance >> l_Position >> l_iRegionID;
            AddPoint(l_fDistance, l_Position, l_iRegionID);
        }
        in_Buffer >> m_fSpeedInv >> m_fSpeed >> m_fStartTime >> m_fStartDist
                  >> m_fProtectionStart >> m_fProtectionEnd;
    }
    return true;
}
}
