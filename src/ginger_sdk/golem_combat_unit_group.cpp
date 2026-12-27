#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   namespace Combat
   {
      GUnitGroup::GUnitGroup()
      {
         m_Position.x = 0.f;
         m_Position.y = 0.f;
         m_iId = 0;
         m_iOwnerID = 0;
      }

      GUnitGroup::~GUnitGroup()
      {
      }

      const GVector2D<REAL32>& GUnitGroup::Position() const
      {
         return m_Position;
      }

      void GUnitGroup::Position(const GVector2D<REAL32>& in_Position)
      {
         m_Position = in_Position;
      }

      const vector<GUnit*>& GUnitGroup::Units() const
      {
         return m_vUnits;
      }

      void GUnitGroup::Units(const vector<GUnit*>& in_vUnits)
      {
         m_vUnits = in_vUnits;
         ContentChanged();
      }

      GUnit* GUnitGroup::Unit(UINT32 in_iId) const
      {
         for(size_t i = 0; i < m_vUnits.size(); ++i)
         {
            if(m_vUnits[i]->Id() == in_iId)
               return m_vUnits[i];
         }
         return NULL;
      }

      void GUnitGroup::UnitAdd(GUnit* in_pUnit)
      {
         if(find(m_vUnits.begin(), m_vUnits.end(), in_pUnit) == m_vUnits.end())
         {
            m_vUnits.push_back(in_pUnit);
            ContentChanged();
         }
      }

      bool GUnitGroup::UnitRemove(GUnit* in_pUnit)
      {
         vector<GUnit*>::iterator l_Unit = find(m_vUnits.begin(), m_vUnits.end(), in_pUnit);
         if(l_Unit == m_vUnits.end())
            return false;

         m_vUnits.erase(l_Unit);
         in_pUnit->Group(NULL);
         ContentChanged();
         return true;
      }

      bool GUnitGroup::UnitReplace(GUnit* in_pNewUnit)
      {
         for(vector<GUnit*>::iterator l_Unit = m_vUnits.begin(); l_Unit != m_vUnits.end(); ++l_Unit)
         {
            if((*l_Unit)->Id() == in_pNewUnit->Id())
            {
               *l_Unit = in_pNewUnit;
               ContentChanged();
               return true;
            }
         }
         return false;
      }

      UINT32 GUnitGroup::OwnerId() const
      {
         return m_iOwnerID;
      }

      void GUnitGroup::OwnerId(UINT32 in_iId)
      {
         m_iOwnerID = in_iId;
      }

      UINT32 GUnitGroup::Id() const
      {
         return m_iId;
      }

      void GUnitGroup::Id(UINT32 in_iId)
      {
         m_iId = in_iId;
      }

      void GUnitGroup::EnterCombat(GArena*)
      {
      }

      void GUnitGroup::LeaveCombat()
      {
      }

      void GUnitGroup::ContentChanged()
      {
      }

      bool GUnitGroup::Serialize(GIBuffer& out_Buffer) const
      {
         out_Buffer << m_iId << m_iOwnerID << m_Position;
         return true;
      }

      bool GUnitGroup::Unserialize(GOBuffer& in_Buffer)
      {
         in_Buffer >> m_iId >> m_iOwnerID >> m_Position;
         return true;
      }
   }
}
