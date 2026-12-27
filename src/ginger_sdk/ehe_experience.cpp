#include "../golem_pch.hpp"
#include "golem_sdk_api.h"

#include "../includes/AI/golem_ehe_experience.h"

namespace SDK
{
   namespace EHE
   {
      INERTIA_LEVEL BoundInertiaLevel(INERTIA_LEVEL in_fLevel)
      {
         return Bound(in_fLevel, 0.f, 1.f);
      }

      INERTIA_LEVEL GExperience::Inertia() const
      {
         return m_fInertia;
      }

      void GExperience::Inertia(INERTIA_LEVEL in_fInertia)
      {
         m_fInertia = BoundInertiaLevel(in_fInertia);
      }

      GExperience::GExperience()
      {
         Clear();
      }

      GExperience::~GExperience()
      {
         Clear();
      }

      void GExperience::Clear()
      {
         m_fInertia = 0.f;
         m_Actions.clear();
         m_Objectives.clear();
         DeepCleanKeyedContainer(m_ExperienceNodes);
      }

      GExperience& GExperience::operator=(const GExperience& in_Experience)
      {
         m_fInertia = in_Experience.m_fInertia;
         DeepCopyHashMap(m_ExperienceNodes, in_Experience.m_ExperienceNodes);
         for(hash_map<GExperienceKey, GExperienceNode*>::iterator i = m_ExperienceNodes.begin();
              i != m_ExperienceNodes.end(); ++i)
         {
            m_Actions[i->first.Action].insert(i->second);
            m_Objectives[i->first.Objective].insert(i->second);
         }
         return *this;
      }

      GExperience::GExperienceNode::GExperienceNode(ACTION_ID in_iAction, OBJECTIVE_ID in_iObjective,
                                                     EXPERIENCE_LEVEL in_fLevel)
         : Action(in_iAction), Objective(in_iObjective), Level(in_fLevel)
      {
      }

      GExperience::GExperienceKey::GExperienceKey(ACTION_ID in_iAction, OBJECTIVE_ID in_iObjective)
         : Action(in_iAction), Objective(in_iObjective)
      {
      }

      bool GExperience::GExperienceKey::operator<(const GExperienceKey& in_Other) const
      {
         return Action < in_Other.Action ||
                (Action == in_Other.Action && Objective < in_Other.Objective);
      }

      GExperience::GExperienceKey::operator size_t() const
      {
         return Action + Objective;
      }

      bool GExperience::GExperiencePredicate::operator()(const GExperienceNode* in_pLeft,
                                                         const GExperienceNode* in_pRight) const
      {
         if(in_pLeft->Level == in_pRight->Level)
            return in_pLeft > in_pRight;
         return in_pLeft->Level > in_pRight->Level;
      }

      EXPERIENCE_LEVEL GExperience::Level(ACTION_ID in_iAction, OBJECTIVE_ID in_iObjective) const
      {
         hash_map<GExperienceKey, GExperienceNode*>::const_iterator i =
            m_ExperienceNodes.find(GExperienceKey(in_iAction, in_iObjective));
         return i != m_ExperienceNodes.end() ? i->second->Level : 0.f;
      }

      void GExperience::Level(ACTION_ID in_iAction, OBJECTIVE_ID in_iObjective, EXPERIENCE_LEVEL in_fLevel)
      {
         hash_map<GExperienceKey, GExperienceNode*>::iterator i =
            m_ExperienceNodes.find(GExperienceKey(in_iAction, in_iObjective));
         GExperienceNode* l_pNode;
         if(i == m_ExperienceNodes.end())
         {
            l_pNode = new GExperienceNode(in_iAction, in_iObjective, in_fLevel);
            m_ExperienceNodes[GExperienceKey(in_iAction, in_iObjective)] = l_pNode;
         }
         else
         {
            l_pNode = i->second;
            m_Actions[in_iAction].erase(l_pNode);
            m_Objectives[in_iObjective].erase(l_pNode);
            l_pNode->Level = in_fLevel;
         }
         m_Actions[in_iAction].insert(l_pNode);
         m_Objectives[in_iObjective].insert(l_pNode);
      }

      const GExperience::GNodeSet* GExperience::ObjectiveNodes(OBJECTIVE_ID in_iObjective) const
      {
         hash_map<OBJECTIVE_ID, GNodeSet>::const_iterator i = m_Objectives.find(in_iObjective);
         return i == m_Objectives.end() ? NULL : &i->second;
      }

      const GExperience::GNodeSet* GExperience::ActionNodes(ACTION_ID in_iAction) const
      {
         hash_map<ACTION_ID, GNodeSet>::const_iterator i = m_Actions.find(in_iAction);
         return i == m_Actions.end() ? NULL : &i->second;
      }

      void GExperience::Update(ACTION_ID in_iAction, OBJECTIVE_ID in_iObjective,
                               EXPERIENCE_LEVEL in_fNewLevel)
      {
         const EXPERIENCE_LEVEL l_fOldLevel = Level(in_iAction, in_iObjective);
         const EXPERIENCE_LEVEL l_fLevel = static_cast<EXPERIENCE_LEVEL>(
            (1. - m_fInertia) * in_fNewLevel + m_fInertia * l_fOldLevel);
         Level(in_iAction, in_iObjective, l_fLevel);
      }

      bool GExperience::MostEffectiveAction(OBJECTIVE_ID in_iObjective, ACTION_ID& out_iAction,
                                            EXPERIENCE_LEVEL& out_fLevel) const
      {
         const GNodeSet* l_pNodes = ObjectiveNodes(in_iObjective);
         if(!l_pNodes || l_pNodes->empty())
            return false;
         const GExperienceNode* l_pNode = *l_pNodes->begin();
         out_iAction = l_pNode->Action;
         out_fLevel = l_pNode->Level;
         return true;
      }

      const hash_map<GExperience::GExperienceKey, GExperience::GExperienceNode*>& GExperience::Nodes() const
      {
         return m_ExperienceNodes;
      }
   }
}
