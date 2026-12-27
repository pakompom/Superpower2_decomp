#pragma once

#include "../golem_pch.hpp"
#include "../includes/Database/database.h"
#include "../includes/Database/ibase.h"

namespace DB
{
   class GFirebird : public GDatabase
   {
   public:
      GFirebird();
      ~GFirebird();

      virtual bool StartTransaction();
      virtual EError CommitTransaction();
      virtual EError Init(const GSString& in_sFilename);
      virtual EError Shutdown();
      virtual EError ExecuteQuery(const GSString& in_sSqlQuery);
      virtual EError ExecuteQueryDuringTransaction(const vector<GSString>& in_vSqlQueries,
                                                   GTable& out_Table);
      virtual EError ExecuteQuery(const GSString& in_sSqlQuery, GTable& out_Table);
      virtual EError CreateDatabase(const GSString& in_sDatabaseName);
      virtual EError DeleteDatabase();

   private:
      enum EQueryWord
      {
         e_Invalid,
         e_Create,
         e_Drop,
         e_Delete,
         e_Insert,
         e_Update,
         e_Select,
         e_Table,
         e_Database,
         e_Other
      };

      EQueryWord QueryWord(const GSString& in_sQuery) const;
      EQueryWord QueryObject(const GSString& in_sQuery) const;
      EError Execute(const GSString& in_sQuery, GTable& out_Table);
      EError ExecuteImmediate(const char* in_pQuery, const char* in_pOperation,
                              EError in_eError);
      EError ExecuteSelect(const char* in_pQuery, GTable& out_Table);
      EError LogError(const GSString& in_sMessage, EError in_eError);
      EError LogStatus(const GSString& in_sOperation, EError in_eError);
      bool RollbackTransaction(const char* in_pOperation);

      isc_db_handle m_Database;
      GLogger* m_pLogger;
      isc_tr_handle m_Transaction;
      ISC_STATUS m_Status[ISC_STATUS_LENGTH];
      stdext::hash_map<GSString, EQueryWord> m_QueryWords;

      GFirebird(const GFirebird&);
      GFirebird& operator=(const GFirebird&);
   };
}
