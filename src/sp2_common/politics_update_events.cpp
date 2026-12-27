#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GPoliticUpdate::GPoliticUpdate()
{
}

GPoliticUpdate::~GPoliticUpdate()
{
}

SDK::GGameEventSPtr GPoliticUpdate::New()
{
   return SDK::GGameEventSPtr(new GPoliticUpdate);
}

bool GPoliticUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
      out_Buffer << CountryId;
   else
      out_Buffer << GvtType << PoliticalIdeology << GvtApproval << GvtStability
                 << CorruptionLevel << Pressure << MartialLaw;
   return true;
}

bool GPoliticUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
      in_Buffer >> CountryId;
   else
      in_Buffer >> GvtType >> PoliticalIdeology >> GvtApproval >> GvtStability
                >> CorruptionLevel >> Pressure >> MartialLaw;
   return true;
}

SDK::GGameEventSPtr GSendPlan::New()
{
   return SDK::GGameEventSPtr(new GSendPlan);
}

bool GSendPlan::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   const UINT32 l_iChangeCount = static_cast<UINT32>(m_vObjectiveChanges.size());
   const UINT32 l_iActionCount = static_cast<UINT32>(m_vActionsID.size());
   out_Buffer << m_iObjectiveID << l_iActionCount << m_TypeOfPlan << m_bAccept << l_iChangeCount;
   for(UINT32 i = 0; i < m_vActionsID.size(); ++i)
      out_Buffer << m_vActionsID[i].first << m_vActionsID[i].second;
   for(UINT32 i = 0; i < m_vObjectiveChanges.size(); ++i)
      out_Buffer << m_vObjectiveChanges[i].first << m_vObjectiveChanges[i].second;
   return true;
}

bool GSendPlan::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   UINT32 l_iActionCount;
   UINT32 l_iChangeCount;
   in_Buffer >> m_iObjectiveID >> l_iActionCount >> m_TypeOfPlan >> m_bAccept >> l_iChangeCount;
   m_vActionsID.resize(l_iActionCount);
   m_vObjectiveChanges.resize(l_iChangeCount);
   for(UINT32 i = 0; i < l_iActionCount; ++i)
      in_Buffer >> m_vActionsID[i].first >> m_vActionsID[i].second;
   for(UINT32 i = 0; i < l_iChangeCount; ++i)
      in_Buffer >> m_vObjectiveChanges[i].first >> m_vObjectiveChanges[i].second;
   return true;
}
}
}
