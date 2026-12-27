#include "../golem_pch.hpp"
#include "../includes/Database/database.h"

namespace DB
{
   UINT32 GTable::RowCount() const
   {
      return m_Rows.size();
   }

   UINT32 GTable::ColCount() const
   {
      return m_Cols.size();
   }

   bool GTable::Serialize(GIBuffer& out_Buffer) const
   {
      out_Buffer << ColCount();
      for (UINT32 i = 0; i < ColCount(); ++i)
      {
         out_Buffer << m_Cols[i].Name() << m_Cols[i].Type() << m_Cols[i].Size();
      }

      out_Buffer << RowCount();
      for (UINT32 i = 0; i < RowCount(); ++i)
         out_Buffer.push(m_Rows[i]->m_pData, m_RowSize);
      return true;
   }

   const GCol* GTable::Col(UINT32 in_iIndex) const
   {
      return in_iIndex < ColCount() ? &m_Cols.at(in_iIndex) : NULL;
   }

   GCol* GTable::Col(UINT32 in_iIndex)
   {
      return const_cast<GCol*>(static_cast<const GTable*>(this)->Col(in_iIndex));
   }

   const GRow* GTable::Row(UINT32 in_iIndex) const
   {
      return in_iIndex < RowCount() ? m_Rows.at(in_iIndex) : NULL;
   }

   GRow* GTable::Row(UINT32 in_iIndex)
   {
      return const_cast<GRow*>(static_cast<const GTable*>(this)->Row(in_iIndex));
   }

   const GCol* GTable::Col(const GSString& in_sName) const
   {
      for (vector<GCol>::const_iterator l_It = m_Cols.begin(); l_It != m_Cols.end(); ++l_It)
      {
         if (l_It->Name() == in_sName)
            return &*l_It;
      }
      return NULL;
   }

   GCol* GTable::Col(const GSString& in_sName)
   {
      return const_cast<GCol*>(static_cast<const GTable*>(this)->Col(in_sName));
   }

   void GTable::DeleteRow(UINT32 in_iIndex)
   {
      if (in_iIndex < RowCount())
         m_Rows.erase(m_Rows.begin() + in_iIndex);
   }

   GRow* GTable::NewRow()
   {
      if (!ColCount())
         return NULL;

      if (!RowCount())
      {
         m_RowSize = 0;
         for (UINT32 i = 0; i < ColCount(); ++i)
         {
            m_RowSize += m_Cols[i].Size() + 1;
            const EDataType l_eType = m_Cols[i].Type();
            if (l_eType == e_Varchar || l_eType == e_Char)
               ++m_RowSize;
         }
      }

      GRow* l_pRow = new GRow(this, m_RowSize);
      m_Rows.push_back(l_pRow);
      return l_pRow;
   }

   void GTable::DeleteCol(UINT32 in_iIndex)
   {
      if (!RowCount() && in_iIndex < ColCount())
         m_Cols.erase(m_Cols.begin() + in_iIndex);
   }

   void GTable::DeleteCol(const GSString& in_sName)
   {
      if (RowCount())
         return;

      const GSString l_sName = in_sName.ToUpper();
      for (vector<GCol>::iterator l_It = m_Cols.begin(); l_It != m_Cols.end(); ++l_It)
      {
         if (l_It->Name() == l_sName)
         {
            m_Cols.erase(l_It);
            break;
         }
      }
   }

   void GTable::Clear()
   {
      for (vector<GRow*>::iterator l_It = m_Rows.begin(); l_It != m_Rows.end(); ++l_It)
         delete *l_It;
      m_Rows.clear();
      m_Cols.clear();
   }

   GTable::~GTable()
   {
      Clear();
   }

   GCol* GTable::NewColInternal(const GSString& in_sName, EDataType in_eType, UINT32 in_iSize)
   {
      m_Cols.push_back(GCol(in_sName.ToUpper(), in_eType, in_iSize, ColCount()));
      return &m_Cols.back();
   }

   bool GTable::Unserialize(GOBuffer& in_Buffer)
   {
      UINT32 l_iCols, l_iRows, l_iSize;
      EDataType l_eType;
      GSString l_sName;

      Clear();
      in_Buffer >> l_iCols;
      for (UINT32 i = 0; i < l_iCols; ++i)
      {
         in_Buffer >> l_sName >> l_eType >> l_iSize;
         NewColInternal(l_sName.ToUpper(), l_eType, l_iSize);
      }

      in_Buffer >> l_iRows;
      for (UINT32 i = 0; i < l_iRows; ++i)
      {
         GRow* l_pRow = NewRow();
         in_Buffer.pop(l_pRow->m_pData, m_RowSize);
      }
      return true;
   }

   GCol* GTable::NewCol(const GSString& in_sName, EDataType in_eType, UINT32 in_iSize)
   {
      if (RowCount())
         return NULL;

      switch (in_eType)
      {
      case e_Decimal:
      case e_Double:
      case e_Numeric:
      case e_Timestamp:
         in_iSize = 8;
         break;
      case e_Float:
      case e_Int:
         in_iSize = 4;
         break;
      case e_SmallInt:
         in_iSize = 2;
         break;
      default:
         if (in_iSize == (UINT32)-1)
            return NULL;
      }
      return NewColInternal(in_sName, in_eType, in_iSize);
   }
}
