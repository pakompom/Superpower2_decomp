#include "firebird.h"

namespace DB
{
   EDataType FirebirdDataType(short in_iType)
   {
      switch(in_iType)
      {
      case SQL_TEXT:
      case SQL_TEXT + 1:
         return e_Char;
      case 4:
         return e_Decimal;
      case SQL_DOUBLE:
      case SQL_DOUBLE + 1:
         return e_Double;
      case SQL_SHORT:
      case SQL_SHORT + 1:
         return e_SmallInt;
      case SQL_LONG:
      case SQL_LONG + 1:
         return e_Int;
      case SQL_FLOAT:
      case SQL_FLOAT + 1:
         return e_Float;
      case 1:
      case 2:
      case 3:
         return e_Numeric;
      case SQL_TIMESTAMP:
      case SQL_TIMESTAMP + 1:
         return e_Timestamp;
      case SQL_VARYING:
      case SQL_VARYING + 1:
         return e_Varchar;
      default:
         return e_Unknown;
      }
   }

   void __stdcall AppendFirebirdRow(const XSQLDA* in_Descriptor, GTable* io_Table)
   {
      if(!io_Table->RowCount())
      {
         io_Table->Clear();
         for(int i = 0; i < in_Descriptor->sqld; ++i)
         {
            const XSQLVAR& l_Field = in_Descriptor->sqlvar[i];
            EDataType l_eType;
            if(l_Field.sqltype == SQL_LONG && l_Field.sqlscale)
               l_eType = FirebirdDataType(l_Field.sqlsubtype);
            else
               l_eType = FirebirdDataType(l_Field.sqltype);
            const UINT32 l_iSize = (l_eType == e_Varchar || l_eType == e_Char)
                                 ? l_Field.sqllen : -1;
            io_Table->NewCol(l_Field.sqlname, l_eType, l_iSize);
         }
      }

      GRow* l_pRow = io_Table->NewRow();

      for(int i = 0; i < in_Descriptor->sqld; ++i)
      {
         const XSQLVAR& l_Field = in_Descriptor->sqlvar[i];
         GCell* l_pCell = l_pRow->Cell(i);

         if((l_Field.sqltype & 1) && *l_Field.sqlind < 0)
            l_pCell->Data(NULL, l_Field.sqllen);
         else switch(l_Field.sqltype)
         {
         case SQL_VARYING:
         case SQL_VARYING + 1:
         {
            vary* l_pValue = reinterpret_cast<vary*>(l_Field.sqldata);
            l_pCell->Data(reinterpret_cast<INT8*>(l_pValue->vary_string), l_pValue->vary_length);
            break;
         }
         case SQL_LONG:
         case SQL_LONG + 1:
            if(l_Field.sqlscale)
            {
               double l_fValue = pow(10.0, l_Field.sqlscale) *
                                 *reinterpret_cast<double*>(l_Field.sqldata);
               l_pCell->Data(reinterpret_cast<INT8*>(&l_fValue), l_Field.sqllen);
               break;
            }
            l_pCell->Data(reinterpret_cast<INT8*>(l_Field.sqldata), l_Field.sqllen);
            break;
         case SQL_TIMESTAMP:
         case SQL_TIMESTAMP + 1:
         {
            tm l_Date;
            isc_decode_date(reinterpret_cast<ISC_QUAD*>(l_Field.sqldata), &l_Date);
            GDateTime l_DateTime(l_Date);
            INT64 l_iValue = l_DateTime.Serialize();
            l_pCell->Data(reinterpret_cast<INT8*>(&l_iValue), sizeof(l_iValue));
            break;
         }
         default:
            l_pCell->Data(reinterpret_cast<INT8*>(l_Field.sqldata), l_Field.sqllen);
            break;
         }
      }
   }

   GFirebird::GFirebird()
      : m_Database(0),
        m_pLogger(new GLogger("database_fb.log")),
        m_Transaction(0)
   {
      typedef pair<GSString, EQueryWord> QueryEntry;
      m_QueryWords.insert(QueryEntry("CREATE", e_Create));
      m_QueryWords.insert(QueryEntry("DROP", e_Drop));
      m_QueryWords.insert(QueryEntry("DELETE", e_Delete));
      m_QueryWords.insert(QueryEntry("INSERT", e_Insert));
      m_QueryWords.insert(QueryEntry("UPDATE", e_Update));
      m_QueryWords.insert(QueryEntry("SELECT", e_Select));
      m_QueryWords.insert(QueryEntry("DATABASE", e_Database));
      m_QueryWords.insert(QueryEntry("TABLE", e_Table));
   }

   GFirebird::~GFirebird()
   {
      delete m_pLogger;
   }

   bool GFirebird::StartTransaction()
   {
      if(m_Database)
      {
         m_Transaction = 0;
         const bool l_bStarted = isc_start_transaction(m_Status, &m_Transaction,
                                                       1, &m_Database, 0, NULL) == 0;
         isc_print_status(m_Status);
         return l_bStarted;
      }
      return false;
   }

   EError GFirebird::CommitTransaction()
   {
      if(m_Transaction && isc_commit_transaction(m_Status, &m_Transaction))
         return isc_sqlcode(m_Status) == -803 ? DB_FB_DUPLICATE_UNIQUE_INDEX_ENTRY
                                             : DB_FB_ERROR_COMMITING_TRANSACTION;
      return DB_NO_ERROR;
   }

   bool GFirebird::RollbackTransaction(const char* in_pOperation)
   {
      if(m_Transaction)
      {
         if(in_pOperation)
            LogStatus(in_pOperation, DB_UNKNOWN_ERROR);
         const bool l_bFailed = isc_rollback_transaction(m_Status, &m_Transaction) != 0;
         m_Transaction = 0;
         return l_bFailed;
      }
      return false;
   }

   EError GFirebird::Init(const GSString& in_sFilename)
   {
      if(m_Database)
         return DB_ALREADY_INITIALIZED;

      if(in_sFilename.empty())
      {
         const GSString l_sMessage("Received as args an invalid value for filename");
         return LogError(l_sMessage, DB_INVALID_INIT_PARAMETERS);
      }

      char l_Buffer[255] = {isc_dpb_version1, isc_dpb_num_buffers, 1, 90, 0};
      char* l_pDpb = l_Buffer;
      short l_iDpbLength = 4;
      isc_expand_dpb(&l_pDpb, &l_iDpbLength, isc_dpb_user_name, "GOLEM",
                     isc_dpb_password, "GOLEM", 0);
      if(isc_attach_database(m_Status, 0, const_cast<char*>(in_sFilename.c_str()),
                              &m_Database, l_iDpbLength, l_pDpb))
         return LogStatus("attach database", DB_UNKNOWN_ERROR);
      return DB_NO_ERROR;
   }

   EError GFirebird::Shutdown()
   {
      if(!m_Database)
         return DB_NOT_INITIALIZED;
      if(isc_detach_database(m_Status, &m_Database))
         return LogStatus("Detaching database", DB_FB_DETACH_ERROR);
      return DB_NO_ERROR;
   }

   EError GFirebird::CreateDatabase(const GSString& in_sDatabaseName)
   {
      if(m_Database)
         return DB_ALREADY_INITIALIZED;

      EError l_eResult = DB_NO_ERROR;
      const GSString l_sQuery = "CREATE DATABASE \"" + in_sDatabaseName +
                                "\" user 'GOLEM' password 'GOLEM'";
      if(isc_dsql_execute_immediate(m_Status, &m_Database, &m_Transaction,
                                     static_cast<unsigned short>(l_sQuery.size()),
                                     const_cast<char*>(static_cast<const char*>(l_sQuery)),
                                     SQL_DIALECT_V5, NULL))
      {
         if(isc_sqlcode(m_Status) == -902)
         {
            const GSString l_sMessage("Database already exists");
            m_pLogger->Log(MSGTYPE_ERROR, l_sMessage);
         }
         isc_rollback_transaction(m_Status, &m_Transaction);
         l_eResult = LogStatus("creating database", DB_FB_DB_ALREADY_EXIST);
      }
      else
      {
         isc_commit_transaction(m_Status, &m_Transaction);
         isc_detach_database(m_Status, &m_Database);
      }

      m_Database = 0;
      m_Transaction = 0;
      return l_eResult;
   }

   EError GFirebird::DeleteDatabase()
   {
      if(!m_Database)
         return DB_NOT_INITIALIZED;
      if(isc_drop_database(m_Status, &m_Database))
         return LogStatus("dropping database", DB_FB_ERROR_DROPPING_DATABASE);
      return DB_NO_ERROR;
   }

   EError GFirebird::LogStatus(const GSString& in_sOperation, EError in_eError)
   {
      char l_Buffer[512] = {0};
      ISC_STATUS* l_pStatus = m_Status;
      isc_interprete(l_Buffer, &l_pStatus);
      m_pLogger->Log(MSGTYPE_ERROR, GString(l_Buffer) + GString(L" while ") +
                     in_sOperation + GString(L"( ") +
                     GString(in_eError) + GString(L" )"));
      if(l_pStatus[0] == isc_arg_gds && l_pStatus[1] > 0)
      {
         isc_print_sqlerror(static_cast<short>(isc_sqlcode(l_pStatus)), l_pStatus);
         isc_sql_interprete(static_cast<short>(isc_sqlcode(l_pStatus)), l_Buffer,
                           sizeof(l_Buffer));
         m_pLogger->Log(MSGTYPE_ERROR, l_Buffer);
      }
      return in_eError;
   }

   EError GFirebird::LogError(const GSString& in_sMessage, EError in_eError)
   {
      m_pLogger->Log(MSGTYPE_ERROR, in_sMessage);
      return in_eError;
   }

   GFirebird::EQueryWord GFirebird::QueryWord(const GSString& in_sQuery) const
   {
      const size_t l_iSpace = in_sQuery.find(" ", 0);
      if(l_iSpace == GSString::npos)
         return e_Invalid;

      const GSString l_sWord = GSString(in_sQuery.substr(0, l_iSpace)).ToUpper();
      const stdext::hash_map<GSString, EQueryWord>::const_iterator l_It = m_QueryWords.find(l_sWord);
      if(l_It == m_QueryWords.end())
         return e_Other;
      return l_It->second;
   }

   GFirebird::EQueryWord GFirebird::QueryObject(const GSString& in_sQuery) const
   {
      const size_t l_iSpace = in_sQuery.find(" ", 0);
      if(l_iSpace == GSString::npos)
         return e_Invalid;
      return QueryWord(in_sQuery.substr(l_iSpace + 1));
   }

   EError GFirebird::ExecuteImmediate(const char* in_pQuery, const char* in_pOperation,
                                     EError in_eError)
   {
      if(!m_Database)
         return DB_NOT_INITIALIZED;
      if(!m_Transaction)
         return DB_FB_NO_TRANSACTION_STARTED;
      if(isc_dsql_execute_immediate(m_Status, &m_Database, &m_Transaction,
                                     0, const_cast<char*>(in_pQuery),
                                     SQL_DIALECT_V5, NULL))
         return LogStatus(in_pOperation, in_eError);
      return DB_NO_ERROR;
   }

   EError GFirebird::ExecuteSelect(const char* in_pQuery, GTable& out_Table)
   {
      isc_stmt_handle l_Statement = 0;
      UINT32 l_iDataSize = 0;
      if(!m_Database)
         return DB_NOT_INITIALIZED;
      if(!m_Transaction)
         return DB_FB_NO_TRANSACTION_STARTED;

      XSQLDA l_Header[XSQLDA_LENGTH(1)];
      l_Header->sqln = 1;
      l_Header->version = SQLDA_VERSION1;
      if(isc_dsql_allocate_statement(m_Status, &m_Database, &l_Statement))
         return LogStatus("allocating statement", DB_FB_ERROR_ALLOCATE_STATEMENT);
      if(isc_dsql_prepare(m_Status, &m_Transaction, &l_Statement, 0,
                           const_cast<char*>(in_pQuery), SQL_DIALECT_V5, l_Header))
         return LogStatus("preparing transaction", DB_FB_ERROR_PREPARE_QUERY);

      GSmartPtr<XSQLDA> l_Descriptor(new XSQLDA[XSQLDA_LENGTH(l_Header->sqld)]);
      l_Descriptor->sqln = l_Header->sqld;
      l_Descriptor->version = SQLDA_VERSION1;
      if(isc_dsql_describe(m_Status, &l_Statement, SQL_DIALECT_V5, l_Descriptor))
         return LogStatus("requesting information from sqlda", DB_FB_ERROR_RESQUESTING_INFO);

      for(int i = 0; i < l_Descriptor->sqln; ++i)
         l_iDataSize += l_Descriptor->sqlvar[i].sqllen;
      if(!l_iDataSize)
         return DB_UNKNOWN_ERROR;

      l_iDataSize += 12 * l_Descriptor->sqln;
      GSmartPtr<char> l_Data(new char[l_iDataSize]);
      memset(l_Data, 0, l_iDataSize);
      short l_iOffset = 0;
      XSQLVAR* l_pField = l_Descriptor->sqlvar;
      for(int i = 0; i < l_Descriptor->sqln; ++i, ++l_pField)
      {
         unsigned short l_iAlignment = l_pField->sqllen;
         unsigned short l_iLength = l_iAlignment;
         const short l_iType = l_pField->sqltype & ~1;
         if(l_iType == SQL_TEXT || l_iType == SQL_TEXT + 1)
            l_iAlignment = 1;
         else if(l_iType == SQL_VARYING)
         {
            l_iLength += 2;
            l_iAlignment = sizeof(short);
         }

         l_iOffset = (l_iOffset + l_iAlignment - 1) & ~(l_iAlignment - 1);
         l_pField->sqldata = static_cast<char*>(l_Data) + l_iOffset;
         l_iOffset = (l_iOffset + l_iLength + 1) & ~1;
         l_pField->sqlind = reinterpret_cast<short*>(static_cast<char*>(l_Data) + l_iOffset);
         l_iOffset += sizeof(short);
      }

      if(isc_dsql_execute(m_Status, &m_Transaction, &l_Statement, SQL_DIALECT_V5, NULL))
         return LogStatus("executing query", DB_FB_ERROR_EXECUTE_QUERY);

      ISC_STATUS* l_pStatus = m_Status;
      ISC_STATUS l_iFetch = isc_dsql_fetch(l_pStatus, &l_Statement, SQL_DIALECT_V5, l_Descriptor);
      while(l_iFetch == 0)
      {
         AppendFirebirdRow(l_Descriptor, &out_Table);
         l_iFetch = isc_dsql_fetch(l_pStatus, &l_Statement, SQL_DIALECT_V5, l_Descriptor);
      }

      ISC_STATUS l_Status[ISC_STATUS_LENGTH];
      isc_dsql_free_statement(l_Status, &l_Statement, DSQL_drop);
      if(l_iFetch != 100)
         return LogStatus("fetching results", DB_FB_ERROR_FETCHING);
      return DB_NO_ERROR;
   }

   EError GFirebird::Execute(const GSString& in_sQuery, GTable& out_Table)
   {
      out_Table.Clear();
      switch(QueryWord(in_sQuery))
      {
      case e_Invalid:
      case e_Table:
      case e_Database:
      {
         const GSString l_sMessage("An invalid query has been given to Execute_Query function");
         m_pLogger->Log(MSGTYPE_ERROR, l_sMessage);
         return DB_INVALID_QUERY;
      }
      case e_Create:
         switch(QueryObject(in_sQuery))
         {
         case e_Table:
            return ExecuteImmediate(GSString(static_cast<const string&>(in_sQuery)), "creating table",
                                    DB_FB_INVALID_CREATE_TABLE_QUERY);
         case e_Database:
            return LogError("A Database cannot be created with SQL commands", DB_INVALID_QUERY);
         }
         break;
      case e_Drop:
         switch(QueryObject(in_sQuery))
         {
         case e_Table:
            return ExecuteImmediate(GSString(static_cast<const string&>(in_sQuery)), "deleting table",
                                    DB_FB_INVALID_DELETE_TABLE_QUERY);
         case e_Database:
            return LogError("A Database cannot be deleted with SQL commands", DB_INVALID_QUERY);
         }
         break;
      case e_Select:
         return ExecuteSelect(GSString(in_sQuery), out_Table);
      }

      return ExecuteImmediate(GSString(in_sQuery), "executing query",
                              DB_FB_ERROR_EXECUTE_QUERY);
   }

   EError GFirebird::ExecuteQuery(const GSString& in_sSqlQuery, GTable& out_Table)
   {
      StartTransaction();
      const EError l_eResult = Execute(in_sSqlQuery, out_Table);
      if(l_eResult != DB_NO_ERROR)
      {
         RollbackTransaction("executing query");
         return l_eResult;
      }

      if(!CommitTransaction())
      {
         RollbackTransaction("commit transaction");
         return DB_FB_ERROR_COMMITING_TRANSACTION;
      }

      return DB_NO_ERROR;
   }

   EError GFirebird::ExecuteQuery(const GSString& in_sSqlQuery)
   {
      GTable l_Table;
      return ExecuteQuery(in_sSqlQuery, l_Table);
   }

   EError GFirebird::ExecuteQueryDuringTransaction(const vector<GSString>& in_vSqlQueries,
                                                  GTable& out_Table)
   {
      for(size_t i = 0; i < in_vSqlQueries.size(); ++i)
      {
         const EError l_eResult = Execute(in_vSqlQueries[i], out_Table);
         if(l_eResult != DB_NO_ERROR)
         {
            RollbackTransaction("executing query");
            return l_eResult;
         }
      }
      return DB_NO_ERROR;
   }
}
