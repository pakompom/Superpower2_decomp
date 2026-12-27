#include "../golem_pch.hpp"
#include "golem_sdk_api.h"

#include "../includes/AI/golem_ehe_action.h"
#include "../includes/AI/golem_ehe_entity.h"
#include "../includes/AI/golem_ehe_manager.h"
#include "../includes/AI/golem_ehe_objective.h"
#include "../includes/AI/golem_ehe_plan.h"

namespace SDK
{
   namespace EHE
   {
      // The release EHE logger returns immediately. Its callers still evaluate the message.
      void GManager::Log(const GString&, EMessageType)
      {
      }

      PRIORITY_LEVEL BoundPriorityLevel(PRIORITY_LEVEL in_fLevel)
      {
         return Bound(in_fLevel, 0.f, 1.f);
      }

      GEntity::GEntity()
      {
         Clear();
      }

      GEntity::GEntity(ENTITY_ID in_iId, const GString& in_sName)
      {
         Clear();
         m_iId = in_iId;
         m_sName = in_sName;
      }

      GEntity::GEntity(const GEntity& in_Entity)
      {
         *this = in_Entity;
      }

      GEntity::~GEntity()
      {
         Clear();
      }

      GEntity& GEntity::operator=(const GEntity& in_Entity)
      {
         m_iId = in_Entity.m_iId;
         m_iObjectiveReviewPeriod = in_Entity.m_iObjectiveReviewPeriod;
         m_iNextObjectiveReview = in_Entity.m_iNextObjectiveReview;
         m_iMaxPlanDepth = in_Entity.m_iMaxPlanDepth;
         m_sName = in_Entity.m_sName;
         DeepCopyHashMap(m_Plans, in_Entity.m_Plans);
         m_Experience = in_Entity.m_Experience;
         m_Priorities = in_Entity.m_Priorities;
         return *this;
      }

      void GEntity::Clear()
      {
         m_iObjectiveReviewPeriod = 0.;
         m_iNextObjectiveReview = 0.;
         m_iId = 0;
         m_iMaxPlanDepth = 0;
         m_sName.clear();
         DeepCleanKeyedContainer(m_Plans);
         m_Experience.Clear();
         m_Priorities.clear();
      }

      ENTITY_ID GEntity::Id() const
      {
         return m_iId;
      }

      void GEntity::Id(ENTITY_ID in_iId)
      {
         m_iId = in_iId;
      }

      const GString& GEntity::Name() const
      {
         return m_sName;
      }

      void GEntity::Name(const GString& in_sName)
      {
         m_sName = in_sName;
      }

      GString GEntity::Description() const
      {
         return GString("(Id: ") + GString(m_iId) + COMMA + "NAME: " + m_sName + ")";
      }

      TIME_SPAN GEntity::ObjectiveReviewPeriod() const
      {
         return m_iObjectiveReviewPeriod;
      }

      void GEntity::ObjectiveReviewPeriod(TIME_SPAN in_iPeriod)
      {
         m_iObjectiveReviewPeriod = in_iPeriod;
      }

      UINT32 GEntity::MaxPlanDepth() const
      {
         return m_iMaxPlanDepth;
      }

      void GEntity::MaxPlanDepth(UINT32 in_iMaxDepth)
      {
         m_iMaxPlanDepth = in_iMaxDepth;
      }

      PRIORITY_LEVEL GEntity::Priority(OBJECTIVE_ID in_iObjective) const
      {
         hash_map<OBJECTIVE_ID, PRIORITY_LEVEL>::const_iterator i = m_Priorities.find(in_iObjective);
         return i != m_Priorities.end() ? i->second : 0.f;
      }

      void GEntity::Priority(OBJECTIVE_ID in_iObjective, PRIORITY_LEVEL in_fPriority)
      {
         m_Priorities[in_iObjective] = BoundPriorityLevel(in_fPriority);
      }

      void GEntity::RemovePriority(OBJECTIVE_ID in_iObjective)
      {
         m_Priorities.erase(in_iObjective);
      }

      GExperience& GEntity::Experience()
      {
         return m_Experience;
      }

      OBJECTIVE_LEVEL GEntity::PredictObjectiveLevel(OBJECTIVE_LEVEL in_fInitialLevel,
                                                      STRENGTH in_fStrength,
                                                      EXPERIENCE_LEVEL in_fExperience)
      {
         const OBJECTIVE_LEVEL l_fInitialLevel = BoundObjectiveLevel(in_fInitialLevel);
         const REAL32 l_fProduct = in_fStrength * in_fExperience;
         const REAL32 l_fMultiplier = static_cast<REAL32>(exp(static_cast<REAL64>(l_fProduct)));
         const REAL32 l_fRatio = static_cast<REAL32>((l_fInitialLevel + 1.) * l_fMultiplier /
                                                    (1. - l_fInitialLevel));
         const REAL32 l_fLevel = static_cast<REAL32>((l_fRatio - 1.) / (l_fRatio + 1.));
         return BoundObjectiveLevel(l_fLevel);
      }

      REAL32 GEntity::ExperienceStrengthProduct(OBJECTIVE_LEVEL in_fInitialLevel,
                                                 OBJECTIVE_LEVEL in_fFinalLevel)
      {
         const OBJECTIVE_LEVEL l_fInitialLevel = BoundObjectiveLevel(in_fInitialLevel);
         const OBJECTIVE_LEVEL l_fFinalLevel = BoundObjectiveLevel(in_fFinalLevel);

         const REAL32 l_fRatio = static_cast<REAL32>((1. - l_fInitialLevel) * (l_fFinalLevel + 1.) /
                                       ((1. - l_fFinalLevel) * (l_fInitialLevel + 1.)));
         return static_cast<REAL32>(log(static_cast<REAL64>(l_fRatio)));
      }

      EXPERIENCE_LEVEL GEntity::ComputeExperienceLevel(OBJECTIVE_LEVEL in_fInitialLevel,
                                                       OBJECTIVE_LEVEL in_fFinalLevel,
                                                       STRENGTH in_fStrength)
      {
         if(in_fStrength == 0.f)
            return 0.f;
         return ExperienceStrengthProduct(in_fInitialLevel, in_fFinalLevel) / in_fStrength;
      }

      STRENGTH GEntity::ComputeStrength(OBJECTIVE_LEVEL in_fInitialLevel,
                                        OBJECTIVE_LEVEL in_fFinalLevel,
                                        EXPERIENCE_LEVEL in_fExperience)
      {
         if(in_fExperience == 0.f)
            return 0.f;
         STRENGTH l_fStrength = ExperienceStrengthProduct(in_fInitialLevel, in_fFinalLevel) /
                                in_fExperience;
         if(l_fStrength > 5.f)
            l_fStrength = 5.f;
         return l_fStrength;
      }

      void GEntity::FillHistory(OBJECTIVE_ID in_iObjective, ACTION_ID in_iAction)
      {
         m_History[in_iObjective] = in_iAction;
      }

      void GEntity::PredictState(const GState& in_InitialState, ACTION_ID in_iAction,
                                  STRENGTH in_fStrength, GState& out_ProjectedState) const
      {
         for(GState::const_iterator i = in_InitialState.begin(); i != in_InitialState.end(); ++i)
         {
            const EXPERIENCE_LEVEL l_fExperience = m_Experience.Level(in_iAction, i->first);
            out_ProjectedState[i->first] = PredictObjectiveLevel(i->second, in_fStrength, l_fExperience);
         }
      }

      void GEntity::PredictState(const GState& in_InitialState, const GPlan& in_Plan,
                                  GState& out_ProjectedState) const
      {
         GState l_State;
         out_ProjectedState = in_InitialState;
         const list<GAction*>& l_Actions = in_Plan.ScheduledActions();
         for(list<GAction*>::const_iterator i = l_Actions.begin(); i != l_Actions.end(); ++i)
         {
            l_State.swap(out_ProjectedState);
            PredictState(l_State, (*i)->m_iId, (*i)->m_fStrength, out_ProjectedState);
         }
      }

      void GEntity::ComputeState(GState& out_State) const
      {
         out_State.clear();
         const hash_map<OBJECTIVE_ID, GObjective*>& l_Objectives = GManager::Objectives();
         for(hash_map<OBJECTIVE_ID, GObjective*>::const_iterator i = l_Objectives.begin();
              i != l_Objectives.end(); ++i)
         {
            const GObjective* l_pObjective = i->second;
            if(!l_pObjective->IsConditionOnly())
            {
               OBJECTIVE_LEVEL& l_fLevel = out_State[l_pObjective->Id()];
               l_fLevel = l_pObjective->CurrentLevel(m_iId);
            }
         }
      }

      bool GEntity::CheckConditions(const vector<GCondition>& in_Conditions, const GState& in_State)
      {
         for(vector<GCondition>::const_iterator i = in_Conditions.begin(); i != in_Conditions.end(); ++i)
         {
            GState::const_iterator l_Level = in_State.find(i->ObjectiveID);
            if(l_Level == in_State.end() || l_Level->second < i->Level)
            {
               GManager::Log(L"Condition for" + GManager::Objective(i->ObjectiveID)->Description() +
                             L" not met.");
               return false;
            }
         }
         return true;
      }

      bool GEntity::ObjectiveReviewIsDue(TIME in_iCurrentTime)
      {
         return in_iCurrentTime >= m_iNextObjectiveReview;
      }

      void GEntity::ScheduleNextObjectiveReview(TIME in_iCurrentTime)
      {
         m_iNextObjectiveReview = in_iCurrentTime + m_iObjectiveReviewPeriod;
      }

      GPlan* GEntity::BuildPlan(OBJECTIVE_ID in_iObjective, OBJECTIVE_LEVEL in_fDesiredLevel,
                                const GState& in_CurrentState, GState& out_ProjectedState)
      {
         GManager::Log("Attempting to build plan for objective " +
                       GManager::Objective(in_iObjective)->Description() + NEWLINE +
                       "CURRENT LEVEL: " + GString(in_CurrentState.find(in_iObjective)->second) +
                       NEWLINE + "DESIRED LEVEL: " + GString(in_fDesiredLevel));

         GPlan* l_pPlan = GManager::CreateNewPlan();
         l_pPlan->Entity(m_iId);
         UINT32 l_iRecursionLevel = 0;
         if(ReachObjective(in_iObjective, in_fDesiredLevel, in_CurrentState, out_ProjectedState,
                            *l_pPlan, l_iRecursionLevel))
         {
            GManager::Log(L"Plan succesfully built to solve " +
                          GManager::Objective(in_iObjective)->Description() + L": " +
                          NEWLINE + l_pPlan->Description());
            GManager::Log(DescribeStateTransition(in_CurrentState, out_ProjectedState));
            return l_pPlan;
         }

         GManager::Log("Plan could not be built");
         delete l_pPlan;
         return NULL;
      }

      void GEntity::ReviewObjectives()
      {
         GManager::Log("Entity " + Description() + " is reviewing its objectives");
         GState l_CurrentState;
         GState l_ProjectedState;
         ComputeState(l_CurrentState);

         for(hash_map<OBJECTIVE_ID, PRIORITY_LEVEL>::const_iterator i = m_Priorities.begin();
              i != m_Priorities.end(); ++i)
         {
            const GObjective* l_pObjective = GManager::Objective(i->first);
            if(!l_pObjective)
               continue;

            if(!m_Plans.count(l_pObjective->Id()))
            {
               OBJECTIVE_LEVEL l_fCurrentLevel = l_CurrentState[l_pObjective->Id()];
               OBJECTIVE_LEVEL l_fOptimalLevel = l_pObjective->OptimalLevel(m_iId);
               if(GObjective::ActionIsRequired(l_fCurrentLevel, l_fOptimalLevel, i->second))
               {
                  GManager::Log("Objective " + l_pObjective->Description() + " needs attention");
                  GPlan* l_pPlan = BuildPlan(l_pObjective->Id(), l_fOptimalLevel, l_CurrentState, l_ProjectedState);
                  if(l_pPlan)
                  {
                     l_pPlan->Objective(l_pObjective->Id());
                     m_Plans[l_pObjective->Id()] = l_pPlan;
                     l_CurrentState = l_ProjectedState;
                  }
               }
            }
            else
            {
               GManager::Log(L"A plan already exists for objective " + l_pObjective->Description());
            }
         }
      }

      GString GEntity::DescribeStateTransition(const GState& in_InitialState, const GState& in_FinalState) const
      {
         map<OBJECTIVE_ID, OBJECTIVE_LEVEL> l_InitialState;
         l_InitialState.insert(in_InitialState.begin(), in_InitialState.end());
         GString l_sDescription("State transition expected:" + NEWLINE);
         for(map<OBJECTIVE_ID, OBJECTIVE_LEVEL>::const_iterator i = l_InitialState.begin();
              i != l_InitialState.end(); ++i)
         {
            const GObjective* l_pObjective = GManager::Objective(i->first);
            GState::const_iterator l_Final = in_FinalState.find(i->first);
            l_sDescription += "Objective " + l_pObjective->Description() + TAB +
                              "from " + GString(i->second) + " to " + GString(l_Final->second) + NEWLINE;
         }
         return l_sDescription;
      }

      void GEntity::AcquireExperience(ACTION_ID in_iAction, STRENGTH in_fStrength,
                                      const GState& in_InitialState, const GState& in_FinalState)
      {
         GString l_sDescription(L"");
         for(GState::const_iterator i = in_InitialState.begin(); i != in_InitialState.end(); ++i)
         {
            GState::const_iterator l_Final = in_FinalState.find(i->first);
            if(l_Final == in_FinalState.end())
               continue;

            const GAction* l_pAction = GManager::Action(in_iAction);
            EXPERIENCE_LEVEL l_fPreviousLevel = m_Experience.Level(in_iAction, i->first);
            l_sDescription += L"Experience gained from " + l_pAction->Description() + TAB +
                              L" === XP: " + GString(l_fPreviousLevel);

            EXPERIENCE_LEVEL l_fAcquired = ComputeExperienceLevel(i->second, l_Final->second, in_fStrength);
            m_Experience.Update(in_iAction, i->first, l_fAcquired);

            const GObjective* l_pObjective = GManager::Objective(i->first);
            l_sDescription += (L" to XP: " + GString(m_Experience.Level(in_iAction, i->first))) +
                              L" in regard to objective " + l_pObjective->Description() + NEWLINE;
         }
         GManager::Log(L"EXPERIENCE GAINED");
         GManager::Log(l_sDescription);
      }

      void GEntity::FollowPlans(TIME in_iCurrentTime)
      {
         typedef hash_map<OBJECTIVE_ID, GPlan*> GPlans;
         typedef pair<GAction*, OBJECTIVE_ID> GPendingAction;
         GPlans::iterator l_It = m_Plans.begin();
         vector<GPendingAction> l_Actions;
         // BUG: The original reads the first objective before checking for an empty plan map.
         m_Plans.count(l_It->first);
         GState l_State;
         ComputeState(l_State);

         while(l_It != m_Plans.end())
         {
            GPlan* l_pPlan = l_It->second;
            switch(l_pPlan->GoOnWithPlan())
            {
               case EPlanStatus::Cancel:
               {
                  const list<GAction*> l_ScheduledActions(l_pPlan->ScheduledActions());
                  for(list<GAction*>::const_iterator j = l_ScheduledActions.begin();
                       j != l_ScheduledActions.end(); ++j)
                  {
                     AcquireExperience((*j)->Id(), (*j)->Strength(), l_pPlan->EntityState(), l_State);
                  }
                  l_pPlan->Clear();
                  break;
               }
               case EPlanStatus::Ready:
                  if(l_pPlan->ReadyToStepForward())
                  {
                     const GAction* l_pAction = l_pPlan->CurrentAction();
                     if(l_pAction)
                        AcquireExperience(l_pAction->Id(), l_pAction->Strength(), l_pPlan->EntityState(), l_State);

                     l_pPlan->StepForward(in_iCurrentTime, l_State);
                     if(!l_pPlan->Empty())
                        l_Actions.push_back(GPendingAction(l_pPlan->CurrentAction(), l_It->first));
                  }
                  break;
            }

            if(l_pPlan->Empty())
            {
               delete l_It->second;
               m_Plans.erase(l_It++);
            }
            else
            {
               ++l_It;
            }
         }

         vector<GPendingAction>::const_iterator i = l_Actions.begin();
         while(i != l_Actions.end())
         {
            GAction* l_pAction = i->first;
            const OBJECTIVE_ID l_iObjective = i->second;
            GPlan* l_pPlan = m_Plans[l_iObjective];
            vector<GCondition> l_Conditions;
            l_pAction->Conditions(l_Conditions);
            ComputeState(l_State);
            if(CheckConditions(l_Conditions, l_State) && l_pAction->CheckHardConditions())
               l_pAction->Execute();
            else
            {
               m_Plans.count(l_iObjective);
               l_pPlan->Clear();
            }

            if(l_pPlan->Empty())
            {
               delete m_Plans[l_iObjective];
               m_Plans.erase(m_Plans.find(l_iObjective));
            }
            ++i;
         }
      }

      void GEntity::WriteToXMLNode(GTreeNode<GXMLNode>& out_Node) const
      {
         using namespace XMLTags;

         out_Node.AddChild(GXMLNode(ID, GString(m_iId)));
         out_Node.AddChild(GXMLNode(NAME, m_sName));
         out_Node.AddChild(GXMLNode(OBJECTIVE_REVIEW_PERIOD, GString(m_iObjectiveReviewPeriod)));
         out_Node.AddChild(GXMLNode(MAX_PLAN_DEPTH, GString(m_iMaxPlanDepth)));

         map<OBJECTIVE_ID, PRIORITY_LEVEL> l_Priorities;
         l_Priorities.insert(m_Priorities.begin(), m_Priorities.end());
         GTreeNode<GXMLNode>* l_pPriorities = new GTreeNode<GXMLNode>();
         l_pPriorities->Data().m_sName = PRIORITY_LIST;
         for(map<OBJECTIVE_ID, PRIORITY_LEVEL>::const_iterator i = l_Priorities.begin();
              i != l_Priorities.end(); ++i)
         {
            GXMLNode l_Node(PRIORITY, GString(i->second));
            l_Node.m_attributeList.push_back(GXMLAttribute(OBJECTIVE, GString(i->first)));
            l_pPriorities->AddChild(l_Node);
         }
         out_Node.AddChild(l_pPriorities);
         out_Node.AddChild(GXMLNode(INERTIA, GString(m_Experience.Inertia())));

         typedef GExperience::GExperienceKey GExperienceKey;
         typedef hash_map<GExperienceKey, GExperience::GExperienceNode*> GExperienceNodes;
         map<GExperienceKey, EXPERIENCE_LEVEL> l_Experience;
         GExperienceNodes::const_iterator i = m_Experience.Nodes().begin();
         while(i != m_Experience.Nodes().end())
         {
            l_Experience[i->first] = i->second->Level;
            ++i;
         }

         GTreeNode<GXMLNode>* l_pExperience = new GTreeNode<GXMLNode>();
         l_pExperience->Data().m_sName = EXPERIENCE_LIST;
         for(map<GExperienceKey, EXPERIENCE_LEVEL>::const_iterator i = l_Experience.begin();
              i != l_Experience.end(); ++i)
         {
            GXMLNode l_Node(EXPERIENCE, GString(i->second));
            l_Node.m_attributeList.push_back(GXMLAttribute(ACTION, GString(i->first.Action)));
            l_Node.m_attributeList.push_back(GXMLAttribute(OBJECTIVE, GString(i->first.Objective)));
            l_pExperience->AddChild(l_Node);
         }
         out_Node.AddChild(l_pExperience);
      }

      void GEntity::ReadInXMLNode(GTreeNode<GXMLNode>& in_Node)
      {
         using namespace XMLTags;

         CXML_Util l_Reader;
         GTreeNode<GXMLNode>* l_pNode = l_Reader.Search_Node(&in_Node, ID, GString(), NULL, 1);
         if(l_pNode)
            m_iId = l_pNode->Data().m_value.ToINT32();

         l_pNode = l_Reader.Search_Node(&in_Node, NAME, GString(), NULL, 1);
         if(l_pNode)
            m_sName = l_pNode->Data().m_value;

         l_pNode = l_Reader.Search_Node(&in_Node, OBJECTIVE_REVIEW_PERIOD, GString(), NULL, 1);
         if(l_pNode)
            m_iObjectiveReviewPeriod = l_pNode->Data().m_value.ToREAL64();

         l_pNode = l_Reader.Search_Node(&in_Node, MAX_PLAN_DEPTH, GString(), NULL, 1);
         if(l_pNode)
            m_iMaxPlanDepth = l_pNode->Data().m_value.ToINT32();

         l_pNode = l_Reader.Search_Node(&in_Node, PRIORITY_LIST, GString(), NULL, 1);
         if(l_pNode)
         {
            GTreeNode<GXMLNode>* l_pChild = l_pNode->FirstChild();
            while(l_pChild)
            {
               if(l_pChild->Data().m_sName == PRIORITY)
               {
                  GString l_sObjective;
                  if(l_pChild->Data().Attribute(OBJECTIVE, l_sObjective))
                     Priority(l_sObjective.ToINT32(), l_pChild->Data().m_value.ToREAL32());
               }
               l_pChild = l_pNode->NextChild();
            }
         }

         l_pNode = l_Reader.Search_Node(&in_Node, INERTIA, GString(), NULL, 1);
         if(l_pNode)
            m_Experience.Inertia(l_pNode->Data().m_value.ToREAL32());

         l_pNode = l_Reader.Search_Node(&in_Node, EXPERIENCE_LIST, GString(), NULL, 1);
         if(l_pNode)
         {
            GTreeNode<GXMLNode>* l_pChild = l_pNode->FirstChild();
            while(l_pChild)
            {
               if(l_pChild->Data().m_sName == EXPERIENCE)
               {
                  GString l_sAction;
                  GString l_sObjective;
                  if(l_pChild->Data().Attribute(ACTION, l_sAction) && l_pChild->Data().Attribute(OBJECTIVE, l_sObjective))
                     m_Experience.Level(l_sAction.ToINT32(), l_sObjective.ToINT32(), l_pChild->Data().m_value.ToREAL32());
               }
               l_pChild = l_pNode->NextChild();
            }
         }
      }

      bool GEntity::ReachObjective(OBJECTIVE_ID in_iObjective,
                                   OBJECTIVE_LEVEL in_fDesiredLevel,
                                   const GState& in_InitialState,
                                   GState& out_ProjectedState,
                                   GPlan& out_Plan,
                                   UINT32& io_iRecursionLevel,
                                   OBJECTIVE_ID in_iObjectiveWarning)
      {
         bool l_bReached = false;
         const OBJECTIVE_LEVEL l_fCurrentLevel = in_InitialState.find(in_iObjective)->second;
         if(++io_iRecursionLevel <= m_iMaxPlanDepth)
         {
            if(l_fCurrentLevel >= in_fDesiredLevel)
            {
               out_ProjectedState = in_InitialState;
               l_bReached = true;
            }
            else
            {
               const GExperience::GNodeSet* l_pNodes = m_Experience.ObjectiveNodes(in_iObjective);
               if(l_pNodes)
               {
                  for(GExperience::GNodeSet::const_iterator i = l_pNodes->begin();
                       i != l_pNodes->end() && (*i)->Level > 0.f; ++i)
                  {
                     if(!in_iObjectiveWarning || m_Experience.Level((*i)->Action, in_iObjectiveWarning) >= 0.f)
                     {
                        GAction* l_pAction = GManager::Action((*i)->Action);
                        const STRENGTH l_fStrength = ComputeStrength(l_fCurrentLevel, in_fDesiredLevel, (*i)->Level);
                        GManager::Log("Action " + l_pAction->Description() +
                                      " was selected with strength " + GString(l_fStrength));
                        l_pAction->Source(m_iId);
                        l_pAction->Strength(l_fStrength);
                        l_pAction->Target(l_pAction->FindTarget());
                        if(l_pAction->CheckHardConditions())
                        {
                           vector<GCondition> l_Conditions;
                           l_pAction->Conditions(l_Conditions);
                           GPlan l_Plan;
                           l_Plan.Entity(m_iId);
                           GState l_ConditionState;
                           GState l_ProjectedConditionState(in_InitialState);
                           bool l_bConditionsMet = true;
                           for(vector<GCondition>::const_iterator j = l_Conditions.begin(); j != l_Conditions.end(); ++j)
                           {
                              GPlan l_ConditionPlan;
                              l_ConditionPlan.Entity(m_iId);
                              const GObjective* l_pObjective = GManager::Objective(j->ObjectiveID);
                              GManager::Log("Attempting to resolve condition " + l_pObjective->Description() +
                                            " of action " + l_pAction->Description());
                              l_ConditionState = l_ProjectedConditionState;
                              if(!ReachObjective(j->ObjectiveID, j->Level, l_ConditionState, l_ProjectedConditionState,
                                                  l_ConditionPlan, io_iRecursionLevel, in_iObjective))
                              {
                                 l_pObjective = GManager::Objective(j->ObjectiveID);
                                 GManager::Log("Failure to resolve condition " + l_pObjective->Description() +
                                               " of action " + l_pAction->Description());
                                 l_bConditionsMet = false;
                                 break;
                              }
                              l_Plan.PushPlan(l_ConditionPlan);
                           }

                           if(l_bConditionsMet)
                           {
                              GState l_StateBeforeAction;
                              PredictState(in_InitialState, l_Plan, l_StateBeforeAction);
                              PredictState(l_StateBeforeAction, l_pAction->Id(), l_fStrength, out_ProjectedState);
                              REAL32 l_fDifference = 0.f;
                              for(GState::const_iterator k = out_ProjectedState.begin(); k != out_ProjectedState.end(); ++k)
                              {
                                 l_fDifference += (k->second - l_StateBeforeAction.find(k->first)->second) *
                                                  m_Priorities[k->first];
                              }
                              GManager::Log("Conditions for " + l_pAction->Description() +
                                            " were met. Its difference value is: " + GString(l_fDifference));

                              if(l_fDifference >= 0.f)
                              {
                                 out_Plan = l_Plan;
                                 // BUG: PushAction takes a reference and never frees this clone.
                                 out_Plan.PushAction(*l_pAction->Clone());
                                 FillHistory(in_iObjective, l_pAction->Id());
                                 l_bReached = true;
                                 break;
                              }
                              GManager::Log(l_pAction->Description() + L" has too many disadvantages.");
                           }
                        }
                        else
                        {
                           GManager::Log(l_pAction->Description() + L" cannot be done at this moment (Hard Conditions not met).");
                        }
                     }
                  }
               }
            }
         }
         else
         {
            GManager::Log("Maximum plan depth " + GString(m_iMaxPlanDepth) + " exceeded");
         }
         --io_iRecursionLevel;
         return l_bReached;
      }
   }
}
