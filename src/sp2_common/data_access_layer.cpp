#include "golem_pch.hpp"

namespace SP2
{
GDALInterface* GDALInterface::Instance = NULL;

GDALInterface::GDALInterface()
{
    m_fSellingUnitCostRatio = 0.0f;
    m_fAMDSResearchTimeInDays = -1.0f;
    m_pConfigFile = NULL;
    m_pAdminView = NULL;
    m_iNbCountry = 0;
    m_iNbRegion = 0;
    m_pCountryValidityArray = NULL;
    m_iInfantryCost = 5000;
    m_fAMDSResearchCost = -1.0;
    m_fMilitaryResearchStandardBudget = -1.0;
    memset(m_MilitaryResearchTimeInDays, 0, sizeof(m_MilitaryResearchTimeInDays));
    m_StringTableIdsObjectiveResults = NULL;
}

GDALInterface::~GDALInterface()
{
    SAFE_DELETE_ARRAY(m_pCountryValidityArray);
    SAFE_DELETE_ARRAY(m_StringTableIdsObjectiveResults);
}

const CTreeXMLNode* GDALInterface::XMLNode(const GString& in_sNodename) const
{
   if(in_sNodename.length() == 0)
      return m_pConfigFile->Root();

   CXML_Util l_XMLUtil;
   return l_XMLUtil.Search_Node(m_pConfigFile->Root(), in_sNodename, GString(), NULL, 1);
}

void GDALInterface::SaveNodeToXML(GString& in_NodeName, GString& in_sValue, GString in_sPath)
{
   if(!m_pConfigFile)
      return;

   CXML_Util l_XMLUtil;
   CTreeXMLNode* l_pRoot = m_pConfigFile->Root();
   for(UINT32 i = 0; i < l_pRoot->NbChilds(); i++)
   {
      CTreeXMLNode* l_pNode = l_XMLUtil.Search_Node(l_pRoot->Child(i), in_NodeName, GString(""), NULL, 2);
      if(l_pNode)
         l_pNode->Data().m_value = in_sValue;
   }

   GString l_sFile = g_Joshua.CurrentMod().m_sPath + in_sPath;
   GXMLWriter l_Writer;
   l_Writer.write(l_sFile, m_pConfigFile->Root());
}

bool GDALInterface::XMLValue(const GString& in_sNodename, GString& out_sValue)
{
   if(!m_pConfigFile)
      return false;

   CXML_Util l_XMLUtil;
   if(!l_XMLUtil.Get_XML_Node_Value(m_pConfigFile->Root(), in_sNodename, out_sValue))
      return false;
   return true;
}

bool GDALInterface::File(const GString& in_sFilename, GFile& out_File)
{
   if(!g_Joshua.FileManager()->File(in_sFilename, out_File))
      return false;
   return true;
}

bool GDALInterface::MapEngineInit(bool in_bCompleteLoad)
{
    GString l_sConfigFilename;
    GString l_sMapPath;
    if(!XMLValue(MAP_PATH, l_sMapPath))
        return false;
    l_sMapPath = l_sMapPath + "\\";

    {
        GString l_sAdminConfig;
        if(!XMLValue(ADMIN_MAP_CONFIG, l_sAdminConfig))
            return false;
        l_sConfigFilename = l_sMapPath + l_sAdminConfig;

        GFile l_ConfigFile;
        g_Joshua.FileManager()->File(l_sConfigFilename, l_ConfigFile);
        GString l_sExtracted;
        if(!l_ConfigFile.Extract(l_sExtracted))
            return false;
        if(!m_AdminMap.Init(l_sExtracted, g_Joshua.FileManager(), g_Joshua.Logger()))
            return false;
        m_pAdminView = m_AdminMap.OpenView();
        if(!m_pAdminView)
            return false;
    }

    if(in_bCompleteLoad)
    {
        {
            GString l_sElevationConfig;
            if(!XMLValue(ELEVATION_MAP_CONFIG, l_sElevationConfig))
            {
                g_Joshua.Log(L"No raster map elevation provided ??? ", MSGTYPE_ERROR);
                return false;
            }
            l_sConfigFilename = l_sMapPath + l_sElevationConfig;

            GFile l_ConfigFile;
            g_Joshua.FileManager()->File(l_sConfigFilename, l_ConfigFile);
            GString l_sExtracted;
            if(!l_ConfigFile.Extract(l_sExtracted))
                return false;
            if(!m_ElevationMap.Init(l_sExtracted, g_Joshua.FileManager(), 64, g_Joshua.Logger()))
                return false;
        }

        {
            GString l_sWaterConfig;
            if(!XMLValue(WATER_MAP_CONFIG, l_sWaterConfig))
            {
                g_Joshua.Log(L"No water map elevation provided ??? ", MSGTYPE_ERROR);
                return false;
            }
            l_sConfigFilename = l_sMapPath + l_sWaterConfig;

            GFile l_ConfigFile;
            g_Joshua.FileManager()->File(l_sConfigFilename, l_ConfigFile);
            GString l_sExtracted;
            if(!l_ConfigFile.Extract(l_sExtracted))
                return false;
            if(!m_WaterMap.Init(l_sExtracted, g_Joshua.FileManager(), g_Joshua.Logger()))
                return false;
        }

        {
            GString l_sCoastlinesConfig;
            if(!XMLValue(COASTLINES_MAP_CONFIG, l_sCoastlinesConfig))
            {
                g_Joshua.Log(L"No coastlines map provided ??? ", MSGTYPE_ERROR);
                return false;
            }
            l_sConfigFilename = l_sMapPath + l_sCoastlinesConfig;

            GFile l_ConfigFile;
            g_Joshua.FileManager()->File(l_sConfigFilename, l_ConfigFile);
            GString l_sExtracted;
            if(!l_ConfigFile.Extract(l_sExtracted))
                return false;
            if(!m_CoastlinesMap.Init(l_sExtracted, g_Joshua.FileManager(), g_Joshua.Logger()))
                return false;
        }

        {
            GString l_sRiverConfig;
            if(!XMLValue(RIVER_MAP_CONFIG, l_sRiverConfig))
            {
                g_Joshua.Log(L"No river map provided ??? ", MSGTYPE_ERROR);
                return false;
            }
            l_sConfigFilename = l_sMapPath + l_sRiverConfig;

            GFile l_ConfigFile;
            g_Joshua.FileManager()->File(l_sConfigFilename, l_ConfigFile);
            GString l_sExtracted;
            if(!l_ConfigFile.Extract(l_sExtracted))
                return false;
            if(!m_RiverMap.Init(l_sExtracted, g_Joshua.FileManager(), g_Joshua.Logger()))
                return false;
        }

        {
            GString l_sRoadConfig;
            if(!XMLValue(ROAD_MAP_CONFIG, l_sRoadConfig))
            {
                g_Joshua.Log(L"No road map provided ??? ", MSGTYPE_ERROR);
                return false;
            }
            l_sConfigFilename = l_sMapPath + l_sRoadConfig;

            GFile l_ConfigFile;
            g_Joshua.FileManager()->File(l_sConfigFilename, l_ConfigFile);
            GString l_sExtracted;
            if(!l_ConfigFile.Extract(l_sExtracted))
                return false;
            if(!m_RoadMap.Init(l_sExtracted, g_Joshua.FileManager(), g_Joshua.Logger()))
                return false;
        }
    }

    if(!m_RegionGraph.Init())
    {
        g_Joshua.Log(L"Region graph failed to initialize");
        return false;
    }
    m_iNbRegion = static_cast<UINT16>(m_AdminMap.NbFeatures());
    return true;
}

bool GDALInterface::MapEngineShutdown()
{
    m_AdminMap.CloseAllViews();
    m_AdminMap.Clear();
    m_pAdminView = NULL;

    m_WaterMap.CloseAllViews();
    m_WaterMap.Clear();

    m_ElevationMap.CloseAllViews();
    m_ElevationMap.Clear();

    m_RiverMap.CloseAllViews();
    m_RiverMap.Clear();

    m_RoadMap.CloseAllViews();
    m_RoadMap.Clear();

    m_CoastlinesMap.CloseAllViews();
    m_CoastlinesMap.Clear();
    return true;
}

Map::GMultifaceView* GDALInterface::CountryView()
{
    return m_pAdminView;
}

Map::GMultifaceMap& GDALInterface::Admin()
{
    return m_AdminMap;
}

bool GDALInterface::FindWaterAccess(const Map::GMultiface* in_pMultiface)
{
    bool l_bWaterAccess = false;
    for(UINT32 i = 0; i < in_pMultiface->NbFaces() && !l_bWaterAccess; ++i)
    {
        const Map::GPolygon* l_pPolygon = in_pMultiface->Face(i)->Outer();
        for(UINT32 j = 0; j < l_pPolygon->NbEdges() && !l_bWaterAccess; ++j)
        {
            if(l_pPolygon->Edge(j)->RightFace() == l_pPolygon->Edge(j)->LeftFace())
                l_bWaterAccess = true;
            if(!l_pPolygon->Edge(j)->LeftFace())
                l_bWaterAccess = true;
            if(!l_pPolygon->Edge(j)->RightFace())
                l_bWaterAccess = true;
        }
    }
    return l_bWaterAccess;
}

bool GDALInterface::MapEngineElevationMap(const REAL32& in_fCenterX,
                                          const REAL32& in_fCenterY,
                                          const REAL32& in_fWidth,
                                          const REAL32& in_fHeight,
                                          const INT32& in_iSamplingX,
                                          const INT32& in_iSamplingY,
                                          REAL32* out_pMap)
{
    Map::GContinuousRasterView* l_pView = m_ElevationMap.OpenView(
        in_fCenterX, in_fCenterY, in_fWidth, in_fHeight);
    l_pView->FillRectangularGrid(in_fCenterX, in_fCenterY, in_fWidth, in_fHeight,
                                 in_iSamplingX, in_iSamplingY, out_pMap);
    m_ElevationMap.CloseView(l_pView);
    return out_pMap != NULL;
}

Map::GContinuousRasterView* GDALInterface::MapEngineElevationView(
    REAL32 in_fCenterX, REAL32 in_fCenterY, REAL32 in_fWidth, REAL32 in_fHeight)
{
    return m_ElevationMap.OpenView(in_fCenterX, in_fCenterY, in_fWidth, in_fHeight);
}

bool GDALInterface::MapEngineElevationCloseView(Map::GContinuousRasterView* in_pView)
{
    m_ElevationMap.CloseView(in_pView);
    return true;
}

bool GDALInterface::Initialize(const GString& in_sXMLFilename)
{
    if(!LoadCommonConfig())
    {
        g_Joshua.Log(L"Couldnt load common config file");
        return false;
    }

    if(in_sXMLFilename != L"")
    {
        GFile l_ConfigFile;
        GString l_sExtracted;
        GXMLParser l_Parser;
        if(!File(in_sXMLFilename, l_ConfigFile))
            g_Joshua.Log(ERROR_CANT_FIND_FILE + in_sXMLFilename, MSGTYPE_FATAL_ERROR);

        if(!l_ConfigFile.Extract(l_sExtracted))
        {
            g_Joshua.Log(ERROR_EXTRACT_FILE + l_ConfigFile.Name(), MSGTYPE_FATAL_ERROR);
            return false;
        }

        m_pConfigFile = l_Parser.Parse(l_sExtracted);
        l_ConfigFile.Unextract();
        if(!m_pConfigFile)
        {
            g_Joshua.Log(ERROR_PARSING_XML_FILE + l_ConfigFile.Name(), MSGTYPE_FATAL_ERROR);
            return false;
        }
    }

    GFile l_StringTable;
    GString l_sStringTable(L"\\data\\StringTable.");
    l_sStringTable += g_Joshua.GetSteamLanguage();
    l_sStringTable += L".gst";
    g_Joshua.FileManager()->File(l_sStringTable.c_str(), l_StringTable);
    g_Joshua.StringTableInit(l_StringTable);
    return true;
}

bool GDALInterface::Shutdown()
{
    MapEngineShutdown();
    SAFE_DELETE(m_pConfigFile);
    return true;
}

bool GDALInterface::MapEngineWaterData(const REAL32& in_fCenterX,
                                       const REAL32& in_fCenterY,
                                       const REAL32& in_fWidth,
                                       const REAL32& in_fHeight,
                                       GShape& out_WaterShape,
                                       GFaceList<GPolygon>& out_Water,
                                       GFaceList<GPolygon>& out_Islands)
{
    Map::GLoneAreaView* l_pView = m_WaterMap.OpenView(
        in_fCenterX, in_fCenterY, in_fWidth, in_fHeight);
    l_pView->ClipLoneAreasInRectangle(in_fCenterX, in_fCenterY, in_fWidth, in_fHeight,
                                      out_WaterShape, out_Water, out_Islands);
    return true;
}

REAL32 GDALInterface::DistanceBetween2PointsLatLong(const GVector2D<REAL32>& in_Start,
                                                   const GVector2D<REAL32>& in_End)
{
    REAL64 l_fStartLatitude = in_Start.y * Math::PI / 180.f;
    REAL64 l_fEndLatitude = in_End.y * Math::PI / 180.f;
    return (REAL32)acos(sin(l_fStartLatitude) * sin(l_fEndLatitude)
                      + cos(l_fStartLatitude) * cos(l_fEndLatitude)
                      * cos((in_Start.x - in_End.x) * (Math::PI / 180.f))) * 6378.1f;
}

bool GDALInterface::MapEngineCoastlinesClipOuterLimitsRectangle(
    REAL32 in_fCenterX, REAL32 in_fCenterY, REAL32 in_fWidth, REAL32 in_fHeight,
    GShape& out_Shape, GFaceList<GPolygon>& out_Outers, GFaceList<GPolygon>& out_Inners)
{
    Map::GMultifaceView* l_pView = m_CoastlinesMap.OpenView(
        in_fCenterX, in_fCenterY, in_fWidth, in_fHeight);
    l_pView->ClipOuterLimitsInRectangle(in_fCenterX, in_fCenterY, in_fWidth, in_fHeight,
                                        out_Shape, out_Outers, out_Inners);
    m_CoastlinesMap.CloseView(l_pView);
    return true;
}

void GDALInterface::NbCountry(UINT16 in_iNbCountry)
{
    m_iNbCountry = in_iNbCountry;
    g_Joshua.UnitManager().NbCountries(in_iNbCountry);
    m_vCountryUnitValues.resize(in_iNbCountry + 1);

    for(UINT32 i = 0; i <= in_iNbCountry; ++i)
    {
        for(UINT32 j = 0; j <= EUnitCategory::ItemCount; ++j)
            m_vCountryUnitValues[i].m_pValues[j] = 0.0f;
        m_vCountryUnitValues[i].m_fTotalMissileValue = 0.0f;
        m_vCountryUnitValues[i].m_iDirtyFlag = 1;
    }
}

UINT16 GDALInterface::NbRegion()
{
    return m_iNbRegion;
}

void GDALInterface::ZeroDate(const GDateTime& in_BeginningDate)
{
    m_ZeroDate = in_BeginningDate;
}

const GDateTime& GDALInterface::ZeroDate() const
{
    return m_ZeroDate;
}

GDateTime GDALInterface::ActualDate() const
{
    GDateTime l_Date;
    GTimeSpan l_TimeSpan(static_cast<INT64>(g_Joshua.GameTime() * c_fSP2TimeToTenthOfSecs));
    l_Date = m_ZeroDate + l_TimeSpan;
    return l_Date;
}

GDateTime GDALInterface::DateFromTime(REAL64 in_fTime) const
{
    GDateTime l_Date;
    GTimeSpan l_TimeSpan(static_cast<INT64>(in_fTime * c_fSP2TimeToTenthOfSecs));
    l_Date = m_ZeroDate + l_TimeSpan;
    return l_Date;
}

const vector<GRegionControl>& GDALInterface::RegionControlArray() const
{
    return m_vRegionControl;
}

GRegionControl GDALInterface::RegionControl(UINT32 in_iRegionID) const
{
    static GRegionControl s_NoControl;
    if(in_iRegionID >= m_vRegionControl.size())
        return s_NoControl;
    return m_vRegionControl[in_iRegionID];
}

const set<UINT32>& GDALInterface::CountryMilitaryControl(UINT32 in_iCountry) const
{
    static const set<UINT32> s_EmptyControlMilitary;
    if(in_iCountry > m_iNbCountry)
        return s_EmptyControlMilitary;
    return m_vCountryControl[in_iCountry].first;
}

const set<UINT32>& GDALInterface::CountryPoliticalControl(UINT32 in_iCountry) const
{
    static const set<UINT32> s_EmptyControlPolitic;
    if(in_iCountry > m_iNbCountry)
        return s_EmptyControlPolitic;
    return m_vCountryControl[in_iCountry].second;
}

const bool* GDALInterface::CountryValidityArray() const
{
    return m_pCountryValidityArray;
}

bool GDALInterface::CountryValidityArray(UINT32 in_iCountry) const
{
    return in_iCountry <= m_iNbCountry && m_pCountryValidityArray[in_iCountry];
}

GString GDALInterface::GetString(INT32 in_iStringId)
{
    GString result;
    g_Joshua.StringTable()->Get_String(in_iStringId, result);
    return result;
}

bool GDALInterface::LoadUnitTypes()
{
    GFile l_File;
    {
        CXML_Util l_XMLUtil;
        CTreeXMLNode* l_pMilitary = l_XMLUtil.Search_Node(
            m_pConfigFile->Root(), MILITARY_NODE, GString(""), NULL, 2);
        if(!l_pMilitary)
            return false;

        CTreeXMLNode* l_pTypesNode = l_XMLUtil.Search_Node(
            l_pMilitary, UNIT_TYPES_NODE, L"", NULL, 1);
        if(!l_pTypesNode)
            return false;
        if(!g_Joshua.FileManager()->File(l_pTypesNode->Data().m_value, l_File))
            return false;
    }

    {
        GXMLParser l_Parser;
        GTree<GXMLNode>* l_pTree = l_Parser.Parse(l_File);
        if(!l_pTree)
            return false;

        CXML_Util l_XMLUtil;
        CTreeXMLNode* l_pRoot = l_pTree->Root();
        GString l_sID;
        GString l_sName;
        GString l_sHP;
        GString l_sGunFireRate;
        GString l_sMissileFireRate;
        GString l_sMissileRearmingDelay;
        EUnitCategory::Enum l_UnitCategory;

        for(UINT32 i = 0; i < l_pRoot->NbChilds(); ++i)
        {
            CTreeXMLNode* l_pNode = l_XMLUtil.Search_Node(
                l_pRoot->Child(i), L"ID", GString(""), NULL, 2);
            if(!l_pNode)
                return false;
            l_sID = l_pNode->Data().m_value;

            l_pNode = l_XMLUtil.Search_Node(
                l_pRoot->Child(i), L"NAME", GString(""), NULL, 2);
            if(!l_pNode)
                return false;
            INT32 l_iNameID = l_pNode->Data().m_value.ToINT32();
            l_sName = GetString(l_iNameID);

            l_pNode = l_XMLUtil.Search_Node(
                l_pRoot->Child(i), L"HP", GString(""), NULL, 2);
            if(!l_pNode)
                return false;
            l_sHP = l_pNode->Data().m_value;

            l_pNode = l_XMLUtil.Search_Node(
                l_pRoot->Child(i), L"GunFireRate", GString(""), NULL, 2);
            if(!l_pNode)
                return false;
            l_sGunFireRate = l_pNode->Data().m_value;

            l_pNode = l_XMLUtil.Search_Node(
                l_pRoot->Child(i), L"MissileFireRate", GString(""), NULL, 2);
            if(!l_pNode)
                return false;
            l_sMissileFireRate = l_pNode->Data().m_value;

            l_pNode = l_XMLUtil.Search_Node(
                l_pRoot->Child(i), L"MissileRearmingDelay", GString(""), NULL, 2);
            if(!l_pNode)
                return false;
            l_sMissileRearmingDelay = l_pNode->Data().m_value;

            l_pNode = l_XMLUtil.Search_Node(
                l_pRoot->Child(i), L"Category", GString(""), NULL, 2);
            if(!l_pNode)
                return false;
            l_UnitCategory = static_cast<EUnitCategory::Enum>(l_pNode->Data().m_value.ToINT32());

            GUnitType* l_pUnitType = new GUnitType;
            l_pUnitType->Id(l_sID.ToINT32());
            l_pUnitType->Name(l_sName);
            l_pUnitType->HP(l_sHP.ToINT32());
            l_pUnitType->GunFireRate(l_sGunFireRate.ToREAL32());
            l_pUnitType->MissileFireRate(l_sMissileFireRate.ToREAL32());
            l_pUnitType->MissileRearmingDelay(l_sMissileRearmingDelay.ToREAL32());
            l_pUnitType->Category(l_UnitCategory);
            m_vUnitTypes.push_back(l_pUnitType);
        }
        SAFE_DELETE(l_pTree);
    }

    m_CombatEfficiencyTableGun = new REAL32*[m_vUnitTypes.size()];
    m_CombatEfficiencyTableMissile = new REAL32*[m_vUnitTypes.size()];
    for(size_t i = 0; i < m_vUnitTypes.size(); ++i)
    {
        m_CombatEfficiencyTableGun[i] = new REAL32[m_vUnitTypes.size()];
        m_CombatEfficiencyTableMissile[i] = new REAL32[m_vUnitTypes.size()];
    }

    {
        GFile l_File;
        if(!g_Joshua.FileManager()->File(COMBAT_EFFICIENCY_TABLE_FILE, l_File))
            return false;
        if(!l_File.Open())
            return false;

        INT8* l_pBuffer = new INT8[static_cast<size_t>(l_File.Size())];
        l_File.Read(l_pBuffer, static_cast<INT32>(l_File.Size()));
        INT8* l_pCursor = l_pBuffer;
        while(*l_pCursor != '\n')
            ++l_pCursor;
        ++l_pCursor;

        char l_pNumber[32];
        INT8 i = 0;
        INT8 j = 0;
        bool l_bGunTable = true;
        while(l_pCursor - l_pBuffer != l_File.Size())
        {
            if(j >= static_cast<INT8>(m_vUnitTypes.size()))
            {
                if(l_bGunTable)
                {
                    l_bGunTable = false;
                    l_pCursor += 2;
                    while(*l_pCursor != '\n')
                        ++l_pCursor;
                    ++l_pCursor;
                    i = 0;
                    j = 0;
                }
                else
                    break;
            }

            if(*l_pCursor == '\t')
            {
                ++i;
            }
            else if(*l_pCursor == '\n')
            {
                ++j;
                i = 0;
            }
            else
            {
                INT8 k = 0;
                memset(l_pNumber, 0, sizeof(l_pNumber));
                while(*l_pCursor != '\t' && *l_pCursor != '\n')
                {
                    l_pNumber[k] = *l_pCursor;
                    ++l_pCursor;
                    ++k;
                }

                if(l_bGunTable)
                    m_CombatEfficiencyTableGun[j][i] = GString(l_pNumber).ToREAL32();
                else
                    m_CombatEfficiencyTableMissile[j][i] = GString(l_pNumber).ToREAL32();
                continue;
            }
            ++l_pCursor;
        }
        SAFE_DELETE_ARRAY(l_pBuffer);
        l_File.Close();
    }

    {
        GFile l_File;
        if(!g_Joshua.FileManager()->File(UNIT_TYPE_CHARACTERISTIC_BY_LEVEL_FILE, l_File))
            return false;

        GXMLParser l_Parser;
        GTree<GXMLNode>* l_pTree = l_Parser.Parse(l_File);
        if(!l_pTree)
            return false;

        CXML_Util l_XMLUtil;
        CTreeXMLNode* l_pRoot = l_pTree->Root();
        GString l_sTemp;
        INT32 l_iUnitTypeID;
        REAL32 l_fDensity;
        REAL32 l_GunRangeByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_MissileRangeByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_SpeedByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_MissilePayloadByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_MissileDamageByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_GunDamageByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_ArmorByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_SensorsByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_CounterMesuresByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_GunPrecisionByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_MissilePrecisionByLevel[MAX_CHARACTERISTIC_LEVEL];
        REAL32 l_StealthByLevel[MAX_CHARACTERISTIC_LEVEL];

        for(UINT32 i = 0; i < l_pRoot->NbChilds(); ++i)
        {
            CTreeXMLNode* l_pTypeNode = l_pRoot->Child(i);
            l_XMLUtil.Get_XML_Node_Value(l_pTypeNode, L"Type", l_sTemp);
            l_iUnitTypeID = l_sTemp.ToINT32();

            CTreeXMLNode* l_pNode = l_XMLUtil.Search_Node(
                l_pTypeNode, L"Density", GString(), NULL, 2);
            l_fDensity = l_pNode->Data().m_value.ToREAL32();

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"GunRange", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_GunRangeByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"MissileRange", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_MissileRangeByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"Speed", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_SpeedByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"MissilePayload", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_MissilePayloadByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"MissileDamage", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_MissileDamageByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"GunDamage", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_GunDamageByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"Armor", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_ArmorByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"Sensors", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_SensorsByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"CounterMesures", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_CounterMesuresByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"GunPrecision", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_GunPrecisionByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"MissilePrecision", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_MissilePrecisionByLevel[j] = l_sTemp.ToREAL32();
            }

            l_pNode = l_XMLUtil.Search_Node(l_pTypeNode, L"Stealth", GString(), NULL, 2);
            for(UINT32 j = 0; j < MAX_CHARACTERISTIC_LEVEL; ++j)
            {
                l_sTemp = l_pNode->Child(j)->Data().m_value;
                l_StealthByLevel[j] = l_sTemp.ToREAL32();
            }

            m_vUnitTypes[l_iUnitTypeID - 1]->Density(l_fDensity);
            m_vUnitTypes[l_iUnitTypeID - 1]->SpeedByLevel(l_SpeedByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->GunRangeByLevel(l_GunRangeByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->MissileRangeByLevel(l_MissileRangeByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->MissilePayloadByLevel(l_MissilePayloadByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->GunDamageByLevel(l_GunDamageByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->MissileDamageByLevel(l_MissileDamageByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->ArmorByLevel(l_ArmorByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->SensorsByLevel(l_SensorsByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->CounterMesuresByLevel(l_CounterMesuresByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->GunPrecisionByLevel(l_GunPrecisionByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->MissilePrecisionByLevel(l_MissilePrecisionByLevel);
            m_vUnitTypes[l_iUnitTypeID - 1]->StealthByLevel(l_StealthByLevel);
        }
        SAFE_DELETE(l_pTree);
    }
    return true;
}

const vector<GUnitType*>& GDALInterface::UnitTypes() const
{
    return m_vUnitTypes;
}

const REAL32** GDALInterface::MissileCombatEfficiencyTable()
{
    return const_cast<const REAL32**>(m_CombatEfficiencyTableMissile);
}

const REAL32** GDALInterface::GunCombatEfficiencyTable()
{
    return const_cast<const REAL32**>(m_CombatEfficiencyTableGun);
}

void GDALInterface::ModifyMilitaryControl(UINT32 in_iRegionID, UINT32 in_iNewControl)
{
    gassert(in_iNewControl <= m_iNbCountry, "invalid control modification");
    SDK::GPlayer* l_pPlayer = g_Joshua.ActivePlayerByModID(in_iNewControl);
    if(l_pPlayer)
    {
        SDK::GGameEventSPtr l_Event = CREATE_GAME_EVENT(SP2::Event::GObjectiveCompleted);
        l_Event->m_iSource = SDK::Event::ESpecialTargets::Server;
        l_Event->m_iTarget = l_pPlayer->Id();
        SP2::Event::GObjectiveCompleted* l_pObjectiveCompleted = (SP2::Event::GObjectiveCompleted*)l_Event.get();
        l_pObjectiveCompleted->m_iCompletedObjectivesID = 10000 + 4;
        l_pObjectiveCompleted->m_eStatus = EObjectiveStatus::Reached;
        g_Joshua.RaiseEvent(l_Event);

        const GRegionControl l_PoliticalControl = m_vRegionControl[in_iRegionID];
        SDK::GPlayer* l_pPoliticalPlayer = g_Joshua.ActivePlayerByModID(l_PoliticalControl.m_iPolitical);
        if(l_pPoliticalPlayer && !l_pPoliticalPlayer->AIControlled())
        {
            SDK::GGameEventSPtr l_Event = CREATE_GAME_EVENT(SP2::Event::GObjectiveCompleted);
            l_Event->m_iSource = SDK::Event::ESpecialTargets::Server;
            l_Event->m_iTarget = l_pPlayer->Id();
            SP2::Event::GObjectiveCompleted* l_pObjectiveCompleted = (SP2::Event::GObjectiveCompleted*)l_Event.get();
            l_pObjectiveCompleted->m_iCompletedObjectivesID = 10000 + 7;
            l_pObjectiveCompleted->m_eStatus = EObjectiveStatus::Reached;
            g_Joshua.RaiseEvent(l_Event);
        }
    }

    const GRegionControl l_PreviousControl = m_vRegionControl[in_iRegionID];
    const UINT32 l_iPreviousControl = l_PreviousControl.m_iMilitary;
    m_vRegionControl[in_iRegionID].m_iMilitary = static_cast<UINT16>(in_iNewControl);
    m_vCountryControl[l_iPreviousControl].first.erase(in_iRegionID);
    m_vCountryControl[in_iNewControl].first.insert(in_iRegionID);
}

void GDALInterface::ModifyPoliticalControl(UINT32 in_iRegionID, UINT32 in_iNewControl)
{
    gassert(in_iNewControl <= m_iNbCountry, "invalid control modification");
    const GRegionControl l_PreviousControl = m_vRegionControl[in_iRegionID];
    const UINT32 l_iPreviousControl = l_PreviousControl.m_iPolitical;
    m_vRegionControl[in_iRegionID].m_iPolitical = static_cast<UINT16>(in_iNewControl);
    m_vCountryControl[l_iPreviousControl].second.erase(in_iRegionID);
    m_vCountryControl[in_iNewControl].second.insert(in_iRegionID);
}

void GDALInterface::UnitQtyByCountryAndCategory(UINT32 in_iCountryID,
                                               EUnitCategory::Enum in_Category,
                                               UINT32& out_iQty) const
{
    out_iQty = 0;
    set<UINT32>::const_iterator l_GroupIt = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID).begin();
    const set<UINT32>::const_iterator l_UnitGroupsEnd = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID).end();
    for(; l_GroupIt != l_UnitGroupsEnd; ++l_GroupIt)
    {
        const SDK::Combat::GUnitGroup* l_pGroup = g_Joshua.UnitManager().UnitGroup(*l_GroupIt);
        for(vector<SDK::Combat::GUnit*>::const_iterator l_UnitIt = l_pGroup->Units().begin();
            l_UnitIt != l_pGroup->Units().end(); ++l_UnitIt)
        {
            const GUnit* l_pUnit = (const GUnit*)*l_UnitIt;
            const GUnitDesign* l_pDesign = (const GUnitDesign*)l_pUnit->Design();
            if(l_pDesign->Type()->Category() == in_Category)
                out_iQty += l_pUnit->Qty();
        }
    }
}

bool GDALInterface::FetchUnitListInformation(UINT32 in_iCountryID,
                                           GUnitListByType* out_pUnitListByType,
                                           const set<UINT32>* in_pUnitGroupList)
{
    set<UINT32>::const_iterator l_UnitGroupsIt;
    set<UINT32>::const_iterator l_UnitGroupsEnd;
    bool l_bUseWriter;

    // BUG: Both the writer and reader branches use the same unit manager.
    if(!in_pUnitGroupList)
    {
        if(!g_Joshua.UnitManager().Units().empty())
        {
            l_UnitGroupsIt = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID).begin();
            l_UnitGroupsEnd = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID).end();
            l_bUseWriter = false;
        }
        else
        {
            l_UnitGroupsIt = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID).begin();
            l_UnitGroupsEnd = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID).end();
            l_bUseWriter = true;
        }
    }
    else
    {
        l_UnitGroupsIt = in_pUnitGroupList->begin();
        l_UnitGroupsEnd = in_pUnitGroupList->end();
        l_bUseWriter = false;
    }

    for(; l_UnitGroupsIt != l_UnitGroupsEnd; ++l_UnitGroupsIt)
    {
        SDK::Combat::GUnitGroup* l_pGroup;
        if(l_bUseWriter)
            l_pGroup = g_Joshua.UnitManager().UnitGroup(*l_UnitGroupsIt);
        else
            l_pGroup = g_Joshua.UnitManager().UnitGroup(*l_UnitGroupsIt);

        for(vector<SDK::Combat::GUnit*>::const_iterator l_UnitsIt = l_pGroup->Units().begin();
            l_UnitsIt != l_pGroup->Units().end(); ++l_UnitsIt)
        {
            const GUnitDesign* l_pDesign = (const GUnitDesign*)(*l_UnitsIt)->Design();
            GUnitListByType* l_pList = &out_pUnitListByType[l_pDesign->Type()->Id()];
            GUnitListByType::iterator l_DesignIt = FindUnitListInformationDesign(l_pList, l_pDesign->Id());

            GUnitListInformation l_UnitInfo;
            l_UnitInfo.m_Position = (*l_UnitsIt)->Group()->Position();
            l_UnitInfo.m_Status = ((GUnitGroup*)(*l_UnitsIt)->Group())->Status();
            l_UnitInfo.m_pUnit = (GUnit*)*l_UnitsIt;
            if(l_DesignIt == l_pList->end())
            {
                pair<UINT32, vector<GUnitListInformation> > l_Pair;
                l_Pair.first = l_pDesign->Id();
                l_Pair.second.push_back(l_UnitInfo);
                l_pList->push_back(l_Pair);
            }
            else
                l_DesignIt->second.push_back(l_UnitInfo);
        }
    }

    return true;
}

GUnitListByType::iterator GDALInterface::FindUnitListInformationDesign(GUnitListByType* in_pList,
                                                                    UINT32 in_iDesignID)
{
    for(GUnitListByType::iterator l_It = in_pList->begin(); l_It != in_pList->end(); ++l_It)
    {
        if(l_It->first == in_iDesignID)
            return l_It;
    }
    return in_pList->end();
}

const SCityInfo* GDALInterface::City(UINT32 in_iCityID) const
{
    if(in_iCityID >= m_vCities.size())
        return NULL;

    const SCityInfo& l_City = m_vCities[in_iCityID];
    return l_City.m_iId != 0xFFFFFFFF ? &l_City : NULL;
}

const vector<SCityInfo>& GDALInterface::Cities() const
{
    return m_vCities;
}

const vector<UINT32>& GDALInterface::CitiesInRegion(UINT32 in_iRegionID) const
{
    gassert(in_iRegionID <= m_iNbRegion, "Invalid region ID for cities");
    return m_vRegionCities[in_iRegionID];
}

bool GDALInterface::CityIsCapital(const SCityInfo& in_City) const
{
    gassert(in_City.m_iId != 0xFFFFFFFF, "Invalid ciy info ID");
    gassert(in_City.m_iId < m_vCities.size(), "Invalid ciy info ID (too large)");
    gassert(in_City.m_iRegionId <= m_iNbRegion, "Invalid ciy info region ID");
    return (m_vCapitalsCityID[m_vRegionControl[in_City.m_iRegionId].m_iMilitary] == in_City.m_iId) ? true : false;
}

UINT32 GDALInterface::CapitalID(UINT32 in_iCountryID) const
{
    gassert(in_iCountryID <= m_iNbCountry, "Invalid country ID for capital ID");
    return m_vCapitalsCityID[in_iCountryID];
}

const SCityInfo* GDALInterface::CapitalCity(UINT32 in_iCountryID) const
{
    gassert(in_iCountryID <= m_iNbCountry, "Invalid country ID for capital city");
    const UINT32 l_iCapitalID = m_vCapitalsCityID[in_iCountryID];
    if((l_iCapitalID & 0x80000000) == 0)
        return &m_vCities[l_iCapitalID];
    return NULL;
}

UINT32 GDALInterface::CapitalRegion(UINT32 in_iCountryID) const
{
    gassert(in_iCountryID <= m_iNbCountry, "Invalid country ID for capital region");
    const UINT32 l_iCapitalID = m_vCapitalsCityID[in_iCountryID];
    if((l_iCapitalID & 0x80000000) == 0)
        return m_vCities[l_iCapitalID].m_iRegionId;
    return l_iCapitalID & 0x7FFFFFFF;
}

bool GDALInterface::CapitalExists(UINT32 in_iCountryID) const
{
    if(m_vCapitalsCityID.empty())
        return false;
    gassert(in_iCountryID <= m_iNbCountry, "Invalid country ID for capital existance");
    return m_vCapitalsCityID[in_iCountryID] != 0x80000000;
}

const GVector2D<REAL32>& GDALInterface::CapitalPosition(UINT32 in_iCountryID) const
{
    gassert(in_iCountryID <= m_iNbCountry, "Invalid country ID for capital position");
    const UINT32 l_iCapitalID = m_vCapitalsCityID[in_iCountryID];
    if((l_iCapitalID & 0x80000000) == 0)
        return m_vCities[l_iCapitalID].m_Position;
    return m_RegionGraph.Graph()[l_iCapitalID & 0x7FFFFFFF].m_Position;
}

void GDALInterface::ChangeCapitalID(UINT32 in_iCountryID, UINT32 in_iCapitalID)
{
    gassert(in_iCountryID <= m_iNbCountry, "Invalid country ID for capital ID change");
    m_vCapitalsCityID[in_iCountryID] = in_iCapitalID;
}

const hash_map<UINT32, GRegionAnnex>& GDALInterface::Annexes() const
{
    return m_AnnexedRegions;
}

bool GDALInterface::RegionIsAnnexed(UINT32 in_iRegionID) const
{
    return m_AnnexedRegions.count(in_iRegionID) > 0;
}

const GRegionAnnex* GDALInterface::RegionAnnex(UINT32 in_iRegionID) const
{
    if(m_AnnexedRegions.count(in_iRegionID))
        return &m_AnnexedRegions.find(in_iRegionID)->second;
    return NULL;
}

const hash_map<UINT32, GTreaty>& GDALInterface::Treaties() const
{
    return m_Treaties;
}

const hash_map<UINT32, GWar>& GDALInterface::CurrentWars() const
{
    return m_CurrentWars;
}

const UINT8* GDALInterface::CountryDiplomaticStatuses(UINT32 in_iCountryID) const
{
    gassert(in_iCountryID > 0 && in_iCountryID <= m_iNbCountry,
            "Invalid country ID for diplomatic status");
    return m_pDiplomaticArray + (m_iNbCountry + 1) * in_iCountryID;
}

EDiplomaticStatus::Enum GDALInterface::DiplomaticStatus(UINT32 in_iFirstCountryID,
                                                       UINT32 in_iSecondCountryID) const
{
    gassert(in_iFirstCountryID <= m_iNbCountry, "Invalid first country ID for diplomatic status");
    gassert(in_iSecondCountryID <= m_iNbCountry, "Invalid second country ID for diplomatic status");
    return static_cast<EDiplomaticStatus::Enum>(
        (m_pDiplomaticArray + (m_iNbCountry + 1) * in_iFirstCountryID)[in_iSecondCountryID]);
}

const bool* GDALInterface::TradeEmbargos() const
{
    return m_pTradeEmbargos;
}

const bool* GDALInterface::WeaponTradeEmbargos() const
{
    return m_pWeaponTradeEmbargos;
}

const bool* GDALInterface::CountryTradeEmbargos(UINT32 in_iCountryID) const
{
    gassert(in_iCountryID > 0 && in_iCountryID <= m_iNbCountry, "Invalid country ID for trade embargos");
    return m_pTradeEmbargos + (m_iNbCountry + 1) * in_iCountryID;
}

const bool* GDALInterface::CountryWeaponTradeEmbargos(UINT32 in_iCountryID) const
{
    gassert(in_iCountryID > 0 && in_iCountryID <= m_iNbCountry, "Invalid country ID for weapon trade embargos");
    return m_pWeaponTradeEmbargos + (m_iNbCountry + 1) * in_iCountryID;
}

bool GDALInterface::TradeEmbargo(UINT32 in_iFirstCountryID, UINT32 in_iSecondCountryID) const
{
    gassert(in_iFirstCountryID <= m_iNbCountry, "Invalid first country ID for trade embargos");
    gassert(in_iSecondCountryID <= m_iNbCountry, "Invalid second country ID for trade embargos");
    return (m_pTradeEmbargos + (m_iNbCountry + 1) * in_iFirstCountryID)[in_iSecondCountryID];
}

bool GDALInterface::WeaponTradeEmbargo(UINT32 in_iFirstCountryID, UINT32 in_iSecondCountryID) const
{
    gassert(in_iFirstCountryID <= m_iNbCountry, "Invalid first country ID for weapon trade embargos");
    gassert(in_iSecondCountryID <= m_iNbCountry, "Invalid second country ID for weapon trade embargos");
    return (m_pWeaponTradeEmbargos + (m_iNbCountry + 1) * in_iFirstCountryID)[in_iSecondCountryID];
}

const hash_set<SWarPair>& GDALInterface::Wars() const
{
    return m_Wars;
}

bool GDALInterface::IsAtWar(UINT32 in_iCountryID) const
{
    const UINT8* l_pStatuses = CountryDiplomaticStatuses(in_iCountryID);
    const UINT32 l_iNbCountry = NbCountry();
    for(UINT32 i = 1; i <= l_iNbCountry; ++i)
    {
        if(l_pStatuses[i] == EDiplomaticStatus::Hostile)
            return true;
    }
    return false;
}

void GDALInterface::IsAtWarWith(UINT32 in_iCountryID, set<UINT32>& out_vListOfCountries) const
{
    const UINT8* l_pStatuses = CountryDiplomaticStatuses(in_iCountryID);
    const UINT32 l_iNbCountry = m_iNbCountry;
    for(UINT32 i = 1; i <= l_iNbCountry; ++i)
    {
        if(l_pStatuses[i] == EDiplomaticStatus::Hostile)
            out_vListOfCountries.insert(i);
    }
}

void GDALInterface::CountryAllies(UINT32 in_iCountryID, set<UINT32>& out_vListOfAllies) const
{
    const UINT8* l_pStatuses = CountryDiplomaticStatuses(in_iCountryID);
    for(UINT32 i = 1; i <= m_iNbCountry; ++i)
    {
        if(m_pCountryValidityArray[i] && i != in_iCountryID && l_pStatuses[i] == EDiplomaticStatus::Allied)
            out_vListOfAllies.insert(i);
    }
}

REAL32 GDALInterface::MilitarySpeed(REAL64 in_fMilitaryValue) const
{
    return 120000.f / pow(2.f, (REAL32)log10(in_fMilitaryValue * 0.0002) - 1.f);
}

REAL32 GDALInterface::MilitaryMoveDelay(EDestinationStatus::Enum in_Status,
                                       REAL32 in_fInfrastructureLevel) const
{
    REAL32 l_fBasis = 0.0f;
    REAL32 l_fVariation = 0.0f;
    switch(in_Status)
    {
    case EDestinationStatus::Home:
        l_fVariation = l_fBasis = 0.25f;
        break;
    case EDestinationStatus::Allied:
        l_fVariation = l_fBasis = 0.5f;
        break;
    case EDestinationStatus::Enemy:
        l_fVariation = l_fBasis = 2.0f;
        break;
    }
    return static_cast<REAL32>((1.0 - in_fInfrastructureLevel) * l_fVariation + l_fBasis);
}

INT32 GDALInterface::StringIdReligion(INT32 in_iReligionID)
{
   return m_vStringTableIdsReligions[in_iReligionID];
}

INT32 GDALInterface::StringIdResource(EResources::Enum in_iResourceID)
{
   return m_vStringTableIdsResources[in_iResourceID];
}

INT32 GDALInterface::StringIdRandomEvent(ERandomEvents::Enum in_RandomEvent)
{
   return m_StringTableIdsRandomEvents[in_RandomEvent];
}

INT32 GDALInterface::StringIdLanguage(INT32 in_iLanguageID)
{
   return m_vStringTableIdsLanguages[in_iLanguageID];
}

INT32 GDALInterface::StringIdPoliticalParty(INT32 in_iPoliticalPartyID)
{
   return m_vStringTableIdsPoliticalParties[in_iPoliticalPartyID];
}

INT32 GDALInterface::StringIdGvtType(INT32 in_iGvtTypeID)
{
   return m_vStringTableIdsGvtType[in_iGvtTypeID];
}

INT32 GDALInterface::StringIdObjectiveResult(EAdvisorObjectives::Enum l_Objective, bool in_bImprovement) const
{
   INT32 l_iIndex = l_Objective * 2;
   if(in_bImprovement)
      l_iIndex--;
   return m_StringTableIdsObjectiveResults[l_iIndex];
}

INT32 GDALInterface::StringIdStatus(INT32 in_iStatusID)
{
   return m_vStringTableIdsStatus[in_iStatusID];
}

bool GDALInterface::LoadCountryData()
{
    SAFE_DELETE_ARRAY(m_StringTableIdsObjectiveResults);
    m_StringTableIdsObjectiveResults = new INT32[2 * EAdvisorObjectives::Undefined];

    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EconomyTooHigh - 1] = 100985;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EconomyTooHigh] = 100986;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EconomyTooLow - 1] = 100983;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EconomyTooLow] = 100984;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::GovernmentStability - 1] = 100981;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::GovernmentStability] = 100982;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HavePositiveBudget - 1] = 100987;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HavePositiveBudget] = 100988;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HaveSpace - 1] = 100979;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HaveSpace] = 100980;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EnemiesLowStability - 1] = 100995;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EnemiesLowStability] = 100996;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EnemiesNoMilitary - 1] = 100993;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EnemiesNoMilitary] = 100994;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighSelfRelations - 1] = 101001;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighSelfRelations] = 101002;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::MeetResourceDemand - 1] = 100989;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::MeetResourceDemand] = 100990;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EnemiesNoMoney - 1] = 100999;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::EnemiesNoMoney] = 101000;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::GoodResearchLevel - 1] = 100997;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::GoodResearchLevel] = 100998;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HaveAMDS - 1] = 100991;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HaveAMDS] = 100992;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::PopulationSupport - 1] = 100977;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::PopulationSupport] = 100978;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::TooManyMilitaryUnits - 1] = 100992;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::TooManyMilitaryUnits] = 100991;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HaveMilitaryAllies - 1] = 101323;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HaveMilitaryAllies] = 101324;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HaveNoDebt - 1] = 101325;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HaveNoDebt] = 101326;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighEconomicHealth - 1] = 101327;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighEconomicHealth] = 101328;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighHumanDevelopment - 1] = 101329;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighHumanDevelopment] = 101330;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighInfrastructure - 1] = 101331;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighInfrastructure] = 101332;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighNationalSecurity - 1] = 101333;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighNationalSecurity] = 101334;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighTelecomLevel - 1] = 101335;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::HighTelecomLevel] = 101336;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::LowCorruptionLevel - 1] = 101337;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::LowCorruptionLevel] = 101338;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::MilitaryAccess - 1] = 101339;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::MilitaryAccess] = 101340;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongAirForces - 1] = 101341;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongAirForces] = 101342;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongGroundForces - 1] = 101343;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongGroundForces] = 101344;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongInfantryForces - 1] = 101345;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongInfantryForces] = 101346;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongNavalForces - 1] = 101347;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongNavalForces] = 101348;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongNuclearForces - 1] = 101349;
    m_StringTableIdsObjectiveResults[2 * EAdvisorObjectives::StrongNuclearForces] = 101350;

    m_NewsString[News::EType::BeginLowPriorityNews] = 0;
    m_NewsString[News::EType::MartialLawOn] = 100404;
    m_NewsString[News::EType::MartialLawOff] = 100405;
    m_NewsString[News::EType::PublicControlRes] = 100406;
    m_NewsString[News::EType::PrivateControlRes] = 100407;
    m_NewsString[News::EType::RaiseTaxRes] = 100408;
    m_NewsString[News::EType::LowerTaxRes] = 100409;
    m_NewsString[News::EType::RaiseGlobalModTax] = 100455;
    m_NewsString[News::EType::LowerGlobalModTax] = 100456;
    m_NewsString[News::EType::ChangeSuffrage] = 100410;
    m_NewsString[News::EType::RaiseInterestRate] = 100411;
    m_NewsString[News::EType::LowerInterestRate] = 100412;
    m_NewsString[News::EType::RaisePersonalIncomeTax] = 100413;
    m_NewsString[News::EType::LowerPersonalIncomeTax] = 100414;
    m_NewsString[News::EType::RaiseMinimumWage] = 100415;
    m_NewsString[News::EType::LowerMinimumWage] = 100416;
    m_NewsString[News::EType::DisbandUnits] = 100417;
    m_NewsString[News::EType::StartProductionUnits] = 100418;
    m_NewsString[News::EType::CancelProductionUnits] = 100419;
    m_NewsString[News::EType::BoughtUnits] = 100420;
    m_NewsString[News::EType::EndLowPriorityNews] = 0;
    m_NewsString[News::EType::BeginMediumPriorityNews] = 0;
    m_NewsString[News::EType::TakenMilitaryControl] = 100421;
    m_NewsString[News::EType::AnnexedRegions] = 100422;
    m_NewsString[News::EType::ChangedGovernmentType] = 100423;
    m_NewsString[News::EType::FallenAnarchy] = 100424;
    m_NewsString[News::EType::ChangeStatusLanguage] = 100425;
    m_NewsString[News::EType::ChangeStatusReligion] = 100426;
    m_NewsString[News::EType::IllegalizedRes] = 100427;
    m_NewsString[News::EType::LegalizedRes] = 100428;
    m_NewsString[News::EType::ChangeStatusPoliticalParties] = 100429;
    m_NewsString[News::EType::OpenedEmigration] = 100430;
    m_NewsString[News::EType::ClosedEmigration] = 100431;
    m_NewsString[News::EType::OpenedImmigration] = 100432;
    m_NewsString[News::EType::ClosedImmigration] = 100433;
    m_NewsString[News::EType::SignedCeaseFire] = 100434;
    m_NewsString[News::EType::SignedTreatyTwo] = 100435;
    m_NewsString[News::EType::SignedTreatySingle] = 100671;
    m_NewsString[News::EType::LongTermTreatySigned] = 102267;
    m_NewsString[News::EType::NuclearAttacks] = 100436;
    m_NewsString[News::EType::MoveCapital] = 100437;
    m_NewsString[News::EType::OrderedUnits] = 100438;
    m_NewsString[News::EType::ReadiedUnits] = 100439;
    m_NewsString[News::EType::ProposedTreaty] = 100440;
    m_NewsString[News::EType::BattleOver] = 100617;
    m_NewsString[News::EType::LegalizedLaw] = 100677;
    m_NewsString[News::EType::IllegalizedLaw] = 100678;
    m_NewsString[News::EType::NbChildrenLimited] = 100680;
    m_NewsString[News::EType::NbChildrenIllimited] = 100679;
    m_NewsString[News::EType::EndMediumPriorityNews] = 0;
    m_NewsString[News::EType::BeginHighPriorityNews] = 0;
    m_NewsString[News::EType::DeclareWar] = 100441;
    m_NewsString[News::EType::Conquered] = 100442;
    m_NewsString[News::EType::PeaceTreatyLiberation] = 100443;
    m_NewsString[News::EType::PeaceTreatyAnnexation] = 100444;
    m_NewsString[News::EType::AMDSResearch] = 100445;
    m_NewsString[News::EType::LaunchNuclearAttack] = 100446;
    m_NewsString[News::EType::DeclareIntentionToAnnexRegions] = 100447;
    m_NewsString[News::EType::AMDSActivation] = 100448;
    m_NewsString[News::EType::Elections] = 100681;
    m_NewsString[News::EType::EndHighPriorityNews] = 0;
    m_NewsString[News::EType::REAvalanche] = 100884;
    m_NewsString[News::EType::REBlizzard] = 100885;
    m_NewsString[News::EType::REColdWave] = 100886;
    m_NewsString[News::EType::RECyclone] = 100887;
    m_NewsString[News::EType::REDrought] = 100888;
    m_NewsString[News::EType::REEarthquake] = 100889;
    m_NewsString[News::EType::REFlood] = 100890;
    m_NewsString[News::EType::REHeatwave] = 100891;
    m_NewsString[News::EType::REHurricane] = 100892;
    m_NewsString[News::EType::REInsectInfestation] = 100893;
    m_NewsString[News::EType::RELandslide] = 100894;
    m_NewsString[News::EType::REStorm] = 100895;
    m_NewsString[News::EType::RETidalwave] = 100896;
    m_NewsString[News::EType::RETornado] = 100897;
    m_NewsString[News::EType::RETsunami] = 100898;
    m_NewsString[News::EType::RETyphoon] = 100899;
    m_NewsString[News::EType::REVolcanicEruption] = 100900;
    m_NewsString[News::EType::REWildfire] = 100901;
    m_NewsString[News::EType::REStockMarketCrash] = 100902;
    m_NewsString[News::EType::REEconomicDepression] = 100903;
    m_NewsString[News::EType::REEconomicBoom] = 100904;
    m_NewsString[News::EType::REPoorHarvest] = 100905;
    m_NewsString[News::EType::REBountifulHarvest] = 100906;
    m_NewsString[News::EType::RELivestockEpidemic] = 100907;
    m_NewsString[News::EType::REResourceDiscoveryOre] = 100908;
    m_NewsString[News::EType::REResourceDiscoveryEnergy] = 100909;
    m_NewsString[News::EType::REResourceDiscoveryWealth] = 100910;
    m_NewsString[News::EType::REEpidemic] = 100911;
    m_NewsString[News::EType::REPopulationBoom] = 100912;
    m_NewsString[News::EType::REFamine] = 100913;
    m_NewsString[News::EType::RENuclearMeltdown] = 100914;
    m_NewsString[News::EType::REChemicalSpill] = 100915;
    m_NewsString[News::EType::REIndustrialAccident] = 100916;
    m_NewsString[News::EType::REAntiGlobalProtest] = 100917;
    m_NewsString[News::EType::Assassination] = 100930;
    m_NewsString[News::EType::AssassinationFailed] = 100932;
    m_NewsString[News::EType::AssassinationFramed] = 100931;
    m_NewsString[News::EType::CoupEtat] = 100936;
    m_NewsString[News::EType::CoupEtatFailed] = 101617;
    m_NewsString[News::EType::CoupEtatFramed] = 100937;
    m_NewsString[News::EType::EspionageMilitary] = 100921;
    m_NewsString[News::EType::EspionageMilitaryFailed] = 100923;
    m_NewsString[News::EType::EspionageMilitaryFramed] = 100922;
    m_NewsString[News::EType::EspionageCivilian] = 100918;
    m_NewsString[News::EType::EspionageCivilianFailed] = 100920;
    m_NewsString[News::EType::EspionageCivilianFramed] = 100919;
    m_NewsString[News::EType::SabotageMilitary] = 100927;
    m_NewsString[News::EType::SabotageMilitaryFailed] = 100929;
    m_NewsString[News::EType::SabotageMilitaryFramed] = 100928;
    m_NewsString[News::EType::SabotageCivilian] = 100924;
    m_NewsString[News::EType::SabotageCivilianFailed] = 100926;
    m_NewsString[News::EType::SabotageCivilianFramed] = 100925;
    m_NewsString[News::EType::SocialUpheaval] = 0;
    m_NewsString[News::EType::SocialUpheavalFailed] = 0;
    m_NewsString[News::EType::SocialUpheavalFramed] = 0;
    m_NewsString[News::EType::Terrorism] = 100933;
    m_NewsString[News::EType::TerrorismFailed] = 100935;
    m_NewsString[News::EType::TerrorismFramed] = 100934;

    m_AdvisorActionsString[EAdvisorActions::DeclareMartialLaw] = 100755;
    m_AdvisorActionsString[EAdvisorActions::Alliance] = 100754;
    m_AdvisorActionsString[EAdvisorActions::Annexation] = 100742;
    m_AdvisorActionsString[EAdvisorActions::Assassination] = 100740;
    m_AdvisorActionsString[EAdvisorActions::AssumeForeignDebtGive] = 100741;
    m_AdvisorActionsString[EAdvisorActions::AssumeForeignDebtReceive] = 100750;
    m_AdvisorActionsString[EAdvisorActions::WarDeclaration] = 100747;
    m_AdvisorActionsString[EAdvisorActions::BuildAirUnits] = 100732;
    m_AdvisorActionsString[EAdvisorActions::BuildGroundUnits] = 100730;
    m_AdvisorActionsString[EAdvisorActions::BuildNavalUnits] = 100728;
    m_AdvisorActionsString[EAdvisorActions::ChangeToCommunism] = 100733;
    m_AdvisorActionsString[EAdvisorActions::DisbandNuke] = 100751;
    m_AdvisorActionsString[EAdvisorActions::ChangeToDemocracy] = 100743;
    m_AdvisorActionsString[EAdvisorActions::EnrollInfantry] = 100739;
    m_AdvisorActionsString[EAdvisorActions::ChangeToDictatorship] = 100731;
    m_AdvisorActionsString[EAdvisorActions::ChangeToMonarchy] = 100729;
    m_AdvisorActionsString[EAdvisorActions::ChangeToTheocracy] = 100727;
    m_AdvisorActionsString[EAdvisorActions::CloseEmigration] = 100734;
    m_AdvisorActionsString[EAdvisorActions::CloseImmigration] = 100757;
    m_AdvisorActionsString[EAdvisorActions::CommonMarket] = 100758;
    m_AdvisorActionsString[EAdvisorActions::LaunchNuke] = 100752;
    m_AdvisorActionsString[EAdvisorActions::CoupEtat] = 100738;
    m_AdvisorActionsString[EAdvisorActions::LowerInterestRate] = 100736;
    m_AdvisorActionsString[EAdvisorActions::LowerTaxes] = 100726;
    m_AdvisorActionsString[EAdvisorActions::CreateSpecops] = 100746;
    m_AdvisorActionsString[EAdvisorActions::CulturalExchanges] = 100748;
    m_AdvisorActionsString[EAdvisorActions::DisbandAirUnits] = 100745;
    m_AdvisorActionsString[EAdvisorActions::NuclearizeCountry] = 100753;
    m_AdvisorActionsString[EAdvisorActions::DisbandGroundUnits] = 100737;
    m_AdvisorActionsString[EAdvisorActions::RaiseInterestRate] = 100735;
    m_AdvisorActionsString[EAdvisorActions::RaiseTaxes] = 100725;
    m_AdvisorActionsString[EAdvisorActions::DisbandInfantry] = 100756;
    m_AdvisorActionsString[EAdvisorActions::TrainSpecops] = 100749;
    m_AdvisorActionsString[EAdvisorActions::DisbandNavalUnits] = 100744;
    m_AdvisorActionsString[EAdvisorActions::DisbandSpecops] = 101351;
    m_AdvisorActionsString[EAdvisorActions::EconomicAidGive] = 101352;
    m_AdvisorActionsString[EAdvisorActions::EconomicAidReceive] = 101353;
    m_AdvisorActionsString[EAdvisorActions::EconomicEmbargo] = 101354;
    m_AdvisorActionsString[EAdvisorActions::EconomicPartnership] = 101355;
    m_AdvisorActionsString[EAdvisorActions::EspionageCivilian] = 101356;
    m_AdvisorActionsString[EAdvisorActions::EspionageMilitary] = 101357;
    m_AdvisorActionsString[EAdvisorActions::FreeRegion] = 101358;
    m_AdvisorActionsString[EAdvisorActions::GiveBetterStatusRelLang] = 101359;
    m_AdvisorActionsString[EAdvisorActions::GiveWorseStatusRelLang] = 101360;
    m_AdvisorActionsString[EAdvisorActions::HumanDevelopmentCollaboration] = 101361;
    m_AdvisorActionsString[EAdvisorActions::IllegalAbortion] = 101362;
    m_AdvisorActionsString[EAdvisorActions::IllegalContraception] = 101363;
    m_AdvisorActionsString[EAdvisorActions::IllegalFreedomDemonstration] = 101364;
    m_AdvisorActionsString[EAdvisorActions::IllegalFreedomSpeech] = 101365;
    m_AdvisorActionsString[EAdvisorActions::IllimitedNbChildren] = 101366;
    m_AdvisorActionsString[EAdvisorActions::LegalAbortion] = 101367;
    m_AdvisorActionsString[EAdvisorActions::LegalContraception] = 101368;
    m_AdvisorActionsString[EAdvisorActions::LegalFreedomDemonstration] = 101369;
    m_AdvisorActionsString[EAdvisorActions::LegalFreedomSpeech] = 101370;
    m_AdvisorActionsString[EAdvisorActions::LimitedNbChildren] = 101371;
    m_AdvisorActionsString[EAdvisorActions::MilitaryTrespassingRight] = 101372;
    m_AdvisorActionsString[EAdvisorActions::NobleCause] = 101373;
    m_AdvisorActionsString[EAdvisorActions::OpenEmigration] = 101374;
    m_AdvisorActionsString[EAdvisorActions::OpenImmigration] = 101375;
    m_AdvisorActionsString[EAdvisorActions::PrivateControlResource] = 101376;
    m_AdvisorActionsString[EAdvisorActions::PublicControlResource] = 101377;
    m_AdvisorActionsString[EAdvisorActions::ResearchAmds] = 101378;
    m_AdvisorActionsString[EAdvisorActions::ResearchPartnership] = 101379;
    m_AdvisorActionsString[EAdvisorActions::SabotageCivilian] = 101380;
    m_AdvisorActionsString[EAdvisorActions::SabotageMilitary] = 101381;
    m_AdvisorActionsString[EAdvisorActions::Terrorism] = 101382;
    m_AdvisorActionsString[EAdvisorActions::TradeInRegion] = 101383;
    m_AdvisorActionsString[EAdvisorActions::TradeInResearch] = 101384;
    m_AdvisorActionsString[EAdvisorActions::TrainAirUnits] = 101385;
    m_AdvisorActionsString[EAdvisorActions::TrainGroundUnits] = 101386;
    m_AdvisorActionsString[EAdvisorActions::TrainInfantry] = 101387;
    m_AdvisorActionsString[EAdvisorActions::TrainNavalUnits] = 101388;
    m_AdvisorActionsString[EAdvisorActions::WeaponTrade] = 101389;
    m_AdvisorActionsString[EAdvisorActions::WeaponTradeEmbargo] = 101390;
    m_AdvisorActionsString[EAdvisorActions::IncreaseProduction] = 101472;
    m_AdvisorActionsString[EAdvisorActions::LowerResourceTaxes] = 101473;
    m_AdvisorActionsString[EAdvisorActions::RaiseResourceTaxes] = 101474;
    m_AdvisorActionsString[EAdvisorActions::ParkUnits] = 100772;

    m_AdvisorObjectivesString[EAdvisorObjectives::EconomyTooHigh] = 100763;
    m_AdvisorObjectivesString[EAdvisorObjectives::EconomyTooLow] = 100762;
    m_AdvisorObjectivesString[EAdvisorObjectives::GovernmentStability] = 100761;
    m_AdvisorObjectivesString[EAdvisorObjectives::HavePositiveBudget] = 100764;
    m_AdvisorObjectivesString[EAdvisorObjectives::HaveSpace] = 100760;
    m_AdvisorObjectivesString[EAdvisorObjectives::EnemiesLowStability] = 100768;
    m_AdvisorObjectivesString[EAdvisorObjectives::EnemiesNoMilitary] = 100767;
    m_AdvisorObjectivesString[EAdvisorObjectives::HighSelfRelations] = 100771;
    m_AdvisorObjectivesString[EAdvisorObjectives::MeetResourceDemand] = 100765;
    m_AdvisorObjectivesString[EAdvisorObjectives::EnemiesNoMoney] = 100770;
    m_AdvisorObjectivesString[EAdvisorObjectives::GoodResearchLevel] = 100769;
    m_AdvisorObjectivesString[EAdvisorObjectives::HaveAMDS] = 100766;
    m_AdvisorObjectivesString[EAdvisorObjectives::PopulationSupport] = 100759;
    m_AdvisorObjectivesString[EAdvisorObjectives::HaveMilitaryAllies] = 101309;
    m_AdvisorObjectivesString[EAdvisorObjectives::HaveNoDebt] = 101310;
    m_AdvisorObjectivesString[EAdvisorObjectives::HighEconomicHealth] = 101311;
    m_AdvisorObjectivesString[EAdvisorObjectives::HighHumanDevelopment] = 101312;
    m_AdvisorObjectivesString[EAdvisorObjectives::HighInfrastructure] = 101313;
    m_AdvisorObjectivesString[EAdvisorObjectives::HighNationalSecurity] = 101314;
    m_AdvisorObjectivesString[EAdvisorObjectives::HighTelecomLevel] = 101315;
    m_AdvisorObjectivesString[EAdvisorObjectives::LowCorruptionLevel] = 101316;
    m_AdvisorObjectivesString[EAdvisorObjectives::MilitaryAccess] = 101317;
    m_AdvisorObjectivesString[EAdvisorObjectives::StrongAirForces] = 101318;
    m_AdvisorObjectivesString[EAdvisorObjectives::StrongGroundForces] = 101319;
    m_AdvisorObjectivesString[EAdvisorObjectives::StrongNavalForces] = 101320;
    m_AdvisorObjectivesString[EAdvisorObjectives::StrongNuclearForces] = 101321;
    m_AdvisorObjectivesString[EAdvisorObjectives::StrongInfantryForces] = 101322;
    m_AdvisorObjectivesString[EAdvisorObjectives::TooManyMilitaryUnits] = 100773;

    m_StringTableIdsRandomEvents[ERandomEvents::Avalanche] = 100845;
    m_StringTableIdsRandomEvents[ERandomEvents::Blizzard] = 100846;
    m_StringTableIdsRandomEvents[ERandomEvents::ColdWave] = 100847;
    m_StringTableIdsRandomEvents[ERandomEvents::Cyclone] = 100848;
    m_StringTableIdsRandomEvents[ERandomEvents::Drought] = 100849;
    m_StringTableIdsRandomEvents[ERandomEvents::Earthquake] = 100850;
    m_StringTableIdsRandomEvents[ERandomEvents::Flood] = 100851;
    m_StringTableIdsRandomEvents[ERandomEvents::HeathWave] = 100852;
    m_StringTableIdsRandomEvents[ERandomEvents::Hurricane] = 100853;
    m_StringTableIdsRandomEvents[ERandomEvents::InsectInfestation] = 100854;
    m_StringTableIdsRandomEvents[ERandomEvents::Landslide] = 100855;
    m_StringTableIdsRandomEvents[ERandomEvents::Storm] = 100856;
    m_StringTableIdsRandomEvents[ERandomEvents::TidalWave] = 100857;
    m_StringTableIdsRandomEvents[ERandomEvents::Tornado] = 100858;
    m_StringTableIdsRandomEvents[ERandomEvents::Tsunami] = 100859;
    m_StringTableIdsRandomEvents[ERandomEvents::Typhoon] = 100860;
    m_StringTableIdsRandomEvents[ERandomEvents::VolcanicEruption] = 100861;
    m_StringTableIdsRandomEvents[ERandomEvents::WildFire] = 100862;
    m_StringTableIdsRandomEvents[ERandomEvents::StockMarketCrash] = 100863;
    m_StringTableIdsRandomEvents[ERandomEvents::EconomicDepression] = 100864;
    m_StringTableIdsRandomEvents[ERandomEvents::EconomicBoom] = 100865;
    m_StringTableIdsRandomEvents[ERandomEvents::PoorHarvest] = 100866;
    m_StringTableIdsRandomEvents[ERandomEvents::BountifulHarvest] = 100867;
    m_StringTableIdsRandomEvents[ERandomEvents::LivestockEpidemic] = 100868;
    m_StringTableIdsRandomEvents[ERandomEvents::ResourceDiscoveryOre] = 100869;
    m_StringTableIdsRandomEvents[ERandomEvents::ResourceDiscoveryEnergy] = 100870;
    m_StringTableIdsRandomEvents[ERandomEvents::ResourceDiscoveryWealth] = 100871;
    m_StringTableIdsRandomEvents[ERandomEvents::Epidemic] = 100872;
    m_StringTableIdsRandomEvents[ERandomEvents::PopulationBoom] = 100873;
    m_StringTableIdsRandomEvents[ERandomEvents::Famine] = 100874;
    m_StringTableIdsRandomEvents[ERandomEvents::NuclearMeltdown] = 100875;
    m_StringTableIdsRandomEvents[ERandomEvents::ChemicalSpill] = 100876;
    m_StringTableIdsRandomEvents[ERandomEvents::IndustrialAccident] = 100877;
    m_StringTableIdsRandomEvents[ERandomEvents::AntiGlobalizationProtest] = 100878;

    return true;
}

void GDALInterface::UpdateTradeEmbargos()
{
    const UINT32 l_iWidth = m_iNbCountry + 1;
    memset(m_pTradeEmbargos, 0, l_iWidth * l_iWidth * sizeof(bool));
    for(hash_map<UINT32, GTreaty>::const_iterator l_It = m_Treaties.begin();
        l_It != m_Treaties.end(); ++l_It)
    {
        const GTreaty& l_Treaty = l_It->second;
        if(!l_Treaty.Active() || l_Treaty.Type() != ETreatyType::EconomicEmbargo)
            continue;

        const set<UINT32>& l_vSideA = l_Treaty.MembersSideA(true);
        const set<UINT32>& l_vSideB = l_Treaty.MembersSideB(false);
        for(set<UINT32>::const_iterator l_A = l_vSideA.begin(); l_A != l_vSideA.end(); ++l_A)
        {
            for(set<UINT32>::const_iterator l_B = l_vSideB.begin(); l_B != l_vSideB.end(); ++l_B)
                m_pTradeEmbargos[l_iWidth * *l_A + *l_B] = true;
        }
    }
}

void GDALInterface::UpdateWeaponTradeEmbargos()
{
    const UINT32 l_iWidth = m_iNbCountry + 1;
    memset(m_pWeaponTradeEmbargos, 0, l_iWidth * l_iWidth * sizeof(bool));
    for(hash_map<UINT32, GTreaty>::const_iterator l_It = m_Treaties.begin();
        l_It != m_Treaties.end(); ++l_It)
    {
        const GTreaty& l_Treaty = l_It->second;
        if(!l_Treaty.Active() || l_Treaty.Type() != ETreatyType::WeaponTradeEmbargo)
            continue;

        const set<UINT32>& l_vSideA = l_Treaty.MembersSideA(true);
        const set<UINT32>& l_vSideB = l_Treaty.MembersSideB(false);
        for(set<UINT32>::const_iterator l_A = l_vSideA.begin(); l_A != l_vSideA.end(); ++l_A)
        {
            for(set<UINT32>::const_iterator l_B = l_vSideB.begin(); l_B != l_vSideB.end(); ++l_B)
                m_pWeaponTradeEmbargos[l_iWidth * *l_A + *l_B] = true;
        }
    }
}

void GDALInterface::UpdateDiplomaticStatuses()
{
    const UINT32 l_iWidth = m_iNbCountry + 1;
    memset(m_pDiplomaticArray, EDiplomaticStatus::Neutral, l_iWidth * l_iWidth);
    for(UINT32 i = 1; i <= m_iNbCountry; ++i)
        m_pDiplomaticArray[l_iWidth * i + i] = EDiplomaticStatus::Allied;

    for(hash_map<UINT32, GTreaty>::const_iterator l_It = m_Treaties.begin();
        l_It != m_Treaties.end(); ++l_It)
    {
        const GTreaty& l_Treaty = l_It->second;
        if(!l_Treaty.Active())
            continue;

        const set<UINT32>& l_vSideA = l_Treaty.MembersSideA(true);
        const EDiplomaticStatus::Enum l_eStatus = l_Treaty.DiplomaticStatus();
        if(l_eStatus == EDiplomaticStatus::Neutral)
            continue;

        if(l_Treaty.Type() == ETreatyType::Alliance)
        {
            for(set<UINT32>::const_iterator l_A = l_vSideA.begin(); l_A != l_vSideA.end(); ++l_A)
            {
                set<UINT32>::const_iterator l_B = l_A;
                for(++l_B; l_B != l_vSideA.end(); ++l_B)
                {
                    const UINT32 l_iA = *l_A;
                    const UINT32 l_iB = *l_B;
                    UINT8* l_pStatuses = m_pDiplomaticArray + l_iWidth * l_iA;
                    if(l_pStatuses[l_iB] != EDiplomaticStatus::Hostile)
                    {
                        l_pStatuses[l_iB] = static_cast<UINT8>(l_eStatus);
                        m_pDiplomaticArray[l_iWidth * l_iB + l_iA] = static_cast<UINT8>(l_eStatus);
                    }
                }
            }
        }
        else if(l_Treaty.Type() == ETreatyType::MilitaryAccess)
        {
            const set<UINT32>& l_vSideB = l_Treaty.MembersSideB(true);
            if(l_vSideA.size() > 0 && l_vSideB.size() > 0)
            {
                const UINT32 l_iA = *l_vSideA.begin();
                const UINT32 l_iB = *l_vSideB.begin();
                UINT8* l_pStatuses = m_pDiplomaticArray + l_iWidth * l_iA;
                const UINT8 l_iCurrentStatus = l_pStatuses[l_iB];
                if(l_iCurrentStatus != EDiplomaticStatus::Hostile && l_iCurrentStatus != EDiplomaticStatus::Allied)
                {
                    l_pStatuses[l_iB] = static_cast<UINT8>(l_eStatus);
                    m_pDiplomaticArray[l_iWidth * l_iB + l_iA] = static_cast<UINT8>(l_eStatus);
                }
            }
        }
    }

    for(hash_set<SWarPair>::const_iterator l_It = m_Wars.begin(); l_It != m_Wars.end(); ++l_It)
    {
        m_pDiplomaticArray[l_iWidth * l_It->m_iFirstCountry + l_It->m_iSecondCountry] = EDiplomaticStatus::Hostile;
        m_pDiplomaticArray[l_iWidth * l_It->m_iSecondCountry + l_It->m_iFirstCountry] = EDiplomaticStatus::Hostile;
    }
}

INT32 GDALInterface::FindNewsStringID(News::EType::Enum in_eType) const
{
    return m_NewsString[in_eType];
}

bool GDALInterface::LoadCommonConfig()
{
    GFile l_ConfigFile;
    GString l_sExtracted;
    GXMLParser l_Parser;
    if(!File(COMMON_CONFIG, l_ConfigFile))
    {
        g_Joshua.Log(GString(ERROR_CANT_FIND_FILE) + COMMON_CONFIG, MSGTYPE_FATAL_ERROR);
        return false;
    }
    if(!l_ConfigFile.Extract(l_sExtracted))
    {
        g_Joshua.Log(ERROR_EXTRACT_FILE + l_ConfigFile.Name(), MSGTYPE_FATAL_ERROR);
        return false;
    }
    GTree<GXMLNode>* l_pConfig = l_Parser.Parse(l_sExtracted);
    l_ConfigFile.Unextract();
    if(!l_pConfig)
    {
        g_Joshua.Log(ERROR_PARSING_XML_FILE + l_ConfigFile.Name(), MSGTYPE_FATAL_ERROR);
        return false;
    }

    {
        CXML_Util l_XMLUtil;
        GString l_sValue;
        if(!l_XMLUtil.Get_XML_Node_Value(l_pConfig->Root(), INFANTRY_VALUE_NODE, l_sValue))
        {
            g_Joshua.Log("Couldnt get infantry node value from common xml file");
            m_iInfantryCost = 5000;
        }
        else
        {
            m_iInfantryCost = l_sValue.ToINT32();
        }

        const CTreeXMLNode* l_pNode = l_XMLUtil.Search_Const_Node(l_pConfig->Root(), SELLING_UNIT_COST_RATIO, GString(""), NULL, 1);
        if(!l_pNode)
        {
            g_Joshua.Log(L"No nuclear missile speed node present");
            return false;
        }
        m_fSellingUnitCostRatio = l_pNode->Data().m_value.ToREAL32();
        m_fTrainingUnitTime[ETrainingLevel::Regular] = 60.875f;
        m_fTrainingUnitTime[ETrainingLevel::Veteran] = 121.75f;
        m_fTrainingUnitTime[ETrainingLevel::Elite] = 243.5f;
        m_fTrainingUnitCost[ETrainingLevel::Regular] = 25000.f;
        m_fTrainingUnitCost[ETrainingLevel::Veteran] = 100000.f;
        m_fTrainingUnitCost[ETrainingLevel::Elite] = 500000.f;

        l_pNode = l_XMLUtil.Search_Const_Node(l_pConfig->Root(), AMDS_RESEARCH_COST_NODE, GString(""), NULL, 2);
        gassert(l_pNode, L"No AMDS Research cost node present");
        m_fAMDSResearchCost = l_pNode->Data().m_value.ToREAL64();
        l_pNode = l_XMLUtil.Search_Const_Node(l_pConfig->Root(), AMDS_RESEARCH_TIME_NODE, GString(""), NULL, 2);
        gassert(l_pNode, L"No AMDS Research time node present");
        m_fAMDSResearchTimeInDays = l_pNode->Data().m_value.ToREAL32();
        l_pNode = l_XMLUtil.Search_Const_Node(l_pConfig->Root(), MILITARY_RESEARCH_NORMAL_BUDGET, L"", NULL, 2);
        gassert(l_pNode, "Should be a normal budget node");
        m_fMilitaryResearchStandardBudget = l_pNode->Data().m_value.ToREAL64();

        const CTreeXMLNode* l_pResearchDays = l_XMLUtil.Search_Const_Node(l_pConfig->Root(), MILITARY_RESEARCH_DAYS, L"", NULL, 2);
        gassert(l_pResearchDays, "Node should be present");
        for(UINT32 i = 0; i < c_iMaxResearchLevel; ++i)
        {
            l_pNode = l_XMLUtil.Search_Const_Node(l_pResearchDays, MILITARY_RESEARCH_DAYS_LVL + GString(i), L"", NULL, 2);
            gassert(l_pNode, "node should be present");
            m_MilitaryResearchTimeInDays[i] = l_pNode->Data().m_value.ToINT32();
        }

        const CTreeXMLNode* l_pProduction = l_XMLUtil.Search_Const_Node(l_pConfig->Root(), PRODUCTION_TABLE_NODE, GString(""), NULL, 2);
        gassert(l_pProduction, L"No Production Table found in .xml");
        for(UINT32 i = EUnitType::Infantry; i < EUnitType::TotalCount; ++i)
        {
            const CTreeXMLNode* l_pUnit = l_XMLUtil.Search_Const_Node(l_pProduction, c_UnitTypeXMLName[i - EUnitType::Infantry], L"", NULL, 1);
            gassert(l_pUnit, "Unit hasn't been setup for production in common.xml");
            if(l_pUnit)
            {
                const CTreeXMLNode* l_pTime = l_XMLUtil.Search_Const_Node(l_pUnit, "TimeBeforeProduction", L"", NULL, 1);
                gassert(l_pTime, "Node couldn't be found");
                const CTreeXMLNode* l_pRate = l_XMLUtil.Search_Const_Node(l_pUnit, "UnitsPerDay", L"", NULL, 1);
                gassert(l_pRate, "Node couldn't be found");
                m_ProductionTable[i].m_fInitialTimeInDays = l_pTime->Data().m_value.ToREAL64();
                m_ProductionTable[i].m_fUnitsPerDays = l_pRate->Data().m_value.ToREAL64();
            }
            else
            {
                m_ProductionTable[i].m_fInitialTimeInDays = 365.0;
                m_ProductionTable[i].m_fUnitsPerDays = 365.0;
            }
        }
    }
    LoadBombardmentPointList();
    return true;
}

GProductionInformation& GDALInterface::ProductionInformation(EUnitType::Enum in_eUnitType)
{
    gassert(in_eUnitType < EUnitType::TotalCount, "Invalid Paramanter for unit type");
    return m_ProductionTable[in_eUnitType];
}

News::ECategory::Enum GDALInterface::NewsCategory(News::EType::Enum in_eType) const
{
    switch(in_eType)
    {
    case News::EType::MartialLawOn:
    case News::EType::MartialLawOff:
    case News::EType::ChangeSuffrage:
    case News::EType::REAvalanche:
    case News::EType::REBlizzard:
    case News::EType::REColdWave:
    case News::EType::RECyclone:
    case News::EType::REDrought:
    case News::EType::REEarthquake:
    case News::EType::REFlood:
    case News::EType::REHeatwave:
    case News::EType::REHurricane:
    case News::EType::REInsectInfestation:
    case News::EType::RELandslide:
    case News::EType::REStorm:
    case News::EType::RETidalwave:
    case News::EType::RETornado:
    case News::EType::RETsunami:
    case News::EType::RETyphoon:
    case News::EType::REVolcanicEruption:
    case News::EType::REWildfire:
    case News::EType::REStockMarketCrash:
    case News::EType::REEconomicDepression:
    case News::EType::REEconomicBoom:
    case News::EType::REPoorHarvest:
    case News::EType::REBountifulHarvest:
    case News::EType::RELivestockEpidemic:
    case News::EType::REResourceDiscoveryOre:
    case News::EType::REResourceDiscoveryEnergy:
    case News::EType::REResourceDiscoveryWealth:
    case News::EType::REEpidemic:
    case News::EType::REPopulationBoom:
    case News::EType::REFamine:
    case News::EType::RENuclearMeltdown:
    case News::EType::REChemicalSpill:
    case News::EType::REIndustrialAccident:
    case News::EType::REAntiGlobalProtest:
    case News::EType::ChangedGovernmentType:
    case News::EType::FallenAnarchy:
    case News::EType::ChangeStatusLanguage:
    case News::EType::ChangeStatusReligion:
    case News::EType::ChangeStatusPoliticalParties:
    case News::EType::OpenedEmigration:
    case News::EType::ClosedEmigration:
    case News::EType::OpenedImmigration:
    case News::EType::ClosedImmigration:
    case News::EType::SignedTreatySingle:
    case News::EType::SignedTreatyTwo:
    case News::EType::MoveCapital:
    case News::EType::ProposedTreaty:
    case News::EType::LegalizedLaw:
    case News::EType::IllegalizedLaw:
    case News::EType::NbChildrenLimited:
    case News::EType::NbChildrenIllimited:
    case News::EType::LongTermTreatySigned:
    case News::EType::PeaceTreatyLiberation:
    case News::EType::PeaceTreatyAnnexation:
    case News::EType::Elections:
        return News::ECategory::Political;

    case News::EType::DisbandUnits:
    case News::EType::StartProductionUnits:
    case News::EType::CancelProductionUnits:
    case News::EType::BoughtUnits:
    case News::EType::TakenMilitaryControl:
    case News::EType::AnnexedRegions:
    case News::EType::SignedCeaseFire:
    case News::EType::NuclearAttacks:
    case News::EType::OrderedUnits:
    case News::EType::ReadiedUnits:
    case News::EType::BattleOver:
    case News::EType::EspionageMilitary:
    case News::EType::SabotageMilitary:
    case News::EType::EspionageCivilian:
    case News::EType::SabotageCivilian:
    case News::EType::SocialUpheaval:
    case News::EType::EspionageCivilianFailed:
    case News::EType::SabotageCivilianFailed:
    case News::EType::EspionageMilitaryFailed:
    case News::EType::SabotageMilitaryFailed:
    case News::EType::SocialUpheavalFailed:
    case News::EType::EspionageCivilianFramed:
    case News::EType::SabotageCivilianFramed:
    case News::EType::EspionageMilitaryFramed:
    case News::EType::SabotageMilitaryFramed:
    case News::EType::SocialUpheavalFramed:
    case News::EType::DeclareWar:
    case News::EType::Conquered:
    case News::EType::AMDSResearch:
    case News::EType::LaunchNuclearAttack:
    case News::EType::DeclareIntentionToAnnexRegions:
    case News::EType::AMDSActivation:
    case News::EType::Assassination:
    case News::EType::Terrorism:
    case News::EType::CoupEtat:
    case News::EType::AssassinationFailed:
    case News::EType::TerrorismFailed:
    case News::EType::CoupEtatFailed:
    case News::EType::AssassinationFramed:
    case News::EType::TerrorismFramed:
    case News::EType::CoupEtatFramed:
        return News::ECategory::Military;

    case News::EType::PublicControlRes:
    case News::EType::PrivateControlRes:
    case News::EType::RaiseTaxRes:
    case News::EType::LowerTaxRes:
    case News::EType::RaiseGlobalModTax:
    case News::EType::LowerGlobalModTax:
    case News::EType::RaiseInterestRate:
    case News::EType::LowerInterestRate:
    case News::EType::RaisePersonalIncomeTax:
    case News::EType::LowerPersonalIncomeTax:
    case News::EType::RaiseMinimumWage:
    case News::EType::LowerMinimumWage:
    case News::EType::IllegalizedRes:
    case News::EType::LegalizedRes:
        return News::ECategory::Economical;

    default:
        gassert(false, "Should never be reached");
        return News::ECategory::Undefined;
    }
}

UINT8 GDALInterface::NewsPriority(News::EType::Enum in_eType) const
{
    if(in_eType > News::EType::BeginLowPriorityNews && in_eType < News::EType::EndLowPriorityNews)
        return 1;
    if(in_eType > News::EType::BeginMediumPriorityNews && in_eType < News::EType::EndMediumPriorityNews)
        return 2;
    if(in_eType > News::EType::BeginHighPriorityNews && in_eType < News::EType::EndHighPriorityNews)
        return 3;

    gassert(false, "Should never be reached, means an undefined news type or a badly placed (in the enum declaration)");
    return 0;
}

GString GDALInterface::TreatyName(ETreatyType::Enum in_eTreatyType, const GString& in_sConstructorName)
{
    GString l_sTreatyName(L"");
    switch(in_eTreatyType)
    {
    case ETreatyType::Alliance:
        l_sTreatyName += Instance->GetString(EStrId::TreatyAlliance);
        break;
    case ETreatyType::Annexation:
        l_sTreatyName += Instance->GetString(EStrId::TreatyAnnexation);
        break;
    case ETreatyType::AssumeForeignDebt:
        l_sTreatyName += Instance->GetString(EStrId::TreatyAssumeForeignDebt);
        break;
    case ETreatyType::CommonMarket:
        l_sTreatyName += Instance->GetString(EStrId::TreatyCommonMarket);
        break;
    case ETreatyType::CulturalExchanges:
        l_sTreatyName += Instance->GetString(EStrId::TreatyCulturalExchanges);
        break;
    case ETreatyType::EconomicAid:
        l_sTreatyName += Instance->GetString(EStrId::TreatyEconomicAid);
        break;
    case ETreatyType::EconomicEmbargo:
        l_sTreatyName += Instance->GetString(EStrId::TreatyEconomicEmbargo);
        break;
    case ETreatyType::EconomicPartnership:
        l_sTreatyName += Instance->GetString(EStrId::TreatyEconomicPartnership);
        break;
    case ETreatyType::FreeRegion:
        l_sTreatyName += Instance->GetString(EStrId::TreatyFreeRegion);
        break;
    case ETreatyType::HumanDevelopmentCollaboration:
        l_sTreatyName += Instance->GetString(EStrId::TreatyHumanDevelopmentCollaboration);
        break;
    case ETreatyType::MilitaryAccess:
        l_sTreatyName += Instance->GetString(EStrId::TreatyMilitaryAccess);
        break;
    case ETreatyType::NobleCause:
        l_sTreatyName += Instance->GetString(EStrId::TreatyNobleCause);
        break;
    case ETreatyType::RequestMilitaryPresenceRemoval:
        l_sTreatyName += Instance->GetString(EStrId::TreatyRequestMilitaryPresenceRemoval);
        break;
    case ETreatyType::ResearchPartnership:
        l_sTreatyName += Instance->GetString(EStrId::TreatyResearchPartnership);
        break;
    case ETreatyType::War:
        l_sTreatyName += Instance->GetString(EStrId::TreatyWar);
        break;
    case ETreatyType::WeaponTrade:
        l_sTreatyName += Instance->GetString(EStrId::TreatyWeaponTrade);
        break;
    case ETreatyType::WeaponTradeEmbargo:
        l_sTreatyName += Instance->GetString(EStrId::TreatyWeaponTradeEmbargo);
        break;
    }

    l_sTreatyName += L" - " + in_sConstructorName;
    const GString l_sOriginalName(l_sTreatyName);
    const hash_map<UINT32, GTreaty>& l_Treaties = Instance->Treaties();
    UINT32 l_iNameNumber = 1;
    for(hash_map<UINT32, GTreaty>::const_iterator l_It = l_Treaties.begin(); l_It != l_Treaties.end(); ++l_It)
    {
        const GString l_sExistingName = l_It->second.Name();
        if(l_sTreatyName == l_sExistingName)
        {
            l_sTreatyName = l_sOriginalName + L" - " + GString(l_iNameNumber);
            ++l_iNameNumber;
            l_It = l_Treaties.begin();
        }
    }
    return l_sTreatyName;
}

EContinent::Enum GDALInterface::RegionContinent(UINT32 in_iRegionID) const
{
    return m_vRegionContinent[in_iRegionID];
}

EGeoGroups::Enum GDALInterface::RegionGeoGroup(UINT32 in_iRegionID) const
{
    return m_vRegionGeoGroup[in_iRegionID];
}

bool GDALInterface::RegionTouchesCountry(UINT32 in_iRegionID, UINT32 in_iAttackingCountry) const
{
    for(UINT32 i = 0; i < m_RegionGraph.Graph()[in_iRegionID].m_iNbNeighbors; ++i)
    {
        if(m_vRegionControl[m_RegionGraph.Graph()[in_iRegionID].m_pNeighborIDs[i]].m_iPolitical == in_iAttackingCountry)
            return true;
    }
    return false;
}

REAL32 GDALInterface::RelationBetweenGovernmentType(EGovernmentType::Enum in_eFirstType,
                                                     EGovernmentType::Enum in_eSecondType) const
{
    using namespace EGovernmentType;
    Enum l_eLowerType, l_eHigherType;
    if(in_eFirstType < in_eSecondType)
    {
        l_eLowerType = in_eFirstType;
        l_eHigherType = in_eSecondType;
    }
    else
    {
        l_eLowerType = in_eSecondType;
        l_eHigherType = in_eFirstType;
    }

    if(l_eLowerType == l_eHigherType)
    {
        if(l_eLowerType == Monarchy)
            return c_fRelationsGvtTypeSameMonarchy;
        return c_fRelationsGvtTypeSame;
    }

    if(l_eLowerType == Theocracy)
    {
        if(l_eHigherType == Monarchy)
            return c_fRelationsGvtTypeClose;
        if(l_eHigherType == Communist || l_eHigherType == MultiPartyDemocracy)
            return c_fRelationsGvtTypeFar;
    }
    else if(l_eLowerType == MilitaryDictatorship)
    {
        if(l_eHigherType == Communist || l_eHigherType == SinglePartyDemocracy)
            return c_fRelationsGvtTypeFar;
        if(l_eHigherType == MultiPartyDemocracy)
            return c_fRelationsGvtTypeVeryFar;
    }
    else if(l_eLowerType == Monarchy)
    {
        if(l_eHigherType == Communist || l_eHigherType == MultiPartyDemocracy)
            return c_fRelationsGvtTypeFar;
    }
    else if(l_eLowerType == Communist)
    {
        if(l_eHigherType == SinglePartyDemocracy || l_eHigherType == MultiPartyDemocracy)
            return c_fRelationsGvtTypeFar;
    }
    else if(l_eLowerType == SinglePartyDemocracy)
    {
        // BUG: Equal types have already returned, so this penalty is unreachable.
        if(l_eHigherType == SinglePartyDemocracy)
            return c_fRelationsGvtTypeFar;
    }

    return c_fRelationsGvtTypeNeutral;
}

EEHECategory::Enum GDALInterface::EHEObjectiveCategory(UINT32 in_iObjectiveID) const
{
    switch(in_iObjectiveID)
    {
    case EAdvisorObjectives::EconomyTooLow:
    case EAdvisorObjectives::EconomyTooHigh:
    case EAdvisorObjectives::HavePositiveBudget:
    case EAdvisorObjectives::MeetResourceDemand:
    case EAdvisorObjectives::LowCorruptionLevel:
    case EAdvisorObjectives::EnemiesNoMoney:
    case EAdvisorObjectives::HighEconomicHealth:
    case EAdvisorObjectives::HaveNoDebt:
        return EEHECategory::Economic;

    case EAdvisorObjectives::PopulationSupport:
    case EAdvisorObjectives::HaveSpace:
    case EAdvisorObjectives::GovernmentStability:
    case EAdvisorObjectives::EnemiesLowStability:
    case EAdvisorObjectives::HighSelfRelations:
    case EAdvisorObjectives::HighHumanDevelopment:
    case EAdvisorObjectives::HighTelecomLevel:
    case EAdvisorObjectives::HighInfrastructure:
        return EEHECategory::Politic;

    case EAdvisorObjectives::HaveAMDS:
    case EAdvisorObjectives::HaveMilitaryAllies:
    case EAdvisorObjectives::EnemiesNoMilitary:
    case EAdvisorObjectives::HighNationalSecurity:
    case EAdvisorObjectives::StrongGroundForces:
    case EAdvisorObjectives::StrongInfantryForces:
    case EAdvisorObjectives::StrongAirForces:
    case EAdvisorObjectives::StrongNavalForces:
    case EAdvisorObjectives::StrongNuclearForces:
    case EAdvisorObjectives::GoodResearchLevel:
    case EAdvisorObjectives::MilitaryAccess:
        return EEHECategory::Military;

    default:
        gassert(false, "GDALInterface::EHEObjectiveCategory: Unidentified objective id");
        return EEHECategory::Undefined;
    }
}

EEHECategory::Enum GDALInterface::EHEActionCategory(UINT32 in_iActionID) const
{
    switch(in_iActionID)
    {
    case EAdvisorActions::RaiseTaxes:
    case EAdvisorActions::LowerTaxes:
    case EAdvisorActions::RaiseInterestRate:
    case EAdvisorActions::LowerInterestRate:
    case EAdvisorActions::IncreaseProduction:
    case EAdvisorActions::RaiseResourceTaxes:
    case EAdvisorActions::LowerResourceTaxes:
    case EAdvisorActions::PrivateControlResource:
    case EAdvisorActions::PublicControlResource:
        return EEHECategory::Economic;

    case EAdvisorActions::DeclareMartialLaw:
    case EAdvisorActions::ChangeToDemocracy:
    case EAdvisorActions::ChangeToMonarchy:
    case EAdvisorActions::ChangeToCommunism:
    case EAdvisorActions::ChangeToTheocracy:
    case EAdvisorActions::ChangeToDictatorship:
    case EAdvisorActions::GiveBetterStatusRelLang:
    case EAdvisorActions::GiveWorseStatusRelLang:
    case EAdvisorActions::LegalFreedomSpeech:
    case EAdvisorActions::IllegalFreedomSpeech:
    case EAdvisorActions::LegalFreedomDemonstration:
    case EAdvisorActions::IllegalFreedomDemonstration:
    case EAdvisorActions::IllimitedNbChildren:
    case EAdvisorActions::LimitedNbChildren:
    case EAdvisorActions::LegalAbortion:
    case EAdvisorActions::IllegalAbortion:
    case EAdvisorActions::LegalContraception:
    case EAdvisorActions::IllegalContraception:
    case EAdvisorActions::Alliance:
    case EAdvisorActions::Annexation:
    case EAdvisorActions::FreeRegion:
    case EAdvisorActions::CulturalExchanges:
    case EAdvisorActions::NobleCause:
    case EAdvisorActions::ResearchPartnership:
    case EAdvisorActions::HumanDevelopmentCollaboration:
    case EAdvisorActions::EconomicPartnership:
    case EAdvisorActions::CommonMarket:
    case EAdvisorActions::EconomicAidGive:
    case EAdvisorActions::EconomicAidReceive:
    case EAdvisorActions::AssumeForeignDebtGive:
    case EAdvisorActions::AssumeForeignDebtReceive:
    case EAdvisorActions::EconomicEmbargo:
    case EAdvisorActions::WeaponTrade:
    case EAdvisorActions::WeaponTradeEmbargo:
    case EAdvisorActions::CloseEmigration:
    case EAdvisorActions::CloseImmigration:
    case EAdvisorActions::OpenEmigration:
    case EAdvisorActions::OpenImmigration:
    case EAdvisorActions::TradeInRegion:
    case EAdvisorActions::TradeInResearch:
        return EEHECategory::Politic;

    case EAdvisorActions::Assassination:
    case EAdvisorActions::TrainSpecops:
    case EAdvisorActions::DisbandSpecops:
    case EAdvisorActions::DisbandNuke:
    case EAdvisorActions::LaunchNuke:
    case EAdvisorActions::NuclearizeCountry:
    case EAdvisorActions::CreateSpecops:
    case EAdvisorActions::WarDeclaration:
    case EAdvisorActions::MilitaryTrespassingRight:
    case EAdvisorActions::ResearchAmds:
    case EAdvisorActions::TrainInfantry:
    case EAdvisorActions::EnrollInfantry:
    case EAdvisorActions::DisbandInfantry:
    case EAdvisorActions::TrainGroundUnits:
    case EAdvisorActions::BuildGroundUnits:
    case EAdvisorActions::DisbandGroundUnits:
    case EAdvisorActions::TrainAirUnits:
    case EAdvisorActions::BuildAirUnits:
    case EAdvisorActions::DisbandAirUnits:
    case EAdvisorActions::TrainNavalUnits:
    case EAdvisorActions::BuildNavalUnits:
    case EAdvisorActions::DisbandNavalUnits:
    case EAdvisorActions::EspionageCivilian:
    case EAdvisorActions::EspionageMilitary:
    case EAdvisorActions::Terrorism:
    case EAdvisorActions::CoupEtat:
    case EAdvisorActions::SabotageCivilian:
    case EAdvisorActions::SabotageMilitary:
        return EEHECategory::Military;

    default:
        gassert(false, "GDALInterface::EHEActionCategory: Unidentified action id");
        return EEHECategory::Undefined;
    }
}

INT32 GDALInterface::StringIdAdvisorAction(EAdvisorActions::Enum in_eAction) const
{
   return m_AdvisorActionsString[in_eAction];
}

INT32 GDALInterface::StringIdAdvisorObjective(EAdvisorObjectives::Enum in_eObjective) const
{
   return m_AdvisorObjectivesString[in_eObjective];
}

void GDALInterface::ComputeTotalUnitsValue(UINT32 in_iCountryID)
{
    GCountryUnitValue& l_Values = m_vCountryUnitValues[in_iCountryID];
    memset(l_Values.m_pValues, 0, sizeof(l_Values.m_pValues));

    const set<UINT32>& l_GroupIDs = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID);
    for(set<UINT32>::const_iterator l_GroupIt = l_GroupIDs.begin();
        l_GroupIt != l_GroupIDs.end(); ++l_GroupIt)
    {
        const GUnitGroup* l_pGroup = (const GUnitGroup*)g_Joshua.UnitManager().UnitGroup(*l_GroupIt);
        gassert(l_pGroup, "GDALInterface::ComputeTotalUnitsValue(): unit group fucked");
        l_Values.m_pValues[EUnitCategory::ItemCount] += (REAL32)l_pGroup->Value();

        for(vector<SDK::Combat::GUnit*>::const_iterator l_UnitIt = l_pGroup->Units().begin();
            l_UnitIt != l_pGroup->Units().end(); ++l_UnitIt)
        {
            const GUnit* l_pUnit = (const GUnit*)*l_UnitIt;
            const GUnitDesign* l_pDesign = (const GUnitDesign*)l_pUnit->Design();
            const INT32 l_iQuantity = (INT32)l_pUnit->Qty();
            l_Values.m_pValues[l_pDesign->Type()->Category()] += l_iQuantity * l_pDesign->Cost();
        }
    }
}

REAL32 GDALInterface::TotalUnitsValueWithAllies(UINT32 in_iCountryID) const
{
    set<UINT32> l_Countries;
    CountryAllies(in_iCountryID, l_Countries);
    l_Countries.insert(in_iCountryID);

    REAL32 l_fValue = 0.0f;
    for(set<UINT32>::const_iterator l_It = l_Countries.begin(); l_It != l_Countries.end(); ++l_It)
        l_fValue += TotalUnitsValue(*l_It);
    return l_fValue;
}

UINT32 GDALInterface::TotalUnitType(UINT32 in_iCountryID, EUnitType::Enum in_eUnitType) const
{
    UINT32 l_iTotal = 0;
    const set<UINT32>& l_GroupIDs = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID);
    for(set<UINT32>::const_iterator l_GroupIt = l_GroupIDs.begin();
        l_GroupIt != l_GroupIDs.end(); ++l_GroupIt)
    {
        const SDK::Combat::GUnitGroup* l_pGroup = g_Joshua.UnitManager().UnitGroup(*l_GroupIt);
        gassert(l_pGroup, "GDataAccessLayerServer::TotalUnitType(): unit group invalid");
        if(l_pGroup)
        {
            for(vector<SDK::Combat::GUnit*>::const_iterator l_UnitIt = l_pGroup->Units().begin();
                l_UnitIt != l_pGroup->Units().end(); ++l_UnitIt)
            {
                const GUnit* l_pUnit = (const GUnit*)*l_UnitIt;
                const GUnitDesign* l_pDesign = (const GUnitDesign*)l_pUnit->Design();
                if(l_pDesign->Type()->Id() == (UINT32)in_eUnitType)
                    l_iTotal += l_pUnit->Qty();
            }
        }
    }
    return l_iTotal;
}

INT32 GDALInterface::TotalUnitsRaw(UINT32 in_iCountryID, UINT32 in_iUnitType) const
{
    INT32 l_iTotal = 0;
    const set<UINT32>& l_GroupIDs = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryID);
    for(set<UINT32>::const_iterator l_Group = l_GroupIDs.begin(); l_Group != l_GroupIDs.end(); ++l_Group)
    {
        const SDK::Combat::GUnitGroup* l_pGroup = g_Joshua.UnitManager().UnitGroup(*l_Group);
        const vector<SDK::Combat::GUnit*>& l_vUnits = l_pGroup->Units();
        for(vector<SDK::Combat::GUnit*>::const_iterator l_Unit = l_vUnits.begin();
            l_Unit != l_vUnits.end(); ++l_Unit)
        {
            const GUnit* l_pUnit = static_cast<const GUnit*>(*l_Unit);
            const GUnitDesign* l_pDesign = static_cast<const GUnitDesign*>(l_pUnit->Design());
            if(in_iUnitType == 0 || l_pDesign->Type()->Id() == in_iUnitType)
                l_iTotal += l_pUnit->Qty();
        }
    }
    return l_iTotal;
}

void GDALInterface::FindUnitTypeRanks(UINT32 in_iCountryID,
                                    INT32& out_iInfantryRank,
                                    INT32& out_iGroundRank,
                                    INT32& out_iAirRank,
                                    INT32& out_iNavalRank) const
{
    std::vector<REAL32> l_vInfantry;
    std::vector<REAL32> l_vGround;
    std::vector<REAL32> l_vAir;
    std::vector<REAL32> l_vNaval;
    const UINT32 l_iCountryCount = NbCountry();
    for(UINT32 i = 1; i <= l_iCountryCount; ++i)
    {
        l_vInfantry.push_back(TotalUnitsValue(i, EUnitCategory::Infantry));
        l_vGround.push_back(TotalUnitsValue(i, EUnitCategory::Ground));
        l_vAir.push_back(TotalUnitsValue(i, EUnitCategory::Air));
        l_vNaval.push_back(TotalUnitsValue(i, EUnitCategory::Naval));
    }

    const REAL32 l_fInfantry = TotalUnitsValue(in_iCountryID, EUnitCategory::Infantry);
    const REAL32 l_fGround = TotalUnitsValue(in_iCountryID, EUnitCategory::Ground);
    const REAL32 l_fAir = TotalUnitsValue(in_iCountryID, EUnitCategory::Air);
    const REAL32 l_fNaval = TotalUnitsValue(in_iCountryID, EUnitCategory::Naval);

    std::sort(l_vInfantry.begin(), l_vInfantry.end());
    out_iInfantryRank = l_iCountryCount -
        (std::find(l_vInfantry.begin(), l_vInfantry.end(), l_fInfantry) - l_vInfantry.begin());
    std::sort(l_vGround.begin(), l_vGround.end());
    out_iGroundRank = l_iCountryCount -
        (std::find(l_vGround.begin(), l_vGround.end(), l_fGround) - l_vGround.begin());
    std::sort(l_vAir.begin(), l_vAir.end());
    out_iAirRank = l_iCountryCount -
        (std::find(l_vAir.begin(), l_vAir.end(), l_fAir) - l_vAir.begin());
    std::sort(l_vNaval.begin(), l_vNaval.end());
    out_iNavalRank = l_iCountryCount -
        (std::find(l_vNaval.begin(), l_vNaval.end(), l_fNaval) - l_vNaval.begin());
}

REAL32 GDALInterface::ProductionSpeedCostModificator(UINT16 in_iSpeedLevel)
{
    // IsBuildUnitsOk tests normal speed separately before the unsigned comparison.
    if(in_iSpeedLevel == 0)
        return 1.0f;
    if(in_iSpeedLevel > 0)
        return 2.5f;
    return 1.0f;
}

REAL32 GDALInterface::SellingUnitCostRatio() const
{
    return m_fSellingUnitCostRatio;
}

REAL32 GDALInterface::TrainingUnitCost(ETrainingLevel::Enum in_eTrainingLevel) const
{
    gassert(in_eTrainingLevel >= ETrainingLevel::Regular && in_eTrainingLevel <= ETrainingLevel::Elite,
            "Training Level data doesn't exist");
    return m_fTrainingUnitCost[in_eTrainingLevel];
}

REAL32 GDALInterface::TrainingUnitTime(ETrainingLevel::Enum in_eTrainingLevel) const
{
    gassert(in_eTrainingLevel >= ETrainingLevel::Regular && in_eTrainingLevel <= ETrainingLevel::Elite,
            "Training Level data doesn't exist");
    return m_fTrainingUnitTime[in_eTrainingLevel];
}

GString GDALInterface::ConvertCellStateToString(ECovertActionsCellState::Enum in_State)
{
   switch(in_State)
   {
   case ECovertActionsCellState::InCreation:       return GetString(EStrId::CellInCreation);
   case ECovertActionsCellState::Dormant:          return GetString(EStrId::CellDormant);
   case ECovertActionsCellState::GettingReady:     return GetString(EStrId::CellGettingReady);
   case ECovertActionsCellState::Active:           return GetString(EStrId::CellActive);
   case ECovertActionsCellState::Training:         return GetString(EStrId::CellTraining);
   case ECovertActionsCellState::InTransit:        return GetString(EStrId::CellInTransit);
   case ECovertActionsCellState::PreparingMission: return GetString(EStrId::CellPreparingMission);
   case ECovertActionsCellState::ReadyToExecute:   return GetString(EStrId::CellReadyToExecute);
   }
   return L"";
}

ECovertActionsCellState::Enum GDALInterface::ConvertCellStateToEnum(GString in_sState)
{
   if(in_sState == GetString(EStrId::CellInCreation))
      return ECovertActionsCellState::InCreation;
   if(in_sState == GetString(EStrId::CellDormant))
      return ECovertActionsCellState::Dormant;
   if(in_sState == GetString(EStrId::CellGettingReady))
      return ECovertActionsCellState::GettingReady;
   if(in_sState == GetString(EStrId::CellActive))
      return ECovertActionsCellState::Active;
   if(in_sState == GetString(EStrId::CellTraining))
      return ECovertActionsCellState::Training;
   if(in_sState == GetString(EStrId::CellInTransit))
      return ECovertActionsCellState::InTransit;
   if(in_sState == GetString(EStrId::CellPreparingMission))
      return ECovertActionsCellState::PreparingMission;
   if(in_sState == GetString(EStrId::CellReadyToExecute))
      return ECovertActionsCellState::ReadyToExecute;
   return ECovertActionsCellState::Undefined;
}

UINT32 GDALInterface::ConvertMissionTypeStrID(ECovertActionsMissionType::Enum in_Type)
{
   switch(in_Type)
   {
   case ECovertActionsMissionType::Sabotage:       return EStrId::MissionTypeSabotage;
   case ECovertActionsMissionType::SocialUpheaval: return EStrId::MissionTypeSocialUpheaval;
   case ECovertActionsMissionType::Assassination:  return EStrId::MissionTypeAssassination;
   case ECovertActionsMissionType::Espionage:      return EStrId::MissionTypeEspionage;
   case ECovertActionsMissionType::Terrorism:      return EStrId::MissionTypeTerrorism;
   case ECovertActionsMissionType::CoupEtat:       return EStrId::MissionTypeCoupEtat;
   }
   return 0;
}

GString GDALInterface::ConvertMissionTypeToString(ECovertActionsMissionType::Enum in_Type)
{
   return GetString(ConvertMissionTypeStrID(in_Type));
}

ECovertActionsMissionType::Enum GDALInterface::ConvertMissionTypeToEnum(GString in_sType)
{
   if(in_sType == GetString(EStrId::MissionTypeSabotage))
      return ECovertActionsMissionType::Sabotage;
   if(in_sType == GetString(EStrId::MissionTypeSocialUpheaval))
      return ECovertActionsMissionType::SocialUpheaval;
   if(in_sType == GetString(EStrId::MissionTypeAssassination))
      return ECovertActionsMissionType::Assassination;
   if(in_sType == GetString(EStrId::MissionTypeEspionage))
      return ECovertActionsMissionType::Espionage;
   if(in_sType == GetString(EStrId::MissionTypeTerrorism))
      return ECovertActionsMissionType::Terrorism;
   if(in_sType == GetString(EStrId::MissionTypeCoupEtat))
      return ECovertActionsMissionType::CoupEtat;
   return ECovertActionsMissionType::Undefined;
}

GString GDALInterface::ConvertTargetSectorToString(ECovertActionsTargetSector::Enum in_Target)
{
   switch(in_Target)
   {
   case ECovertActionsTargetSector::Civilian: return GetString(EStrId::MissionTargetCivilian);
   case ECovertActionsTargetSector::Military: return GetString(EStrId::MissionTargetMilitary);
   }
   return L"";
}

ECovertActionsTargetSector::Enum GDALInterface::ConvertTargetSectorToEnum(GString in_sTarget)
{
   if(in_sTarget == GetString(EStrId::MissionTargetCivilian))
      return ECovertActionsTargetSector::Civilian;
   if(in_sTarget == GetString(EStrId::MissionTargetMilitary))
      return ECovertActionsTargetSector::Military;
   return ECovertActionsTargetSector::Undefined;
}

GString GDALInterface::ConvertMissionComplexityToString(ECovertActionsMissionComplexity::Enum in_Complexity)
{
   switch(in_Complexity)
   {
   case ECovertActionsMissionComplexity::Low:    return GetString(EStrId::MissionComplexityLow);
   case ECovertActionsMissionComplexity::Medium: return GetString(EStrId::MissionComplexityMedium);
   case ECovertActionsMissionComplexity::High:   return GetString(EStrId::MissionComplexityHigh);
   }
   return L"";
}

ECovertActionsMissionComplexity::Enum GDALInterface::ConvertMissionComplexityToEnum(GString in_sComplexity)
{
   if(in_sComplexity == GetString(EStrId::MissionComplexityLow))
      return ECovertActionsMissionComplexity::Low;
   if(in_sComplexity == GetString(EStrId::MissionComplexityMedium))
      return ECovertActionsMissionComplexity::Medium;
   if(in_sComplexity == GetString(EStrId::MissionComplexityHigh))
      return ECovertActionsMissionComplexity::High;
   return ECovertActionsMissionComplexity::Undefined;
}

GString GDALInterface::ConvertCellTrainingToString(ECovertActionCellTraining::Enum in_Training)
{
   switch(in_Training)
   {
   case ECovertActionCellTraining::Recruit: return GetString(EStrId::TrainingRecruit);
   case ECovertActionCellTraining::Regular: return GetString(EStrId::TrainingRegular);
   case ECovertActionCellTraining::Veteran: return GetString(EStrId::TrainingVeteran);
   case ECovertActionCellTraining::Elite:   return GetString(EStrId::TrainingElite);
   }
   return L"";
}

ECovertActionCellTraining::Enum GDALInterface::ConvertCellTrainingToEnum(GString in_sTraining)
{
   if(in_sTraining == GetString(EStrId::TrainingRecruit))
      return ECovertActionCellTraining::Recruit;
   if(in_sTraining == GetString(EStrId::TrainingRegular))
      return ECovertActionCellTraining::Regular;
   if(in_sTraining == GetString(EStrId::TrainingVeteran))
      return ECovertActionCellTraining::Veteran;
   if(in_sTraining == GetString(EStrId::TrainingElite))
      return ECovertActionCellTraining::Elite;
   return ECovertActionCellTraining::Recruit;
}

EResources::Enum GDALInterface::ConvertResourcesToEnum(const GString& in_sResourceName)
{
   if(in_sResourceName == GetString(100359))
      return EResources::Cereals;
   if(in_sResourceName == GetString(100360))
      return EResources::Vegetable_Fruits;
   if(in_sResourceName == GetString(100361))
      return EResources::Meat;
   if(in_sResourceName == GetString(100362))
      return EResources::Dairy;
   if(in_sResourceName == GetString(100363))
      return EResources::Tobacco;
   if(in_sResourceName == GetString(100364))
      return EResources::Drugs;
   if(in_sResourceName == GetString(100365))
      return EResources::Electricity;
   if(in_sResourceName == GetString(100366))
      return EResources::Fossile_Fuels;
   if(in_sResourceName == GetString(100367))
      return EResources::Wood_Paper;
   if(in_sResourceName == GetString(100368))
      return EResources::Minerals;
   if(in_sResourceName == GetString(100369))
      return EResources::Iron_Steel;
   if(in_sResourceName == GetString(100370))
      return EResources::Precious_Stones;
   if(in_sResourceName == GetString(100371))
      return EResources::Fabrics;
   if(in_sResourceName == GetString(100372))
      return EResources::Plastics;
   if(in_sResourceName == GetString(100373))
      return EResources::Chemicals;
   if(in_sResourceName == GetString(100374))
      return EResources::Pharmaceuticals;
   if(in_sResourceName == GetString(100375))
      return EResources::Appliances;
   if(in_sResourceName == GetString(100376))
      return EResources::Vehicules;
   if(in_sResourceName == GetString(100377))
      return EResources::Machinery;
   if(in_sResourceName == GetString(100378))
      return EResources::Commodities;
   if(in_sResourceName == GetString(100379))
      return EResources::Luxury_Commodities;
   if(in_sResourceName == GetString(100380))
      return EResources::Construction;
   if(in_sResourceName == GetString(100381))
      return EResources::Engineering;
   if(in_sResourceName == GetString(100382))
      return EResources::Health_Care;
   if(in_sResourceName == GetString(100383))
      return EResources::Retail;
   if(in_sResourceName == GetString(100384))
      return EResources::Legal_Services;
   if(in_sResourceName == GetString(100385))
      return EResources::Marketing_Advertising;
   return EResources::Cereals;
}

GString GDALInterface::ConvertResourcesToString(const EResources::Enum& in_eResource)
{
   switch(in_eResource)
   {
   case EResources::Cereals:              return GetString(100359);
   case EResources::Vegetable_Fruits:     return GetString(100360);
   case EResources::Meat:                 return GetString(100361);
   case EResources::Dairy:                return GetString(100362);
   case EResources::Tobacco:              return GetString(100363);
   case EResources::Drugs:                return GetString(100364);
   case EResources::Electricity:          return GetString(100365);
   case EResources::Fossile_Fuels:        return GetString(100366);
   case EResources::Wood_Paper:           return GetString(100367);
   case EResources::Minerals:             return GetString(100368);
   case EResources::Iron_Steel:           return GetString(100369);
   case EResources::Precious_Stones:      return GetString(100370);
   case EResources::Fabrics:              return GetString(100371);
   case EResources::Plastics:             return GetString(100372);
   case EResources::Chemicals:            return GetString(100373);
   case EResources::Pharmaceuticals:      return GetString(100374);
   case EResources::Appliances:           return GetString(100375);
   case EResources::Vehicules:            return GetString(100376);
   case EResources::Machinery:            return GetString(100377);
   case EResources::Commodities:          return GetString(100378);
   case EResources::Luxury_Commodities:   return GetString(100379);
   case EResources::Construction:         return GetString(100380);
   case EResources::Engineering:          return GetString(100381);
   case EResources::Health_Care:          return GetString(100382);
   case EResources::Retail:               return GetString(100383);
   case EResources::Legal_Services:       return GetString(100384);
   case EResources::Marketing_Advertising:return GetString(100385);
   }
   return L"";
}

EUnitCategory::Enum GDALInterface::ConvertUnitCategoryToEnum(const GString& in_sUnitCategoryName)
{
   if(in_sUnitCategoryName == GetString(EStrId::UnitTypeGround))
      return EUnitCategory::Ground;
   if(in_sUnitCategoryName == GetString(EStrId::UnitTypeAir))
      return EUnitCategory::Air;
   if(in_sUnitCategoryName == GetString(EStrId::UnitTypeNaval))
      return EUnitCategory::Naval;
   if(in_sUnitCategoryName == GetString(EStrId::UnitTypeStrategic))
      return EUnitCategory::Nuclear;
   return EUnitCategory::ItemCount;
}

GString GDALInterface::ConvertUnitCategoryToString(const EUnitCategory::Enum& in_eUnitCategory)
{
   switch(in_eUnitCategory)
   {
   case EUnitCategory::Ground:  return GetString(EStrId::UnitTypeGround);
   case EUnitCategory::Air:     return GetString(EStrId::UnitTypeAir);
   case EUnitCategory::Naval:   return GetString(EStrId::UnitTypeNaval);
   case EUnitCategory::Nuclear: return GetString(EStrId::UnitTypeStrategic);
   }
   return L"";
}

REAL64 GDALInterface::AMDSResearchCost() const
{
    return m_fAMDSResearchCost;
}

REAL32 GDALInterface::AMDSResearchTimeDays() const
{
    return m_fAMDSResearchTimeInDays;
}

UINT32* GDALInterface::MilitaryResearchTimeInDays() const
{
    return const_cast<UINT32*>(m_MilitaryResearchTimeInDays);
}

REAL64 GDALInterface::MilitaryResearchStdBudget() const
{
    return m_fMilitaryResearchStandardBudget;
}

REAL64 GDALInterface::CovertActionCellSetupCost(ECovertActionCellTraining::Enum in_eTraining)
{
    REAL64 l_fCost = 0.0;
    switch(in_eTraining)
    {
    case ECovertActionCellTraining::Regular:
        l_fCost = c_fCellCreationCost + c_fCellTrainingCostRegular;
        break;
    case ECovertActionCellTraining::Recruit:
        l_fCost = c_fCellCreationCost;
        break;
    case ECovertActionCellTraining::Veteran:
        l_fCost = c_fCellCreationCost + c_fCellTrainingCostVeteran;
        break;
    case ECovertActionCellTraining::Elite:
        l_fCost = c_fCellCreationCost + c_fCellTrainingCostElite;
        break;
    }
    return l_fCost;
}

void GDALInterface::UpdateCountryUnitValues()
{
    for(UINT32 i = 1; i <= m_iNbCountry; ++i)
    {
        if(m_vCountryUnitValues[i].m_iDirtyFlag)
        {
            ComputeTotalUnitsValue(i);
            m_vCountryUnitValues[i].m_iDirtyFlag = 0;
        }
    }
}

REAL32 GDALInterface::TotalUnitsValue(UINT32 in_iCountryID, EUnitCategory::Enum in_eCategory) const
{
    return m_vCountryUnitValues[in_iCountryID].m_pValues[in_eCategory];
}

void GDALInterface::DirtyCountryUnits(UINT32 in_iCountryID)
{
    m_vCountryUnitValues[in_iCountryID].m_iDirtyFlag = 1;
}

void GDALInterface::LoadBombardmentPointList()
{
    GFile l_File;
    const bool l_bFound = g_Joshua.FileManager()->File(c_sBombardmentPointsFile, l_File);
    gassert(l_bFound, "Should be able to access bombardment points file");
    l_File.Open();

    UINT32 l_iNbRegions;
    l_File.Read(&l_iNbRegions, sizeof(l_iNbRegions));
    m_vBombardmentPointsByRegion.resize(l_iNbRegions + 1);
    for(UINT32 i = 1; i < l_iNbRegions; ++i)
    {
        UINT32 l_iRegionId;
        UINT32 l_iNbPointsForRegion;
        l_File.Read(&l_iRegionId, sizeof(l_iRegionId));
        l_File.Read(&l_iNbPointsForRegion, sizeof(l_iNbPointsForRegion));
        for(UINT32 j = 0; j < l_iNbPointsForRegion; ++j)
        {
            REAL32 x;
            REAL32 y;
            l_File.Read(&x, sizeof(x));
            l_File.Read(&y, sizeof(y));
            GVector2D<REAL32> l_BombardPoint(x, y);
            m_vBombardmentPointsByRegion[l_iRegionId].push_back(l_BombardPoint);
        }
    }
    l_File.Close();
}

const vector<GVector2D<REAL32> >& GDALInterface::RegionBombardmentPoints(UINT32 in_iRegionId) const
{
    gassert(in_iRegionId < m_vBombardmentPointsByRegion.size(), "Trying to access inexisting region");
    return m_vBombardmentPointsByRegion[in_iRegionId];
}

bool GDALInterface::ClosestBombardmentPoint(UINT32 in_iRegionID,
                                            const GVector2D<REAL32>& in_ActualPosition,
                                            GVector2D<REAL32>& out_ClosestPoint)
{
    const vector<GVector2D<REAL32> >& l_vPoints = RegionBombardmentPoints(in_iRegionID);
    if(l_vPoints.empty())
        return false;

    const GVector2D<REAL32>* l_pClosest = &l_vPoints.front();
    REAL32 l_fClosestDistance = 1.0e37f;
    for(UINT32 i = 0; i < l_vPoints.size(); ++i)
    {
        const REAL32 l_fDistance = in_ActualPosition.DistanceSquared(l_vPoints[i]);
        if(l_fDistance < l_fClosestDistance)
        {
            l_fClosestDistance = l_fDistance;
            l_pClosest = &l_vPoints[i];
        }
    }

    out_ClosestPoint = *l_pClosest;
    return true;
}

bool GDALInterface::RandomBombardmentPoint(UINT32 in_iRegionID, GVector2D<REAL32>& out_ClosestPoint)
{
    const vector<GVector2D<REAL32> >& l_vPoints = RegionBombardmentPoints(in_iRegionID);
    if(l_vPoints.size() == 0)
        return false;

    const REAL32 l_fRandom = SDK::Combat::GManager::Instance().RandomReal();
    const UINT32 l_iPoint = static_cast<UINT32>(l_vPoints.size() * l_fRandom);
    out_ClosestPoint = l_vPoints[min(l_vPoints.size() - 1, l_iPoint)];
    return true;
}

vector<UINT32> GDALInterface::BombardableRegions(UINT32 in_iCountryID)
{
    vector<UINT32> l_vBombardableRegions;
    const set<UINT32>& l_Regions = CountryPoliticalControl(in_iCountryID);
    for(set<UINT32>::const_iterator l_It = l_Regions.begin(); l_It != l_Regions.end(); ++l_It)
    {
        if(m_vBombardmentPointsByRegion[*l_It].size() != 0)
            l_vBombardableRegions.push_back(*l_It);
    }
    return l_vBombardableRegions;
}

vector<SDK::Combat::GUnitGroup*> GDALInterface::UnitGroupsThatCanBombard(UINT32 in_iCountryId)
{
    vector<SDK::Combat::GUnitGroup*> l_vGroups;
    const set<UINT32>& l_GroupIDs = g_Joshua.UnitManager().CountryUnitGroups(in_iCountryId);
    for(set<UINT32>::const_iterator l_It = l_GroupIDs.begin(); l_It != l_GroupIDs.end(); ++l_It)
    {
        GUnitGroup* l_pGroup = static_cast<GUnitGroup*>(g_Joshua.UnitManager().UnitGroup(*l_It));
        if(l_pGroup->CanPerformOffShoreBombardment())
            l_vGroups.push_back(l_pGroup);
    }
    return l_vGroups;
}

GString GDALInterface::TreatyRefusalEnumToString(ETreatyRefusal::Enum in_eRefusal)
{
    switch(in_eRefusal)
    {
    case ETreatyRefusal::UpkeepTooHigh:
        return GetString(102321);
    case ETreatyRefusal::RelationsAreTooLow:
        return GetString(102322);
    case ETreatyRefusal::SameTypeOfTreatyAlreadyExist:
        return GetString(102323);
    case ETreatyRefusal::HostileRelationsWithOneOfItsFriend:
        return GetString(102324);
    case ETreatyRefusal::NoRegionsWouldBeGained:
        return GetString(102325);
    case ETreatyRefusal::RegionsGainedAreNotAcceptable:
        return GetString(102326);
    case ETreatyRefusal::NoRegionsToFree:
        return GetString(102327);
    case ETreatyRefusal::WantToKeepRegions:
        return GetString(102328);
    case ETreatyRefusal::TooGoodRelationsWithTheEnemies:
        return GetString(102329);
    case ETreatyRefusal::AlliedForcesAreTooWeak:
        return GetString(102330);
    case ETreatyRefusal::DoesNotWantToLoseRelationsWithOtherFriendlyCountries:
        return GetString(102331);
    case ETreatyRefusal::WillNotHelpCountriesInBetterShapeThanItsOwnCountry:
        return GetString(102332);
    case ETreatyRefusal::CannotAffordTreaty:
        return GetString(102333);
    case ETreatyRefusal::DoesNotMindTheOtherCountryMilitaryUnits:
        return GetString(102334);
    case ETreatyRefusal::SomeCountriesInsideTheTreatyAreTooWeakEconomically:
        return GetString(102335);
    case ETreatyRefusal::NoNeedToHaveAnotherCommonMarket:
        return GetString(102336);
    case ETreatyRefusal::CannotAffordToMeetResearchConditions:
        return GetString(102337);
    case ETreatyRefusal::DoesNotWantAPublicTreaty:
        return GetString(102338);
    case ETreatyRefusal::LikeTheOtherCountriesTooMuch:
        return GetString(102339);
    case ETreatyRefusal::OwnCountryIsInBadEconomicShapeAlready:
        return GetString(102340);
    case ETreatyRefusal::TheOtherCountriesHaveATooStrongMilitary:
        return GetString(102341);
    case ETreatyRefusal::WantsToKeepItsUnitsThere:
        return GetString(102342);
    case ETreatyRefusal::ResearchTreatyNotProfitableEnough:
        return GetString(102343);
    default:
        return GetString(102344);
    }
}

REAL64 GDALInterface::GetTechValues(UINT8 in_iTechLevelOffering, UINT8 in_iTechLevelWant) const
{
    if(in_iTechLevelWant >= in_iTechLevelOffering || in_iTechLevelWant >= 10.0)
        return 0.0;

    return GetTechValues(in_iTechLevelOffering, in_iTechLevelWant + 1)
         + c_fTechnologieCost[in_iTechLevelWant];
}

REAL32 GDALInterface::ProportionGainedByCountryFromCountry(UINT32 in_iCountryHavingMilitaryControl,
                                                         UINT32 in_iCountryHavingPoliticalRegion)
{
    const vector<GRegionControl>& l_RegionControl = RegionControlArray();
    const set<UINT32>& l_Regions = CountryPoliticalControl(in_iCountryHavingPoliticalRegion);
    const UINT32 l_iRegionCount = l_Regions.size();
    UINT32 l_iControlledRegions = 0;
    for(set<UINT32>::const_iterator l_It = l_Regions.begin(); l_It != l_Regions.end(); ++l_It)
    {
        if(l_RegionControl[*l_It].m_iMilitary == in_iCountryHavingMilitaryControl)
            ++l_iControlledRegions;
    }

    if(!l_iRegionCount)
        return 0.0f;
    return (REAL32)l_iControlledRegions / (REAL32)l_iRegionCount;
}
}
