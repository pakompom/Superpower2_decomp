#include "golem_pch.hpp"
#include "golem_xml.h"

GXMLWriter::GXMLWriter()
{
}

GXMLWriter::~GXMLWriter()
{
}

bool GXMLWriter::write(const GString& filename, GTreeNode<GXMLNode>* nodePtr)
{
   if(!nodePtr)
      return false;

   string l_String = filename;
   m_pFilePtr = fopen(l_String.c_str(), "wb+");
   if(!m_pFilePtr)
      return false;

   fputwc(0xFEFF, m_pFilePtr);
   writeNode(nodePtr);
   fclose(m_pFilePtr);
   return true;
}

void GXMLWriter::writeNode(GTreeNode<GXMLNode>* nodePtr)
{
   const GXMLNode& XMLNode = nodePtr->Data();

   fputwc(L'<', m_pFilePtr);
   fwrite(XMLNode.m_sName.c_str(), sizeof(wchar_t), XMLNode.m_sName.size(), m_pFilePtr);

   UINT32 i;
   if(XMLNode.m_attributeList.size() > 0)
   {
      for(i = 0; i < XMLNode.m_attributeList.size(); ++i)
      {
         fputwc(L' ', m_pFilePtr);
         fwrite(XMLNode.m_attributeList[i].m_sName.c_str(),
                sizeof(wchar_t), XMLNode.m_attributeList[i].m_sName.size(), m_pFilePtr);
         fputws(L"=\"", m_pFilePtr);
         fwrite(XMLNode.m_attributeList[i].m_value.c_str(),
                sizeof(wchar_t), XMLNode.m_attributeList[i].m_value.size(), m_pFilePtr);
         fputwc(L'"', m_pFilePtr);
      }
   }

   fputwc(L'>', m_pFilePtr);
   fwrite(XMLNode.m_value.c_str(), sizeof(wchar_t), XMLNode.m_value.size(), m_pFilePtr);

   for(i = 0; i < nodePtr->NbChilds(); ++i)
      writeNode(nodePtr->Child(i));

   fputws(L"</", m_pFilePtr);
   fwrite(XMLNode.m_sName.c_str(), sizeof(wchar_t), XMLNode.m_sName.size(), m_pFilePtr);
   fputws(L">\r\n", m_pFilePtr);
}
