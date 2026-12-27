#define INCLUDE_DATABASE
#include "../golem_pch.hpp"

#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace Event
{
   GSyncCombatData::GSyncCombatData()
   {
      m_pSynchronizedGOBuffer = NULL;
   }

   GSyncCombatData::~GSyncCombatData()
   {
      SAFE_DELETE(m_pSynchronizedGOBuffer);
   }

   GGameEventSPtr GSyncCombatData::New()
   {
      return GGameEventSPtr(new GSyncCombatData);
   }

   bool GSyncCombatData::Serialize(GIBuffer& io_Buffer) const
   {
      GGameEvent::Serialize(io_Buffer);
      io_Buffer << static_cast<UINT32>(m_vAddedModifiedDesigns.size());
      for(hash_map<UINT32, Combat::Design::GUnit*>::const_iterator l_It = m_vAddedModifiedDesigns.begin();
          l_It != m_vAddedModifiedDesigns.end(); ++l_It)
      {
         io_Buffer << l_It->second->Id();
         l_It->second->Serialize(io_Buffer);
      }

      io_Buffer << static_cast<UINT32>(m_vAddedModifiedUnits.size());
      for(hash_map<UINT32, Combat::GUnit*>::const_iterator l_It = m_vAddedModifiedUnits.begin();
          l_It != m_vAddedModifiedUnits.end(); ++l_It)
      {
         io_Buffer << l_It->second->Id();
         l_It->second->Serialize(io_Buffer);
         io_Buffer << l_It->second->Design()->Id() << l_It->second->Group()->Id();
      }
      io_Buffer << static_cast<UINT32>(m_vDeletedUnits.size());
      for(set<UINT32>::const_iterator l_It = m_vDeletedUnits.begin();
          l_It != m_vDeletedUnits.end(); ++l_It)
         io_Buffer << *l_It;

      io_Buffer << static_cast<UINT32>(m_vAddedModifiedUnitGroups.size());
      for(hash_map<UINT32, Combat::GUnitGroup*>::const_iterator l_It = m_vAddedModifiedUnitGroups.begin();
          l_It != m_vAddedModifiedUnitGroups.end(); ++l_It)
      {
         io_Buffer << l_It->second->Id();
         l_It->second->Serialize(io_Buffer);
         io_Buffer << static_cast<UINT32>(l_It->second->m_vUnits.size());
         for(UINT32 i = 0; i < l_It->second->m_vUnits.size(); ++i)
            io_Buffer << l_It->second->m_vUnits[i]->Id();
      }
      io_Buffer << static_cast<UINT32>(m_vDeletedUnitGroups.size());
      for(set<UINT32>::const_iterator l_It = m_vDeletedUnitGroups.begin();
          l_It != m_vDeletedUnitGroups.end(); ++l_It)
         io_Buffer << *l_It;

      io_Buffer << static_cast<UINT32>(m_vAddedModifiedArenas.size());
      for(hash_map<UINT32, Combat::GArenaInfo*>::const_iterator l_It = m_vAddedModifiedArenas.begin();
          l_It != m_vAddedModifiedArenas.end(); ++l_It)
      {
         io_Buffer << l_It->second->m_iId;
         l_It->second->Serialize(io_Buffer);
      }
      io_Buffer << static_cast<UINT32>(m_vDeletedArenas.size());
      for(set<UINT32>::const_iterator l_It = m_vDeletedArenas.begin();
          l_It != m_vDeletedArenas.end(); ++l_It)
         io_Buffer << *l_It;
      return true;
   }

   bool GSyncCombatData::Unserialize(GOBuffer& io_Buffer)
   {
      GGameEvent::Unserialize(io_Buffer);
      m_pSynchronizedGOBuffer = new GOBuffer(io_Buffer);
      return true;
   }

   GSyncCombatDataFirst::GSyncCombatDataFirst()
   {
   }

   GGameEventSPtr GSyncCombatDataFirst::New()
   {
      return GGameEventSPtr(new GSyncCombatDataFirst);
   }

   bool GSyncCombatDataFirst::Serialize(GIBuffer& io_Buffer) const
   {
      io_Buffer << m_iNbCountries;
      return GSyncCombatData::Serialize(io_Buffer);
   }

   bool GSyncCombatDataFirst::Unserialize(GOBuffer& io_Buffer)
   {
      io_Buffer >> m_iNbCountries;
      return GSyncCombatData::Unserialize(io_Buffer);
   }
}
}
