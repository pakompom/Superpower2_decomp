#include "../golem_pch.hpp"
#include "../includes/Database/database.h"

namespace DB
{
   UINT32 GTableHolderInternal::TablesUsed()
   {
      return m_iTablesUsed;
   }

   UINT32 GTableHolderInternal::MaxTables()
   {
      return m_iMaxCount;
   }

   GTable& GTableHolderInternal::GetTable(GString in_sName, bool* out_pFound,
                                         GDateTime* out_pTime)
   {
      stdext::hash_map<GString, TableData>::iterator l_It = m_pTablesMap.find(in_sName);
      if (l_It != m_pTablesMap.end())
      {
         if (out_pFound)
            *out_pFound = true;
         if (out_pTime)
            *out_pTime = l_It->second.m_TimeCreated;
         return m_pTables[l_It->second.m_TableID];
      }

      if (m_iTablesUsed < m_iMaxCount)
      {
         for (UINT32 i = 0; i < m_iMaxCount; ++i)
         {
            if (m_pTableUsed[i])
               continue;

            m_pTableUsed[i] = true;
            ++m_iTablesUsed;
            TableData l_Data;
            l_Data.m_TableID = i;
            l_Data.m_TimeCreated = GDateTime::Now();
            if (out_pTime)
               *out_pTime = l_Data.m_TimeCreated;
            m_pTablesMap.insert(make_pair(in_sName, l_Data));
            return m_pTables[i];
         }
      }

      stdext::hash_map<GString, TableData>::iterator l_Oldest = m_pTablesMap.begin();
      GDateTime l_Time = GDateTime::Now();
      for (l_It = m_pTablesMap.begin(); l_It != m_pTablesMap.end(); ++l_It)
      {
         if (l_It->second.m_TimeCreated < l_Time)
         {
            l_Time = l_It->second.m_TimeCreated;
            l_Oldest = l_It;
         }
      }

      const UINT32 l_iID = l_Oldest->second.m_TableID;
      m_pTablesMap.erase(l_Oldest);
      m_pTables[l_iID].Clear();
      TableData l_Data;
      l_Data.m_TableID = l_iID;
      l_Data.m_TimeCreated = GDateTime::Now();
      if (out_pTime)
         *out_pTime = l_Data.m_TimeCreated;
      return m_pTables[l_Data.m_TableID];
   }

   bool GTableHolderInternal::ReleaseTable(GString in_sName)
   {
      stdext::hash_map<GString, TableData>::iterator l_It = m_pTablesMap.find(in_sName);
      if (l_It == m_pTablesMap.end())
         return false;

      m_pTables[l_It->second.m_TableID].Clear();
      m_pTableUsed[l_It->second.m_TableID] = false;
      m_pTablesMap.erase(l_It);
      return true;
   }

   GTableHolderInternal::GTableHolderInternal(UINT32 in_iMaxCount, GTable* in_pTables,
                                             bool* in_pTableUsed)
      : m_iMaxCount(in_iMaxCount), m_pTables(in_pTables), m_pTableUsed(in_pTableUsed)
   {
      memset(m_pTableUsed, 0, m_iMaxCount * sizeof(*m_pTableUsed));
      m_iTablesUsed = 0;
   }
}
