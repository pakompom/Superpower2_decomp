#include "../golem_pch.hpp"
#include "golem_sdk_api.h"

#include "../includes/AI/golem_ehe_objective.h"

namespace SDK
{
   namespace EHE
   {
      GCondition::GCondition()
         : ObjectiveID(0), Level(0.f)
      {
      }

      GCondition::GCondition(OBJECTIVE_ID in_iObjective, OBJECTIVE_LEVEL in_fLevel)
         : ObjectiveID(in_iObjective), Level(in_fLevel)
      {
      }

      OBJECTIVE_LEVEL BoundObjectiveLevel(OBJECTIVE_LEVEL in_fLevel)
      {
         const OBJECTIVE_LEVEL l_fLimit = 1.f - numeric_limits<OBJECTIVE_LEVEL>::epsilon();
         return Bound(in_fLevel, -l_fLimit, l_fLimit);
      }

      GObjective::GObjective()
      {
         Clear();
      }

      GObjective::GObjective(OBJECTIVE_ID in_iId, const GString& in_sName, bool in_bConditionOnly)
      {
         Clear();
         m_iId = in_iId;
         m_sName = in_sName;
         m_bConditionOnly = in_bConditionOnly;
      }

      GObjective::~GObjective()
      {
         Clear();
      }

      void GObjective::Clear()
      {
         m_iId = 0;
         m_sName.clear();
      }

      OBJECTIVE_ID GObjective::Id() const
      {
         return m_iId;
      }

      void GObjective::Id(OBJECTIVE_ID in_iId)
      {
         m_iId = in_iId;
      }

      const GString& GObjective::Name() const
      {
         return m_sName;
      }

      void GObjective::Name(const GString& in_sName)
      {
         m_sName = in_sName;
      }

      bool GObjective::IsConditionOnly() const
      {
         return m_bConditionOnly;
      }

      void GObjective::IsConditionOnly(bool in_bConditionOnly)
      {
         m_bConditionOnly = in_bConditionOnly;
      }

      GString GObjective::Description() const
      {
         return GString("(Id: ") + GString(m_iId) + COMMA + "NAME: " + m_sName + ")";
      }

      bool GObjective::ActionIsRequired(OBJECTIVE_LEVEL in_fCurrentLevel,
                                        OBJECTIVE_LEVEL in_fOptimalLevel,
                                        PRIORITY_LEVEL in_fPriority)
      {
         return in_fOptimalLevel - in_fCurrentLevel > 2. * (1. - in_fPriority);
      }
   }
}
