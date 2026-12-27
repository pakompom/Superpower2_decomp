#include "../golem_pch.hpp"
#include "../includes/Database/database.h"

namespace DB
{
   const GCell* GRow::Cell(UINT32 in_iIndex) const
   {
      return in_iIndex < m_Cells.size() ? &m_Cells.at(in_iIndex) : NULL;
   }

   GCell* GRow::Cell(UINT32 in_iIndex)
   {
      return const_cast<GCell*>(static_cast<const GRow*>(this)->Cell(in_iIndex));
   }

   const GCell* GRow::Cell(const GSString& in_sName) const
   {
      const GSString l_sName = in_sName.ToUpper();
      for (vector<GCell>::const_iterator l_It = m_Cells.begin(); l_It != m_Cells.end(); ++l_It)
      {
         if (l_It->m_pCol->Name() == l_sName)
            return &*l_It;
      }
      return NULL;
   }

   GCell* GRow::Cell(const GSString& in_sName)
   {
      return const_cast<GCell*>(static_cast<const GRow*>(this)->Cell(in_sName));
   }

   GRow::~GRow()
   {
      // Both the SDK row object and the shipped adapter use scalar delete here.
      delete m_pData;
   }

   GRow::GRow(const GTable* in_pTable, UINT32 in_iSize)
      : m_pData(new INT8[in_iSize])
   {
      INT8* l_pData = m_pData;
      m_Cells.resize(in_pTable->ColCount());
      for (UINT32 i = 0; i < in_pTable->ColCount(); ++i)
      {
         m_Cells[i] = GCell(l_pData + 1, in_pTable->Col(i), l_pData);
         l_pData += in_pTable->Col(i)->Size() + 1;
         if (in_pTable->Col(i)->Type() == e_Varchar || in_pTable->Col(i)->Type() == e_Char)
            ++l_pData;
      }
   }
}
