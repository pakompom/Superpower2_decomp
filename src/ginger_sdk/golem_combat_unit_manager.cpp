#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   namespace Combat
   {
      GUnitManager::GUnitManager(bool in_bWriter)
         : m_bWriter(in_bWriter)
      {
         ResetNextIDs();
         m_pUnitDesignConstrFunc = NULL;
         m_pUnitConstrFunc = NULL;
         m_pArenaInfoConstrFunc = NULL;
         // BUG: m_pUnitGroupConstrFunc is indeterminate until the game registers its factory.
         m_pDestroyGroupHandlerFunc = NULL;
         m_pDestroyGroupHandlerInstance = NULL;
         m_bFirstSyncReceived = false;
      }

      GUnitManager::~GUnitManager()
      {
         Shutdown();
      }

      void GUnitManager::ResetNextIDs()
      {
         m_iNextUnitDesignID = 1;
         m_iNextUnitID = 1;
         m_iNextUnitGroupID = 1;
         m_iNextArenaInfoID = 1;
      }

      bool GUnitManager::NbCountries(UINT32 in_iCount)
      {
         m_CountryUnitGroups.resize(in_iCount + 1);
         return true;
      }

      UINT32 GUnitManager::NewUnitDesignID()
      {
         return m_iNextUnitDesignID++;
      }

      bool GUnitManager::RegisterUnitDesign(Design::GUnit* in_pDesign)
      {
         m_iNextUnitDesignID = max(in_pDesign->Id() + 1, m_iNextUnitDesignID);
         hash_map<UINT32, Design::GUnit*>::iterator l_It = m_UnitDesigns.find(in_pDesign->Id());
         if(l_It != m_UnitDesigns.end())
         {
            DeleteUnitDesign(l_It->second);
            l_It->second = in_pDesign;
         }
         else
            m_UnitDesigns.insert(make_pair(in_pDesign->Id(), in_pDesign));
         ModifyUnitDesign(in_pDesign);
         return true;
      }

      Design::GUnit* GUnitManager::UnitDesign(UINT32 in_iId) const
      {
         hash_map<UINT32, Design::GUnit*>::const_iterator l_It = m_UnitDesigns.find(in_iId);
         if(l_It != m_UnitDesigns.end())
            return l_It->second;
         return NULL;
      }

      const hash_map<UINT32, Design::GUnit*>& GUnitManager::UnitDesigns() const
      {
         return m_UnitDesigns;
      }

      const hash_map<UINT32, Design::GUnit*>& GUnitManager::RegisteredUnitDesigns() const
      {
         return m_UnitDesigns;
      }

      UINT32 GUnitManager::NewUnitID()
      {
         return m_iNextUnitID++;
      }

      bool GUnitManager::AddNewUnit(GUnit* in_pUnit)
      {
         m_iNextUnitID = max(in_pUnit->Id() + 1, m_iNextUnitID);
         m_Units.insert(make_pair(in_pUnit->Id(), in_pUnit));
         ModifyUnit(in_pUnit);
         return true;
      }

      bool GUnitManager::KillUnit(UINT32 in_iId, bool in_bPurgeGroup)
      {
         NotifyObserver(c_notificationBeforeUnitKilled, reinterpret_cast<void*>(in_iId));
         hash_map<UINT32, GUnit*>::iterator l_It = m_Units.find(in_iId);
         if(l_It != m_Units.end())
         {
            m_ModUnits.erase(l_It->second->Id());
            GUnitGroup* l_pGroup = l_It->second->Group();
            l_pGroup->UnitRemove(l_It->second);
            m_DelUnits.insert(in_iId);
            DeleteUnit(l_It->second);
            m_Units.erase(l_It);

            if(l_pGroup->Units().size() || !in_bPurgeGroup)
               ModifyUnitGroup(l_pGroup);
            else
               RemoveUnitGroup(l_pGroup->Id());
            return true;
         }
         return false;
      }

      bool GUnitManager::AddUnitGroup(GUnitGroup* in_pGroup)
      {
         m_iNextUnitGroupID = max(in_pGroup->Id() + 1, m_iNextUnitGroupID);
         hash_map<UINT32, GUnitGroup*>::iterator l_It = m_UnitGroups.find(in_pGroup->Id());
         if(l_It != m_UnitGroups.end())
         {
            DeleteUnitGroup(l_It->second);
            l_It->second = in_pGroup;
         }
         else
            m_UnitGroups.insert(make_pair(in_pGroup->Id(), in_pGroup));
         m_CountryUnitGroups[in_pGroup->OwnerId()].insert(in_pGroup->Id());
         ModifyUnitGroup(in_pGroup);
         return true;
      }

      bool GUnitManager::AddUnit2Group(GUnit* in_pUnit, GUnitGroup* in_pGroup)
      {
         if(in_pUnit->Group() == in_pGroup)
            return true;

         if(in_pUnit->Group())
         {
            ModifyUnitGroup(in_pUnit->Group());
            in_pUnit->Group()->UnitRemove(in_pUnit);
         }
         in_pUnit->Group(in_pGroup);
         in_pGroup->UnitAdd(in_pUnit);
         ModifyUnitGroup(in_pUnit->Group());
         ModifyUnit(in_pUnit);
         return true;
      }

      GUnit* GUnitManager::Unit(UINT32 in_iId) const
      {
         hash_map<UINT32, GUnit*>::const_iterator l_It = m_Units.find(in_iId);
         if(l_It != m_Units.end())
            return l_It->second;
         return NULL;
      }

      const hash_map<UINT32, GUnit*>& GUnitManager::Units() const
      {
         return m_Units;
      }

      UINT32 GUnitManager::NewUnitGroupID()
      {
         return m_iNextUnitGroupID++;
      }

      bool GUnitManager::RemoveUnitGroup(UINT32 in_iId)
      {
         if(m_pDestroyGroupHandlerFunc && m_pDestroyGroupHandlerInstance)
         {
            hash_map<UINT32, GUnitGroup*>::iterator l_It = m_UnitGroups.find(in_iId);
            if(l_It != m_UnitGroups.end())
               (m_pDestroyGroupHandlerInstance->*m_pDestroyGroupHandlerFunc)(l_It->second);
         }
         return RemoveUnitGroupNoCallback(in_iId);
      }

      bool GUnitManager::RemoveUnitGroupNoCallback(UINT32 in_iId)
      {
         hash_map<UINT32, GUnitGroup*>::iterator l_It = m_UnitGroups.find(in_iId);
         if(l_It != m_UnitGroups.end())
         {
            m_ModUnitGroups.erase(l_It->second->Id());
            set<UINT32>& l_CountryGroups = m_CountryUnitGroups[l_It->second->OwnerId()];
            set<UINT32>::iterator l_CountryGroup = l_CountryGroups.find(in_iId);
            if(l_CountryGroup != l_CountryGroups.end())
               l_CountryGroups.erase(l_CountryGroup);
            m_DelUnitGroups.insert(in_iId);
            DeleteUnitGroup(l_It->second);
            m_UnitGroups.erase(l_It);
            return true;
         }
         return false;
      }

      GUnitGroup* GUnitManager::UnitGroup(UINT32 in_iId) const
      {
         hash_map<UINT32, GUnitGroup*>::const_iterator l_It = m_UnitGroups.find(in_iId);
         if(l_It != m_UnitGroups.end())
            return l_It->second;
         return NULL;
      }

      const hash_map<UINT32, GUnitGroup*>& GUnitManager::UnitGroups() const
      {
         return m_UnitGroups;
      }

      const set<UINT32>& GUnitManager::CountryUnitGroups(UINT32 in_iCountryId) const
      {
         return m_CountryUnitGroups[in_iCountryId];
      }

      UINT32 GUnitManager::NewArenaInfoID()
      {
         return m_iNextArenaInfoID++;
      }

      bool GUnitManager::AddNewArenaInfo(GArenaInfo* in_pArenaInfo)
      {
         m_ArenaInfos.insert(make_pair(in_pArenaInfo->m_iId, in_pArenaInfo));
         ModifyArenaInfo(in_pArenaInfo);
         m_iNextArenaInfoID = max(m_iNextArenaInfoID, in_pArenaInfo->m_iId) + 1;
         return true;
      }

      bool GUnitManager::RemoveArenaInfo(UINT32 in_iId)
      {
         hash_map<UINT32, GArenaInfo*>::iterator l_It = m_ArenaInfos.find(in_iId);
         if(l_It != m_ArenaInfos.end())
         {
            m_ModArenaInfos.erase(l_It->second->m_iId);
            m_DelArenaInfos.insert(in_iId);
            delete l_It->second;
            m_ArenaInfos.erase(l_It);
            return true;
         }
         return false;
      }

      GArenaInfo* GUnitManager::ArenaInfo(UINT32 in_iId) const
      {
         hash_map<UINT32, GArenaInfo*>::const_iterator l_It = m_ArenaInfos.find(in_iId);
         if(l_It != m_ArenaInfos.end())
            return l_It->second;
         return NULL;
      }

      const hash_map<UINT32, GArenaInfo*>& GUnitManager::ArenaInfos() const
      {
         return m_ArenaInfos;
      }

      bool GUnitManager::ModificationTracking()
      {
         return m_bWriter;
      }

      bool GUnitManager::ClearModifications()
      {
         m_ModUnitDesigns.clear();
         m_ModUnits.clear();
         m_ModUnitGroups.clear();
         m_ModArenaInfos.clear();
         m_DelUnits.clear();
         m_DelUnitGroups.clear();
         m_DelArenaInfos.clear();
         return true;
      }

      bool GUnitManager::SetUnitHP(GUnit* in_pUnit, INT32 in_iNewHP, bool in_bPurgeGroup)
      {
         if(in_iNewHP <= 0)
            in_iNewHP = 0;
         const UINT32 l_iHP = static_cast<UINT32>(in_iNewHP);
         if(in_pUnit->HP() != l_iHP)
         {
            in_pUnit->HP(l_iHP);
            if(!l_iHP)
               KillUnit(in_pUnit->Id(), in_bPurgeGroup);
            else
               ModifyUnit(in_pUnit);
         }
         return true;
      }

      bool GUnitManager::SetGroupPosition(GUnitGroup* in_pGroup, const GVector2D<REAL32>& in_Position)
      {
         in_pGroup->Position(in_Position);
         ModifyUnitGroup(in_pGroup);
         return true;
      }

      const hash_map<UINT32, Design::GUnit*>& GUnitManager::ModifiedUnitDesigns() const
      {
         return m_ModUnitDesigns;
      }

      const hash_map<UINT32, GUnit*>& GUnitManager::ModifiedUnits() const
      {
         return m_ModUnits;
      }

      const hash_map<UINT32, GUnitGroup*>& GUnitManager::ModifiedUnitGroups() const
      {
         return m_ModUnitGroups;
      }

      const hash_map<UINT32, GArenaInfo*>& GUnitManager::ModifiedArenaInfos() const
      {
         return m_ModArenaInfos;
      }

      const set<UINT32>& GUnitManager::RemovedUnits() const
      {
         return m_DelUnits;
      }

      const set<UINT32>& GUnitManager::RemovedUnitGroups() const
      {
         return m_DelUnitGroups;
      }

      const set<UINT32>& GUnitManager::RemovedArenaInfos() const
      {
         return m_DelArenaInfos;
      }

      void GUnitManager::ModifyUnitDesign(Design::GUnit* in_pDesign)
      {
         m_ModUnitDesigns[in_pDesign->Id()] = in_pDesign;
      }

      void GUnitManager::ModifyUnit(GUnit* in_pUnit)
      {
         m_ModUnits[in_pUnit->m_iId] = in_pUnit;
      }

      void GUnitManager::ModifyUnitGroup(GUnitGroup* in_pGroup)
      {
         m_ModUnitGroups[in_pGroup->m_iId] = in_pGroup;
      }

      void GUnitManager::ModifyArenaInfo(GArenaInfo* in_pArenaInfo)
      {
         m_ModArenaInfos[in_pArenaInfo->m_iId] = in_pArenaInfo;
      }

      void GUnitManager::RegisterArenaInfoCreationFunc(ARENA_INFO_CONSTR_FUNCTION in_pFunc)
      {
         m_pArenaInfoConstrFunc = in_pFunc;
      }

      GArenaInfo* GUnitManager::CreateArenaInfo()
      {
         return m_pArenaInfoConstrFunc();
      }

      void GUnitManager::RegisterUnitCreationFunc(UNIT_CONSTR_FUNCTION in_pFunc)
      {
         m_pUnitConstrFunc = in_pFunc;
      }

      GUnit* GUnitManager::CreateUnit()
      {
         GUnit* l_pUnit = m_pUnitConstrFunc();
#ifdef GOLEM_DEBUG
         m_vCreatedUnits.insert(l_pUnit);
#endif
         return l_pUnit;
      }

      bool GUnitManager::DeleteUnit(GUnit* in_pUnit)
      {
#ifdef GOLEM_DEBUG
         m_vCreatedUnits.erase(in_pUnit);
#endif
         delete in_pUnit;
         return true;
      }

      void GUnitManager::RegisterUnitGroupCreationFunc(UNIT_GROUP_CONSTR_FUNCTION in_pFunc)
      {
         m_pUnitGroupConstrFunc = in_pFunc;
      }

      GUnitGroup* GUnitManager::CreateUnitGroup()
      {
         GUnitGroup* l_pGroup = m_pUnitGroupConstrFunc();
#ifdef GOLEM_DEBUG
         m_vCreatedUnitGroups.insert(l_pGroup);
#endif
         return l_pGroup;
      }

      bool GUnitManager::DeleteUnitGroup(GUnitGroup* in_pGroup)
      {
#ifdef GOLEM_DEBUG
         m_vCreatedUnitGroups.erase(in_pGroup);
#endif
         delete in_pGroup;
         return true;
      }

      void GUnitManager::RegisterUnitDesignCreationFunc(UNIT_DESIGN_CONSTR_FUNCTION in_pFunc)
      {
         m_pUnitDesignConstrFunc = in_pFunc;
      }

      Design::GUnit* GUnitManager::CreateUnitDesign()
      {
         Design::GUnit* l_pDesign = m_pUnitDesignConstrFunc();
#ifdef GOLEM_DEBUG
         m_vCreatedUnitDesigns.insert(l_pDesign);
#endif
         return l_pDesign;
      }

      bool GUnitManager::DeleteUnitDesign(Design::GUnit* in_pDesign)
      {
#ifdef GOLEM_DEBUG
         m_vCreatedUnitDesigns.erase(in_pDesign);
#endif
         delete in_pDesign;
         return true;
      }

      void GUnitManager::RegistedDestroyGroupCallback(CALLBACK_HANDLER_pGroup in_pFunc, void* in_pInstance)
      {
         if(in_pFunc && in_pInstance)
         {
            m_pDestroyGroupHandlerFunc = in_pFunc;
            m_pDestroyGroupHandlerInstance = static_cast<GCallbackHandlerItf*>(in_pInstance);
         }
      }

      bool GUnitManager::Shutdown()
      {
         for(hash_map<UINT32, Design::GUnit*>::iterator l_It = m_UnitDesigns.begin(); l_It != m_UnitDesigns.end(); ++l_It)
            DeleteUnitDesign(l_It->second);
         m_UnitDesigns.clear();

         for(hash_map<UINT32, GUnit*>::iterator l_It = m_Units.begin(); l_It != m_Units.end(); ++l_It)
            DeleteUnit(l_It->second);
         m_Units.clear();

         for(hash_map<UINT32, GUnitGroup*>::iterator l_It = m_UnitGroups.begin(); l_It != m_UnitGroups.end(); ++l_It)
            DeleteUnitGroup(l_It->second);
         m_UnitGroups.clear();

         for(hash_map<UINT32, GArenaInfo*>::iterator l_It = m_ArenaInfos.begin(); l_It != m_ArenaInfos.end(); ++l_It)
            delete l_It->second;
         m_ArenaInfos.clear();

         m_CountryUnitGroups.clear();
         m_ModUnitDesigns.clear();
         m_ModArenaInfos.clear();
         m_ModUnitGroups.clear();
         m_ModUnits.clear();
         m_DelArenaInfos.clear();
         m_DelUnitGroups.clear();
         m_DelUnits.clear();
         ResetNextIDs();
         m_bFirstSyncReceived = false;
         return true;
      }

      bool GUnitManager::SynchronizeData(GGameEventSPtr in_Event)
      {
         if(m_bWriter || !m_bFirstSyncReceived)
            return false;

         Event::GSyncCombatData& l_Data = *static_cast<Event::GSyncCombatData*>(in_Event.get());
         ClearModifications();
         SynchronizeUnitDesign(l_Data);
         SynchronizeUnits(l_Data);
         SynchronizeGroup(l_Data);
         SynchronizeArena(l_Data);

         if(m_ModUnitDesigns.size() > 0)
            NotifyObserver(c_notificationNewUnitDesign);
         if(m_ModUnits.size() > 0)
            NotifyObserver(c_notificationUnitModified);
         if(m_DelUnits.size() > 0)
            NotifyObserver(c_notificationUnitRemoved);
         if(m_DelUnitGroups.size() > 0)
            NotifyObserver(c_notificationUnitGroupRemoved);
         if(m_ModUnitGroups.size() > 0)
            NotifyObserver(c_notificationUnitGroupModified);
         return true;
      }

      bool GUnitManager::SynchronizeDataFirst(GGameEventSPtr in_Event)
      {
         if(m_bWriter)
            return false;

         Event::GSyncCombatDataFirst* l_pData = static_cast<Event::GSyncCombatDataFirst*>(in_Event.get());
         NbCountries(l_pData->m_iNbCountries);
         m_bFirstSyncReceived = true;
         if(SynchronizeData(in_Event))
         {
            NotifyObserver(c_notificationFirstSynchro);
            return true;
         }
         m_bFirstSyncReceived = false;
         return false;
      }

      void GUnitManager::SynchronizeUnitDesign(Event::GSyncCombatData& in_Data)
      {
         UINT32 l_iCount;
         *in_Data.m_pSynchronizedGOBuffer >> l_iCount;
         for(UINT32 i = 0; i < l_iCount; ++i)
         {
            UINT32 l_iId;
            *in_Data.m_pSynchronizedGOBuffer >> l_iId;
            Design::GUnit* l_pDesign = UnitDesign(l_iId);
            if(!l_pDesign)
            {
               l_pDesign = CreateUnitDesign();
               m_UnitDesigns.insert(make_pair(l_iId, l_pDesign));
            }
            l_pDesign->Unserialize(*in_Data.m_pSynchronizedGOBuffer);
            ModifyUnitDesign(l_pDesign);
         }
      }

      void GUnitManager::SynchronizeUnits(Event::GSyncCombatData& in_Data)
      {
         UINT32 l_iCount;
         *in_Data.m_pSynchronizedGOBuffer >> l_iCount;
         for(UINT32 i = 0; i < l_iCount; ++i)
         {
            UINT32 l_iId;
            *in_Data.m_pSynchronizedGOBuffer >> l_iId;
            GUnit* l_pUnit = Unit(l_iId);
            if(!l_pUnit)
            {
               l_pUnit = CreateUnit();
               m_Units.insert(make_pair(l_iId, l_pUnit));
            }
            l_pUnit->Unserialize(*in_Data.m_pSynchronizedGOBuffer);

            UINT32 l_iDesignId, l_iGroupId;
            *in_Data.m_pSynchronizedGOBuffer >> l_iDesignId >> l_iGroupId;
            l_pUnit->Design(UnitDesign(l_iDesignId));
            GUnitGroup* l_pGroup = UnitGroup(l_iGroupId);
            if(l_pGroup)
               l_pUnit->Group(l_pGroup);
            ModifyUnit(l_pUnit);
         }

         *in_Data.m_pSynchronizedGOBuffer >> l_iCount;
         for(UINT32 i = 0; i < l_iCount; ++i)
         {
            UINT32 l_iId;
            *in_Data.m_pSynchronizedGOBuffer >> l_iId;
            KillUnit(l_iId, false);
         }
      }

      void GUnitManager::SynchronizeGroup(Event::GSyncCombatData& in_Data)
      {
         UINT32 l_iCount;
         *in_Data.m_pSynchronizedGOBuffer >> l_iCount;
         for(UINT32 i = 0; i < l_iCount; ++i)
         {
            vector<GUnit*> l_vUnits;
            UINT32 l_iId;
            *in_Data.m_pSynchronizedGOBuffer >> l_iId;
            GUnitGroup* l_pGroup = UnitGroup(l_iId);
            const bool l_bCreate = l_pGroup == NULL;
            if(l_bCreate)
            {
               l_pGroup = CreateUnitGroup();
               m_UnitGroups.insert(make_pair(l_iId, l_pGroup));
            }
            l_pGroup->Unserialize(*in_Data.m_pSynchronizedGOBuffer);
            if(l_bCreate)
               m_CountryUnitGroups[l_pGroup->OwnerId()].insert(l_iId);

            UINT32 l_iUnits;
            *in_Data.m_pSynchronizedGOBuffer >> l_iUnits;
            for(UINT32 j = 0; j < l_iUnits; ++j)
            {
               UINT32 l_iUnitId;
               *in_Data.m_pSynchronizedGOBuffer >> l_iUnitId;
               GUnit* l_pUnit = Unit(l_iUnitId);
               l_pUnit->Group(l_pGroup);
               l_vUnits.push_back(l_pUnit);
            }
            l_pGroup->Units(l_vUnits);
            ModifyUnitGroup(l_pGroup);
         }

         *in_Data.m_pSynchronizedGOBuffer >> l_iCount;
         for(UINT32 i = 0; i < l_iCount; ++i)
         {
            UINT32 l_iId;
            *in_Data.m_pSynchronizedGOBuffer >> l_iId;
            RemoveUnitGroupNoCallback(l_iId);
         }
      }

      void GUnitManager::SynchronizeArena(Event::GSyncCombatData& in_Data)
      {
         UINT32 l_iCount;
         *in_Data.m_pSynchronizedGOBuffer >> l_iCount;
         for(UINT32 i = 0; i < l_iCount; ++i)
         {
            UINT32 l_iId;
            *in_Data.m_pSynchronizedGOBuffer >> l_iId;
            GArenaInfo* l_pArena = ArenaInfo(l_iId);
            if(!l_pArena)
            {
               l_pArena = CreateArenaInfo();
               m_ArenaInfos.insert(make_pair(l_iId, l_pArena));
            }
            l_pArena->Unserialize(*in_Data.m_pSynchronizedGOBuffer);
            ModifyArenaInfo(l_pArena);
         }

         *in_Data.m_pSynchronizedGOBuffer >> l_iCount;
         for(UINT32 i = 0; i < l_iCount; ++i)
         {
            UINT32 l_iId;
            *in_Data.m_pSynchronizedGOBuffer >> l_iId;
            RemoveArenaInfo(l_iId);
         }
      }
   }
}
