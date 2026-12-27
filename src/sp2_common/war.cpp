#include "golem_pch.hpp"

namespace SP2
{
GWar::GWar()
{
}

GWar::~GWar()
{
}

bool GWar::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_iID << m_iMasterAttacking << m_iMasterDefending
               << m_AttackingSide << m_DefendingSide << m_StartOfWar
               << m_bMasterAttackingWantsPeace << m_bMasterDefendingWantsPeace;
    return true;
}

bool GWar::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_iID >> m_iMasterAttacking >> m_iMasterDefending
              >> m_AttackingSide >> m_DefendingSide >> m_StartOfWar
              >> m_bMasterAttackingWantsPeace >> m_bMasterDefendingWantsPeace;
    return true;
}

UINT32 GWar::ID() const
{
    return m_iID;
}

void GWar::ID(UINT32 in_iID)
{
    m_iID = in_iID;
}

UINT32 GWar::MasterAttacking() const
{
    return m_iMasterAttacking;
}

UINT32 GWar::MasterDefending() const
{
    return m_iMasterDefending;
}

void GWar::MasterAttacking(UINT32 in_iAttacking)
{
    m_iMasterAttacking = in_iAttacking;
}

void GWar::MasterDefending(UINT32 in_iDefending)
{
    m_iMasterDefending = in_iDefending;
}

void GWar::Date(const GDateTime& in_Date)
{
    m_StartOfWar = in_Date;
}

const GDateTime& GWar::Date() const
{
    return m_StartOfWar;
}

const set<UINT32>& GWar::AttackingSide() const
{
    return m_AttackingSide;
}

const set<UINT32>& GWar::DefendingSide() const
{
    return m_DefendingSide;
}

void GWar::AddCountryToAttackingSide(UINT32 in_iAttacking)
{
    m_AttackingSide.insert(in_iAttacking);
}

void GWar::AddCountryToDefendingSide(UINT32 in_iDefending)
{
    m_DefendingSide.insert(in_iDefending);
}

void GWar::RemoveCountryFromAttackingSide(UINT32 in_iAttacking)
{
    m_AttackingSide.erase(in_iAttacking);
}

void GWar::RemoveCountryFromDefendingSide(UINT32 in_iDefending)
{
    m_DefendingSide.erase(in_iDefending);
}

bool GWar::MasterAttackingWantsPeace() const
{
    return m_bMasterAttackingWantsPeace;
}

bool GWar::MasterDefendingWantsPeace() const
{
    return m_bMasterDefendingWantsPeace;
}

void GWar::MasterAttackingWantsPeace(bool in_bWantsPeace)
{
    m_bMasterAttackingWantsPeace = in_bWantsPeace;
}

void GWar::MasterDefendingWantsPeace(bool in_bWantsPeace)
{
    m_bMasterDefendingWantsPeace = in_bWantsPeace;
}
}
