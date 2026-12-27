#include "golem_pch.hpp"

namespace Map
{

GMultifaceMap::GMultifaceMap()
{
   Clear();
}

GMultifaceMap::~GMultifaceMap()
{
   Clear();
}

bool GMultifaceMap::Init(const GString& in_sConfigFileName, GFileManager* in_pFileManager, GLogger* in_pLogger)
{
   using namespace VectorMapXmlTags;
   using namespace MultifaceMapXmlTags;

   GXMLParser l_Parser;
   CXML_Util l_XMLUtil;
   GString l_sMultifaceFile;
   GString l_sFaceFile;
   GString l_sPolygonFile;
   GString l_sEdgeFile;
   GString l_sConnectingNodeFile;
   GString l_sMultifaceIndex;
   GString l_sFaceIndex;
   GString l_sPolygonIndex;
   GString l_sEdgeIndex;
   GString l_sConnectingNodeIndex;

   if(!GVectorMap::Init(in_sConfigFileName, in_pFileManager, in_pLogger))
      return false;

   GTree<GXMLNode>* l_pTree = l_Parser.Parse(in_sConfigFileName);
   if(!l_pTree)
   {
      Log("GMultifaceMap::Init() : Could not parse XML file " + in_sConfigFileName, MSGTYPE_FATAL_ERROR);
      return false;
   }

   CTreeXMLNode* l_pRoot = l_pTree->Root();
   CTreeXMLNode* l_pDataFiles = l_XMLUtil.Search_Node(l_pRoot, DATA_FILES, GString(), NULL, 5);
   l_sMultifaceFile = l_XMLUtil.Search_Node(l_pDataFiles, MULTIFACE, GString(), NULL, 5)->Data().m_value;
   l_sFaceFile = l_XMLUtil.Search_Node(l_pDataFiles, FACE, GString(), NULL, 5)->Data().m_value;
   l_sPolygonFile = l_XMLUtil.Search_Node(l_pDataFiles, MultifaceMapXmlTags::POLYGON, GString(), NULL, 5)->Data().m_value;
   l_sEdgeFile = l_XMLUtil.Search_Node(l_pDataFiles, EDGE, GString(), NULL, 5)->Data().m_value;
   l_sConnectingNodeFile = l_XMLUtil.Search_Node(l_pDataFiles, CONNECTING_NODE, GString(), NULL, 5)->Data().m_value;
   CTreeXMLNode* l_pIndexFiles = l_XMLUtil.Search_Node(l_pRoot, OFFSET_INDEX_FILES, GString(), NULL, 5);
   l_sMultifaceIndex = l_XMLUtil.Search_Node(l_pIndexFiles, MULTIFACE, GString(), NULL, 5)->Data().m_value;
   l_sFaceIndex = l_XMLUtil.Search_Node(l_pIndexFiles, FACE, GString(), NULL, 5)->Data().m_value;
   l_sPolygonIndex = l_XMLUtil.Search_Node(l_pIndexFiles, MultifaceMapXmlTags::POLYGON, GString(), NULL, 5)->Data().m_value;
   l_sEdgeIndex = l_XMLUtil.Search_Node(l_pIndexFiles, EDGE, GString(), NULL, 5)->Data().m_value;
   l_sConnectingNodeIndex = l_XMLUtil.Search_Node(l_pIndexFiles, CONNECTING_NODE, GString(), NULL, 5)->Data().m_value;
   delete l_pTree;

   m_MultifaceStream.InitFileManager(in_pFileManager);
   if(!m_MultifaceStream.OpenWithIndex(l_sMultifaceFile, l_sMultifaceIndex))
   {
      Log("GMultifaceMap::Init() : Could not open indexed file stream with " +
         l_sMultifaceFile + " and " + l_sMultifaceIndex, MSGTYPE_FATAL_ERROR);
      return false;
   }

   m_FaceStream.InitFileManager(in_pFileManager);
   if(!m_FaceStream.OpenWithIndex(l_sFaceFile, l_sFaceIndex))
   {
      Log("GMultifaceMap::Init() : Could not open indexed file stream with " +
         l_sFaceFile + " and " + l_sFaceIndex, MSGTYPE_FATAL_ERROR);
      return false;
   }

   m_PolygonStream.InitFileManager(in_pFileManager);
   if(!m_PolygonStream.OpenWithIndex(l_sPolygonFile, l_sPolygonIndex))
   {
      Log("GMultifaceMap::Init() : Could not open indexed file stream with " +
         l_sPolygonFile + " and " + l_sPolygonIndex, MSGTYPE_FATAL_ERROR);
      return false;
   }

   m_EdgeStream.InitFileManager(in_pFileManager);
   if(!m_EdgeStream.OpenWithIndex(l_sEdgeFile, l_sEdgeIndex))
   {
      Log("GMultifaceMap::Init() : Could not open indexed file stream with " +
         l_sEdgeFile + " and " + l_sEdgeIndex, MSGTYPE_FATAL_ERROR);
      return false;
   }

   m_ConnectingNodeStream.InitFileManager(in_pFileManager);
   if(!m_ConnectingNodeStream.OpenWithIndex(l_sConnectingNodeFile, l_sConnectingNodeIndex))
   {
      Log("GMultifaceMap::Init() : Could not open indexed file stream with " +
         l_sConnectingNodeFile + " and " + l_sConnectingNodeIndex, MSGTYPE_FATAL_ERROR);
      return false;
   }
   return true;
}

void GMultifaceMap::Clear()
{
   GVectorMap::Clear();
   m_MultifaceStream.close();
   m_FaceStream.close();
   m_PolygonStream.close();
   m_EdgeStream.close();
   m_ConnectingNodeStream.close();
}

UINT32 GMultifaceMap::NbFeatures() const
{
   return m_MultifaceStream.NbItems();
}

GMultifaceView* GMultifaceMap::CreateView()
{
   return new GMultifaceView(this);
}

GMultifaceView* GMultifaceMap::OpenView()
{
   return static_cast<GMultifaceView*>(GVectorMap::OpenView());
}

GMultifaceView* GMultifaceMap::OpenView(REAL32 in_fCenterX, REAL32 in_fCenterY, REAL32 in_fWidth, REAL32 in_fHeight)
{
   return static_cast<GMultifaceView*>(GVectorMap::OpenView(in_fCenterX, in_fCenterY, in_fWidth, in_fHeight));
}

GMultifaceView* GMultifaceMap::OpenView(const GPoint& in_CenterPoint, REAL32 in_fWidth, REAL32 in_fHeight)
{
   return static_cast<GMultifaceView*>(GVectorMap::OpenView(in_CenterPoint, in_fWidth, in_fHeight));
}

GMultifaceView* GMultifaceMap::OpenView(ID in_iMultiface)
{
   return static_cast<GMultifaceView*>(GVectorMap::OpenView(in_iMultiface));
}

GMultifaceView* GMultifaceMap::OpenView(const vector<ID>& in_Multifaces)
{
   return static_cast<GMultifaceView*>(GVectorMap::OpenView(in_Multifaces));
}

}
