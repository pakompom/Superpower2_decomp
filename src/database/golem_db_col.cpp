#include "../golem_pch.hpp"
#include "../includes/Database/database.h"

namespace DB
{
   GCol::GCol(const GSString& in_sName, EDataType in_eType,
              UINT32 in_iSize, UINT32 in_iIndex)
      : m_sName(in_sName), m_iType(in_eType), m_iSize(in_iSize), m_iIndex(in_iIndex)
   {
   }
}
