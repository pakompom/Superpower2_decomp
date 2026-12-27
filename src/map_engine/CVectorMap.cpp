#include "golem_pch.hpp"

namespace Map
{

GVectorMap::GVectorMap()
{
    Clear();
}

GVectorMap::~GVectorMap()
{
    Clear();
}

bool GVectorMap::Init(const GString& in_sConfigFileName, GFileManager* in_pFileManager,
                      GLogger* in_pLogger)
{
    using namespace VectorMapXmlTags;

    GXMLParser l_Parser;
    CXML_Util l_XMLUtil;
    GString l_sSpatialIndexFile;
    gassert(in_pFileManager, "There should be a file manager specified");

    Clear();
    m_pLogger = in_pLogger;
    m_pFileManager = in_pFileManager;

    GTree<GXMLNode>* l_pTree = l_Parser.Parse(in_sConfigFileName);
    if (!l_pTree)
    {
        Log("GVectorMap::Init() : Could not parse XML file " + in_sConfigFileName,
            MSGTYPE_FATAL_ERROR);
        return false;
    }

    CTreeXMLNode* l_pRoot = l_pTree->Root();
    CTreeXMLNode* l_pDomain = l_XMLUtil.Search_Node(l_pRoot, GEO_DOMAIN, GString(), NULL, 5);
    m_GeoDomain.Xmin = l_XMLUtil.Search_Node(l_pDomain, X_MIN, GString(), NULL, 5)->Data().m_value.ToREAL32();
    m_GeoDomain.Xmax = l_XMLUtil.Search_Node(l_pDomain, X_MAX, GString(), NULL, 5)->Data().m_value.ToREAL32();
    m_GeoDomain.Ymin = l_XMLUtil.Search_Node(l_pDomain, Y_MIN, GString(), NULL, 5)->Data().m_value.ToREAL32();
    m_GeoDomain.Ymax = l_XMLUtil.Search_Node(l_pDomain, Y_MAX, GString(), NULL, 5)->Data().m_value.ToREAL32();
    m_bPeriodicX = l_XMLUtil.Search_Node(l_pRoot, X_PERIODIC, GString(), NULL, 5)->Data().m_value.ToINT32() != 0;
    m_bPeriodicY = l_XMLUtil.Search_Node(l_pRoot, Y_PERIODIC, GString(), NULL, 5)->Data().m_value.ToINT32() != 0;
    const UINT32 l_iRows = l_XMLUtil.Search_Node(l_pRoot, NUM_CELL_ROWS, GString(), NULL, 5)->Data().m_value.ToINT32();
    const UINT32 l_iCols = l_XMLUtil.Search_Node(l_pRoot, NUM_CELL_COLS, GString(), NULL, 5)->Data().m_value.ToINT32();
    l_sSpatialIndexFile = l_XMLUtil.Search_Node(l_pRoot, SPATIAL_INDEX_FILE, GString(), NULL, 5)->Data().m_value;

    if (!LoadSpatialIndex(l_sSpatialIndexFile, l_iRows, l_iCols))
    {
        Log("GVectorMap::Init() : Could not load spatial index with " + GString(l_sSpatialIndexFile),
            MSGTYPE_FATAL_ERROR);
        return false;
    }

    m_fCellWidth = m_GeoDomain.Width() / m_SpatialIndex.NbCellCols;
    m_fCellHeight = m_GeoDomain.Height() / m_SpatialIndex.NbCellRows;
    SAFE_DELETE(l_pTree);
    return true;
}

void GVectorMap::Clear()
{
    m_GeoDomain.Set(0, 0, 0, 0);
    m_SpatialIndex.Clear();
    m_pLogger = NULL;
    m_fCellWidth = 0;
    m_fCellHeight = 0;
    CloseAllViews();
}

GVectorView* GVectorMap::OpenView()
{
    GVectorView* view_ptr = CreateView();
    m_Views.insert(view_ptr);
    view_ptr->Load();
    return view_ptr;
}

GVectorView* GVectorMap::OpenView(REAL32 in_fCenterX, REAL32 in_fCenterY, REAL32 in_fWidth,
                                  REAL32 in_fHeight)
{
    return OpenView(GPoint(in_fCenterX, in_fCenterY), in_fWidth, in_fHeight);
}

GVectorView* GVectorMap::OpenView(const GPoint& in_CenterPoint, REAL32 in_fWidth,
                                  REAL32 in_fHeight)
{
    GVectorView* view_ptr = CreateView();
    m_Views.insert(view_ptr);
    vector<ID> feature_list;
    BuildFeatureList(in_CenterPoint, in_fWidth, in_fHeight, feature_list);
    view_ptr->Load(feature_list);
    return view_ptr;
}

GVectorView* GVectorMap::OpenView(ID in_iFeatureId)
{
    GVectorView* view_ptr = CreateView();
    m_Views.insert(view_ptr);
    view_ptr->Load(vector<ID>(1, in_iFeatureId));
    return view_ptr;
}

GVectorView* GVectorMap::OpenView(const vector<ID>& in_iFeatureIdList)
{
    GVectorView* view_ptr = CreateView();
    m_Views.insert(view_ptr);
    view_ptr->Load(in_iFeatureIdList);
    return view_ptr;
}

void GVectorMap::CloseView(GVectorView* io_pView)
{
    if (m_Views.count(io_pView))
    {
        m_Views.erase(io_pView);
        delete io_pView;
    }
}

void GVectorMap::CloseAllViews()
{
    while (!m_Views.empty())
        CloseView(*m_Views.begin());
}

const GBox& GVectorMap::GeoDomain() const
{
    return m_GeoDomain;
}

bool GVectorMap::PeriodicX() const
{
    return m_bPeriodicX;
}

bool GVectorMap::PeriodicY() const
{
    return m_bPeriodicY;
}

GPoint GVectorMap::BringPointInMap(const GPoint& in_Point) const
{
    GPoint l_Point = in_Point;
    if (m_bPeriodicX)
    {
        if (l_Point.X < m_GeoDomain.Xmin)
        {
            while (l_Point.X < m_GeoDomain.Xmin)
                l_Point.X += m_GeoDomain.Width();
        }
        else if (l_Point.X >= m_GeoDomain.Xmax)
        {
            while (l_Point.X >= m_GeoDomain.Xmax)
                l_Point.X -= m_GeoDomain.Width();
        }
    }
    else
    {
        if (l_Point.X < m_GeoDomain.Xmin)
            l_Point.X = m_GeoDomain.Xmin;
        else if (l_Point.X >= m_GeoDomain.Xmax)
            l_Point.X = m_GeoDomain.Xmax;
    }

    if (m_bPeriodicY)
    {
        if (l_Point.Y < m_GeoDomain.Ymin)
        {
            while (l_Point.Y < m_GeoDomain.Ymin)
                l_Point.Y += m_GeoDomain.Width();
        }
        else if (l_Point.Y >= m_GeoDomain.Ymax)
        {
            while (l_Point.Y >= m_GeoDomain.Ymax)
                l_Point.Y -= m_GeoDomain.Width();
        }
    }
    else
    {
        if (l_Point.Y < m_GeoDomain.Ymin)
            l_Point.Y = m_GeoDomain.Ymin;
        else if (l_Point.Y >= m_GeoDomain.Ymax)
            l_Point.Y = m_GeoDomain.Ymax;
    }
    return l_Point;
}

void GVectorMap::ClipRectangleInGeoDomain(const GPoint& in_Center, REAL32 in_fWidth,
                                          REAL32 in_fHeight, vector<GBox>& out_Boxes) const
{
    const GPoint l_Center = BringPointInMap(in_Center);
    const GBox l_Box(l_Center.X - in_fWidth * 0.5f, l_Center.X + in_fWidth * 0.5f,
                     l_Center.Y - in_fHeight * 0.5f, l_Center.Y + in_fHeight * 0.5f);
    const bool l_bClipX = l_Box.Xmin < m_GeoDomain.Xmin || l_Box.Xmax > m_GeoDomain.Xmax;
    const bool l_bClipY = l_Box.Ymin < m_GeoDomain.Ymin || l_Box.Ymax > m_GeoDomain.Ymax;
    if (!l_bClipX && !l_bClipY)
    {
        out_Boxes.push_back(l_Box);
        return;
    }

    vector<pair<REAL32, REAL32> > l_XRanges;
    vector<pair<REAL32, REAL32> > l_YRanges;
    if (l_bClipX)
    {
        if (l_Box.Xmin < m_GeoDomain.Xmin)
        {
            l_XRanges.push_back(make_pair(m_GeoDomain.Xmin, l_Box.Xmax));
            if (m_bPeriodicX)
                l_XRanges.push_back(make_pair(l_Box.Xmin + m_GeoDomain.Width(), m_GeoDomain.Xmax));
        }
        else
        {
            l_XRanges.push_back(make_pair(l_Box.Xmin, m_GeoDomain.Xmax));
            if (m_bPeriodicX)
                l_XRanges.push_back(make_pair(m_GeoDomain.Xmin, l_Box.Xmax - m_GeoDomain.Width()));
        }
    }
    else
        l_XRanges.push_back(make_pair(l_Box.Xmin, l_Box.Xmax));

    if (l_bClipY)
    {
        if (l_Box.Ymin < m_GeoDomain.Ymin)
        {
            l_YRanges.push_back(make_pair(m_GeoDomain.Ymin, l_Box.Ymax));
            if (m_bPeriodicY)
                l_YRanges.push_back(make_pair(l_Box.Ymin + m_GeoDomain.Height(), m_GeoDomain.Ymax));
        }
        else
        {
            l_YRanges.push_back(make_pair(l_Box.Ymin, m_GeoDomain.Ymax));
            if (m_bPeriodicY)
                l_YRanges.push_back(make_pair(m_GeoDomain.Ymin, l_Box.Ymax - m_GeoDomain.Height()));
        }
    }
    else
        l_YRanges.push_back(make_pair(l_Box.Ymin, l_Box.Ymax));

    for (UINT32 x = 0; x < l_XRanges.size(); ++x)
    {
        for (UINT32 y = 0; y < l_YRanges.size(); ++y)
            out_Boxes.push_back(GBox(l_XRanges[x].first, l_XRanges[x].second,
                                     l_YRanges[y].first, l_YRanges[y].second));
    }
}

GLogger* GVectorMap::Logger() const
{
    return m_pLogger;
}

void GVectorMap::Logger(GLogger* in_pLogger)
{
    m_pLogger = in_pLogger;
}

void GVectorMap::Log(const GString& in_sMessage, EMessageType in_iMessageType)
{
    if (m_pLogger)
        m_pLogger->Log(in_iMessageType, GString("--- Vector Map Message ---") + "\r\n\t" + in_sMessage);
}

GCellPosition GVectorMap::PointToCellPosition(const GPoint& in_Point) const
{
    GCellPosition l_Position;
    GPoint l_Point;
    l_Point = BringPointInMap(in_Point);
    l_Position.Row = min((UINT32)floor((m_GeoDomain.Ymax - l_Point.Y) / m_fCellHeight),
                         m_SpatialIndex.NbCellRows - 1);
    l_Position.Col = min((UINT32)floor((l_Point.X - m_GeoDomain.Xmin) / m_fCellWidth),
                         m_SpatialIndex.NbCellCols - 1);
    return l_Position;
}

const GSpatialIndexCell& GVectorMap::Cell(const GCellPosition& in_CellPosition) const
{
    return m_SpatialIndex[in_CellPosition];
}

const GSpatialIndexCell& GVectorMap::Cell(const GPoint& in_Point) const
{
    return m_SpatialIndex[PointToCellPosition(in_Point)];
}

bool GVectorMap::LoadSpatialIndex(const GString& in_sFileName, UINT32 in_iNbCellRows,
                                  UINT32 in_iNbCellCols)
{
    GFile l_File;
    m_pFileManager->File(in_sFileName, l_File);
    if (!l_File.Open())
        return false;

    m_SpatialIndex.NbCellRows = in_iNbCellRows;
    m_SpatialIndex.NbCellCols = in_iNbCellCols;
    m_SpatialIndex.Cells.Init(in_iNbCellRows * in_iNbCellCols);
    for (UINT32 i = 0; i < in_iNbCellRows; ++i)
    {
        for (UINT32 j = 0; j < in_iNbCellCols; ++j)
        {
            GSpatialIndexCell& l_Cell = m_SpatialIndex.Cells[i * in_iNbCellCols + j];
            UINT32 l_iFeatureCount;
            l_File.Read(&l_iFeatureCount, sizeof(l_iFeatureCount));
            if (l_iFeatureCount)
            {
                l_Cell.Init(l_iFeatureCount);
                l_File.Read(l_Cell.Items, l_Cell.NbItems * sizeof(ID));
            }
        }
    }
    l_File.Close();
    return true;
}

void GVectorMap::BuildFeatureList(const GPoint& in_CenterPoint, REAL32 in_fWidth,
                                  REAL32 in_fHeight, vector<ID>& out_FeatureList)
{
    GCellPosition upper_left_cell;
    GCellPosition lower_right_cell;
    GCellPosition cell_pos;
    GCellPosition row_pos;

    upper_left_cell = PointToCellPosition(
        GPoint(in_CenterPoint.X - in_fWidth * 0.5f, in_CenterPoint.Y + in_fHeight * 0.5f));
    lower_right_cell = PointToCellPosition(
        GPoint(in_CenterPoint.X + in_fWidth * 0.5f, in_CenterPoint.Y - in_fHeight * 0.5f));

    if (m_bPeriodicY && upper_left_cell.Row == lower_right_cell.Row && in_fHeight > m_fCellHeight)
        UpperCell(lower_right_cell, lower_right_cell);
    if (m_bPeriodicX && upper_left_cell.Col == lower_right_cell.Col && in_fWidth > m_fCellWidth)
        LeftCell(lower_right_cell, lower_right_cell);

    row_pos = upper_left_cell;
    do
    {
        cell_pos = row_pos;
        do
        {
            const GSpatialIndexCell& cell = Cell(cell_pos);
            for (UINT32 i = 0; i < cell.NbItems; ++i)
            {
                if (!count(out_FeatureList.begin(), out_FeatureList.end(), cell[i]))
                    out_FeatureList.push_back(cell[i]);
            }
        }
        while (cell_pos.Col != lower_right_cell.Col && RightCell(cell_pos, cell_pos));
    }
    while (row_pos.Row != lower_right_cell.Row && LowerCell(row_pos, row_pos));
}

bool GVectorMap::LeftCell(const GCellPosition& in_Start, GCellPosition& out_Destination) const
{
    if (in_Start.Col)
        out_Destination.Set(in_Start.Row, in_Start.Col - 1);
    else if (m_bPeriodicX)
        out_Destination.Set(in_Start.Row, m_SpatialIndex.NbCellCols - 1);
    else
        return false;
    return true;
}

bool GVectorMap::RightCell(const GCellPosition& in_Start, GCellPosition& out_Destination) const
{
    if (in_Start.Col != m_SpatialIndex.NbCellCols - 1)
        out_Destination.Set(in_Start.Row, in_Start.Col + 1);
    else if (m_bPeriodicX)
        out_Destination.Set(in_Start.Row, 0);
    else
        return false;
    return true;
}

bool GVectorMap::UpperCell(const GCellPosition& in_Start, GCellPosition& out_Destination) const
{
    if (in_Start.Row)
        out_Destination.Set(in_Start.Row - 1, in_Start.Col);
    else if (m_bPeriodicY)
        out_Destination.Set(m_SpatialIndex.NbCellRows - 1, in_Start.Col);
    else
        return false;
    return true;
}

bool GVectorMap::LowerCell(const GCellPosition& in_Start, GCellPosition& out_Destination) const
{
    if (in_Start.Row != m_SpatialIndex.NbCellRows - 1)
        out_Destination.Set(in_Start.Row + 1, in_Start.Col);
    else if (m_bPeriodicY)
        out_Destination.Set(0, in_Start.Col);
    else
        return false;
    return true;
}

}
