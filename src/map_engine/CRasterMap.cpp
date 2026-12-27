#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/CRasterMap.h"
#include "../includes/XML/golem_xml_util.h"

namespace Map
{

GRasterMap::GRasterMap()
{
    Clear();
}

GRasterMap::~GRasterMap()
{
    Clear();
}

bool GRasterMap::Init(const GString& in_sConfigFileName, GFileManager* in_pFileManager,
                      UINT32 in_iMaxNbTiles, GLogger* in_pLogger)
{
    using namespace RasterMapXmlTags;

    GXMLParser l_Parser;
    CXML_Util l_XML;
    GString l_sDataFileName;
    GString l_sIndexFileName;
    Clear();
    m_pLogger = in_pLogger;
    m_iMaxTileCount = in_iMaxNbTiles;

    GTree<GXMLNode>* l_pTree = l_Parser.Parse(in_sConfigFileName);
    if (!l_pTree)
    {
        Log("GRasterMap::Init() : Could not parse XML file " + in_sConfigFileName, MSGTYPE_FATAL_ERROR);
        return false;
    }

    CTreeXMLNode* l_pRoot = l_pTree->Root();
    m_iNumRows = l_XML.Search_Node(l_pRoot, NUM_ROWS, GString(), NULL, 5)->Data().m_value.ToINT32();
    m_iNumCols = l_XML.Search_Node(l_pRoot, NUM_COLS, GString(), NULL, 5)->Data().m_value.ToINT32();
    m_bPeriodicX = l_XML.Search_Node(l_pRoot, X_PERIODIC, GString(), NULL, 5)->Data().m_value.ToINT32() != 0;
    m_bPeriodicY = l_XML.Search_Node(l_pRoot, Y_PERIODIC, GString(), NULL, 5)->Data().m_value.ToINT32() != 0;
    l_sDataFileName = l_XML.Search_Node(l_pRoot, DATA_FILE_NAME, GString(), NULL, 5)->Data().m_value;
    l_sIndexFileName = l_XML.Search_Node(l_pRoot, INDEX_FILE_NAME, GString(), NULL, 5)->Data().m_value;
    m_iRowsPerTile = l_XML.Search_Node(l_pRoot, ROWS_PER_TILE, GString(), NULL, 5)->Data().m_value.ToINT32();
    m_iColsPerTile = l_XML.Search_Node(l_pRoot, COLS_PER_TILE, GString(), NULL, 5)->Data().m_value.ToINT32();

    CTreeXMLNode* l_pDomain = l_XML.Search_Node(l_pRoot, GEO_DOMAIN, GString(), NULL, 5);
    m_GeoDomain.Xmin = l_XML.Search_Node(l_pDomain, X_MIN, GString(), NULL, 5)->Data().m_value.ToREAL32();
    m_GeoDomain.Xmax = l_XML.Search_Node(l_pDomain, X_MAX, GString(), NULL, 5)->Data().m_value.ToREAL32();
    m_GeoDomain.Ymin = l_XML.Search_Node(l_pDomain, Y_MIN, GString(), NULL, 5)->Data().m_value.ToREAL32();
    m_GeoDomain.Ymax = l_XML.Search_Node(l_pDomain, Y_MAX, GString(), NULL, 5)->Data().m_value.ToREAL32();
    delete l_pTree;

    m_DataFileStream.InitFileManager(in_pFileManager);
    if (!m_DataFileStream.OpenWithIndex(l_sDataFileName, l_sIndexFileName))
    {
        Log("GRasterMap::Init() : Could not open indexed file stream with " + l_sDataFileName
            + " and " + l_sIndexFileName, MSGTYPE_FATAL_ERROR);
        return false;
    }

    m_fPixelHeight = m_GeoDomain.Height() / (REAL64)m_iNumRows;
    m_fPixelWidth = m_GeoDomain.Width() / (REAL64)m_iNumCols;
    return true;
}

void GRasterMap::Clear()
{
    m_pLogger = NULL;
    m_iNumRows = 0;
    m_iNumCols = 0;
    m_bPeriodicX = false;
    m_bPeriodicY = false;
    m_GeoDomain.Set(0.f, 0.f, 0.f, 0.f);
    m_fPixelHeight = 0.;
    m_fPixelWidth = 0.;
    m_DataFileStream.close();
    CloseAllViews();
    m_iRowsPerTile = 0;
    m_iColsPerTile = 0;
}

void GRasterMap::CloseView(GRasterView* io_pView)
{
    if (m_Views.count(io_pView))
    {
        m_Views.erase(io_pView);
        delete io_pView;
    }
}

void GRasterMap::CloseAllViews()
{
    while (!m_Views.empty())
        CloseView(*m_Views.begin());
}

const GBox& GRasterMap::GeoDomain() const
{
    return m_GeoDomain;
}

bool GRasterMap::PeriodicX() const
{
    return m_bPeriodicX;
}

bool GRasterMap::PeriodicY() const
{
    return m_bPeriodicY;
}

GLogger* GRasterMap::Logger() const
{
    return m_pLogger;
}

void GRasterMap::Logger(GLogger* in_pLogger)
{
    m_pLogger = in_pLogger;
}

void GRasterMap::Log(const GString& in_sMessage, EMessageType in_iMessageType)
{
    if (m_pLogger)
        m_pLogger->Log(in_iMessageType, GString("--- Raster Map Message ---") + "\r\n\t" + in_sMessage);
}

GRasterView* GRasterMap::OpenView(REAL32 in_fCenterX, REAL32 in_fCenterY,
                                  REAL32 in_fWidth, REAL32 in_fHeight)
{
    return OpenView(GPoint(in_fCenterX, in_fCenterY), in_fWidth, in_fHeight);
}

GRasterView* GRasterMap::OpenView(const GPoint& in_CenterPoint, REAL32 in_fWidth, REAL32 in_fHeight)
{
    if (!m_DataFileStream.NbItems())
        return NULL;

    GRasterCoord upper_left_coord;
    GRasterCoord lower_right_coord;
    GPixelCoord upper_left_tile;
    GPixelCoord lower_right_tile;

    in_fWidth = (REAL32)(in_fWidth + m_fPixelWidth * 2.0);
    in_fHeight = (REAL32)(in_fHeight + m_fPixelHeight * 2.0);
    in_fWidth = min(in_fWidth, m_GeoDomain.Width());
    in_fHeight = min(in_fHeight, m_GeoDomain.Height());

    upper_left_coord = PointToRasterCoord(
        GPoint(in_CenterPoint.X - in_fWidth * 0.5f, in_CenterPoint.Y + in_fHeight * 0.5f));
    lower_right_coord = PointToRasterCoord(
        GPoint(in_CenterPoint.X + in_fWidth * 0.5f, in_CenterPoint.Y - in_fHeight * 0.5f));
    upper_left_tile = RasterCoordToTileCoord(upper_left_coord);
    lower_right_tile = RasterCoordToTileCoord(lower_right_coord);
    GRasterView* view_ptr = CreateView(upper_left_coord, lower_right_coord);
    m_Views.insert(view_ptr);
    FillView(*view_ptr, upper_left_tile, lower_right_tile);
    return view_ptr;
}

GRasterCoord GRasterMap::PointToRasterCoord(const GPoint& in_Point) const
{
    GRasterCoord l_Result;
    l_Result.HPos = (REAL32)((in_Point.X - m_GeoDomain.Xmin) / m_fPixelWidth);
    l_Result.VPos = (REAL32)((m_GeoDomain.Ymax - in_Point.Y) / m_fPixelHeight);
    if (m_bPeriodicX)
    {
        if (l_Result.HPos < 0.f)
        {
            while (l_Result.HPos < 0.f)
                l_Result.HPos += m_iNumCols;
        }
        else if (l_Result.HPos >= m_iNumCols)
        {
            while (l_Result.HPos >= m_iNumCols)
                l_Result.HPos -= m_iNumCols;
        }
    }
    else if (l_Result.HPos < 0.f)
        l_Result.HPos = 0.f;
    else if (l_Result.HPos > m_iNumCols)
        l_Result.HPos = (REAL32)m_iNumCols;

    if (m_bPeriodicY)
    {
        if (l_Result.VPos < 0.f)
        {
            while (l_Result.VPos < 0.f)
                l_Result.VPos += m_iNumRows;
        }
        else if (l_Result.VPos >= m_iNumRows)
        {
            while (l_Result.VPos >= m_iNumRows)
                l_Result.VPos -= m_iNumRows;
        }
    }
    else if (l_Result.VPos < 0.f)
        l_Result.VPos = 0.f;
    else if (l_Result.VPos > m_iNumRows)
        l_Result.VPos = (REAL32)m_iNumRows;

    return l_Result;
}

GPixelCoord GRasterMap::RasterCoordToPixelCoord(const GRasterCoord& in_RasterCoord) const
{
    GPixelCoord l_Result;
    l_Result.Row = min((UINT32)floor(in_RasterCoord.VPos), m_iNumRows - 1);
    l_Result.Col = min((UINT32)floor(in_RasterCoord.HPos), m_iNumCols - 1);
    return l_Result;
}

GPixelCoord GRasterMap::PointToPixelCoord(const GPoint& in_Point) const
{
    return RasterCoordToPixelCoord(PointToRasterCoord(in_Point));
}

GPixelCoord GRasterMap::PixelCoordToTileCoord(const GPixelCoord& in_PixelCoord) const
{
    GPixelCoord l_Result;
    l_Result.Row = in_PixelCoord.Row / m_iRowsPerTile * m_iRowsPerTile;
    l_Result.Col = in_PixelCoord.Col / m_iColsPerTile * m_iColsPerTile;
    return l_Result;
}

GPixelCoord GRasterMap::RasterCoordToTileCoord(const GRasterCoord& in_RasterCoord) const
{
    return PixelCoordToTileCoord(RasterCoordToPixelCoord(in_RasterCoord));
}

UINT32 GRasterMap::TileCoordToTileNumber(const GPixelCoord& in_TileCoord) const
{
    return (in_TileCoord.Col + m_iNumCols * (in_TileCoord.Row / m_iRowsPerTile)) / m_iColsPerTile;
}

void GRasterMap::FillView(GRasterView& io_View, const GPixelCoord& in_UpperLeftTile,
                          const GPixelCoord& in_LowerRightTile)
{
    GPixelCoord l_Tile;
    GPixelCoord l_LeftTile;
    l_LeftTile = in_UpperLeftTile;
    do
    {
        l_Tile = l_LeftTile;
        do
        {
            io_View.AddTile(LocateTile(l_Tile));
        }
        while (l_Tile.Col != in_LowerRightTile.Col && RightTile(l_Tile, l_Tile));
    }
    while (l_LeftTile.Row != in_LowerRightTile.Row && LowerTile(l_LeftTile, l_LeftTile));
}

GRasterTile* GRasterMap::LocateTile(const GPixelCoord& in_TileCoord)
{
    hash_map<GPixelCoord, GRasterTile*>::iterator l_It = m_Tiles.find(in_TileCoord);
    if (l_It != m_Tiles.end())
        return l_It->second;

    GRasterTile* l_pTile = new GRasterTile(in_TileCoord, m_iRowsPerTile, m_iColsPerTile);
    m_DataFileStream.GoToItem(TileCoordToTileNumber(in_TileCoord));
    l_pTile->ReadFromFile(m_DataFileStream);
    m_Tiles[in_TileCoord] = l_pTile;
    return l_pTile;
}

void GRasterMap::DeleteTile(GRasterTile* in_pTile)
{
    if (m_Tiles.size() > m_iMaxTileCount && !in_pTile->RefCount() && m_Tiles.count(in_pTile->Position()))
    {
        m_Tiles.erase(in_pTile->Position());
        delete in_pTile;
    }
}

bool GRasterMap::LeftTile(const GPixelCoord& in_Start, GPixelCoord& out_Destination) const
{
    if (in_Start.Col)
        out_Destination.Set(in_Start.Row, in_Start.Col - m_iColsPerTile);
    else if (m_bPeriodicX)
        out_Destination.Set(in_Start.Row, m_iNumCols - m_iColsPerTile);
    else
        return false;
    return true;
}

bool GRasterMap::RightTile(const GPixelCoord& in_Start, GPixelCoord& out_Destination) const
{
    if (in_Start.Col != m_iNumCols - m_iColsPerTile)
        out_Destination.Set(in_Start.Row, in_Start.Col + m_iColsPerTile);
    else if (m_bPeriodicX)
        out_Destination.Set(in_Start.Row, 0);
    else
        return false;
    return true;
}

bool GRasterMap::UpperTile(const GPixelCoord& in_Start, GPixelCoord& out_Destination) const
{
    if (in_Start.Row)
        out_Destination.Set(in_Start.Row - m_iRowsPerTile, in_Start.Col);
    else if (m_bPeriodicY)
        out_Destination.Set(m_iNumRows - m_iRowsPerTile, in_Start.Col);
    else
        return false;
    return true;
}

bool GRasterMap::LowerTile(const GPixelCoord& in_Start, GPixelCoord& out_Destination) const
{
    if (in_Start.Row != m_iNumRows - m_iRowsPerTile)
        out_Destination.Set(in_Start.Row + m_iRowsPerTile, in_Start.Col);
    else if (m_bPeriodicY)
        out_Destination.Set(0, in_Start.Col);
    else
        return false;
    return true;
}

bool GRasterMap::LeftPixel(const GPixelCoord& in_Start, GPixelCoord& out_Destination) const
{
    if (in_Start.Col)
        out_Destination.Set(in_Start.Row, in_Start.Col - 1);
    else if (m_bPeriodicX)
        out_Destination.Set(in_Start.Row, m_iNumCols - 1);
    else
        return false;
    return true;
}

bool GRasterMap::RightPixel(const GPixelCoord& in_Start, GPixelCoord& out_Destination) const
{
    if (in_Start.Col != m_iNumCols - 1)
        out_Destination.Set(in_Start.Row, in_Start.Col + 1);
    else if (m_bPeriodicX)
        out_Destination.Set(in_Start.Row, 0);
    else
        return false;
    return true;
}

bool GRasterMap::UpperPixel(const GPixelCoord& in_Start, GPixelCoord& out_Destination) const
{
    if (in_Start.Row)
        out_Destination.Set(in_Start.Row - 1, in_Start.Col);
    else if (m_bPeriodicY)
        out_Destination.Set(m_iNumRows - 1, in_Start.Col);
    else
        return false;
    return true;
}

bool GRasterMap::LowerPixel(const GPixelCoord& in_Start, GPixelCoord& out_Destination) const
{
    if (in_Start.Row != m_iNumRows - 1)
        out_Destination.Set(in_Start.Row + 1, in_Start.Col);
    else if (m_bPeriodicY)
        out_Destination.Set(0, in_Start.Col);
    else
        return false;
    return true;
}

}
