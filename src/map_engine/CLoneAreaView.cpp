#include "golem_pch.hpp"
#include "../includes/MapEngine/CLoneAreaMap.h"

namespace Map
{

GLoneAreaView::GLoneAreaView(GLoneAreaMap* in_pParentMap)
    : GVectorView(in_pParentMap)
{
}

GLoneAreaView::~GLoneAreaView()
{
    for (hash_map<ID, GLoneArea*>::iterator l_It = m_LoneAreas.begin(); l_It != m_LoneAreas.end(); ++l_It)
        delete l_It->second;
    m_LoneAreas.clear();
}

const GLoneArea* GLoneAreaView::LoneArea(ID in_iLoneArea) const
{
    hash_map<ID, GLoneArea*>::const_iterator l_It = m_LoneAreas.find(in_iLoneArea);
    return l_It == m_LoneAreas.end() ? NULL : l_It->second;
}

const GLoneArea* GLoneAreaView::Locate(const GPoint& in_Point) const
{
    const GLoneAreaMap* l_pMap = static_cast<const GLoneAreaMap*>(m_pParentMap);
    const GSpatialIndexCell& l_Cell = l_pMap->Cell(in_Point);
    for (UINT32 i = 0; i < l_Cell.NbItems; ++i)
    {
        hash_map<ID, GLoneArea*>::const_iterator l_It = m_LoneAreas.find(l_Cell[i]);
        if (l_It != m_LoneAreas.end() && l_It->second->Contains(in_Point))
            return l_It->second;
    }
    return NULL;
}

const GLoneArea* GLoneAreaView::Locate(REAL32 in_fX, REAL32 in_fY) const
{
    return Locate(GPoint(in_fX, in_fY));
}

void GLoneAreaView::Load()
{
    static_cast<GLoneAreaMap*>(m_pParentMap)->m_LoneAreaStream.Seek(e_SEEK_SET, 0);
    while (!static_cast<GLoneAreaMap*>(m_pParentMap)->m_LoneAreaStream.EndOfFile())
        CreateLoneArea(static_cast<GLoneAreaMap*>(m_pParentMap)->m_LoneAreaStream);
}

void GLoneAreaView::Load(const vector<ID>& in_LoneAreas)
{
    for (vector<ID>::const_iterator l_It = in_LoneAreas.begin(); l_It != in_LoneAreas.end(); ++l_It)
    {
        GIndexedInputFileStream& l_Stream = static_cast<GLoneAreaMap*>(m_pParentMap)->m_LoneAreaStream;
        l_Stream.GoToItem(*l_It - 1);
        CreateLoneArea(l_Stream);
    }
}

void GLoneAreaView::CreateLoneArea(GFile& in_File)
{
    GLoneArea* l_pArea = new GLoneArea;
    l_pArea->Load(in_File);
    m_LoneAreas[l_pArea->m_iId] = l_pArea;
}

void GLoneAreaView::BuildFaceList(ID in_iLoneArea, Geometry::GShape& out_Shape,
                                  Geometry::GFaceList<Geometry::GPolygon>& out_FaceList) const
{
    vector<ID> l_Areas(1, in_iLoneArea);
    BuildFaceList(l_Areas, out_Shape, out_FaceList);
}

void GLoneAreaView::BuildFaceList(const vector<ID>& in_LoneAreas, Geometry::GShape& out_Shape,
                                  Geometry::GFaceList<Geometry::GPolygon>& out_FaceList) const
{
    InitGeometryFaceList(out_Shape, out_FaceList, in_LoneAreas);
    UINT32 l_iPosition = 0;
    UINT32 l_iFace = 0;
    for (vector<ID>::const_iterator l_It = in_LoneAreas.begin(); l_It != in_LoneAreas.end(); ++l_It)
    {
        const GLoneArea* l_pArea = LoneArea(*l_It);
        if (l_pArea)
            LoneAreaToGeometryFace(*l_pArea, out_FaceList.Face(l_iFace++), out_Shape, l_iPosition);
    }
}

void GLoneAreaView::BuildFaceList(Geometry::GShape& out_Shape,
                                  Geometry::GFaceList<Geometry::GPolygon>& out_FaceList) const
{
    InitGeometryFaceList(out_Shape, out_FaceList);
    UINT32 l_iPosition = 0;
    UINT32 l_iFace = 0;
    for (hash_map<ID, GLoneArea*>::const_iterator l_It = m_LoneAreas.begin(); l_It != m_LoneAreas.end(); ++l_It)
        LoneAreaToGeometryFace(*l_It->second, out_FaceList.Face(l_iFace++), out_Shape, l_iPosition);
}

void GLoneAreaView::InitGeometryFaceList(Geometry::GShape& out_Shape,
                                         Geometry::GFaceList<Geometry::GPolygon>& out_FaceList) const
{
    out_Shape.ClearAll();
    out_FaceList.NbFaces(0);

    UINT32 l_iVertices = 0;
    for (hash_map<ID, GLoneArea*>::const_iterator l_It = m_LoneAreas.begin(); l_It != m_LoneAreas.end(); ++l_It)
        l_iVertices += l_It->second->NbVertices();
    out_Shape.NbPositions(l_iVertices);
    out_FaceList.NbFaces(m_LoneAreas.size());
}

void GLoneAreaView::InitGeometryFaceList(Geometry::GShape& out_Shape,
                                         Geometry::GFaceList<Geometry::GPolygon>& out_FaceList,
                                         const vector<ID>& in_LoneAreas) const
{
    out_Shape.ClearAll();
    out_FaceList.NbFaces(0);

    UINT32 l_iVertices = 0;
    UINT32 l_iFaces = 0;
    for (vector<ID>::const_iterator l_It = in_LoneAreas.begin(); l_It != in_LoneAreas.end(); ++l_It)
    {
        const GLoneArea* l_pArea = LoneArea(*l_It);
        if (l_pArea)
        {
            l_iVertices += l_pArea->NbVertices();
            ++l_iFaces;
        }
    }
    out_Shape.NbPositions(l_iVertices);
    out_FaceList.NbFaces(l_iFaces);
}

void GLoneAreaView::LoneAreaToGeometryFace(const GLoneArea& in_LoneArea,
                                           Geometry::GFace<Geometry::GPolygon>& out_Face,
                                           Geometry::GShape& out_Shape,
                                           UINT32& io_iCurrentShapePosition) const
{
    FillGeometryPolygon(in_LoneArea.m_OuterLoop, out_Face.Outer(), out_Shape, io_iCurrentShapePosition);
    out_Face.NbInners(in_LoneArea.m_InnerLoops.NbItems);
    for (UINT32 i = 0; i < in_LoneArea.m_InnerLoops.NbItems; ++i)
        FillGeometryPolygon(in_LoneArea.m_InnerLoops[i], out_Face.Inner(i), out_Shape, io_iCurrentShapePosition);
}

void GLoneAreaView::FillGeometryPolygon(const GLoop& in_Loop, Geometry::GPolygon& out_Polygon,
                                        Geometry::GShape& out_Shape, UINT32& io_iCurrentShapePosition) const
{
    out_Polygon.Start() = io_iCurrentShapePosition;
    for (UINT32 i = 0; i < in_Loop.m_Vertices.NbItems; ++i)
    {
        const GPoint& l_Point = in_Loop.m_Vertices[i];
        out_Shape.Position(io_iCurrentShapePosition++) = GVector3D<REAL32>(l_Point.X, l_Point.Y, 0.f);
    }
    out_Polygon.NbIndexes() = io_iCurrentShapePosition - out_Polygon.Start();
}

void GLoneAreaView::GatherVisibleLoneAreas(const GBox& in_ViewPort,
                                           vector<GLoneArea*>& out_VisibleLoneAreas) const
{
    for (hash_map<ID, GLoneArea*>::const_iterator l_It = m_LoneAreas.begin(); l_It != m_LoneAreas.end(); ++l_It)
    {
        if (l_It->second->BoundingBox().Overlaps(in_ViewPort))
            out_VisibleLoneAreas.push_back(l_It->second);
    }
}

void GLoneAreaView::ClipLoneAreasInRectangle(REAL32 in_fCenterX, REAL32 in_fCenterY,
                                             REAL32 in_fWidth, REAL32 in_fHeight,
                                             Geometry::GShape& out_Shape,
                                             Geometry::GFaceList<Geometry::GPolygon>& out_Outers,
                                             Geometry::GFaceList<Geometry::GPolygon>& out_Inners) const
{
    ClipLoneAreasInRectangle(GPoint(in_fCenterX, in_fCenterY), in_fWidth, in_fHeight,
                             out_Shape, out_Outers, out_Inners);
}

void GLoneAreaView::ClipLoneAreasInRectangle(const GPoint& in_Center, REAL32 in_fWidth,
                                             REAL32 in_fHeight, Geometry::GShape& out_Shape,
                                             Geometry::GFaceList<Geometry::GPolygon>& out_Outers,
                                             Geometry::GFaceList<Geometry::GPolygon>& out_Inners) const
{
    vector<GBox> Rectangles;
    m_pParentMap->ClipRectangleInGeoDomain(in_Center, in_fWidth, in_fHeight, Rectangles);
    vector<GPointList*> ClippedOuters;
    vector<GPointList*> ClippedInners;
    for (vector<GBox>::iterator RectangleIter = Rectangles.begin(); RectangleIter != Rectangles.end(); RectangleIter++)
    {
        GPointList ClippingRectangle;
        ClippingRectangle.push_back(RectangleIter->LowerLeftCorner());
        ClippingRectangle.push_back(RectangleIter->LowerRightCorner());
        ClippingRectangle.push_back(RectangleIter->UpperRightCorner());
        ClippingRectangle.push_back(RectangleIter->UpperLeftCorner());

        vector<GLoneArea*> VisibleLoneAreas;
        GatherVisibleLoneAreas(*RectangleIter, VisibleLoneAreas);
        for (vector<GLoneArea*>::const_iterator AreaIter = VisibleLoneAreas.begin(); AreaIter != VisibleLoneAreas.end(); ++AreaIter)
        {
            GPointList Outer;
            (*AreaIter)->Outer()->ToPointList(Outer);
            Clip(Outer, POLYGON, ClippingRectangle, ClippedOuters);

            for (UINT32 i = 0; i < (*AreaIter)->NbInners(); ++i)
            {
                GPointList Inner;
                (*AreaIter)->Inner(i)->ToPointList(Inner);
                Clip(Inner, POLYGON, ClippingRectangle, ClippedInners);
            }
        }
    }

    out_Shape.ClearAll();
    out_Outers.NbFaces(0);
    out_Inners.NbFaces(0);
    UINT32 iNbVertices = 0;
    for (vector<GPointList*>::const_iterator i = ClippedOuters.begin(); i != ClippedOuters.end(); ++i)
        iNbVertices += (*i)->size();
    for (vector<GPointList*>::const_iterator i = ClippedInners.begin(); i != ClippedInners.end(); ++i)
        iNbVertices += (*i)->size();

    out_Shape.NbPositions(iNbVertices);
    out_Outers.NbFaces(ClippedOuters.size());
    out_Inners.NbFaces(ClippedInners.size());
    UINT32 iCurrentShapePosition = 0;
    for (UINT32 i = 0; i < ClippedOuters.size(); ++i)
        PointListToGeometryPolygon(*ClippedOuters[i], out_Outers.Face(i).Outer(), out_Shape, iCurrentShapePosition);
    for (UINT32 i = 0; i < ClippedInners.size(); ++i)
        PointListToGeometryPolygon(*ClippedInners[i], out_Inners.Face(i).Outer(), out_Shape, iCurrentShapePosition);

    DeepCleanVector(ClippedOuters);
    DeepCleanVector(ClippedInners);
}

void GLoneAreaView::WriteLoneAreaPoints(const GString& in_sFileName, const GString& in_sSeparator) const
{
    ofstream l_File((const char*)GSString(in_sFileName));
    for (hash_map<ID, GLoneArea*>::const_iterator l_It = m_LoneAreas.begin(); l_It != m_LoneAreas.end(); ++l_It)
    {
        l_File << GSString(in_sSeparator) << endl;
        const GLoneArea* l_pArea = l_It->second;
        const GLoop& l_Outer = l_pArea->m_OuterLoop;
        for (UINT32 i = 0; i < l_Outer.m_Vertices.NbItems; ++i)
            l_File << l_Outer.m_Vertices[i].X << "   " << -l_Outer.m_Vertices[i].Y << endl;

        for (UINT32 i = 0; i < l_pArea->m_InnerLoops.NbItems; ++i)
        {
            l_File << GSString(in_sSeparator) << endl;
            const GLoop& l_Inner = l_pArea->m_InnerLoops[i];
            for (UINT32 j = 0; j < l_Inner.m_Vertices.NbItems; ++j)
                l_File << l_Inner.m_Vertices[j].X << "   " << -l_Inner.m_Vertices[j].Y << endl;
        }
    }
}

}
