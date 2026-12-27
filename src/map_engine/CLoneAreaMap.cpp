#include "golem_pch.hpp"

namespace Map
{

GLoneAreaMap::GLoneAreaMap()
{
    Clear();
}

GLoneAreaMap::~GLoneAreaMap()
{
    Clear();
}

bool GLoneAreaMap::Init(const GString& in_sConfigFileName, GFileManager* in_pFileManager,
                        GLogger* in_pLogger)
{
    using namespace LoneAreaMapXmlTags;
    using namespace VectorMapXmlTags;

    GXMLParser l_Parser;
    CXML_Util l_XMLUtil;
    GString l_sLoneAreaFile;
    GString l_sLoneAreaIndex;

    if (!GVectorMap::Init(in_sConfigFileName, in_pFileManager, in_pLogger))
        return false;

    GTree<GXMLNode>* l_pTree = l_Parser.Parse(in_sConfigFileName);
    if (!l_pTree)
    {
        Log("GLoneAreaMap::Init() : Could not parse XML file " + in_sConfigFileName,
            MSGTYPE_FATAL_ERROR);
        return false;
    }

    CTreeXMLNode* l_pRoot = l_pTree->Root();
    CTreeXMLNode* l_pDataFiles = l_XMLUtil.Search_Node(l_pRoot, DATA_FILES, GString(), NULL, 5);
    l_sLoneAreaFile = l_XMLUtil.Search_Node(l_pDataFiles, LONE_AREA, GString(), NULL, 5)->Data().m_value;
    CTreeXMLNode* l_pIndexFiles = l_XMLUtil.Search_Node(l_pRoot, OFFSET_INDEX_FILES, GString(), NULL, 5);
    l_sLoneAreaIndex = l_XMLUtil.Search_Node(l_pIndexFiles, LONE_AREA, GString(), NULL, 5)->Data().m_value;
    SAFE_DELETE(l_pTree);

    m_LoneAreaStream.InitFileManager(in_pFileManager);
    if (!m_LoneAreaStream.OpenWithIndex(l_sLoneAreaFile, l_sLoneAreaIndex))
    {
        Log("GLoneAreaMap::Init() : Could not open indexed file stream with " +
            l_sLoneAreaFile + " and " + l_sLoneAreaIndex, MSGTYPE_FATAL_ERROR);
        return false;
    }
    return true;
}

void GLoneAreaMap::Clear()
{
    GVectorMap::Clear();
    m_LoneAreaStream.close();
}

UINT32 GLoneAreaMap::NbFeatures() const
{
    return m_LoneAreaStream.NbItems();
}

GLoneAreaView* GLoneAreaMap::OpenView()
{
    return static_cast<GLoneAreaView*>(GVectorMap::OpenView());
}

GLoneAreaView* GLoneAreaMap::OpenView(REAL32 in_fCenterX, REAL32 in_fCenterY,
                                    REAL32 in_fWidth, REAL32 in_fHeight)
{
    return static_cast<GLoneAreaView*>(GVectorMap::OpenView(in_fCenterX, in_fCenterY,
                                                           in_fWidth, in_fHeight));
}

GLoneAreaView* GLoneAreaMap::OpenView(const GPoint& in_CenterPoint, REAL32 in_fWidth,
                                    REAL32 in_fHeight)
{
    return static_cast<GLoneAreaView*>(GVectorMap::OpenView(in_CenterPoint, in_fWidth, in_fHeight));
}

GLoneAreaView* GLoneAreaMap::OpenView(ID in_iLoneArea)
{
    return static_cast<GLoneAreaView*>(GVectorMap::OpenView(in_iLoneArea));
}

GLoneAreaView* GLoneAreaMap::OpenView(const vector<ID>& in_LoneAreas)
{
    return static_cast<GLoneAreaView*>(GVectorMap::OpenView(in_LoneAreas));
}

GLoneAreaView* GLoneAreaMap::CreateView()
{
    return new GLoneAreaView(this);
}

}
