#include "golem_pch.hpp"

namespace Hector
{
   namespace IndexedData
   {
      GWriter::GWriter()
      {
         m_iNextID = 1000;
      }

      GWriter::~GWriter()
      {
      }

      INT32 GWriter::AddData(const void* in_pBuffer, const INT32 in_iBufferSize)
      {
         GSPtrInt8 l_Buf(new INT8[in_iBufferSize]);
         memcpy(l_Buf.get(), in_pBuffer, in_iBufferSize);

         GData l_Data;
         l_Data.m_iId = m_iNextID++;
         l_Data.m_Buffer = l_Buf;
         l_Data.m_iSize = in_iBufferSize;
         m_Data.push_back(l_Data);
         return l_Data.m_iId;
      }

      void GWriter::NextId(INT32 in_iNextId)
      {
         m_iNextID = in_iNextId;
      }

      bool GWriter::Write(const GString& in_sFilename)
      {
         const string l_string = string(in_sFilename);
         FILE* l_pFile = fopen(l_string.c_str(), "wb");
         if(!l_pFile)
            return false;

         INT32 l_iNbIndex = static_cast<INT32>(m_Data.size());
         fwrite(&l_iNbIndex, 1, sizeof(l_iNbIndex), l_pFile);

         INT32 l_iDataOffset = sizeof(INT32) * (1 + 3 * m_Data.size());
         for(INT32 i = 0; i < static_cast<INT32>(m_Data.size()); ++i)
         {
            INT32 l_iId = m_Data[i].m_iId;
            INT32 l_iOffset = l_iDataOffset;
            INT32 l_iSize = m_Data[i].m_iSize;
            fwrite(&l_iId, 1, sizeof(l_iId), l_pFile);
            fwrite(&l_iOffset, 1, sizeof(l_iOffset), l_pFile);
            fwrite(&l_iSize, 1, sizeof(l_iSize), l_pFile);
            l_iDataOffset += l_iSize;
         }

         for(INT32 i = 0; i < static_cast<INT32>(m_Data.size()); ++i)
            fwrite(m_Data[i].m_Buffer.get(), 1, m_Data[i].m_iSize, l_pFile);

         fclose(l_pFile);
         return true;
      }

      GReader::GReader()
      {
         m_pFile = NULL;
      }

      GReader::~GReader()
      {
      }

      bool GReader::Open(const GString& in_sFilename)
      {
         if(m_pFile)
            return false;

         const string l_string = string(in_sFilename);
         m_pFile = fopen(l_string.c_str(), "rb");
         if(!m_pFile)
            return false;

         fseek(m_pFile, 0, SEEK_SET);
         INT32 l_iNbIndex;
         fread(&l_iNbIndex, 1, sizeof(l_iNbIndex), m_pFile);
         if(l_iNbIndex < 0)
            return false;

         for(INT32 i = 0; i < l_iNbIndex; ++i)
         {
            GIndex_Entry entry;
            fread(&entry.m_iId, 1, sizeof(entry.m_iId), m_pFile);
            fread(&entry.m_iOffset, 1, sizeof(entry.m_iOffset), m_pFile);
            fread(&entry.m_iSize, 1, sizeof(entry.m_iSize), m_pFile);
            m_Index[entry.m_iId] = entry;
         }
         return true;
      }

      bool GReader::Close()
      {
         // BUG: Close leaves m_pFile set, so a subsequent Open fails.
         if(fclose(m_pFile))
            return false;
         return true;
      }

      bool GReader::Data(INT32 in_iIndex, void* out_pBuffer, INT32 in_iBufferSize,
                         INT32& out_iBufferSize)
      {
         if(!m_pFile)
            return false;

         stdext::hash_map<INT32, GIndex_Entry>::iterator l_It = m_Index.find(in_iIndex);
         if(l_It == m_Index.end())
            return false;

         if(in_iBufferSize < l_It->second.m_iSize)
         {
            out_iBufferSize = -1;
            return false;
         }

         fseek(m_pFile, l_It->second.m_iOffset, SEEK_SET);
         fread(out_pBuffer, 1, l_It->second.m_iSize, m_pFile);
         out_iBufferSize = l_It->second.m_iSize;
         return true;
      }

      INT32 GReader::Get_Size(INT32 in_iIndex)
      {
         stdext::hash_map<INT32, GIndex_Entry>::iterator l_It = m_Index.find(in_iIndex);
         return l_It == m_Index.end() ? -1 : l_It->second.m_iSize;
      }

      vector<INT32> GReader::Indexes()
      {
         vector<INT32> l_Indexes;
         l_Indexes.resize(m_Index.size());
         UINT32 l_iIndex = 0;
         for(stdext::hash_map<INT32, GIndex_Entry>::iterator l_It = m_Index.begin();
             l_It != m_Index.end(); l_It++)
         {
            l_Indexes[l_iIndex++] = l_It->first;
         }
         return l_Indexes;
      }
   }
}
