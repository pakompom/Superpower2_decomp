#include "golem_pch.hpp"
#include <malloc.h>

namespace Hector
{
   GNode::GNode()
   {
      m_pData = NULL;
      m_iAllocatedDataSize = 0;
      m_iDataSize = 0;
   }

   GNode::GNode(const GNode& in_Copy)
   {
      // BUG: Assignment tests m_pData before the copy constructor initializes it.
      *this = in_Copy;
   }

   GNode::~GNode()
   {
      if (m_pData)
      {
         delete[] m_pData;
         m_pData = NULL;
      }
   }

   GNode& GNode::operator = (const GNode& in_Copy)
   {
      if (m_pData)
      {
         delete[] m_pData;
         m_pData = NULL;
      }
      m_vParameterIndexes.clear();
      m_sName = in_Copy.m_sName;
      m_iID = in_Copy.m_iID;
      m_iDataSize = in_Copy.m_iDataSize;
      m_iAllocatedDataSize = in_Copy.m_iAllocatedDataSize;
      m_vParameterIndexes = in_Copy.m_vParameterIndexes;
      if (m_iAllocatedDataSize)
      {
         m_pData = new UINT8[m_iAllocatedDataSize];
         Memory::Copy(m_pData, in_Copy.m_pData, m_iDataSize);
      }
      return *this;
   }

   UINT32 GNode::NbParameters() const
   {
      return static_cast<UINT32>(m_vParameterIndexes.size());
   }

   const GNodeParameter& GNode::Parameter(UINT32 in_iID) const
   {
      assert(in_iID < NbParameters());
      return *reinterpret_cast<const GNodeParameter*>(m_pData + m_vParameterIndexes[in_iID]);
   }

   GNodeParameter& GNode::Parameter(UINT32 in_iID)
   {
      assert(in_iID < NbParameters());
      return *reinterpret_cast<GNodeParameter*>(m_pData + m_vParameterIndexes[in_iID]);
   }

   void GNode::AllocateParamMemory(UINT32 in_iParamDataSize)
   {
      if (m_iAllocatedDataSize < in_iParamDataSize)
      {
         UINT8* l_pOldData = m_pData;
         m_pData = new UINT8[in_iParamDataSize];
         m_iAllocatedDataSize = in_iParamDataSize;
         if (l_pOldData)
         {
            Memory::Copy(m_pData, l_pOldData, m_iDataSize);
            delete[] l_pOldData;
         }
      }
   }

   void GNode::MoveParameters(UINT32 in_iStartMoveID, INT32 in_iDataOffset)
   {
      if (in_iStartMoveID < NbParameters())
      {
         const UINT32 l_iStart = m_vParameterIndexes[in_iStartMoveID];
         Memory::Move(m_pData + l_iStart + in_iDataOffset,
                      m_pData + l_iStart, m_iDataSize - l_iStart);
         for (UINT32 i = in_iStartMoveID; i < NbParameters(); ++i)
            m_vParameterIndexes[i] += in_iDataOffset;
      }
   }

   UINT32 GNode::NewParameter(EParameterType::Enum in_eType, UINT32 in_iCount,
                               UINT32 in_iWhere)
   {
      if ((in_iCount != 1 && in_eType < EParameterType::PBool) ||
          in_eType <= EParameterType::Unknown || in_eType >= EParameterType::ItemCount)
         return c_iInvalidIndex;

      const UINT32 l_iSize = GNodeParameterBase::MemorySize(in_eType, in_iCount);
      AllocateParamMemory(m_iDataSize + l_iSize);
      UINT32 l_iCurIndex;
      if (in_iWhere > NbParameters())
      {
         in_iWhere = NbParameters();
         l_iCurIndex = m_iDataSize;
      }
      else
         l_iCurIndex = m_vParameterIndexes[in_iWhere];

      MoveParameters(in_iWhere, l_iSize);
      GNodeParameterBase* l_pParam = reinterpret_cast<GNodeParameterBase*>(m_pData + l_iCurIndex);
      l_pParam->m_iType = in_eType;
      l_pParam->m_iCount = in_iCount;
      m_vParameterIndexes.insert(m_vParameterIndexes.begin() + in_iWhere, l_iCurIndex);
      m_iDataSize += l_iSize;
      return in_iWhere;
   }

   UINT32 GNode::AddParameter(EParameterType::Enum in_eType, UINT32 in_iCount)
   {
      return InsertParameter(in_eType, in_iCount, c_iLastIndex);
   }

   UINT32 GNode::InsertParameter(EParameterType::Enum in_eType, UINT32 in_iCount,
                                 UINT32 in_iWhere)
   {
      const UINT32 l_iIndex = NewParameter(in_eType, in_iCount, in_iWhere);
      if (l_iIndex != c_iInvalidIndex)
      {
         GNodeParameter& l_Param = Parameter(l_iIndex);
         Memory::Clear(static_cast<UINT8*>(l_Param.Pointer()),
                       l_Param.m_iCount * EParameterType::c_iTypeSize[l_Param.m_iType]);
      }
      return l_iIndex;
   }

   bool GNode::ChangeParameterArraySize(UINT32 in_iID, UINT32 in_iNewCount)
   {
      if (in_iID >= NbParameters())
         return false;
      const UINT32 l_iOffset = m_vParameterIndexes[in_iID];
      GNodeParameter& l_Param = *reinterpret_cast<GNodeParameter*>(m_pData + l_iOffset);

      if (l_Param.m_iType < EParameterType::PBool)
         return false;

      const UINT32 l_iOldSize = l_Param.MemorySize();
      const INT32 l_iDifference = GNodeParameterBase::MemorySize(static_cast<EParameterType::Enum>(l_Param.m_iType), in_iNewCount) - l_iOldSize;
      if (l_iDifference)
      {
         if (l_iDifference > 0)
            AllocateParamMemory(m_iDataSize + l_iDifference);
         MoveParameters(in_iID + 1, l_iDifference);
         reinterpret_cast<GNodeParameterBase*>(m_pData + l_iOffset)->m_iCount = in_iNewCount;
         if (l_iDifference > 0)
            Memory::Clear(m_pData + l_iOffset + l_iOldSize, l_iDifference);
         m_iDataSize += l_iDifference;
      }
      return true;
   }

   UINT32 GNode::ArraySizeFromDesc(const GNodeParameterDesc& in_Desc) const
   {
      if (in_Desc.m_eType == EParameterType::PChar)
         return 1;

      UINT32 l_iDim0 = in_Desc.m_iCountDim0;
      UINT32 l_iDim1 = in_Desc.m_iCountDim1;
      if (in_Desc.m_eType >= EParameterType::PBool)
      {
         if (!l_iDim0)
            l_iDim0 = Parameter(in_Desc.m_iParamCountIDDim0).UInt32Value();
         if (!l_iDim1)
            l_iDim1 = Parameter(in_Desc.m_iParamCountIDDim1).UInt32Value();
      }
      return l_iDim0 * l_iDim1;
   }

   bool GNode::ChangeParameterArraySizeFromDesc(UINT32 in_iID, const GNodeParameterDesc& in_ParamDesc)
   {
      if (in_iID >= NbParameters())
         return false;

      const GNodeParameter& l_Param = Parameter(in_iID);
      if (l_Param.m_iType < EParameterType::PBool || l_Param.m_iType != in_ParamDesc.m_eType)
         return false;

      const UINT32 l_iCount = ArraySizeFromDesc(in_ParamDesc);
      return ChangeParameterArraySize(in_iID, l_iCount);
   }

   bool GNode::ChangeParameterText(UINT32 in_iID, const char* in_sNewText)
   {
      if (in_iID >= NbParameters())
         return false;

      if (Parameter(in_iID).m_iType != EParameterType::PChar)
         return false;
      const UINT32 l_iLength = static_cast<UINT32>(strlen(in_sNewText));
      if (!ChangeParameterArraySize(in_iID, l_iLength + 1))
         return false;
      strncpy(Parameter(in_iID).PChar(), in_sNewText, l_iLength);
      return true;
   }

   bool GNode::RemoveParameter(UINT32 in_iID)
   {
      if (in_iID >= NbParameters())
         return false;
      const UINT32 l_iSize = Parameter(in_iID).MemorySize();
      MoveParameters(in_iID + 1, -static_cast<INT32>(l_iSize));
      m_vParameterIndexes.erase(m_vParameterIndexes.begin() + in_iID);
      m_iDataSize -= l_iSize;
      return true;
   }

   void GNode::ClearParameters()
   {
      m_vParameterIndexes.clear();
      m_iDataSize = 0;
   }

   void GNode::Reserve(UINT32 in_iParameterCount, UINT32 in_iByteCount)
   {
      m_vParameterIndexes.reserve(in_iParameterCount);
      if (in_iByteCount > m_iAllocatedDataSize)
         AllocateParamMemory(in_iByteCount);
   }

   void GNode::Pack()
   {
      if (!m_iDataSize)
      {
         if (m_pData)
         {
            delete[] m_pData;
            m_pData = NULL;
         }
         m_iAllocatedDataSize = 0;
      }
      else
      {
         m_iAllocatedDataSize = 0;
         AllocateParamMemory(m_iDataSize);
      }
   }

   void GNode::ConstructParameterArray(UINT32 in_iNbParamDesc,
                                       const GNodeParameterDesc* in_pDescArray)
   {
      if (!in_iNbParamDesc)
         return;

      UINT32 l_iByteCount = 0;
      for (UINT32 i = 0; i < in_iNbParamDesc; ++i)
      {
         const UINT32 l_iCount = in_pDescArray[i].m_iCountDim0 * in_pDescArray[i].m_iCountDim1;
         l_iByteCount += GNodeParameterBase::MemorySize(in_pDescArray[i].m_eType, l_iCount);
      }
      Reserve(in_iNbParamDesc, l_iByteCount);
      for (UINT32 i = 0; i < in_iNbParamDesc; ++i)
      {
         const UINT32 l_iCount = in_pDescArray[i].m_iCountDim0 * in_pDescArray[i].m_iCountDim1;
         AddParameter(in_pDescArray[i].m_eType, l_iCount);
      }
   }

   void GNode::ConstructParameterArray(UINT32 in_iNbParamDesc,
                                       const GNodeParameterDesc* in_pDescArray,
                                       UINT32 in_iDataSize, void* in_pData)
   {
      Reserve(in_iNbParamDesc, in_iDataSize);
      Memory::Copy(m_pData, static_cast<const UINT8*>(in_pData), in_iDataSize);
      for (UINT32 i = 0; i < in_iNbParamDesc; ++i)
         NewParameter(in_pDescArray[i].m_eType, ArraySizeFromDesc(in_pDescArray[i]), c_iLastIndex);
   }

   UINT32 GNode::HeaderSize() const
   {
      return 3 * sizeof(UINT32) + static_cast<UINT32>(m_sName.size()) + 1;
   }

   void GNode::ConstructIndexesFromData()
   {
      UINT32 l_iIndex = 0;
      while (l_iIndex < m_iDataSize)
      {
         m_vParameterIndexes.push_back(l_iIndex);
         const GNodeParameterBase* l_pParam =
            reinterpret_cast<const GNodeParameterBase*>(m_pData + l_iIndex);
         l_iIndex += l_pParam->MemorySize();
      }
   }

   UINT32 GNode::Read(UINT8* io_pBuffer, UINT32 in_iSize)
   {
      if (in_iSize < sizeof(UINT32))
         return 0;
      UINT8* l_pBuffer = io_pBuffer;
      UINT32 l_iDataSize = *reinterpret_cast<UINT32*>(l_pBuffer);
      l_pBuffer += sizeof(UINT32);
      if (in_iSize < l_iDataSize)
         return 0;

      ClearParameters();
      m_iID = *reinterpret_cast<UINT32*>(l_pBuffer);
      l_pBuffer += sizeof(UINT32);
      UINT32 l_iNameLen = *reinterpret_cast<UINT32*>(l_pBuffer);
      l_pBuffer += sizeof(UINT32);
      {
         const GString l_sName(reinterpret_cast<char*>(l_pBuffer));
         m_sName = l_sName;
      }
      l_pBuffer += l_iNameLen;

      UINT32 l_iParamDataSize = l_iDataSize - (l_pBuffer - io_pBuffer);
      AllocateParamMemory(l_iParamDataSize);
      Memory::Copy(m_pData, l_pBuffer, l_iParamDataSize);
      // BUG: The memory reader leaves the used-byte count cleared after copying.
      ConstructIndexesFromData();
      return l_iDataSize;
   }

   UINT32 GNode::ReadFromFile(GFile& in_File)
   {
      const INT64 l_iFileRemainingSize = in_File.Size() - in_File.Offset();
      if (l_iFileRemainingSize < static_cast<INT64>(sizeof(UINT32)))
         return 0;

      UINT32 l_iDataSize;
      in_File.Read(&l_iDataSize, sizeof(l_iDataSize));
      if (l_iFileRemainingSize < l_iDataSize)
         return 0;

      ClearParameters();
      UINT32 l_iNameLen;
      in_File.Read(&m_iID, sizeof(m_iID));
      in_File.Read(&l_iNameLen, sizeof(l_iNameLen));
      char* l_pName = static_cast<char*>(_alloca(l_iNameLen));
      in_File.Read(l_pName, l_iNameLen);
      {
         const GString l_sName(l_pName);
         m_sName = l_sName;
      }
      const UINT32 l_iParamDataSize = l_iDataSize - HeaderSize();
      AllocateParamMemory(l_iParamDataSize);
      m_iDataSize = l_iParamDataSize;
      in_File.Read(m_pData, l_iParamDataSize);
      ConstructIndexesFromData();
      return l_iDataSize;
   }

   UINT32 GNode::Write(UINT8* io_pBuffer) const
   {
      *reinterpret_cast<UINT32*>(io_pBuffer) = WriteSize();
      io_pBuffer += sizeof(UINT32);
      *reinterpret_cast<UINT32*>(io_pBuffer) = m_iID;
      io_pBuffer += sizeof(UINT32);
      *reinterpret_cast<UINT32*>(io_pBuffer) = m_sName.size() + 1;
      io_pBuffer += sizeof(UINT32);
      memcpy(io_pBuffer, GSString(m_sName).c_str(), m_sName.size() + 1);
      io_pBuffer += m_sName.size();
      *io_pBuffer++ = 0;
      Memory::Copy(io_pBuffer, m_pData, m_iDataSize);
      return WriteSize();
   }

   UINT32 GNode::WriteSize() const
   {
      return HeaderSize() + m_iDataSize;
   }
}
