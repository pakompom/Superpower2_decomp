#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   namespace Combat
   {
      bool GArenaInfo::Serialize(GIBuffer& out_Buffer) const
      {
         out_Buffer << m_iId << m_Coordinate;
         return true;
      }

      bool GArenaInfo::Unserialize(GOBuffer& in_Buffer)
      {
         in_Buffer >> m_iId >> m_Coordinate;
         return true;
      }

      GArena::GArena()
      {
      }

      GArena::~GArena()
      {
         list<GUnitGroup*> l_Groups(m_FightingGroups);
         for(list<GUnitGroup*>::const_iterator l_Group = l_Groups.begin(); l_Group != l_Groups.end(); ++l_Group)
            RemoveGroup(*l_Group);
         m_FightingGroups.clear();
         l_Groups.clear();

         g_Joshua.UnitManager().RemoveArenaInfo(m_pArenaInfo->m_iId);
         m_pArenaInfo = NULL;
      }

      GArenaInfo* GArena::Info()
      {
         return m_pArenaInfo;
      }

      bool GArena::AddGroup(GUnitGroup* in_pGroup)
      {
         m_FightingGroups.push_back(in_pGroup);
         in_pGroup->EnterCombat(this);
         const vector<GUnit*>& l_Units = in_pGroup->Units();
         for(vector<GUnit*>::const_iterator l_Unit = l_Units.begin(); l_Unit < l_Units.end(); ++l_Unit)
            (*l_Unit)->EnterCombat(this);
         return true;
      }

      bool GArena::RemoveGroup(GUnitGroup* in_pGroup)
      {
         list<GUnitGroup*>::iterator l_Group = find(m_FightingGroups.begin(), m_FightingGroups.end(), in_pGroup);
         if(l_Group != m_FightingGroups.end())
            m_FightingGroups.erase(l_Group);

         in_pGroup->LeaveCombat();
         const vector<GUnit*>& l_Units = in_pGroup->Units();
         for(vector<GUnit*>::const_iterator l_Unit = l_Units.begin(); l_Unit != l_Units.end(); ++l_Unit)
            (*l_Unit)->LeaveCombat();
         return true;
      }

      set<UINT32> GArena::ListPresentOwnerIDs()
      {
         set<UINT32> l_Owners;
         for(list<GUnitGroup*>::const_iterator l_Group = m_FightingGroups.begin(); l_Group != m_FightingGroups.end(); ++l_Group)
         {
            if((*l_Group)->Units().size())
               l_Owners.insert((*l_Group)->Units()[0]->Group()->OwnerId());
         }
         return l_Owners;
      }

      bool GArena::Serialize(GIBuffer& out_Buffer) const
      {
         m_pArenaInfo->Serialize(out_Buffer);
         out_Buffer << static_cast<UINT32>(m_FightingGroups.size());
         for(list<GUnitGroup*>::const_iterator l_Group = m_FightingGroups.begin(); l_Group != m_FightingGroups.end(); ++l_Group)
            out_Buffer << (*l_Group)->Id();
         return true;
      }

      bool GArena::Unserialize(GOBuffer& in_Buffer)
      {
         m_pArenaInfo = g_Joshua.UnitManager().CreateArenaInfo();
         m_pArenaInfo->Unserialize(in_Buffer);
         g_Joshua.UnitManager().AddNewArenaInfo(m_pArenaInfo);

         UINT32 l_iGroups;
         in_Buffer >> l_iGroups;
         for(UINT32 i = 0; i < l_iGroups; ++i)
         {
            UINT32 l_iId;
            in_Buffer >> l_iId;
            m_FightingGroups.push_back(g_Joshua.UnitManager().UnitGroup(l_iId));
         }
         return true;
      }

      void GArena::ApplyDamageAndCleanGroup(GUnit* in_pTarget, UINT32 in_iDamage)
      {
         if(!in_iDamage)
            return;

         g_Joshua.UnitManager().ModifyArenaInfo(m_pArenaInfo);

         const UINT32 l_iHP = in_pTarget->HP() - min(in_pTarget->HP(), in_iDamage);
         const list<GUnitGroup*>::iterator l_Group = find(m_FightingGroups.begin(), m_FightingGroups.end(), in_pTarget->Group());
         GUnitGroup* l_pGroup = *l_Group;
         const size_t l_iGroupSize = l_pGroup->Units().size();
         if(!l_iHP)
         {
            if(l_iGroupSize <= 1)
               RemoveGroup(l_pGroup);
            else
               in_pTarget->LeaveCombat();
         }
         g_Joshua.UnitManager().SetUnitHP(in_pTarget, static_cast<INT32>(l_iHP), true);
      }

      EBattleStatus::Enum GArena::Iterate()
      {
         OnIterate();
         for(list<GUnitGroup*>::const_iterator l_Group = m_FightingGroups.begin(); l_Group != m_FightingGroups.end(); ++l_Group)
         {
            for(vector<GUnit*>::const_iterator l_Unit = (*l_Group)->Units().begin(); l_Unit != (*l_Group)->Units().end(); ++l_Unit)
               MoveUnit(*l_Unit);
         }

         REAL32 l_fForceModifier = 1.f;
         for(GUnit* l_pAttacker = NextActingUnit(l_fForceModifier); l_pAttacker; l_pAttacker = NextActingUnit(l_fForceModifier))
         {
            if(!(l_fForceModifier < 30000.))
               l_fForceModifier = 30000.f;
            GUnit* l_pTarget = SelectTarget(l_pAttacker);
            if(l_pTarget && l_pAttacker->HitCheck(l_pTarget))
            {
               const UINT32 l_iDamage = static_cast<UINT32>(l_pAttacker->Damage(l_pTarget) * l_fForceModifier);
               const UINT32 l_iCounterDamage = l_pTarget->CounterAttack(l_pAttacker, l_iDamage);
               OnUnitsHit(l_pTarget, l_iDamage, l_pAttacker);
               OnUnitsHit(l_pAttacker, l_iCounterDamage, l_pTarget);
               ApplyDamageAndCleanGroup(l_pTarget, l_iDamage);
               ApplyDamageAndCleanGroup(l_pAttacker, l_iCounterDamage);
            }
         }

         if(CombatStatus() != EBattleStatus::NotOver)
         {
            for(list<GUnitGroup*>::iterator l_Group = m_FightingGroups.begin(); l_Group != m_FightingGroups.end(); )
               RemoveGroup(*l_Group++);
            return EBattleStatus::Over;
         }
         return EBattleStatus::NotOver;
      }
   }
}
