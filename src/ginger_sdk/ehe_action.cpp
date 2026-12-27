#include "../golem_pch.hpp"
#include "golem_sdk_api.h"

#include "../includes/AI/golem_ehe_action.h"

namespace SDK
{
   namespace EHE
   {
      GAction::GAction()
      {
         Clear();
         m_fStrength = 0.f;
         m_iSource = 0;
         m_iTarget = 0;
         m_fStartingTime = 0.;
      }

      GAction::GAction(ACTION_ID in_iId, const GString& in_sName)
      {
         Clear();
         m_iId = in_iId;
         m_sName = in_sName;
         m_fStrength = 0.f;
         m_iSource = 0;
         m_iTarget = 0;
         m_fStartingTime = 0.;
      }

      GAction::~GAction()
      {
         Clear();
      }

      void GAction::Clear()
      {
         m_iId = 0;
         m_sName.clear();
      }

      ACTION_ID GAction::Id() const
      {
         return m_iId;
      }

      void GAction::Id(ACTION_ID in_iId)
      {
         m_iId = in_iId;
      }

      const GString& GAction::Name() const
      {
         return m_sName;
      }

      void GAction::Name(const GString& in_sName)
      {
         m_sName = in_sName;
      }

      ENTITY_ID GAction::Target() const
      {
         return m_iTarget;
      }

      void GAction::Target(ENTITY_ID in_iTarget)
      {
         m_iTarget = in_iTarget;
      }

      ENTITY_ID GAction::Source() const
      {
         return m_iSource;
      }

      void GAction::Source(ENTITY_ID in_iSource)
      {
         m_iSource = in_iSource;
      }

      STRENGTH GAction::Strength() const
      {
         return m_fStrength;
      }

      void GAction::Strength(STRENGTH in_fStrength)
      {
         if(in_fStrength > 5.f)
            in_fStrength = 5.f;
         m_fStrength = in_fStrength;
      }

      REAL64 GAction::StartingTime() const
      {
         return m_fStartingTime;
      }

      void GAction::StartingTime(REAL64 in_fStartingTime)
      {
         m_fStartingTime = in_fStartingTime;
      }

      GString GAction::Description() const
      {
         return GString("(Id: ") + GString(m_iId) + COMMA + "NAME: " + m_sName + ")";
      }

      ENTITY_ID GAction::FindTarget() const
      {
         return m_iSource;
      }

      void GAction::Conditions(vector<GCondition>& out_Conditions) const
      {
         out_Conditions.clear();
      }

      bool GAction::CheckHardConditions() const
      {
         return true;
      }

      bool GAction::ReadyToStepForward() const
      {
         return true;
      }
   }
}
