#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   GStringTable::GStringTable()
   {
      m_bInitialized = false;
      m_iBufferSize = 0;
      m_pBuffer = NULL;
   }

   GStringTable::~GStringTable()
   {
   }

   bool GStringTable::Open(const GFile& in_File)
   {
      if(m_bInitialized)
         return false;

      m_File = in_File;
      GString l_sPath;
      if(!m_File.Extract(l_sPath))
         return false;

      m_bInitialized = m_DataReader.Open(l_sPath);
      return m_bInitialized;
   }

   bool GStringTable::Close()
   {
      SAFE_DELETE_ARRAY(m_pBuffer);
      m_pBuffer = NULL;
      if(m_File.Unextract() && m_DataReader.Close())
         m_bInitialized = false;
      return !m_bInitialized;
   }

   bool GStringTable::Get_String(INT32 in_iID, GString& out_sString)
   {
      const INT32 l_iSize = m_DataReader.Get_Size(in_iID);
      if(l_iSize == -1)
      {
         const GString l_sEmpty(L"");
         out_sString = l_sEmpty;
         return false;
      }

      if(l_iSize > m_iBufferSize)
      {
         SAFE_DELETE_ARRAY(m_pBuffer);
         m_iBufferSize = l_iSize;
         m_pBuffer = new INT8[l_iSize + sizeof(wchar_t)];
         m_pBuffer[l_iSize] = 0;
         m_pBuffer[l_iSize + 1] = 0;
      }

      INT32 l_iBufferSize;
      m_DataReader.Data(in_iID, m_pBuffer, m_iBufferSize, l_iBufferSize);
      m_pBuffer[l_iSize] = 0;
      m_pBuffer[l_iSize + 1] = 0;
      out_sString = GString(reinterpret_cast<const wchar_t*>(m_pBuffer));
      return true;
   }
}
