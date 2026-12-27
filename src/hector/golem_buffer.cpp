#include "golem_pch.hpp"

namespace Hector
{
   GIOBuffer::GIOBuffer(int in_iChunkSize)
      : CHUNK_SIZE(in_iChunkSize), m_bModified(true),
        m_pCurrentChunk(new INT8[CHUNK_SIZE]),
        m_iCurrentWriteOffset(0), m_iCurrentReadOffset(0), m_iSize(0)
   {
      m_Data.push_back(m_pCurrentChunk);
   }

   GIOBuffer::GIOBuffer(const GIOBuffer& in_Buffer)
      : CHUNK_SIZE(in_Buffer.CHUNK_SIZE)
   {
      *this = in_Buffer;
   }

   GIOBuffer::~GIOBuffer()
   {
      Clear();
   }

   GIOBuffer& GIOBuffer::operator=(const GIOBuffer& in_Buffer)
   {
      Clear();
      m_iSize = in_Buffer.m_iSize;
      m_pCurrentChunk = NULL;
      m_iCurrentWriteOffset = in_Buffer.m_iCurrentWriteOffset;
      m_iCurrentReadOffset = in_Buffer.m_iCurrentReadOffset;
      m_Returned = in_Buffer.m_Returned;
      m_bModified = in_Buffer.m_bModified;

      for(list<INT8*>::const_iterator l_It = in_Buffer.m_Data.begin();
          l_It != in_Buffer.m_Data.end(); ++l_It)
      {
         m_pCurrentChunk = new INT8[CHUNK_SIZE];
         memcpy(m_pCurrentChunk, *l_It, m_iCurrentReadOffset + m_iSize);
         m_Data.push_back(m_pCurrentChunk);
      }
      return *this;
   }

   void GIOBuffer::Clear()
   {
      m_bModified = true;
      m_Returned = GSmartPtr<INT8>();
      for(list<INT8*>::iterator l_It = m_Data.begin(); l_It != m_Data.end(); ++l_It)
         delete *l_It;
      m_Data.clear();
      m_iSize = 0;
      m_pCurrentChunk = NULL;
      m_iCurrentWriteOffset = 0;
   }

   UINT32 GIOBuffer::Size() const
   {
      return m_iSize;
   }

   GSmartPtr<INT8> GIOBuffer::Data() const
   {
      if(!m_bModified)
         return m_Returned;

      INT8* l_pData = new INT8[m_iSize];
      UINT32 l_iOffset = 0;
      for(list<INT8*>::const_iterator l_It = m_Data.begin(); l_It != m_Data.end(); ++l_It)
      {
         if(m_iSize - l_iOffset < CHUNK_SIZE)
            memcpy(l_pData + l_iOffset, *l_It, m_iSize - l_iOffset);
         else
         {
            memcpy(l_pData + l_iOffset, *l_It, CHUNK_SIZE);
            l_iOffset += CHUNK_SIZE;
         }
      }

      m_Returned = GSmartPtr<INT8>(l_pData);
      m_bModified = false;
      return m_Returned;
   }

   GIOBuffer& GIOBuffer::Push(const INT8* in_pData, UINT32 in_iSize)
   {
      m_iSize += in_iSize;
      while(in_iSize)
      {
         if(m_iCurrentWriteOffset + in_iSize > CHUNK_SIZE)
         {
            if(in_pData)
               memcpy(m_pCurrentChunk + m_iCurrentWriteOffset, in_pData, CHUNK_SIZE - m_iCurrentWriteOffset);
            else
               memset(m_pCurrentChunk + m_iCurrentWriteOffset, 0, CHUNK_SIZE - m_iCurrentWriteOffset);
            in_iSize -= CHUNK_SIZE - m_iCurrentWriteOffset;
            in_pData += CHUNK_SIZE - m_iCurrentWriteOffset;
            m_pCurrentChunk = new INT8[CHUNK_SIZE];
            m_iCurrentWriteOffset = 0;
            m_Data.push_back(m_pCurrentChunk);
         }
         else
         {
            if(in_pData)
               memcpy(m_pCurrentChunk + m_iCurrentWriteOffset, in_pData, in_iSize);
            else
               memset(m_pCurrentChunk + m_iCurrentWriteOffset, 0, in_iSize);
            m_iCurrentWriteOffset += in_iSize;
            in_iSize = 0;
         }
      }
      m_bModified = true;
      return *this;
   }

   GIOBuffer& GIOBuffer::Pop(INT8* out_pData, UINT32 in_iSize)
   {
      if(m_Data.size() == 1 &&
         static_cast<INT32>(m_iCurrentReadOffset + in_iSize) > m_iCurrentWriteOffset)
         return *this;

      INT8* l_pActualPos = out_pData;
      UINT32 l_iSize = in_iSize;
      while(l_iSize)
      {
         UINT32 l_iCopy;
         if(l_iSize > CHUNK_SIZE - m_iCurrentReadOffset)
            l_iCopy = CHUNK_SIZE - m_iCurrentReadOffset;
         else
            l_iCopy = l_iSize;
         memcpy(l_pActualPos, *m_Data.begin() + m_iCurrentReadOffset, l_iCopy);
         m_iCurrentReadOffset += l_iCopy;
         l_pActualPos += l_iCopy;
         if(static_cast<UINT32>(m_iCurrentReadOffset) == CHUNK_SIZE)
         {
            SAFE_DELETE_ARRAY(*m_Data.begin());
            m_Data.erase(m_Data.begin());
            m_iCurrentReadOffset = 0;
         }
         m_iSize -= l_iCopy;
         l_iSize -= l_iCopy;
      }
      return *this;
   }

   void GIOBuffer::Peek(INT8* out_pData, UINT32 in_iSize)
   {
      INT32 l_iReadOffset = m_iCurrentReadOffset;
      if(m_Data.size() == 1 &&
         static_cast<INT32>(l_iReadOffset + in_iSize) > m_iCurrentWriteOffset)
         return;

      list<INT8*>::iterator l_It = m_Data.begin();
      INT8* l_pActualPos = out_pData;
      UINT32 l_iSize = in_iSize;
      while(l_iSize)
      {
         // BUG: The original uses the member offset even after advancing to the next chunk.
         UINT32 l_iCopy = l_iSize;
         if(l_iCopy > CHUNK_SIZE - m_iCurrentReadOffset)
            l_iCopy = CHUNK_SIZE - m_iCurrentReadOffset;
         memcpy(l_pActualPos, *l_It + l_iReadOffset, l_iCopy);
         l_pActualPos += l_iCopy;
         l_iReadOffset += l_iCopy;
         if(static_cast<UINT32>(l_iReadOffset) == CHUNK_SIZE)
         {
            l_It++;
            l_iReadOffset = 0;
         }
         l_iSize -= l_iCopy;
      }
   }

   GIOBuffer& GIOBuffer::operator<<(const GString& in_sString)
   {
      UINT32 l_iLength = static_cast<UINT32>(in_sString.size());
      const wchar_t* l_pString = in_sString.c_str();
      Push(reinterpret_cast<const INT8*>(&l_iLength), sizeof(l_iLength));
      return Push(reinterpret_cast<const INT8*>(l_pString), l_iLength * sizeof(wchar_t));
   }

   GIOBuffer& GIOBuffer::operator<<(const GSString& in_sString)
   {
      UINT32 l_iLength = static_cast<UINT32>(in_sString.size());
      const char* l_pString = in_sString.c_str();
      Push(reinterpret_cast<const INT8*>(&l_iLength), sizeof(l_iLength));
      return Push(reinterpret_cast<const INT8*>(l_pString), l_iLength);
   }

   GIOBuffer& GIOBuffer::operator<<(const GDateTime& in_Rsh)
   {
      INT64 srd = in_Rsh.Serialize();
      return Push((INT8*)&srd, sizeof(srd));
   }

   GIOBuffer& GIOBuffer::operator<<(const GTimeSpan& in_Rsh)
   {
      INT64 srd = in_Rsh.Serialize();
      return Push((INT8*)&srd, sizeof(srd));
   }

   GIOBuffer& GIOBuffer::operator<<(const GIOBuffer& in_Buffer)
   {
      return Push(in_Buffer.Data().get(), in_Buffer.Size());
   }

   GIOBuffer& GIOBuffer::operator>>(GString& out_sString)
   {
      UINT32 l_iLength;
      Pop((INT8*)&l_iLength, sizeof(l_iLength));
      wchar_t* l_pString = new wchar_t[l_iLength + 1];
      GIOBuffer& l_Buffer = Pop(reinterpret_cast<INT8*>(l_pString), l_iLength * sizeof(wchar_t));
      l_pString[l_iLength] = 0;
      out_sString = l_pString;
      delete l_pString;
      return l_Buffer;
   }

   GIOBuffer& GIOBuffer::operator>>(GSString& out_sString)
   {
      UINT32 l_iLength;
      Pop((INT8*)&l_iLength, sizeof(l_iLength));
      char* l_pString = new char[l_iLength + 1];
      GIOBuffer& l_Buffer = Pop(reinterpret_cast<INT8*>(l_pString), l_iLength);
      l_pString[l_iLength] = 0;
      out_sString = l_pString;
      delete l_pString;
      return l_Buffer;
   }

   GIOBuffer& GIOBuffer::operator>>(GDateTime& in_Rsh)
   {
      INT64 srd;
      GIOBuffer& l_Buffer = Pop((INT8*)&srd, sizeof(srd));
      in_Rsh = GDateTime(srd);
      return l_Buffer;
   }

   GIOBuffer& GIOBuffer::operator>>(GTimeSpan& in_Rsh)
   {
      INT64 srd;
      GIOBuffer& l_Buffer = Pop((INT8*)&srd, sizeof(srd));
      in_Rsh = GTimeSpan(srd);
      return l_Buffer;
   }

   GIBuffer::GIBuffer(int in_iChunkSize)
      : CHUNK_SIZE(in_iChunkSize), m_bModified(true), m_pCurrentChunk(new INT8[CHUNK_SIZE]),
        m_pCurrentChunkoffset(0), m_iSize(0)
   {
      m_Data.push_back(m_pCurrentChunk);
   }

   GIBuffer::GIBuffer(const GIBuffer& in_Buffer)
      : CHUNK_SIZE(in_Buffer.CHUNK_SIZE), m_bModified(true),
        m_pCurrentChunk(new INT8[CHUNK_SIZE]), m_pCurrentChunkoffset(0), m_iSize(0)
   {
      *this << in_Buffer;
   }

   GIBuffer::~GIBuffer()
   {
      Clear();
   }

   GIBuffer& GIBuffer::operator=(const GIBuffer& in_Buffer)
   {
      Clear();
      m_pCurrentChunk = new INT8[CHUNK_SIZE];
      m_Data.push_back(m_pCurrentChunk);
      return *this << in_Buffer;
   }

   void GIBuffer::Clear()
   {
      m_bModified = true;
      m_Returned = GSmartPtr<INT8>();
      for(list<INT8*>::iterator l_It = m_Data.begin(); l_It != m_Data.end(); ++l_It)
         delete *l_It;
      m_Data.clear();
      m_iSize = 0;
      m_pCurrentChunk = NULL;
      m_pCurrentChunkoffset = 0;
   }

   UINT32 GIBuffer::Size() const
   {
      return m_iSize;
   }

   GSmartPtr<INT8> GIBuffer::Data() const
   {
      if(!m_bModified)
         return m_Returned;

      INT8* l_pData = new INT8[m_iSize];
      UINT32 l_iOffset = 0;
      for(list<INT8*>::const_iterator l_It = m_Data.begin(); l_It != m_Data.end(); ++l_It)
      {
         if(m_iSize - l_iOffset < CHUNK_SIZE)
            memcpy(l_pData + l_iOffset, *l_It, m_iSize - l_iOffset);
         else
         {
            memcpy(l_pData + l_iOffset, *l_It, CHUNK_SIZE);
            l_iOffset += CHUNK_SIZE;
         }
      }

      m_Returned = GSmartPtr<INT8>(l_pData);
      m_bModified = false;
      return m_Returned;
   }

   GIBuffer& GIBuffer::push(const INT8* in_pData, UINT32 in_iSize)
   {
      m_iSize += in_iSize;
      while(in_iSize)
      {
         if(m_pCurrentChunkoffset + in_iSize > CHUNK_SIZE)
         {
            if(in_pData)
               memcpy(m_pCurrentChunk + m_pCurrentChunkoffset, in_pData, CHUNK_SIZE - m_pCurrentChunkoffset);
            else
               memset(m_pCurrentChunk + m_pCurrentChunkoffset, 0, CHUNK_SIZE - m_pCurrentChunkoffset);
            in_iSize -= CHUNK_SIZE - m_pCurrentChunkoffset;
            in_pData += CHUNK_SIZE - m_pCurrentChunkoffset;
            m_pCurrentChunk = new INT8[CHUNK_SIZE];
            m_pCurrentChunkoffset = 0;
            m_Data.push_back(m_pCurrentChunk);
         }
         else
         {
            if(in_pData)
               memcpy(m_pCurrentChunk + m_pCurrentChunkoffset, in_pData, in_iSize);
            else
               memset(m_pCurrentChunk + m_pCurrentChunkoffset, 0, in_iSize);
            m_pCurrentChunkoffset += in_iSize;
            in_iSize = 0;
         }
      }
      m_bModified = true;
      return *this;
   }

   GIBuffer& GIBuffer::operator<<(const GString& in_sString)
   {
      UINT32 l_iLength = static_cast<UINT32>(in_sString.size());
      const wchar_t* l_pString = in_sString.c_str();
      push(reinterpret_cast<const INT8*>(&l_iLength), sizeof(l_iLength));
      return push(reinterpret_cast<const INT8*>(l_pString), l_iLength * sizeof(wchar_t));
   }

   GIBuffer& GIBuffer::operator<<(const GSString& in_sString)
   {
      UINT32 l_iLength = static_cast<UINT32>(in_sString.size());
      const char* l_pString = in_sString.c_str();
      push(reinterpret_cast<const INT8*>(&l_iLength), sizeof(l_iLength));
      return push(reinterpret_cast<const INT8*>(l_pString), l_iLength);
   }

   GIBuffer& GIBuffer::operator<<(const GDateTime& in_Rsh)
   {
      INT64 srd = in_Rsh.Serialize();
      return push((INT8*)&srd, sizeof(srd));
   }

   GIBuffer& GIBuffer::operator<<(const GTimeSpan& in_Rsh)
   {
      INT64 srd = in_Rsh.Serialize();
      return push((INT8*)&srd, sizeof(srd));
   }

   GIBuffer& GIBuffer::operator<<(const GIBuffer& in_Buffer)
   {
      return push(in_Buffer.Data().get(), in_Buffer.Size());
   }

   GIBuffer& GIBuffer::operator<<(const GSerializable& in_Object)
   {
      in_Object.Serialize(*this);
      return *this;
   }

   GIBuffer& GIBuffer::operator<<=(UINT32 in_iSize)
   {
      return push(NULL, in_iSize);
   }

   GOBuffer::GOBuffer(GSmartPtr<INT8> in_Data, UINT32 in_iSize)
      : m_Data(in_Data), m_pdata(in_Data.get()), m_position(0), m_iSize(in_iSize)
   {
   }

   GOBuffer::GOBuffer(const GOBuffer& in_Buffer)
      : m_Data(in_Buffer.m_Data), m_pdata(in_Buffer.m_pdata),
        m_position(in_Buffer.m_position), m_iSize(in_Buffer.m_iSize)
   {
   }

   GOBuffer::GOBuffer(const GIBuffer& in_Buffer)
      : m_Data(in_Buffer.Data()), m_pdata(m_Data.get()), m_position(0), m_iSize(in_Buffer.Size())
   {
   }

   GOBuffer::~GOBuffer()
   {
   }

   UINT32 GOBuffer::Remaining() const
   {
      return m_iSize - m_position;
   }

   GOBuffer& GOBuffer::pop(INT8* out_pData, UINT32 in_iSize)
   {
      if(out_pData)
         memcpy(out_pData, m_pdata + m_position, in_iSize);
      m_position += in_iSize;
      return *this;
   }

   void GOBuffer::Peek(INT8* out_pData, UINT32 in_iSize)
   {
      memcpy(out_pData, m_pdata + m_position, in_iSize);
   }

   const INT8* GOBuffer::PeekPtr() const
   {
      return m_pdata + m_position;
   }

   GOBuffer& GOBuffer::operator>>(GString& out_sString)
   {
      UINT32 l_iLength;
      pop((INT8*)&l_iLength, sizeof(l_iLength));
      wchar_t* l_pString = new wchar_t[l_iLength + 1];
      pop(reinterpret_cast<INT8*>(l_pString), l_iLength * sizeof(wchar_t));
      l_pString[l_iLength] = 0;
      out_sString = l_pString;
      delete l_pString;
      return *this;
   }

   GOBuffer& GOBuffer::operator>>(GSString& out_sString)
   {
      UINT32 l_iLength;
      pop((INT8*)&l_iLength, sizeof(l_iLength));
      char* l_pString = new char[l_iLength + 1];
      pop(reinterpret_cast<INT8*>(l_pString), l_iLength);
      l_pString[l_iLength] = 0;
      out_sString = l_pString;
      delete l_pString;
      return *this;
   }

   GOBuffer& GOBuffer::operator>>(GDateTime& in_Rsh)
   {
      INT64 srd;
      pop((INT8*)&srd, sizeof(srd));
      in_Rsh = GDateTime(srd);
      return *this;
   }

   GOBuffer& GOBuffer::operator>>(GTimeSpan& in_Rsh)
   {
      INT64 srd;
      pop((INT8*)&srd, sizeof(srd));
      in_Rsh = GTimeSpan(srd);
      return *this;
   }

   GOBuffer& GOBuffer::operator>>(GSerializable& out_Object)
   {
      out_Object.Unserialize(*this);
      return *this;
   }

   void GOBuffer::operator>>(GIBuffer& out_Buffer)
   {
      out_Buffer.push(m_pdata + m_position, m_iSize - m_position);
      m_position = m_iSize;
   }

   void GOBuffer::operator>>(GOBuffer& out_Buffer)
   {
      out_Buffer.m_Data = m_Data;
      out_Buffer.m_pdata = m_pdata;
      out_Buffer.m_position = m_position;
      out_Buffer.m_iSize = m_iSize;
      m_position = m_iSize;
   }

   GOBuffer& GOBuffer::operator>>=(UINT32 in_iSize)
   {
      m_position += in_iSize;
      return *this;
   }
}
