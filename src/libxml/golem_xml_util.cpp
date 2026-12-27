#include "golem_pch.hpp"
#include "golem_xml.h"

CXML_Util::CXML_Util()
{
}

CXML_Util::~CXML_Util()
{
}

bool CXML_Util::init()
{
   return true;
}

bool CXML_Util::Print_Tree(const CTreeXMLNode* node)
{
   UINT16 i;
   printf("\n");

   // BUG: The original passes GString objects to printf for %s.
   printf("<%s", node->Data().m_sName);
   INT32 nbAttribute = node->Data().nbAttributes();
   for (i = 0; i < nbAttribute; ++i)
   {
      printf(" %s=\"%s\"", node->Data().m_attributeList[i].m_sName, node->Data().m_attributeList[i].m_value);
   }

   string value = string(node->Data().m_value);
   if (value[0] != '\n')
   {
      for (i = 0; i < 1; ++i)
         printf("    ");
      printf("%s\n", node->Data().m_value);
   }
   printf(">\n");

   for (i = 0; i < node->NbChilds(); ++i)
      Print_TreeChild(node->Child(i), 1);

   printf("</%s>\n", node->Data().m_sName);
   return false;
}

bool CXML_Util::Print_TreeChild(const CTreeXMLNode* ChildNode, INT16 place)
{
   UINT16 i;
   printf("\r");
   for (i = 0; i < place; ++i)
      printf("    ");
   printf("<%s", ChildNode->Data().m_sName);

   INT32 nbAttribute = ChildNode->Data().nbAttributes();
   for (i = 0; i < nbAttribute; ++i)
   {
      printf(" %s=\"%s\"", ChildNode->Data().m_attributeList[i].m_sName, ChildNode->Data().m_attributeList[i].m_value);
   }
   printf(">\n");

   string value = string(ChildNode->Data().m_value);
   if (value[0] != '\n')
   {
      for (i = 0; i < place + 1; ++i)
         printf("    ");
      printf("%s\n", ChildNode->Data().m_value);
   }

   for (i = 0; i < ChildNode->NbChilds(); ++i)
      Print_TreeChild(ChildNode->Child(i), place + 1);

   for (i = 0; i < place; ++i)
      printf("    ");
   printf("</%s>\n", ChildNode->Data().m_sName);
   return false;
}

bool CXML_Util::checkElemName(const GString& elementName, const CTreeXMLNode* ChildNode)
{
   return ChildNode->Data().m_sName == elementName;
}

bool CXML_Util::checkElemValue(const GString& elementValue, const CTreeXMLNode* ChildNode)
{
   return ChildNode->Data().m_value == elementValue;
}

bool CXML_Util::checkAttrList(const vector<GXMLAttribute>* attrVector,
                             const CTreeXMLNode* ChildNode, INT32 nbVectorAttr, INT32 nbNodeAttr)
{
   bool checkAttributeNameOnly = false;
   bool last_attribute_found = true;
   for (INT32 compteur1 = 0; compteur1 < nbVectorAttr; ++compteur1)
   {
      if (!last_attribute_found)
         return false;
      last_attribute_found = false;
      if (attrVector->at(compteur1).m_value != "")
         checkAttributeNameOnly = false;
      else
         checkAttributeNameOnly = true;

      GString searchedAttrName = attrVector->at(compteur1).m_sName;
      GString searchedAttrValue = attrVector->at(compteur1).m_value;
      for (INT32 compteur2 = 0; compteur2 < nbNodeAttr; ++compteur2)
      {
         GString ChildAttrName = ChildNode->Data().m_attributeList[compteur2].m_sName;
         GString ChildAttrValue = ChildNode->Data().m_attributeList[compteur2].m_value;
         if (checkAttributeNameOnly)
         {
            if (ChildAttrName == searchedAttrName)
            {
               last_attribute_found = true;
               compteur2 = nbNodeAttr;
            }
         }
         else if (ChildAttrName == searchedAttrName && ChildAttrValue == searchedAttrValue)
         {
            last_attribute_found = true;
            compteur2 = nbNodeAttr;
         }
      }
   }
   if (last_attribute_found)
      return true;
   else
      return false;
}

bool CXML_Util::compareNode(const CTreeXMLNode* node, const GString& elementName,
                            const GString& elementValue, const vector<GXMLAttribute>* attrVector)
{
   if (!node)
      return false;
   INT32 nbNodeAttr = node->Data().nbAttributes();
   if (attrVector && nbNodeAttr > 0)
   {
      INT32 nbVectorAttr = static_cast<INT32>(attrVector->size());
      if (!elementName.empty() && !elementValue.empty() && nbNodeAttr >= nbVectorAttr &&
          checkElemName(elementName, node) && checkElemValue(elementValue, node) &&
          checkAttrList(attrVector, node, nbVectorAttr, nbNodeAttr) == true)
         return true;
      if (!elementName.empty() && elementValue.empty() && nbNodeAttr >= nbVectorAttr &&
          checkElemName(elementName, node) &&
          checkAttrList(attrVector, node, nbVectorAttr, nbNodeAttr) == true)
         return true;
      if (elementName.empty() && !elementValue.empty() && nbNodeAttr >= nbVectorAttr &&
          checkElemValue(elementValue, node) &&
          checkAttrList(attrVector, node, nbVectorAttr, nbNodeAttr) == true)
         return true;
      if (elementName.empty() && elementValue.empty() && nbNodeAttr >= nbVectorAttr &&
          checkAttrList(attrVector, node, nbVectorAttr, nbNodeAttr) == true)
         return true;
   }
   else
   {
      if (!elementName.empty() && !elementValue.empty() &&
          checkElemName(elementName, node) && checkElemValue(elementValue, node))
         return true;
      if (!elementName.empty() && elementValue.empty() && checkElemName(elementName, node))
         return true;
      if (elementName.empty() && !elementValue.empty() && checkElemValue(elementValue, node))
         return true;
   }
   return false;
}

const CTreeXMLNode* CXML_Util::search1Level(const CTreeXMLNode* node, const GString& elementName,
                                           const GString& elementValue, const vector<GXMLAttribute>* attrVector)
{
   if (compareNode(node, elementName, elementValue, attrVector))
      return node;
   const CTreeXMLNode* ChildNode = NULL;
   for (UINT32 i = 0; i < node->NbChilds(); ++i)
   {
      ChildNode = node->Child(i);
      if (compareNode(ChildNode, elementName, elementValue, attrVector))
         return ChildNode;
      else
         continue;
   }
   return NULL;
}

const CTreeXMLNode* CXML_Util::recursedSearch(const CTreeXMLNode* node, const GString& elementName,
                                             const GString& elementValue, const vector<GXMLAttribute>* attrVector,
                                             INT32 recurseLevel)
{
   const CTreeXMLNode* foundNode = NULL;
   if (recurseLevel == 0)
   {
      foundNode = search1Level(node, elementName, elementValue, attrVector);
      if (foundNode)
         return foundNode;
   }
   if (recurseLevel > 0)
   {
      --recurseLevel;
      const CTreeXMLNode* Child;
      for (UINT32 i = 0; i < node->NbChilds(); ++i)
      {
         Child = node->Child(i);
         foundNode = recursedSearch(Child, elementName, elementValue, attrVector, recurseLevel);
         if (foundNode)
            return foundNode;
      }
   }
   return NULL;
}

const CTreeXMLNode* CXML_Util::Search_Const_Node(const CTreeXMLNode* rootNode, const GString& element_name,
                                               const GString& element_value, const vector<GXMLAttribute>* attrVector,
                                               INT32 maxLevelsearch)
{
   const CTreeXMLNode* resultNode = NULL;
   if (attrVector)
   {
      const INT32 nbVectorAttr = static_cast<INT32>(attrVector->size());
      for (INT32 compteur = 0; compteur < nbVectorAttr; ++compteur)
      {
         if (attrVector->at(compteur).m_sName == "")
            return NULL;
      }
   }
   for (INT32 i = 0; i <= maxLevelsearch; ++i)
   {
      resultNode = recursedSearch(rootNode, element_name, element_value, attrVector, i);
      if (resultNode)
         return resultNode;
   }
   return NULL;
}

CTreeXMLNode* CXML_Util::Search_Node(CTreeXMLNode* TreeNode, const GString& element_name,
                                    const GString& element_value, const vector<GXMLAttribute>* attrVector,
                                    INT32 maxLevelsearch)
{
   return const_cast<CTreeXMLNode*>(Search_Const_Node(TreeNode, element_name, element_value, attrVector, maxLevelsearch));
}

bool CXML_Util::Get_XML_Node_Value(const CTreeXMLNode* node_to_search, GString nodeName, GString& outValue)
{
   if (!node_to_search)
      return false;
   const CTreeXMLNode* node = Search_Const_Node(node_to_search, nodeName, GString(), NULL, 2);
   if (!node)
      return false;
   else
   {
      outValue = node->Data().m_value;
      return true;
   }
}
