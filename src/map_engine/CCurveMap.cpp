#include "golem_pch.hpp"

namespace Map
{

GCurveMap::GCurveMap()
{
    Clear();
}

GCurveMap::~GCurveMap()
{
    Clear();
}

bool GCurveMap::Init(const GString& in_sConfigFileName, GFileManager* in_pFileManager,
                     GLogger* in_pLogger)
{
    using CurveMapXmlTags::CONNECTING_NODE;
    using namespace VectorMapXmlTags;

    GXMLParser l_Parser;
    CXML_Util l_XMLUtil;
    GString l_sCurveFile;
    GString l_sConnectingNodeFile;
    GString l_sCurveIndex;
    GString l_sConnectingNodeIndex;

    if (!GVectorMap::Init(in_sConfigFileName, in_pFileManager, in_pLogger))
        return false;

    GTree<GXMLNode>* l_pTree = l_Parser.Parse(in_sConfigFileName);
    if (!l_pTree)
    {
        Log("GCurveMap::Init() : Could not parse XML file " + in_sConfigFileName,
            MSGTYPE_FATAL_ERROR);
        return false;
    }

    CTreeXMLNode* l_pRoot = l_pTree->Root();
    CTreeXMLNode* l_pDataFiles = l_XMLUtil.Search_Node(l_pRoot, DATA_FILES, GString(), NULL, 5);
    l_sCurveFile = l_XMLUtil.Search_Node(l_pDataFiles, CurveMapXmlTags::CURVE, GString(), NULL, 5)->Data().m_value;
    l_sConnectingNodeFile = l_XMLUtil.Search_Node(l_pDataFiles, CONNECTING_NODE, GString(), NULL, 5)->Data().m_value;
    CTreeXMLNode* l_pIndexFiles = l_XMLUtil.Search_Node(l_pRoot, OFFSET_INDEX_FILES, GString(), NULL, 5);
    l_sCurveIndex = l_XMLUtil.Search_Node(l_pIndexFiles, CurveMapXmlTags::CURVE, GString(), NULL, 5)->Data().m_value;
    l_sConnectingNodeIndex = l_XMLUtil.Search_Node(l_pIndexFiles, CONNECTING_NODE, GString(), NULL, 5)->Data().m_value;
    SAFE_DELETE(l_pTree);

    m_CurveStream.InitFileManager(in_pFileManager);
    if (!m_CurveStream.OpenWithIndex(l_sCurveFile, l_sCurveIndex))
    {
        Log("GCurveMap::Init() : Could not open indexed file stream with " +
            l_sCurveFile + " and " + l_sCurveIndex, MSGTYPE_FATAL_ERROR);
        return false;
    }

    m_ConnectingNodeStream.InitFileManager(in_pFileManager);
    if (!m_ConnectingNodeStream.OpenWithIndex(l_sConnectingNodeFile, l_sConnectingNodeIndex))
    {
        Log("GCurveMap::Init() : Could not open indexed file stream with " +
            l_sConnectingNodeFile + " and " + l_sConnectingNodeIndex, MSGTYPE_FATAL_ERROR);
        return false;
    }
    return true;
}

void GCurveMap::Clear()
{
    GVectorMap::Clear();
    m_CurveStream.close();
    m_ConnectingNodeStream.close();
}

UINT32 GCurveMap::NbFeatures() const
{
    return m_CurveStream.NbItems();
}

GCurveView* GCurveMap::OpenView()
{
    return static_cast<GCurveView*>(GVectorMap::OpenView());
}

GCurveView* GCurveMap::OpenView(REAL32 in_fCenterX, REAL32 in_fCenterY,
                               REAL32 in_fWidth, REAL32 in_fHeight)
{
    return static_cast<GCurveView*>(GVectorMap::OpenView(in_fCenterX, in_fCenterY,
                                                         in_fWidth, in_fHeight));
}

GCurveView* GCurveMap::OpenView(const GPoint& in_Center, REAL32 in_fWidth, REAL32 in_fHeight)
{
    return static_cast<GCurveView*>(GVectorMap::OpenView(in_Center, in_fWidth, in_fHeight));
}

GCurveView* GCurveMap::OpenView(ID in_iCurve)
{
    return static_cast<GCurveView*>(GVectorMap::OpenView(in_iCurve));
}

GCurveView* GCurveMap::OpenView(const vector<ID>& in_Curves)
{
    return static_cast<GCurveView*>(GVectorMap::OpenView(in_Curves));
}

GCurveView* GCurveMap::CreateView()
{
    return new GCurveView(this);
}

}
