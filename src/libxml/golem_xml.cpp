#include "golem_pch.hpp"
#include "golem_xml.h"

#include <xercesc/dom/DOMElement.hpp>
#include <xercesc/dom/DOMNamedNodeMap.hpp>
#include <xercesc/parsers/XercesDOMParser.hpp>
#include <xercesc/util/PlatformUtils.hpp>
#include <xercesc/util/XMLException.hpp>

GTree<GXMLNode>* g_treePtr;
GTreeNode<GXMLNode>* g_actualNodePtr;

GXMLAttribute::GXMLAttribute()
{
}

GXMLAttribute::GXMLAttribute(const GString& in_sName, const GString& in_sValue)
{
   m_sName = in_sName;
   m_value = in_sValue;
}

GXMLNode::GXMLNode()
{
}

GXMLNode::GXMLNode(const GString& in_sName, const GString& in_sValue)
{
   m_sName = in_sName;
   m_value = in_sValue;
}

bool GXMLNode::Attribute(const GString& in_sAttributeName, GString& out_sAttributeValue) const
{
   for (vector<GXMLAttribute>::const_iterator Iter = m_attributeList.begin(); Iter != m_attributeList.end(); ++Iter)
   {
      if (Iter->m_sName == in_sAttributeName)
      {
         out_sAttributeValue = Iter->m_value;
         return true;
      }
   }
   return false;
}

GXMLParser::GXMLParser()
{
   init();
}

GXMLParser::~GXMLParser()
{
   SAFE_DELETE(m_parser);
}

bool GXMLParser::init()
{
   m_firstNode = true;
   try
   {
      XMLPlatformUtils::Initialize();
   }
   catch (const XMLException& toCatch)
   {
      return false;
   }

   bool gDoNamespaces = false;
   bool gDoSchema = false;
   bool gSchemaFullChecking = false;
   bool gDoCreate = true;
   AbstractDOMParser::ValSchemes gValScheme = AbstractDOMParser::Val_Auto;

   m_parser = new XercesDOMParser;
   m_parser->setValidationScheme(gValScheme);
   m_parser->setDoNamespaces(gDoNamespaces);
   m_parser->setDoSchema(gDoSchema);
   m_parser->setValidationSchemaFullChecking(gSchemaFullChecking);
   m_parser->setCreateEntityReferenceNodes(gDoCreate);
   return true;
}

bool GXMLParser::parseNode(DOMNode* node)
{
   bool cont = true;
   while (cont)
   {
      if (!node || !g_actualNodePtr)
         break;

      GXMLNode XMLnode;
      GString nodeName;
      GString nodeValue;
      short nodeType = node->getNodeType();
      switch (nodeType)
      {
         case DOMNode::ELEMENT_NODE:
            XMLnode.m_sName = reinterpret_cast<const wchar_t*>(node->getNodeName());
            if (m_firstNode)
            {
               g_actualNodePtr->Data(XMLnode);
               m_firstNode = false;
            }
            else
            {
               g_actualNodePtr = g_actualNodePtr->AddChild(XMLnode);
            }
            break;

         case DOMNode::TEXT_NODE:
            nodeValue = reinterpret_cast<const wchar_t*>(node->getNodeValue());
            XMLnode = g_actualNodePtr->Data();
            XMLnode.m_value = nodeValue;
            if (g_actualNodePtr->Data().m_value == "")
               g_actualNodePtr->Data(XMLnode);
            break;
      }

      if (node->hasAttributes())
      {
         DOMNamedNodeMap* nodeMap = node->getAttributes();
         int size = nodeMap->getLength();
         for (int j = 0; j < size; ++j)
         {
            DOMNode* attrNode = nodeMap->item(j);
            GXMLAttribute attribute;
            attribute.m_sName = reinterpret_cast<const wchar_t*>(attrNode->getNodeName());
            attribute.m_value = reinterpret_cast<const wchar_t*>(attrNode->getNodeValue());
            GXMLNode data = g_actualNodePtr->Data();
            data.m_attributeList.push_back(attribute);
            g_actualNodePtr->Data(data);
         }
      }

      if (node->hasChildNodes())
      {
         DOMNode* l_pChild = node->getFirstChild();
         parseNode(l_pChild);
      }
      else if (nodeType == DOMNode::ELEMENT_NODE)
      {
         g_actualNodePtr = g_actualNodePtr->Parent();
      }
      node = node->getNextSibling();
   }

   if (g_actualNodePtr)
      g_actualNodePtr = g_actualNodePtr->Parent();
   return true;
}

GTree<GXMLNode>* GXMLParser::Parse(const GString& filename)
{
   bool errorsOccured = false;
   try
   {
      m_parser->parse(GSString(filename));
   }
   catch (...)
   {
      cerr << "An error occurred during parsing\n " << endl;
      errorsOccured = true;
   }

   DOMNode* document = NULL;
   if (!errorsOccured)
      document = m_parser->getDocument();

   DOMDocument* doc = static_cast<DOMDocument*>(document);
   // BUG: A parse error leaves doc null here.
   DOMNode* rootNode = doc->getDocumentElement();
   if (!rootNode)
      return NULL;

   g_treePtr = new GTree<GXMLNode>;
   g_actualNodePtr = g_treePtr->Root();
   GXMLNode xmlnode;
   xmlnode.m_sName = "ROOT";
   g_actualNodePtr->Data(xmlnode);
   parseNode(rootNode);
   return g_treePtr;
}

GTree<GXMLNode>* GXMLParser::Parse(GFile& in_File)
{
   GString l_sFilename;
   if (!in_File.Extract(l_sFilename))
   {
      return NULL;
   }

   static wchar_t l_sAbsolutePath[1024];
   GetFullPathNameW(l_sFilename.c_str(), 1024, l_sAbsolutePath, NULL);
   l_sFilename = l_sAbsolutePath;
   UINT32 l_Pos = 0;
   while ((l_Pos = l_sFilename.find(L'\\', l_Pos)) != -1)
      l_sFilename[l_Pos] = L'/';
   l_sFilename.insert(0, L"file:///");

   GTree<GXMLNode>* l_pTree = Parse(l_sFilename);
   in_File.Unextract();
   return l_pTree;
}

bool GXMLParser::printNode(GTreeNode<GXMLNode>* node)
{
   GXMLNode noeud = node->Data();
   cout << "Nom du noeud:  " << noeud.m_sName.c_str() << endl;
   cout << "Valeur      :  " << noeud.m_value.c_str() << endl;

   UINT32 i;
   for (i = 0; i < noeud.m_attributeList.size(); ++i)
   {
      GXMLAttribute attr = noeud.m_attributeList[i];
      cout << "  Attribut nom: " << attr.m_sName.c_str() << endl;
      cout << "  Attribut val: " << attr.m_value.c_str() << endl;
   }

   if (node->HasChild())
   {
      for (i = 0; i < node->NbChilds(); ++i)
         printNode(node->Child(i));
   }

   cout << endl << endl;
   return true;
}

void GXMLParser::printTree(GTree<GXMLNode>* tree)
{
   GTreeNode<GXMLNode>* root = tree->Root();
   printNode(root);
}
