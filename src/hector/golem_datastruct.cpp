#include "golem_pch.hpp"

namespace Hector
{
   GTypeDefinition::GTypeDefinition()
      : m_eType(e_UNKNOWN), m_iSize(1)
   {
   }

   GTypeDefinition::GTypeDefinition(const GTypeDefinition& in_Type)
      : m_eType(in_Type.m_eType), m_iSize(in_Type.m_iSize)
   {
   }

   GTypeDefinition::GTypeDefinition(EGolemDataType in_eType, UINT32 in_iSize)
      : m_eType(in_eType), m_iSize(in_iSize)
   {
   }

   GTypeDefinition::~GTypeDefinition()
   {
   }

   const GTypeDefinition GTypeDefinition::DataType_STRUCT(e_STRUCT, 1);
   const GTypeDefinition GTypeDefinition::DataType_UNKNOWN(e_UNKNOWN, 1);
   const GTypeDefinition GTypeDefinition::DataType_CHAR(e_CHAR, sizeof(char));
   const GTypeDefinition GTypeDefinition::DataType_UCHAR(e_UCHAR, sizeof(wchar_t));
   const GTypeDefinition GTypeDefinition::DataType_INT8(e_INT8, sizeof(INT8));
   const GTypeDefinition GTypeDefinition::DataType_INT16(e_INT16, sizeof(INT16));
   const GTypeDefinition GTypeDefinition::DataType_INT32(e_INT32, sizeof(INT32));
   const GTypeDefinition GTypeDefinition::DataType_INT64(e_INT64, sizeof(INT64));
   const GTypeDefinition GTypeDefinition::DataType_UINT8(e_UINT8, sizeof(UINT8));
   const GTypeDefinition GTypeDefinition::DataType_UINT16(e_UINT16, sizeof(UINT16));
   const GTypeDefinition GTypeDefinition::DataType_UINT32(e_UINT32, sizeof(UINT32));
   const GTypeDefinition GTypeDefinition::DataType_UINT64(e_UINT64, sizeof(UINT64));
   const GTypeDefinition GTypeDefinition::DataType_REAL32(e_REAL32, sizeof(REAL32));
   const GTypeDefinition GTypeDefinition::DataType_REAL64(e_REAL64, sizeof(REAL64));
   const GTypeDefinition GTypeDefinition::DataType_DATETIME(e_DATETIME, sizeof(INT64));
   const GTypeDefinition GTypeDefinition::DataType_TIMESPAN(e_TIMESPAN, sizeof(INT64));

   EGolemDataType GTypeDefinition::Type() const
   {
      return m_eType;
   }

   UINT32 GTypeDefinition::Size() const
   {
      return m_iSize;
   }

   const GTypeDefinition& GTypeDefinition::From_Type(EGolemDataType in_eType)
   {
      switch(in_eType)
      {
         case e_UCHAR:    return DataType_UCHAR;
         case e_CHAR:     return DataType_CHAR;
         case e_INT8:     return DataType_INT8;
         case e_INT16:    return DataType_INT16;
         case e_INT32:    return DataType_INT32;
         case e_INT64:    return DataType_INT64;
         case e_UINT8:    return DataType_UINT8;
         case e_UINT16:   return DataType_UINT16;
         case e_UINT32:   return DataType_UINT32;
         case e_UINT64:   return DataType_UINT64;
         case e_REAL32:   return DataType_REAL32;
         case e_REAL64:   return DataType_REAL64;
         case e_DATETIME: return DataType_DATETIME;
         case e_TIMESPAN: return DataType_TIMESPAN;
         case e_STRUCT:   return DataType_STRUCT;
         default:         return DataType_UNKNOWN;
      }
   }

   GDataStructure::GDataStructure()
   {
      m_FieldList.clear();
   }

   GDataStructure::GDataStructure(const GString& in_sDefinition)
   {
      GStructBuilder l_Builder;
      GDataStructure* l_pStructure = new GDataStructure;
      if(l_Builder.Build(in_sDefinition, l_pStructure))
         m_FieldList = l_pStructure->GetFieldList();
      delete l_pStructure;
   }

   GDataStructure::~GDataStructure()
   {
   }

   bool GDataStructure::AddField(const GString& in_sName, const GTypeDefinition* in_pType,
                                 UINT32 in_iOffset, UINT32 in_iQty)
   {
      if(!in_pType)
         return false;

      GDataField l_Field;
      l_Field.m_sName = in_sName;
      l_Field.m_pTypeDefPtr = in_pType;
      l_Field.m_iOffset = in_iOffset;
      l_Field.m_iQty = in_iQty;
      m_FieldList.push_back(l_Field);
      return true;
   }

   bool GDataStructure::RemoveField(const GString& in_sName)
   {
      const INT32 l_iIndex = GetFieldIndex(in_sName);
      if(l_iIndex < 0)
         return false;
      return RemoveField(l_iIndex);
   }

   bool GDataStructure::RemoveField(UINT32 in_iIndex)
   {
      if(in_iIndex >= m_FieldList.size())
         return false;
      m_FieldList.erase(m_FieldList.begin() + in_iIndex);
      return true;
   }

   bool GDataStructure::GetField(UINT32 in_iIndex, GDataField& out_Field) const
   {
      const GDataField* l_pField = GetField(in_iIndex);
      if(!l_pField)
         return false;
      out_Field = *l_pField;
      return true;
   }

   bool GDataStructure::GetField(const GString& in_sName, GDataField& out_Field) const
   {
      const GDataField* l_pField = GetField(in_sName);
      if(!l_pField)
         return false;
      out_Field = *l_pField;
      return true;
   }

   const GDataField* GDataStructure::GetField(UINT32 in_iIndex) const
   {
      return in_iIndex < m_FieldList.size() ? &m_FieldList[in_iIndex] : NULL;
   }

   const GDataField* GDataStructure::GetField(const GString& in_sName) const
   {
      const INT32 l_iIndex = GetFieldIndex(in_sName);
      if(l_iIndex < 0)
         return NULL;
      return GetField(l_iIndex);
   }

   INT32 GDataStructure::GetFieldIndex(const GString& in_sName) const
   {
      for(UINT32 l_iIndex = 0; l_iIndex < m_FieldList.size(); ++l_iIndex)
      {
         if(m_FieldList[l_iIndex].m_sName == in_sName)
            return l_iIndex;
      }
      return -1;
   }

   UINT32 GDataStructure::Size() const
   {
      UINT32 l_iSize = 0;
      for(vector<GDataField>::const_iterator l_It = m_FieldList.begin(); l_It != m_FieldList.end(); l_It++)
         l_iSize += l_It->Size();
      return l_iSize;
   }

   const vector<GDataField> GDataStructure::GetFieldList() const
   {
      return m_FieldList;
   }

   UINT32 GDataStructure::NbFields() const
   {
      return static_cast<UINT32>(m_FieldList.size());
   }

   GDynamicData::GDynamicData()
      : m_pBuffer(NULL), m_pStructure(NULL), m_bOwnMemory(false)
   {
   }

   GDynamicData::GDynamicData(GDataStructure* in_pStructure, INT8* in_pBuffer)
      : m_pBuffer(in_pBuffer), m_pStructure(in_pStructure), m_bOwnMemory(false)
   {
   }

   GDynamicData::GDynamicData(const GDynamicData& dataObj)
      : m_bOwnMemory(false)
   {
      // BUG: An empty source leaves both pointers uninitialized.
      if(&dataObj && dataObj.m_pBuffer && dataObj.m_pStructure)
      {
         m_pStructure = dataObj.m_pStructure;
         m_bOwnMemory = true;
         m_pBuffer = new INT8[m_pStructure->Size()];
         Memory::Copy(m_pBuffer, dataObj.m_pBuffer, m_pStructure->Size());
      }
   }

   GDynamicData::~GDynamicData()
   {
      if(m_bOwnMemory)
         SAFE_DELETE_ARRAY(m_pBuffer);
      m_bOwnMemory = false;
      m_pStructure = NULL;
   }

   bool GDynamicData::Own_Memory()
   {
      return m_bOwnMemory;
   }

   void GDynamicData::Own_Memory(bool in_bOwn)
   {
      m_bOwnMemory = in_bOwn;
   }

   bool GDynamicData::Structure(const GDataStructure* in_pStructure)
   {
      if(!in_pStructure)
         return false;
      m_pStructure = in_pStructure;
      return true;
   }

   const GDataStructure* GDynamicData::Structure() const
   {
      return m_pStructure;
   }

   bool GDynamicData::Buffer(INT8* in_pBuffer)
   {
      if(!in_pBuffer)
         return false;
      m_pBuffer = in_pBuffer;
      return true;
   }

   const INT8* GDynamicData::Buffer() const
   {
      return m_pBuffer;
   }

   const INT8* GDynamicData::Data(const GString& in_sName, UINT* out_iLength) const
   {
      if(!m_pStructure || !m_pBuffer)
         return NULL;
      const INT32 l_iIndex = m_pStructure->GetFieldIndex(in_sName);
      if(l_iIndex < 0)
         return NULL;
      return Data(l_iIndex, out_iLength);
   }

   const INT8* GDynamicData::Data(UINT32 in_iIndex, UINT* out_iLength) const
   {
      if(!m_pStructure || !m_pBuffer)
         return NULL;
      if(in_iIndex >= m_pStructure->NbFields())
         return NULL;

      GDataField dataField;
      m_pStructure->GetField(in_iIndex, dataField);
      UINT64 offset = dataField.m_iOffset;
      if(out_iLength)
         *out_iLength = dataField.Size();
      return m_pBuffer + offset;
   }

   bool GDynamicData::Data(const GString& in_sName, const INT8* in_pData, UINT32 in_iSize)
   {
      if(!m_pStructure || !m_pBuffer)
         return false;
      const INT32 l_iIndex = m_pStructure->GetFieldIndex(in_sName);
      if(l_iIndex < 0)
         return false;
      return Data(l_iIndex, in_pData, in_iSize);
   }

   bool GDynamicData::Data(UINT32 in_iIndex, const INT8* in_pData, UINT32 in_iSize)
   {
      if(!in_pData || !m_pStructure || !m_pBuffer)
         return false;
      const GDataField* l_pField = m_pStructure->GetField(in_iIndex);
      if(!l_pField)
         return false;
      const UINT32 l_iSize = l_pField->Size();
      if(in_iSize > l_iSize)
         return false;

      INT8* l_pDestination = m_pBuffer + l_pField->m_iOffset;
      UINT32 l_iByte = 0;
      for(; l_iByte < in_iSize; ++l_iByte)
         l_pDestination[l_iByte] = in_pData[l_iByte];
      for(; l_iByte < l_iSize; ++l_iByte)
         l_pDestination[l_iByte] = 0;
      return true;
   }

   GString GDynamicData::DataAsString(UINT32 in_iIndex) const
   {
      if(!m_pStructure)
         return GString();
      UINT len;
      const INT8* l_pData = Data(in_iIndex, &len);
      const GDataField* l_pField = m_pStructure->GetField(in_iIndex);
      if(!l_pData || !l_pField)
         return GString();

      switch(l_pField->m_pTypeDefPtr->Type())
      {
         case e_CHAR:   return GString(reinterpret_cast<const char*>(l_pData));
         case e_UCHAR:  return GString(reinterpret_cast<const wchar_t*>(l_pData));
         case e_INT8:   return GString(static_cast<INT32>(*l_pData));
         case e_INT16:  return GString(static_cast<INT32>(*reinterpret_cast<const INT16*>(l_pData)));
         case e_INT32:  return GString(*reinterpret_cast<const INT32*>(l_pData));
         case e_UINT8:  return GString(static_cast<INT32>(*reinterpret_cast<const UINT8*>(l_pData)));
         case e_UINT16: return GString(static_cast<INT32>(*reinterpret_cast<const UINT16*>(l_pData)));
         case e_UINT32: return GString(static_cast<INT64>(*reinterpret_cast<const UINT32*>(l_pData)));
         case e_INT64:
         case e_UINT64: return GString(*reinterpret_cast<const INT64*>(l_pData));
         case e_REAL32: return GString(*reinterpret_cast<const REAL32*>(l_pData));
         case e_REAL64: return GString(*reinterpret_cast<const REAL64*>(l_pData));
         default:       return GString();
      }
   }

   GString GDynamicData::DataAsString(const GString& in_sName) const
   {
      if(!m_pStructure)
         return GString();
      return DataAsString(m_pStructure->GetFieldIndex(in_sName));
   }

   GStructBuilder::GStructBuilder()
   {
   }

   GStructBuilder::~GStructBuilder()
   {
   }

   bool GStructBuilder::AddMember(GDataStructure* in_pStructure, const GString* in_pToken,
                                  UINT32 in_iNbTokens)
   {
      if(in_iNbTokens < 3 || in_iNbTokens > 4)
         return false;

      const GString l_sType = in_pToken[1].ToLower();
      const GTypeDefinition* typedefi;
      if(l_sType == L"char")
         typedefi = &GTypeDefinition::DataType_CHAR;
      else if(l_sType == L"uchar")
         typedefi = &GTypeDefinition::DataType_UCHAR;
      else if(l_sType == L"int8")
         typedefi = &GTypeDefinition::DataType_INT8;
      else if(l_sType == L"uint8")
         typedefi = &GTypeDefinition::DataType_UINT8;
      else if(l_sType == L"int16")
         typedefi = &GTypeDefinition::DataType_INT16;
      else if(l_sType == L"uint16")
         typedefi = &GTypeDefinition::DataType_UINT16;
      else if(l_sType == L"int32")
         typedefi = &GTypeDefinition::DataType_INT32;
      else if(l_sType == L"uint32")
         typedefi = &GTypeDefinition::DataType_UINT32;
      else if(l_sType == L"int64")
         typedefi = &GTypeDefinition::DataType_INT64;
      else if(l_sType == L"uint64")
         typedefi = &GTypeDefinition::DataType_UINT64;
      else if(l_sType == L"real32")
         typedefi = &GTypeDefinition::DataType_REAL32;
      else if(l_sType == L"real64")
         typedefi = &GTypeDefinition::DataType_REAL64;
      else if(l_sType == L"unknown")
         typedefi = &GTypeDefinition::DataType_UNKNOWN;
      else if(l_sType == L"struct")
         typedefi = &GTypeDefinition::DataType_STRUCT;
      else
         return false;

      const UINT32 qty = _wtoi(in_pToken[2].c_str());
      UINT32 l_iOffset = 0;
      if(in_iNbTokens == 3)
      {
         const UINT32 l_iNbFields = in_pStructure->NbFields();
         if(!l_iNbFields)
            l_iOffset = 0;
         else
         {
            UINT32 l_iEnd = 0;
            for(UINT32 l_iIndex = 0; l_iIndex < l_iNbFields; ++l_iIndex)
            {
               GDataField dfield;
               if(!in_pStructure->GetField(l_iIndex, dfield))
               {
                  Util::ReportError("GDataBuilder", "couldnt evaluate the offset",
                                    "source\\golem_datastruct.cpp", 917);
                  return false;
               }
               if(l_iEnd <= dfield.m_iOffset)
                  l_iEnd = dfield.m_iOffset + dfield.Size();
            }
            l_iOffset = l_iEnd;
         }
      }
      else if(in_iNbTokens == 4)
         l_iOffset = _wtoi(in_pToken[3].c_str());

      in_pStructure->AddField(in_pToken[0], typedefi, l_iOffset, qty);
      return true;
   }

   bool GStructBuilder::Build(const GString& in_sBuildString, GDataStructure* in_pStructure)
   {
      if(!in_pStructure)
         return false;

      GBasicCharScanner scanner;
      scanner.SetText(static_cast<GSString>(in_sBuildString));
      scanner.AddDelimiter(' ');
      scanner.AddDelimiter(',');
      scanner.AddDelimiter(';');

      string token;
      token = "";
      GString tokenFound[4];
      char delim;
      UINT8 l_iTokens = 0;
      while(scanner.GetNextToken(token, delim))
      {
         if(token == "" || token == " ")
            continue;

         tokenFound[l_iTokens] = token;
         ++l_iTokens;
         if(delim == ';' || !delim)
         {
            AddMember(in_pStructure, tokenFound, l_iTokens);
            tokenFound[0] = "";
            tokenFound[1] = "";
            tokenFound[2] = "";
            tokenFound[3] = "";
            l_iTokens = 0;
         }
         if(l_iTokens >= 4)
         {
            Util::ReportError("GStructBuilder", "Invalid definition string in GStructBuilder::build ",
                              "source\\golem_datastruct.cpp", 771);
            return false;
         }
      }
      AddMember(in_pStructure, tokenFound, l_iTokens);
      return true;
   }

   GDataStructure s_MOUSE_EVENT("x,INT32,1,0; y,INT32,1,4;z,INT32,1,8; buttons,UINT16,1,12");
   GDataStructure s_KEYBOARD_EVENT("key,INT32,1,0");
}
