#include "../golem_pch.hpp"
#include "../includes/Database/database.h"

namespace DB
{
   GSString GDatabase::CreateUpdateQuery(const vector<pair<GSString, GSString> >& in_Values,
                                         const GSString& in_sTable,
                                         const GSString& in_sCondition)
   {
      GSString l_sQuery = "UPDATE " + in_sTable + " SET ";
      for (vector<pair<GSString, GSString> >::const_iterator l_It = in_Values.begin();
           l_It < in_Values.end(); ++l_It)
      {
         if (l_It != in_Values.begin())
            l_sQuery += ", ";
         l_sQuery += l_It->first + " = " + l_It->second;
      }
      l_sQuery += " " + in_sCondition;
      return l_sQuery;
   }
}
