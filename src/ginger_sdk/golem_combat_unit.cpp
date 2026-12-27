#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_design_unit.h"
#include "golem_combat_unit_group.h"
#include "golem_combat_unit.h"

namespace SDK
{
   namespace Combat
   {
      GUnit::GUnit()
      {
         m_pGroup = NULL;
         m_iId = 0;
         m_pDesign = NULL;
         m_iHP = 0;
      }

      GUnit::~GUnit()
      {
      }

      UINT32 GUnit::Id() const
      {
         return m_iId;
      }

      void GUnit::Id(UINT32 in_iId)
      {
         m_iId = in_iId;
      }

      void GUnit::Design(const Design::GUnit* const in_pDesign)
      {
         m_pDesign = in_pDesign;
      }

      void GUnit::HP(UINT32 in_iHP)
      {
         m_iHP = in_iHP;
      }

      GUnitGroup* GUnit::Group() const
      {
         return m_pGroup;
      }

      void GUnit::Group(GUnitGroup* in_pGroup)
      {
         m_pGroup = in_pGroup;
      }

      bool GUnit::Serialize(GIBuffer& out_Buffer) const
      {
         out_Buffer << m_iId << m_iHP;
         return true;
      }

      bool GUnit::Unserialize(GOBuffer& in_Buffer)
      {
         in_Buffer >> m_iId >> m_iHP;
         return true;
      }
   }
}
