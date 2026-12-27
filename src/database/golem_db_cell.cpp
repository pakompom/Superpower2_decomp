#include "../golem_pch.hpp"
#include "../includes/Database/database.h"

namespace DB
{
   UINT32 GCell::Size() const
   {
      return m_pCol->Size();
   }

   bool GCell::Null() const
   {
      return *m_pNULL != 0;
   }

   void GCell::Null(bool in_bNull)
   {
      *m_pNULL = in_bNull ? 1 : 0;
      if (in_bNull)
         memset(m_pData, 0, Size());
   }

   EDataType GCell::Type() const
   {
      return m_pCol->Type();
   }

   const GSString& GCell::Name() const
   {
      return m_pCol->Name();
   }

   GCell::GCell(INT8* in_pData, const GCol* in_pCol, INT8* in_pNull)
      : m_pCol(in_pCol), m_pData(in_pData), m_pNULL(in_pNull)
   {
   }

   GCell::GCell()
      : m_pCol(NULL), m_pData(NULL), m_pNULL(NULL)
   {
   }

   void GCell::Data(INT8* in_pData, UINT32 in_iSize)
   {
      if (in_iSize > Size())
         return;

      if (!in_pData)
      {
         Null(true);
         return;
      }

      Null(false);
      memcpy(m_pData, in_pData, in_iSize);
      if (in_iSize < Size())
         memset(m_pData + in_iSize, 0, Size() - in_iSize);
      if (Type() == e_Char || Type() == e_Varchar)
         m_pData[Size()] = 0;
   }

   const INT8* GCell::Data() const
   {
      return Null() ? NULL : m_pData;
   }

   void GCell::Data(INT8* in_pData)
   {
      Data(in_pData, Size());
   }

   bool GCell::SetData(const GSString& in_sValue)
   {
      if (Type() != e_Varchar && Type() != e_Char)
         return false;
      if (in_sValue.size() > Size())
         return false;

      Data((INT8*)in_sValue.c_str(), in_sValue.size() + 1);
      return true;
   }

   bool GCell::SetData(const GDateTime& in_Date)
   {
      if (Type() != e_Timestamp)
         return false;

      INT64 l_iDate = in_Date.Serialize();
      Data((INT8*)&l_iDate);
      return true;
   }

   bool GCell::GetData(GDateTime& out_Date) const
   {
      if (Null())
         return false;
      if (Type() != e_Timestamp)
         return false;

      out_Date = GDateTime(*(const INT64*)Data());
      return true;
   }

   bool GCell::SetData(const char* in_pValue)
   {
      if (Type() != e_Varchar && Type() != e_Char)
         return false;

      if (in_pValue)
         return SetData(GSString(in_pValue));

      Null(true);
      return true;
   }

   bool GCell::GetData(GSString& out_sValue) const
   {
      if (Null())
         return false;
      if (Type() != e_Varchar && Type() != e_Char)
         return false;

      out_sValue = GSString((const char*)Data());
      return true;
   }
}
