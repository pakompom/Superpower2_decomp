#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace Event
{
   UINT32 GEventDBQuery::m_NextQueryID = 1;

   GEventDBQuery::GEventDBQuery(UINT32 in_iQueryID)
      : m_iQueryID(in_iQueryID), m_OutQueries(GSmartPtr<INT8>(), 0), m_iQueryCount(0), m_bAsync(true)
   {
      m_iTarget = ESpecialTargets::Server;
   }

   GGameEventSPtr GEventDBQuery::New()
   {
      return GGameEventSPtr(new GEventDBQuery(m_NextQueryID++));
   }

   void GEventDBQuery::AddQuery(const GSString& in_sQuery)
   {
      m_Queries << in_sQuery;
      ++m_iQueryCount;
   }

   GSString GEventDBQuery::FetchQueryString()
   {
      GSString l_sQuery;
      m_OutQueries >> l_sQuery;
      return l_sQuery;
   }

   bool GEventDBQuery::Serialize(GIBuffer& io_Buffer) const
   {
      if(!GGameEvent::Serialize(io_Buffer))
         return false;
      io_Buffer << m_iQueryID << m_bAsync << m_iQueryCount << m_Queries;
      return true;
   }

   bool GEventDBQuery::Unserialize(GOBuffer& io_Buffer)
   {
      GGameEvent::Unserialize(io_Buffer);
      io_Buffer >> m_iQueryID >> m_bAsync >> m_iQueryCount >> m_OutQueries;
      return true;
   }

   GEventDBQueryResult::GEventDBQueryResult(UINT32 in_iQueryID)
      : m_iQueryID(in_iQueryID), m_iErrorCode(DB::DB_NO_ERROR), m_iResultCount(0),
        m_OutResults(GSmartPtr<INT8>(), 0), m_bAsync(true)
   {
      m_iTarget = ESpecialTargets::Server;
   }

   GGameEventSPtr GEventDBQueryResult::New()
   {
      return GGameEventSPtr(new GEventDBQueryResult(0));
   }

   void GEventDBQueryResult::ResultCode(DB::EError in_eError)
   {
      m_iErrorCode = in_eError;
   }

   void GEventDBQueryResult::AddQueryResult(DB::GTable& in_Table)
   {
      in_Table.Serialize(m_Results);
      ++m_iResultCount;
   }

   bool GEventDBQueryResult::FillTable(DB::GTable& out_Table)
   {
      if(m_iResultCount <= 0)
         return false;
      out_Table.Unserialize(m_OutResults);
      --m_iResultCount;
      return true;
   }

   bool GEventDBQueryResult::FillTables(vector<DB::GTable*>& out_Tables)
   {
      const INT32 l_iCount = static_cast<INT32>(min(out_Tables.size(), m_iResultCount));
      for(INT32 i = 0; i < l_iCount; ++i)
      {
         if(!FillTable(*out_Tables[i]))
            return false;
      }
      return true;
   }

   bool GEventDBQueryResult::Serialize(GIBuffer& io_Buffer) const
   {
      if(!GGameEvent::Serialize(io_Buffer))
         return false;
      io_Buffer << m_iQueryID << m_bAsync << m_iResultCount << m_iErrorCode << m_Results;
      return true;
   }

   bool GEventDBQueryResult::Unserialize(GOBuffer& io_Buffer)
   {
      GGameEvent::Unserialize(io_Buffer);
      io_Buffer >> m_iQueryID >> m_bAsync >> m_iResultCount >> m_iErrorCode >> m_OutResults;
      return true;
   }

   GEventDBQueryResult::GDBQueryResultHolder::GDBQueryResultHolder(GGameEventSPtr in_Event)
      : m_Event(in_Event)
   {
   }

   UINT32 GEventDBQueryResult::GDBQueryResultHolder::QueryID() const
   {
      return static_cast<const GEventDBQueryResult*>(m_Event.get())->m_iQueryID;
   }

   UINT32 GEventDBQueryResult::GDBQueryResultHolder::ResultCount() const
   {
      return static_cast<const GEventDBQueryResult*>(m_Event.get())->m_iResultCount;
   }

   DB::EError GEventDBQueryResult::GDBQueryResultHolder::ErrorCode() const
   {
      return static_cast<const GEventDBQueryResult*>(m_Event.get())->m_iErrorCode;
   }

   bool GEventDBQueryResult::GDBQueryResultHolder::FillTable(DB::GTable& out_Table)
   {
      return static_cast<GEventDBQueryResult*>(m_Event.get())->FillTable(out_Table);
   }

   bool GEventDBQueryResult::GDBQueryResultHolder::FillTables(vector<DB::GTable*>& out_Tables)
   {
      return static_cast<GEventDBQueryResult*>(m_Event.get())->FillTables(out_Tables);
   }
}
}
