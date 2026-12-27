#include "golem_pch.hpp"

namespace Hector
{
   GNodeReaderGenericASCII::GNodeReaderGenericASCII()
   {
      m_pLastChunk = NULL;
      m_cLastDelimiter = 0;
      m_bReadNextNode = false;
      m_pBuffer = NULL;
      m_iBufferSize = 0;
      m_iNextBufferIndex = 0;
   }

   GNodeReaderGenericASCII::~GNodeReaderGenericASCII()
   {
      if (m_pBuffer)
      {
         delete[] m_pBuffer;
         m_pBuffer = NULL;
      }
   }

   bool GNodeReaderGenericASCII::BeginRead()
   {
      m_pBuffer = new char[1024];
      m_iBufferSize = 1024;
      m_pLastChunk = NULL;
      m_bReadNextNode = true;
      m_cLastDelimiter = 0;
      return true;
   }

   void GNodeReaderGenericASCII::EndRead()
   {
   }

   bool GNodeReaderGenericASCII::IsDelimiter(char in_cData) const
   {
      if (in_cData == ';' || in_cData == '{' || in_cData == '}')
         return true;
      return false;
   }

   bool GNodeReaderGenericASCII::ReadChar()
   {
      if(m_iBufferSize <= m_iNextBufferIndex)
      {
         char* l_pOldBuffer = m_pBuffer;
         m_pBuffer = new char[m_iBufferSize + 1024];
         Memory::Copy(m_pBuffer, l_pOldBuffer, m_iBufferSize);
         if(l_pOldBuffer)
            delete[] l_pOldBuffer;
         m_iBufferSize += 1024;
      }
      if(m_pFile->Read(m_pBuffer + m_iNextBufferIndex, 1) != 1)
         return false;
      ++m_iNextBufferIndex;
      return true;
   }

   bool GNodeReaderGenericASCII::SkipComments()
   {
      bool l_bInComment = false;
      bool l_bLongComment = false;
      INT32 l_iCommentIndex = -1;
      while(true)
      {
         if(l_bInComment)
         {
            if(l_bLongComment)
            {
               if(m_pBuffer[m_iNextBufferIndex - 2] == '*' &&
                  m_pBuffer[m_iNextBufferIndex - 1] == '/')
               {
                  m_iNextBufferIndex = l_iCommentIndex;
                  m_pBuffer[m_iNextBufferIndex - 1] = ' ';
                  break;
               }
            }
            else
            {
               if(m_pBuffer[m_iNextBufferIndex - 1] == '\r' ||
                  m_pBuffer[m_iNextBufferIndex - 1] == '\n')
               {
                  m_iNextBufferIndex = l_iCommentIndex;
                  m_pBuffer[m_iNextBufferIndex - 1] = ' ';
                  break;
               }
            }
         }
         else
         {
            if(m_iNextBufferIndex < 2)
               break;
            if(m_pBuffer[m_iNextBufferIndex - 2] == '/' &&
               m_pBuffer[m_iNextBufferIndex - 1] == '/')
            {
               l_bInComment = true;
               l_bLongComment = false;
            }
            else if(m_pBuffer[m_iNextBufferIndex - 2] == '/' &&
                    m_pBuffer[m_iNextBufferIndex - 1] == '*')
            {
               l_bInComment = true;
               l_bLongComment = true;
            }
            else
               break;
            l_iCommentIndex = m_iNextBufferIndex - 1;
         }

         if(!ReadChar())
            return false;
      }

      if(m_pLastChunk && l_iCommentIndex >= 0)
      {
         if(l_iCommentIndex <= m_pLastChunk - m_pBuffer + 1)
            m_pLastChunk = NULL;
      }
      return true;
   }

   bool GNodeReaderGenericASCII::ReadNextChunk()
   {
      m_iNextBufferIndex = 0;
      m_pLastChunk = NULL;
      do
      {
         do
         {
            if(!ReadChar() || !SkipComments())
               return false;
         }
         while(isspace(m_pBuffer[m_iNextBufferIndex - 1]) &&
                !IsDelimiter(m_pBuffer[m_iNextBufferIndex - 1]));

         m_pLastChunk = m_pBuffer + m_iNextBufferIndex - 1;
         if(!IsDelimiter(*m_pLastChunk))
         {
            if(*m_pLastChunk == '"')
            {
               ++m_pLastChunk;
               bool l_bEscaped = false;
               for(;;)
               {
                  if(!ReadChar())
                     return false;
                  const char l_cCurrent = m_pBuffer[m_iNextBufferIndex - 1];
                  if(l_bEscaped)
                  {
                     l_bEscaped = false;
                     switch(l_cCurrent)
                     {
                     case '"':  m_pBuffer[m_iNextBufferIndex - 2] = '"'; break;
                     case '\\': m_pBuffer[m_iNextBufferIndex - 2] = '\\'; break;
                     case 't':  m_pBuffer[m_iNextBufferIndex - 2] = '\t'; break;
                     case 'r':  m_pBuffer[m_iNextBufferIndex - 2] = '\r'; break;
                     case 'n':  m_pBuffer[m_iNextBufferIndex - 2] = '\n'; break;
                     default:   m_pBuffer[m_iNextBufferIndex - 2] = ' '; break;
                     }
                     --m_iNextBufferIndex;
                  }
                  else if(l_cCurrent == '\\')
                     l_bEscaped = true;
                  else if(l_cCurrent == '"')
                  {
                     if(!ReadChar())
                        return false;
                     --m_iNextBufferIndex;
                     m_pBuffer[m_iNextBufferIndex - 1] = m_pBuffer[m_iNextBufferIndex];
                     break;
                  }
               }
            }
            else
            {
               do
               {
                  if(!ReadChar() || !SkipComments())
                     return false;
               }
               while(!isspace(m_pBuffer[m_iNextBufferIndex - 1]) &&
                      !IsDelimiter(m_pBuffer[m_iNextBufferIndex - 1]) && m_pLastChunk);
            }
         }
      }
      while(!m_pLastChunk);

      const UINT32 l_iChunkEnd = m_iNextBufferIndex - 1;
      while(!IsDelimiter(m_pBuffer[m_iNextBufferIndex - 1]))
      {
         if(!ReadChar() || !SkipComments())
            return false;
      }
      m_cLastDelimiter = m_pBuffer[m_iNextBufferIndex - 1];
      m_pBuffer[l_iChunkEnd] = '\0';
      return true;
   }

   bool GNodeReaderGenericASCII::ReadNextNode(UINT32& out_iNodeAvail)
   {
      bool l_bSuccess = true;
      if (m_bReadNextNode)
      {
         l_bSuccess = ReadNextChunk();
         m_bReadNextNode = false;
      }
      if (l_bSuccess)
      {
         if (m_cLastDelimiter == '}')
         {
            out_iNodeAvail = 0;
            m_bReadNextNode = true;
         }
         else if (m_cLastDelimiter != '{')
            out_iNodeAvail = 1;
      }
      else if (m_pFile->EndOfFile())
      {
         l_bSuccess = true;
         out_iNodeAvail = 0;
      }
      return l_bSuccess;
   }

   void GNodeReaderGenericASCII::ReadParameter(GNode* in_pNode, UINT32 in_iParamID,
                                                UINT32 in_iValueIndex)
   {
      using namespace EParameterType;
      GNodeParameter& l_Param = in_pNode->Parameter(in_iParamID);
      switch(l_Param.Type())
      {
      case Bool:    l_Param.BoolValue() = atoi(m_pLastChunk) != 0; break;
      case Int8:    l_Param.Int8Value() = static_cast<INT8>(atoi(m_pLastChunk)); break;
      case UInt8:   l_Param.UInt8Value() = static_cast<UINT8>(atoi(m_pLastChunk)); break;
      case Int16:   l_Param.Int16Value() = static_cast<INT16>(atoi(m_pLastChunk)); break;
      case UInt16:  l_Param.UInt16Value() = static_cast<UINT16>(atoi(m_pLastChunk)); break;
      case Int32:   l_Param.Int32Value() = atoi(m_pLastChunk); break;
      case UInt32:  l_Param.UInt32Value() = atoi(m_pLastChunk); break;
      case Int64:   l_Param.Int64Value() = atoi(m_pLastChunk); break;
      case UInt64:  l_Param.UInt64Value() = atoi(m_pLastChunk); break;
      case Real32:  l_Param.Real32Value() = static_cast<REAL32>(atof(m_pLastChunk)); break;
      case Real64:  l_Param.Real64Value() = atof(m_pLastChunk); break;
      case PBool:   l_Param.PBoolValue()[in_iValueIndex] = atoi(m_pLastChunk) != 0; break;
      case PInt8:   l_Param.PInt8Value()[in_iValueIndex] = static_cast<INT8>(atoi(m_pLastChunk)); break;
      case PUInt8:  l_Param.PUInt8Value()[in_iValueIndex] = static_cast<UINT8>(atoi(m_pLastChunk)); break;
      case PInt16:  l_Param.PInt16Value()[in_iValueIndex] = static_cast<INT16>(atoi(m_pLastChunk)); break;
      case PUInt16: l_Param.PUInt16Value()[in_iValueIndex] = static_cast<UINT16>(atoi(m_pLastChunk)); break;
      case PInt32:  l_Param.PInt32Value()[in_iValueIndex] = atoi(m_pLastChunk); break;
      case PUInt32: l_Param.PUInt32Value()[in_iValueIndex] = atoi(m_pLastChunk); break;
      case PInt64:  l_Param.PInt64Value()[in_iValueIndex] = atoi(m_pLastChunk); break;
      case PUInt64: l_Param.PUInt64Value()[in_iValueIndex] = atoi(m_pLastChunk); break;
      case PReal32: l_Param.PReal32Value()[in_iValueIndex] = static_cast<REAL32>(atof(m_pLastChunk)); break;
      case PReal64: l_Param.PReal64Value()[in_iValueIndex] = atof(m_pLastChunk); break;
      case PChar:
         in_pNode->ChangeParameterArraySize(in_iParamID, strlen(m_pLastChunk) + 1);
         strcpy(in_pNode->Parameter(in_iParamID).PChar(), m_pLastChunk);
         break;
      case PVoid:
         in_pNode->ChangeParameterArraySize(in_iParamID, strlen(m_pLastChunk));
         memcpy(in_pNode->Parameter(in_iParamID).PVoid(), m_pLastChunk, strlen(m_pLastChunk));
         break;
      }
   }

   bool GNodeReaderGenericASCII::ReadNode(GNode* in_pNode)
   {
      if(!m_pLastChunk)
         return false;
      if(!*m_pLastChunk)
         return false;

      in_pNode->Name() = m_pLastChunk;
      const GNodeTypeDesc* l_pNodeDesc = m_pTreeReader->NodeType(in_pNode->Name());
      if(l_pNodeDesc)
      {
         in_pNode->ConstructParameterArray(l_pNodeDesc->m_iParamCount, l_pNodeDesc->m_pParamDescs);
         if(in_pNode->NbParameters() < l_pNodeDesc->m_iParamCount)
            return false;
      }

      UINT32 l_iParamID = 0;
      do
      {
         UINT32 l_iParamCount;
         if(l_pNodeDesc && l_iParamID < l_pNodeDesc->m_iParamCount)
         {
            in_pNode->ChangeParameterArraySizeFromDesc(l_iParamID, l_pNodeDesc->m_pParamDescs[l_iParamID]);
            l_iParamCount = in_pNode->Parameter(l_iParamID).Count();
         }
         else
            l_iParamCount = 1;

         if(l_iParamCount)
         {
            UINT32 l_iValueIndex = 0;
            do
            {
               if(!ReadNextChunk())
                  return false;

               if(m_cLastDelimiter == ';')
               {
                  if(l_iParamID >= in_pNode->NbParameters())
                     in_pNode->AddParameter(EParameterType::PChar, 256);
                  ReadParameter(in_pNode, l_iParamID, l_iValueIndex);
               }
               ++l_iValueIndex;
            }
            while(l_iValueIndex < l_iParamCount && m_cLastDelimiter == ';');
         }
         ++l_iParamID;
      }
      while(m_cLastDelimiter == ';');
      return true;
   }

   GNodeReaderGenericBinary::GNodeReaderGenericBinary()
   {
   }

   GNodeReaderGenericBinary::~GNodeReaderGenericBinary()
   {
   }

   bool GNodeReaderGenericBinary::BeginRead()
   {
      return true;
   }

   void GNodeReaderGenericBinary::EndRead()
   {
   }

   bool GNodeReaderGenericBinary::ReadNextNode(UINT32& out_iNodeAvail)
   {
      out_iNodeAvail = 0;
      if (!m_vNodeSize.empty())
      {
         if (m_vNodeSize.back() == static_cast<UINT32>(m_pFile->Offset()))
         {
            m_vNodeSize.pop_back();
            return true;
         }
         if (static_cast<UINT32>(m_pFile->Offset()) > m_vNodeSize.back())
            return false;
      }
      if (m_pFile->EndOfFile())
         return m_vNodeSize.empty();

      UINT32 l_iOffset = static_cast<UINT32>(m_pFile->Offset());
      UINT32 l_iNodeSize = 0;
      if (m_pFile->Read(&l_iNodeSize, sizeof(l_iNodeSize)) != sizeof(l_iNodeSize))
         return false;
      m_iNextNode = 0;
      if (m_pFile->Read(&m_iNextNode, sizeof(m_iNextNode)) != sizeof(m_iNextNode))
         return false;

      out_iNodeAvail = 1;
      m_vNodeSize.push_back(l_iOffset + l_iNodeSize);
      return true;
   }

   bool GNodeReaderGenericBinary::ReadNode(GNode* in_pNode)
   {
      const UINT32 l_iNode = in_pNode->ReadFromFile(*m_pFile);
      if(l_iNode != m_iNextNode)
         return false;
      return true;
   }

   GNodeTreeReader::GNodeTreeReader()
   {
      m_bReading = false;
      m_pReader = NULL;
   }

   void GNodeTreeReader::RegisterNodeType(const GNodeTypeDesc& in_NodeType)
   {
      const UINT32 l_iSize = static_cast<UINT32>(m_vNodeTypeList.size());
      if (l_iSize <= in_NodeType.m_iID)
      {
         m_vNodeTypeList.resize(in_NodeType.m_iID + 1);
         for (UINT32 i = l_iSize; i < in_NodeType.m_iID; ++i)
            m_vNodeTypeList[i] = NULL;
      }
      m_vNodeTypeList[in_NodeType.m_iID] = &in_NodeType;
      m_NodeTypeNameMap[in_NodeType.m_sName] = in_NodeType.m_iID;
   }

   bool GNodeTreeReader::UnregisterNodeType(UINT32 in_iNodeTypeID)
   {
      if (in_iNodeTypeID >= m_vNodeTypeList.size())
         return false;

      vector<const GNodeTypeDesc*>::iterator l_It = m_vNodeTypeList.begin() + in_iNodeTypeID;
      if (!*l_It)
         return false;

      m_NodeTypeNameMap.erase((*l_It)->m_sName);
      // BUG: Erasing a slot shifts later IDs without updating the name map.
      m_vNodeTypeList.erase(l_It);
      return true;
   }

   bool GNodeTreeReader::UnregisterNodeType(const GString& in_sNodeTypeName)
   {
      stdext::hash_map<GString, UINT32>::iterator l_It = m_NodeTypeNameMap.find(in_sNodeTypeName);
      if (l_It == m_NodeTypeNameMap.end())
         return false;
      m_vNodeTypeList.erase(m_vNodeTypeList.begin() + l_It->second);
      m_NodeTypeNameMap.erase(l_It);
      return true;
   }

   void GNodeTreeReader::UnregisterAllNodeTypes()
   {
      m_NodeTypeNameMap.clear();
      m_vNodeTypeList.clear();
   }

   const GNodeTypeDesc* GNodeTreeReader::NodeType(const GString& in_sNodeTypeName)
   {
      stdext::hash_map<GString, UINT32>::iterator l_It = m_NodeTypeNameMap.find(in_sNodeTypeName);
      return l_It == m_NodeTypeNameMap.end() ? NULL : m_vNodeTypeList[l_It->second];
   }

   const GNodeTypeDesc* GNodeTreeReader::NodeType(UINT32 in_iNodeTypeID)
   {
      if (in_iNodeTypeID >= m_vNodeTypeList.size())
         return NULL;

      return m_vNodeTypeList[in_iNodeTypeID];
   }

   GNodeFileHeader& GNodeTreeReader::FileHeader()
   {
      return m_Header;
   }

   bool GNodeTreeReader::ReadNodeRecursively(GFile& in_File, GTreeNode<GNode>* in_pTreeNode)
   {
      bool l_bSuccess = true;
      UINT32 l_iAvail = 1;
      do
      {
         if (!l_iAvail)
            break;
         l_bSuccess = m_pReader->ReadNextNode(l_iAvail);
         if (!l_bSuccess)
            break;
         if (l_iAvail)
         {
            in_pTreeNode->AddChild(GNode());
            l_bSuccess = m_pReader->ReadNode(&in_pTreeNode->LastChild()->Data());
            if (l_bSuccess)
               l_bSuccess = ReadNodeRecursively(in_File, in_pTreeNode->LastChild());
         }
      }
      while (l_bSuccess);
      return l_bSuccess;
   }

   bool GNodeTreeReader::CreateNodeTree(GFile& in_File, GTree<GNode>& out_NodeTree)
   {
      if (!in_File.Open())
         return false;

      bool l_bSuccess = false;
      if (in_File.Read(&m_Header, sizeof(m_Header)) == sizeof(m_Header))
      {
         if (m_Header.IsEncodingEqual("txt_"))
            m_pReader = &m_DefaultASCIIReader;
         else if (m_Header.IsEncodingEqual("bin_"))
            m_pReader = &m_DefaultBinaryReader;

         NotifyObserver(c_iHeaderRead);
         if (m_pReader)
         {
            m_bReading = true;
            m_pReader->m_pTreeReader = this;
            m_pReader->m_pFile = &in_File;
            l_bSuccess = m_pReader->BeginRead();
            if (l_bSuccess)
            {
               l_bSuccess = ReadNodeRecursively(in_File, out_NodeTree.Root());
               if (l_bSuccess)
                  m_pReader->EndRead();
            }
            m_bReading = false;
            m_pReader = NULL;
         }
      }
      in_File.Close();
      return l_bSuccess;
   }
}
