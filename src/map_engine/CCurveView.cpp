#include "golem_pch.hpp"
#include "../includes/MapEngine/CConnectingNode.h"
#include <fstream>

namespace Map
{

GCurveView::GCurveView(GCurveMap* in_pParentMap)
    : GVectorView(in_pParentMap)
{
}

GCurveView::~GCurveView()
{
    for (hash_map<ID, GCurve*>::iterator i = m_Curves.begin(); i != m_Curves.end(); ++i)
        delete i->second;
    m_Curves.clear();
    for (hash_map<ID, GConnectingNode*>::iterator i = m_ConnectingNodes.begin();
         i != m_ConnectingNodes.end(); ++i)
        delete i->second;
    m_ConnectingNodes.clear();
}

const GCurve* GCurveView::Curve(ID in_iCurve) const
{
    hash_map<ID, GCurve*>::const_iterator l_Curve = m_Curves.find(in_iCurve);
    if (l_Curve != m_Curves.end())
        return l_Curve->second;
    return NULL;
}

void GCurveView::BuildMultiFacetList(ID in_iCurve, Geometry::GShape& out_Shape,
                                    Geometry::GMultiFacetList& out_MultiFacetList) const
{
    BuildMultiFacetList(vector<ID>(1, in_iCurve), out_Shape, out_MultiFacetList);
}

void GCurveView::BuildMultiFacetList(const vector<ID>& in_Curves, Geometry::GShape& out_Shape,
                                    Geometry::GMultiFacetList& out_MultiFacetList) const
{
    InitGeometryMultiFacetList(out_Shape, out_MultiFacetList, in_Curves);
    UINT32 l_iShapePosition = 0;
    UINT32 l_iFacet = 0;
    for (vector<ID>::const_iterator i = in_Curves.begin(); i != in_Curves.end(); ++i)
    {
        const GCurve* l_pCurve = Curve(*i);
        if (l_pCurve)
            CurveToGeometryFacetList(*l_pCurve, out_MultiFacetList.Facet_List(l_iFacet++),
                                     out_Shape, l_iShapePosition);
    }
}

void GCurveView::BuildMultiFacetList(Geometry::GShape& out_Shape,
                                    Geometry::GMultiFacetList& out_MultiFacetList) const
{
    InitGeometryMultiFacetList(out_Shape, out_MultiFacetList);
    UINT32 l_iShapePosition = 0;
    UINT32 l_iFacet = 0;
    for (hash_map<ID, GCurve*>::const_iterator i = m_Curves.begin(); i != m_Curves.end(); ++i)
        CurveToGeometryFacetList(*i->second, out_MultiFacetList.Facet_List(l_iFacet++),
                                 out_Shape, l_iShapePosition);
}

void GCurveView::ClipCurvesInRectangle(REAL32 in_fCenterX, REAL32 in_fCenterY, REAL32 in_fWidth,
                                      REAL32 in_fHeight, Geometry::GShape& out_Shape,
                                      Geometry::GMultiFacetList& out_MultiFacetList) const
{
    ClipCurvesInRectangle(GPoint(in_fCenterX, in_fCenterY), in_fWidth, in_fHeight,
                          out_Shape, out_MultiFacetList);
}

void GCurveView::ClipCurvesInRectangle(const GPoint& in_Center, REAL32 in_fWidth, REAL32 in_fHeight,
                                      Geometry::GShape& out_Shape,
                                      Geometry::GMultiFacetList& out_MultiFacetList) const
{
    vector<GBox> Rectangles;
    m_pParentMap->ClipRectangleInGeoDomain(in_Center, in_fWidth, in_fHeight, Rectangles);

    vector<GPointList*> ClippedCurves;
    for (vector<GBox>::iterator RectangleIter = Rectangles.begin(); RectangleIter != Rectangles.end(); RectangleIter++)
    {
        GPointList ClippingRectangle;
        ClippingRectangle.push_back(RectangleIter->LowerLeftCorner());
        ClippingRectangle.push_back(RectangleIter->LowerRightCorner());
        ClippingRectangle.push_back(RectangleIter->UpperRightCorner());
        ClippingRectangle.push_back(RectangleIter->UpperLeftCorner());

        vector<GCurve*> VisibleCurves;
        GatherVisibleCurves(*RectangleIter, VisibleCurves);
        for (vector<GCurve*>::const_iterator CurveIter = VisibleCurves.begin(); CurveIter != VisibleCurves.end(); ++CurveIter)
        {
            GPointList Curve;
            (*CurveIter)->AddToPointList(Curve);
            Clip(Curve, CURVE, ClippingRectangle, ClippedCurves);
        }
    }

    InitGeometryMultiFacetList(out_Shape, out_MultiFacetList, ClippedCurves);
    UINT32 iCurrentShapePosition = 0;
    for (UINT32 i = 0; i < ClippedCurves.size(); ++i)
        PointListToGeometryFacetList(*ClippedCurves[i], out_MultiFacetList.Facet_List(i),
                                     out_Shape, iCurrentShapePosition);
    DeepCleanVector(ClippedCurves);
}

void GCurveView::WriteCurvePoints(const GString& in_sFileName, const GString& in_sSeparator) const
{
    ofstream l_File((const char*)GSString(in_sFileName));
    for (hash_map<ID, GCurve*>::const_iterator i = m_Curves.begin(); i != m_Curves.end(); ++i)
    {
        l_File << GSString(in_sSeparator) << endl;
        const GCurve* l_pCurve = i->second;
        for (UINT32 j = 0; j < l_pCurve->m_Vertices.NbItems; ++j)
        {
            const GPoint& l_Point = l_pCurve->m_Vertices[j];
            l_File << l_Point.X << "   " << -l_Point.Y << endl;
        }
    }
}

void GCurveView::Load()
{
    CreateCurves();
    ReadCurves();
    ReadConnectingNodes();
}

void GCurveView::Load(const vector<ID>& in_Curves)
{
    CreateCurves(in_Curves);
    ReadCurves();
    ReadConnectingNodes();
}

void GCurveView::CreateCurves()
{
    const UINT32 l_iCount = static_cast<GCurveMap*>(m_pParentMap)->m_CurveStream.NbItems();
    for (ID i = 1; i <= l_iCount; ++i)
        m_Curves[i] = new GCurve(i);
}

void GCurveView::CreateCurves(const vector<ID>& in_Curves)
{
    for (vector<ID>::const_iterator i = in_Curves.begin(); i != in_Curves.end(); ++i)
        m_Curves[*i] = new GCurve(*i);
}

void GCurveView::ReadCurves()
{
    for (hash_map<ID, GCurve*>::iterator i = m_Curves.begin(); i != m_Curves.end(); ++i)
    {
        GCurve* l_pCurve = i->second;
        GIndexedInputFileStream& l_Stream = static_cast<GCurveMap*>(m_pParentMap)->m_CurveStream;
        l_Stream.GoToItem(l_pCurve->m_iId - 1);
        l_Stream.Seek(e_SEEK_CUR, sizeof(ID));
        l_Stream.Read(&l_pCurve->m_BoundingBox, sizeof(GBox));

        ID l_iNode;
        l_Stream.Read(&l_iNode, sizeof(l_iNode));
        if (m_ConnectingNodes.count(l_iNode))
            l_pCurve->m_pFromNode = m_ConnectingNodes[l_iNode];
        else
        {
            l_pCurve->m_pFromNode = new GConnectingNode(l_iNode);
            m_ConnectingNodes[l_iNode] = l_pCurve->m_pFromNode;
        }
        l_Stream.Read(&l_iNode, sizeof(l_iNode));
        if (m_ConnectingNodes.count(l_iNode))
            l_pCurve->m_pToNode = m_ConnectingNodes[l_iNode];
        else
        {
            l_pCurve->m_pToNode = new GConnectingNode(l_iNode);
            m_ConnectingNodes[l_iNode] = l_pCurve->m_pToNode;
        }

        UINT32 l_iVertices;
        l_Stream.Read(&l_iVertices, sizeof(l_iVertices));
        if (l_iVertices)
        {
            l_pCurve->m_Vertices.Init(l_iVertices);
            l_Stream.Read(l_pCurve->m_Vertices.Items, l_iVertices * sizeof(GPoint));
        }
    }
}

void GCurveView::ReadConnectingNodes()
{
    for (hash_map<ID, GConnectingNode*>::iterator i = m_ConnectingNodes.begin();
         i != m_ConnectingNodes.end(); ++i)
    {
        GConnectingNode* l_pNode = i->second;
        GIndexedInputFileStream& l_Stream = static_cast<GCurveMap*>(m_pParentMap)->m_ConnectingNodeStream;
        l_Stream.GoToItem(l_pNode->m_iId - 1);
        l_Stream.Seek(e_SEEK_CUR, sizeof(ID));
        l_Stream.Read(&l_pNode->m_Position, sizeof(GPoint));

        UINT32 l_iCurves;
        l_Stream.Read(&l_iCurves, sizeof(l_iCurves));
        vector<GCurve*> l_ConnectedCurves;
        for (UINT32 j = 0; j < l_iCurves; ++j)
        {
            ID l_iCurve;
            l_Stream.Read(&l_iCurve, sizeof(l_iCurve));
            if (m_Curves.count(l_iCurve))
                l_ConnectedCurves.push_back(m_Curves[l_iCurve]);
        }
        l_iCurves = l_ConnectedCurves.size();
        if (l_iCurves > 0)
        {
            l_pNode->ConnectedCurves.Init(l_iCurves);
            for (UINT32 j = 0; j < l_pNode->ConnectedCurves.NbItems; ++j)
                l_pNode->ConnectedCurves[j] = l_ConnectedCurves[j];
        }
    }
}

void GCurveView::InitGeometryMultiFacetList(Geometry::GShape& out_Shape,
                                            Geometry::GMultiFacetList& out_MultiFacetList) const
{
    out_Shape.ClearAll();
    out_MultiFacetList.NbFacetLists(0);

    UINT32 l_iVertices = 0;
    for (hash_map<ID, GCurve*>::const_iterator i = m_Curves.begin(); i != m_Curves.end(); ++i)
        l_iVertices += i->second->NbVertices();
    out_Shape.NbPositions(l_iVertices);
    out_MultiFacetList.NbFacetLists((UINT32)m_Curves.size());
}

void GCurveView::InitGeometryMultiFacetList(Geometry::GShape& out_Shape,
                                            Geometry::GMultiFacetList& out_MultiFacetList,
                                            const vector<ID>& in_Curves) const
{
    out_Shape.ClearAll();
    out_MultiFacetList.NbFacetLists(0);

    UINT32 l_iVertices = 0;
    UINT32 l_iFacets = 0;
    for (vector<ID>::const_iterator i = in_Curves.begin(); i != in_Curves.end(); ++i)
    {
        const GCurve* l_pCurve = Curve(*i);
        if (l_pCurve)
        {
            l_iVertices += l_pCurve->NbVertices();
            ++l_iFacets;
        }
    }
    out_Shape.NbPositions(l_iVertices);
    out_MultiFacetList.NbFacetLists(l_iFacets);
}

void GCurveView::InitGeometryMultiFacetList(Geometry::GShape& out_Shape,
                                            Geometry::GMultiFacetList& out_MultiFacetList,
                                            const vector<GPointList*>& in_Curves)
{
    out_Shape.ClearAll();
    out_MultiFacetList.NbFacetLists(0);

    UINT32 nb_vertices = 0;
    UINT32 nb_facet_lists = 0;
    for (vector<GPointList*>::const_iterator curve_iter = in_Curves.begin(); curve_iter != in_Curves.end(); ++curve_iter)
    {
        nb_vertices += (*curve_iter)->size();
        ++nb_facet_lists;
    }
    out_Shape.NbPositions(nb_vertices);
    out_MultiFacetList.NbFacetLists(nb_facet_lists);
}

void GCurveView::CurveToGeometryFacetList(const GCurve& in_Curve,
                                         Geometry::GFacetList& out_FacetList,
                                         Geometry::GShape& out_Shape,
                                         UINT32& io_iCurrentShapePosition)
{
    out_FacetList.Type(Geometry::FACETS_LINE_STRIP, false);
    out_FacetList.Start() = io_iCurrentShapePosition;
    for (UINT32 i = 0; i < in_Curve.m_Vertices.NbItems; ++i)
    {
        const GPoint& l_Point = in_Curve.m_Vertices[i];
        out_Shape.Position(io_iCurrentShapePosition++) = GVector3D<REAL32>(l_Point.X, l_Point.Y, 0);
    }
    out_FacetList.Count() = io_iCurrentShapePosition - out_FacetList.Start();
}

void GCurveView::GatherVisibleCurves(const GBox& in_ViewPort, vector<GCurve*>& out_VisibleCurves) const
{
    for (hash_map<ID, GCurve*>::const_iterator i = m_Curves.begin(); i != m_Curves.end(); ++i)
    {
        if (i->second->BoundingBox().Overlaps(in_ViewPort))
            out_VisibleCurves.push_back(i->second);
    }
}

}
