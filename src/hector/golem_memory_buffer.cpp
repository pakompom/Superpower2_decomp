#include "golem_pch.hpp"

namespace Hector
{
   GMemoryBuffer::GMemoryBuffer()
      : m_Buffer(NULL), m_BufferSize(0), m_PageSize(512)
   {
   }

   GMemoryBuffer::~GMemoryBuffer()
   {
      if(m_Buffer)
         HeapFree(GetProcessHeap(), 0, m_Buffer);
   }

   UINT8* GMemoryBuffer::Buffer()
   {
      return m_Buffer;
   }

   bool GMemoryBuffer::Set_Size(UINT32 pSize)
   {
      if(!m_Buffer)
         m_Buffer = static_cast<UINT8*>(HeapAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, pSize));
      else
         m_Buffer = static_cast<UINT8*>(HeapReAlloc(GetProcessHeap(), HEAP_ZERO_MEMORY, m_Buffer, pSize));
      m_BufferSize = pSize;
      return true;
   }

   bool GMemoryBuffer::Allocate(UINT32 pSize)
   {
      return pSize <= m_BufferSize || Set_Size(pSize);
   }

   bool GMemoryBuffer::Data(void* pData, UINT32 pSize)
   {
      Allocate(pSize);
      Memory::Copy(m_Buffer, (UINT8*)pData, pSize);
      return true;
   }

   bool GMemoryBuffer::CopyTo(void* pDest, UINT32 pSize)
   {
      if(!m_Buffer || !pDest)
         return false;
      if(pSize == 0)
         Memory::Copy((UINT8*)pDest, m_Buffer, m_BufferSize);
      else
      {
         if(pSize > m_BufferSize)
            pSize = m_BufferSize;
         Memory::Copy((UINT8*)pDest, m_Buffer, pSize);
      }
      return true;
   }

   bool GMemoryBuffer::Clear()
   {
      if(m_Buffer)
      {
         HeapFree(GetProcessHeap(), 0, m_Buffer);
         m_Buffer = NULL;
      }
      return true;
   }

   UINT32 GMemoryBuffer::Size()
   {
      return m_BufferSize;
   }
}
