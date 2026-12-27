#include "../golem_pch.hpp"
#include "golem_sdk_api.h"

#include "../includes/AI/golem_ehe_action.h"
#include "../includes/AI/golem_ehe_plan.h"

namespace SDK
{
   namespace EHE
   {
      GPlan::GPlan()
      {
         Clear();
      }

      GPlan::GPlan(const GPlan& in_Plan)
      {
         *this = in_Plan;
      }

      GPlan::~GPlan()
      {
         Clear();
      }

      EPlanStatus::Enum GPlan::GoOnWithPlan()
      {
         return EPlanStatus::Ready;
      }

      void GPlan::Clear()
      {
         m_iStartTime = 0.;
         m_pCurrentAction = NULL;
         DeepCleanBasicContainer(m_ScheduledActions);
         m_EntityState.clear();
      }

      GPlan& GPlan::operator=(const GPlan& in_Plan)
      {
         m_pCurrentAction = in_Plan.m_pCurrentAction;
         m_iStartTime = in_Plan.m_iStartTime;
         m_ScheduledActions.clear();
         m_ScheduledActions.insert(m_ScheduledActions.end(), in_Plan.m_ScheduledActions.begin(),
                                   in_Plan.m_ScheduledActions.end());
         for(list<GAction*>::iterator i = m_ScheduledActions.begin(); i != m_ScheduledActions.end(); ++i)
            *i = (*i)->Clone();
         m_EntityState = in_Plan.m_EntityState;
         return *this;
      }

      void GPlan::Entity(ENTITY_ID in_iEntity)
      {
         m_iEntityID = in_iEntity;
      }

      ENTITY_ID GPlan::Entity() const
      {
         return m_iEntityID;
      }

      void GPlan::Objective(OBJECTIVE_ID in_iObjective)
      {
         m_iObjectiveID = in_iObjective;
      }

      OBJECTIVE_ID GPlan::Objective() const
      {
         return m_iObjectiveID;
      }

      bool GPlan::Empty() const
      {
         return m_ScheduledActions.empty() && !m_pCurrentAction;
      }

      bool GPlan::ReadyToStepForward() const
      {
         if(m_pCurrentAction)
            return m_pCurrentAction->ReadyToStepForward();
         return true;
      }

      GAction* GPlan::CurrentAction() const
      {
         return m_pCurrentAction;
      }

      UINT32 GPlan::NbScheduledActions() const
      {
         return static_cast<UINT32>(m_ScheduledActions.size());
      }

      ACTION_ID GPlan::LastActionScheduled()
      {
         return m_ScheduledActions.back()->Id();
      }

      const list<GAction*>& GPlan::ScheduledActions() const
      {
         return m_ScheduledActions;
      }

      const GEntity::GState& GPlan::EntityState() const
      {
         return m_EntityState;
      }

      void GPlan::StepForward(TIME in_iCurrentTime, const GEntity::GState& in_EntityState)
      {
         if(m_pCurrentAction)
         {
            delete m_pCurrentAction;
            m_iStartTime = 0.;
            m_pCurrentAction = NULL;
            m_EntityState.clear();
         }
         if(!m_ScheduledActions.empty())
         {
            m_pCurrentAction = m_ScheduledActions.front();
            m_pCurrentAction->StartingTime(in_iCurrentTime);
            m_iStartTime = in_iCurrentTime;
            m_EntityState = in_EntityState;
            m_ScheduledActions.pop_front();
         }
      }

      GString GPlan::Description() const
      {
         GString l_sDescription;
         if(!m_ScheduledActions.empty())
         {
            // BUG: Adding the count advances into the label instead of formatting a number.
            l_sDescription += (L" ACTIONS IN QUEUE : " + m_ScheduledActions.size()) + NEWLINE;
            for(list<GAction*>::const_iterator i = m_ScheduledActions.begin();
                 i != m_ScheduledActions.end(); ++i)
               l_sDescription += (*i)->Description() + NEWLINE;
         }
         else
         {
            l_sDescription += L"QUEUE EMPTY" + NEWLINE;
         }
         if(m_pCurrentAction)
         {
            l_sDescription += GString("CURRENT ACTION:") + NEWLINE;
            l_sDescription += m_pCurrentAction->Description() + "," + "START AT: " + GString(m_iStartTime);
         }
         else
         {
            l_sDescription += GString("NO CURRENT ACTION") + NEWLINE;
         }
         return l_sDescription;
      }

      void GPlan::PushAction(const GAction& in_Action)
      {
         if(!m_ScheduledActions.empty() && m_ScheduledActions.back()->Id() == in_Action.Id() &&
             m_ScheduledActions.back()->Target() == in_Action.Target())
         {
            m_ScheduledActions.back()->Strength(in_Action.Strength() + m_ScheduledActions.back()->Strength());
         }
         else
         {
            GAction* l_pAction = in_Action.Clone();
            m_ScheduledActions.push_back(l_pAction);
         }
      }

      void GPlan::PushPlan(const GPlan& in_OtherPlan)
      {
         // BUG: This requeues the receiver's current action and skips the one in in_OtherPlan.
         if(m_pCurrentAction)
            PushAction(*m_pCurrentAction);
         for(list<GAction*>::const_iterator i = in_OtherPlan.m_ScheduledActions.begin();
              i != in_OtherPlan.m_ScheduledActions.end(); ++i)
            PushAction(**i);
      }
   }
}
