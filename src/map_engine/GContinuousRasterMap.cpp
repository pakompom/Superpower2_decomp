#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/GContinuousRasterMap.h"
#include "../includes/XML/golem_xml_util.h"

namespace Map
{

GContinuousRasterMap::GContinuousRasterMap()
{
    Clear();
}

GContinuousRasterMap::~GContinuousRasterMap()
{
    Clear();
}

bool GContinuousRasterMap::Init(const GString& in_sConfigFileName, GFileManager* in_pFileManager,
                                UINT32 in_iMaxNbTiles, GLogger* in_pLogger)
{
    using namespace ContinuousRasterMapXmlTags;

    GXMLParser parser;
    CXML_Util util;
    if (!GRasterMap::Init(in_sConfigFileName, in_pFileManager, in_iMaxNbTiles, in_pLogger))
        return false;

    GTree<GXMLNode>* l_pTree = parser.Parse(in_sConfigFileName);
    if (!l_pTree)
    {
        Log("GContinuousRasterMap::Init() : Could not parse XML file " + in_sConfigFileName,
            MSGTYPE_FATAL_ERROR);
        return false;
    }

    CTreeXMLNode* l_pRoot = l_pTree->Root();
    UINT8 l_iZeroLevel = (UINT8)util.Search_Node(l_pRoot, ZERO_LEVEL, GString(), NULL, 5)
                             ->Data().m_value.ToINT32();
    REAL32 l_fLevelIncrement = util.Search_Node(l_pRoot, LEVEL_INCREMENT, GString(), NULL, 5)
                                  ->Data().m_value.ToREAL32();
    SAFE_DELETE(l_pTree);

    for (INT16 i = 0; i <= MAX_UINT8; i++)
        m_pLookupTable[i] = ((REAL32)i - l_iZeroLevel) * l_fLevelIncrement;
    return true;
}

void GContinuousRasterMap::Clear()
{
    GRasterMap::Clear();
    memset(m_pLookupTable, 0, sizeof(m_pLookupTable));
}

GContinuousRasterView* GContinuousRasterMap::OpenView(REAL32 in_fCenterX, REAL32 in_fCenterY,
                                                       REAL32 in_fWidth, REAL32 in_fHeight)
{
    return static_cast<GContinuousRasterView*>(GRasterMap::OpenView(
        in_fCenterX, in_fCenterY, in_fWidth, in_fHeight));
}

GContinuousRasterView* GContinuousRasterMap::OpenView(const GPoint& in_CenterPoint,
                                                       REAL32 in_fWidth, REAL32 in_fHeight)
{
    return static_cast<GContinuousRasterView*>(GRasterMap::OpenView(in_CenterPoint, in_fWidth, in_fHeight));
}

GRasterView* GContinuousRasterMap::CreateView(const GRasterCoord& in_ULCorner,
                                              const GRasterCoord& in_LRCorner)
{
    return new GContinuousRasterView(this, in_ULCorner, in_LRCorner);
}

}
