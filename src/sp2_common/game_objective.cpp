#include "golem_pch.hpp"

namespace SP2
{
UINT32 GGameObjective::m_iIDCounter = 0;

GGameObjective::GGameObjective()
    : m_Id(m_iIDCounter++)
{
    m_fTimeOutTime = -1.0;
    m_eObjectiveType = EObjectiveType::Undefined;
    m_eObjectiveStatus = EObjectiveStatus::NotReached;
    m_fValueToReach = 0.0f;
}

GGameObjective::~GGameObjective()
{
}

bool GGameObjective::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_eObjectiveType << m_fValueToReach << m_fTimeOutTime << m_Id << m_Title;
    out_Buffer << m_Buffer.Size();
    out_Buffer.push(m_Buffer.Data().get(), m_Buffer.Size());
    return true;
}

bool GGameObjective::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_eObjectiveType >> m_fValueToReach >> m_fTimeOutTime >> m_Id >> m_Title;
    UINT32 l_iSize;
    in_Buffer >> l_iSize;
    INT8* l_pData = new INT8[l_iSize];
    in_Buffer.pop(l_pData, l_iSize);
    m_Buffer.Push(l_pData, l_iSize);
    SAFE_DELETE_ARRAY(l_pData);
    return true;
}

bool GGameObjective::IsTimedOut()
{
    return m_fTimeOutTime > 0 && g_Joshua.GameTime() >= m_fTimeOutTime;
}
}
