#include "golem_pch.hpp"
#include "golem_xml.h"
#include "mod_info.h"

static_assert(sizeof(SDK::GMod) == 0x88, "SDK::GMod x86 layout");
static_assert(sizeof(GModInfo) == 0x9C, "GModInfo x86 layout");

GModInfo::GModInfo()
   : m_bValid(false)
{
   memset(&m_Signature, 0, sizeof(m_Signature));
}

GModInfo::~GModInfo()
{
}

const SDK::GMod& GModInfo::Mod() const
{
   return m_Mod;
}

const GMD5Signature& GModInfo::Signature() const
{
   return m_Signature;
}

INT32 GModInfo::Read(const GString& in_sPath)
{
   GString l_sPath(in_sPath);
   if(!l_sPath.empty())
   {
      const wchar_t l_cLast = l_sPath[l_sPath.size() - 1];
      if(l_cLast != L'\\' && l_cLast != L'/')
         l_sPath += L"/";
   }

   m_bValid = false;
   const INT32 l_iResult = ReadMetadata(l_sPath, m_Mod);
   if(l_iResult == 0)
   {
      m_bValid = true;
      ComputeSignature(in_sPath);
   }
   else
   {
      memset(&m_Signature, 0, sizeof(m_Signature));
   }
   return l_iResult;
}

INT32 GModInfo::ReadMetadata(const GString& in_sPath, SDK::GMod& out_Mod)
{
   GXMLParser l_Parser;
   CXML_Util l_XML;
   // BUG: Each metadata read leaves the returned XML tree allocated.
   GTree<GXMLNode>* l_pTree = l_Parser.Parse(in_sPath + L"ModInfo.xml");
   if(!l_pTree)
      return 2;

   out_Mod.m_sPath = in_sPath;
   if(!l_XML.Get_XML_Node_Value(l_pTree->Root(), L"Name", out_Mod.m_sName))
      return 3;
   if(!l_XML.Get_XML_Node_Value(l_pTree->Root(), L"Id", out_Mod.m_sID))
      return 3;
   if(!l_XML.Get_XML_Node_Value(l_pTree->Root(), L"Version", out_Mod.m_sVersion))
      return 3;

   GString l_sParent;
   if(l_XML.Get_XML_Node_Value(l_pTree->Root(), L"ParentMod", l_sParent))
   {
      SDK::GMod* l_pParent = new SDK::GMod;
      l_pParent->m_sPath = l_sParent;
      const INT32 l_iParentResult = ReadMetadata(in_sPath + L"../" + l_sParent + L"/", *l_pParent);
      if(l_iParentResult == 0)
      {
         out_Mod.m_pParentMod = l_pParent;
      }
      else
      {
         delete l_pParent;
         out_Mod.m_pParentMod = NULL;
      }
   }
   else
   {
      out_Mod.m_pParentMod = NULL;
   }

   size_t l_iPos = 0;
   out_Mod.m_iVersionMajor = 0;
   while(l_iPos < out_Mod.m_sVersion.size() && out_Mod.m_sVersion[l_iPos] != L'.')
   {
      out_Mod.m_iVersionMajor *= 10;
      out_Mod.m_iVersionMajor += (UINT8)(out_Mod.m_sVersion[l_iPos++] - L'0');
   }

   ++l_iPos;
   out_Mod.m_iVersionMinor = 0;
   while(l_iPos < out_Mod.m_sVersion.size() && out_Mod.m_sVersion[l_iPos] != L'.')
   {
      out_Mod.m_iVersionMinor *= 10;
      out_Mod.m_iVersionMinor += (UINT8)(out_Mod.m_sVersion[l_iPos++] - L'0');
   }

   ++l_iPos;
   out_Mod.m_iVersionRevision = 0;
   while(l_iPos < out_Mod.m_sVersion.size() && out_Mod.m_sVersion[l_iPos] != L'.')
   {
      out_Mod.m_iVersionRevision *= 10;
      out_Mod.m_iVersionRevision += (UINT8)(out_Mod.m_sVersion[l_iPos++] - L'0');
   }

   GString l_sSignature;
   bool l_bValid = false;
   if(l_XML.Get_XML_Node_Value(l_pTree->Root(), L"Signature", l_sSignature) && l_sSignature.size() == 32)
   {
      // Recursive reads clear the current mod's signature and write to the output mod.
      l_bValid = true;
      memset(&m_Mod.m_Signature, 0, sizeof(m_Mod.m_Signature));
      for(size_t i = 0; i < 32; ++i)
      {
         if(!l_bValid)
            break;

         const wint_t l_iCharacter = towlower(l_sSignature[i]);
         UINT8 l_iNibble = 0;
         if(l_iCharacter >= L'0' && l_iCharacter <= L'9')
            l_iNibble = (UINT8)(l_iCharacter - L'0');
         else if(l_iCharacter >= L'a' && l_iCharacter <= L'f')
            l_iNibble = (UINT8)(l_iCharacter - L'a' + 10);
         else
            l_bValid = false;

         if(l_bValid)
         {
            if((i & 1) == 0)
               l_iNibble <<= 4;
            out_Mod.m_Signature.m_iElements[i >> 1] |= l_iNibble;
         }
      }
   }
   if(!l_bValid)
      memset(&m_Mod.m_Signature, 0, sizeof(m_Mod.m_Signature));
   return 0;
}

void GModInfo::CollectModFiles(const GString& in_sPattern, GModFileMap& out_Files)
{
   WIN32_FIND_DATA l_FileData;
   HANDLE l_hFind = FindFirstFile(in_sPattern.c_str(), &l_FileData);
   if(l_hFind == INVALID_HANDLE_VALUE)
      return;

   do
   {
      if((l_FileData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
         out_Files.insert(make_pair(GString(l_FileData.cFileName), l_FileData.nFileSizeLow));
   }
   while(FindNextFile(l_hFind, &l_FileData));
   FindClose(l_hFind);
}

void GModInfo::ComputeSignature(const GString& in_sPath)
{
   GModFileMap l_Files;
   CollectModFiles(in_sPath + L"/*.glm", l_Files);
   CollectModFiles(in_sPath + L"/*.exe", l_Files);
   CollectModFiles(in_sPath + L"/*.dll", l_Files);

   vector<const GString*> l_Strings;
   const GString* l_pString = &m_Mod.m_sName;
   l_Strings.push_back(l_pString);
   l_pString = &m_Mod.m_sID;
   l_Strings.push_back(l_pString);
   const GString l_sMajor((INT32)m_Mod.m_iVersionMajor);
   const GString l_sMinor((INT32)m_Mod.m_iVersionMinor);
   l_pString = &l_sMajor;
   l_Strings.push_back(l_pString);
   l_pString = &l_sMinor;
   l_Strings.push_back(l_pString);
   if(m_Mod.m_pParentMod)
   {
      l_pString = &m_Mod.m_pParentMod->m_sName;
      l_Strings.push_back(l_pString);
   }

   size_t l_iSize = 0;
   for(GModFileMap::const_iterator l_It = l_Files.begin(); l_It != l_Files.end(); ++l_It)
   {
      l_iSize += sizeof(UINT32) + min(l_It->second, 128u);
      l_pString = &l_It->first;
      l_Strings.push_back(l_pString);
   }

   for(vector<const GString*>::const_iterator l_It = l_Strings.begin(); l_It != l_Strings.end(); ++l_It)
      l_iSize += (*l_It)->size() * sizeof(wchar_t);

   // The digest covers all UTF-16 strings, followed by each file size and sample.
   char* l_pBuffer = new char[l_iSize];
   char* l_pData = l_pBuffer;
   for(vector<const GString*>::const_iterator l_It = l_Strings.begin(); l_It != l_Strings.end(); ++l_It)
   {
      memcpy(l_pData, (*l_It)->c_str(), (*l_It)->size() * sizeof(wchar_t));
      l_pData += (*l_It)->size() * sizeof(wchar_t);
   }

   for(GModFileMap::const_iterator l_It = l_Files.begin(); l_It != l_Files.end(); ++l_It)
   {
      memcpy(l_pData, &l_It->second, sizeof(UINT32));
      l_pData += sizeof(UINT32);
      FILE* l_pStream = fopen(string(in_sPath + L"/" + l_It->first).c_str(), "rb");
      if(l_pStream)
      {
         if(fread(l_pData, min(l_It->second, 128u), 1, l_pStream) != 1)
            memset(l_pData, 0, min(l_It->second, 128u));
         fclose(l_pStream);
      }
      else
      {
         memset(l_pData, 0, min(l_It->second, 128u));
      }
      l_pData += min(l_It->second, 128u);
   }

   m_MD5.GenerateSignature(l_pBuffer, (UINT32)l_iSize, &m_Signature);
}
