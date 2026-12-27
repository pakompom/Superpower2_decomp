#include "golem_pch.hpp"
#include "../includes/MapEngine/C2DVector.h"
#include "../includes/MapEngine/CConnectingNode.h"
#include <fstream>
#include <iomanip>

namespace Map
{

GMultifaceView::GMultifaceView(GMultifaceMap* in_pParentMap)
    : GVectorView(in_pParentMap)
{
    m_MultifaceIt = m_Multifaces.begin();
}

GMultifaceView::~GMultifaceView()
{
    for (hash_map<ID, GMultiface*>::iterator l_It = m_Multifaces.begin(); l_It != m_Multifaces.end(); ++l_It)
        delete l_It->second;
    m_Multifaces.clear();
    for (hash_map<ID, GFace*>::iterator l_It = m_Faces.begin(); l_It != m_Faces.end(); ++l_It)
        delete l_It->second;
    m_Faces.clear();
    for (hash_map<ID, GPolygon*>::iterator l_It = m_Polygons.begin(); l_It != m_Polygons.end(); ++l_It)
        delete l_It->second;
    m_Polygons.clear();
    for (hash_map<ID, GEdge*>::iterator l_It = m_Edges.begin(); l_It != m_Edges.end(); ++l_It)
        delete l_It->second;
    m_Edges.clear();
    for (hash_map<ID, GConnectingNode*>::iterator l_It = m_ConnectingNodes.begin(); l_It != m_ConnectingNodes.end(); ++l_It)
        delete l_It->second;
    m_ConnectingNodes.clear();
}

const GMultiface* GMultifaceView::FirstMultiface()
{
    m_MultifaceIt = m_Multifaces.begin();
    return m_MultifaceIt == m_Multifaces.end() ? NULL : m_MultifaceIt->second;
}

const GMultiface* GMultifaceView::NextMultiface()
{
    if (m_MultifaceIt == m_Multifaces.end())
        return NULL;
    ++m_MultifaceIt;
    return m_MultifaceIt == m_Multifaces.end() ? NULL : m_MultifaceIt->second;
}

const GMultiface* GMultifaceView::Multiface(ID in_iMultiface) const
{
    hash_map<ID, GMultiface*>::const_iterator l_It = m_Multifaces.find(in_iMultiface);
    if (l_It != m_Multifaces.end())
        return l_It->second;
    return NULL;
}

const GMultiface* GMultifaceView::Locate(const GPoint& in_Point) const
{
    const GMultifaceMap* l_pMap = static_cast<const GMultifaceMap*>(m_pParentMap);
    if (!l_pMap->GeoDomain().Contains(in_Point))
        return NULL;
    const GSpatialIndexCell& l_Cell = l_pMap->Cell(in_Point);
    for (UINT32 i = 0; i < l_Cell.NbItems; ++i)
    {
        hash_map<ID, GMultiface*>::const_iterator l_It = m_Multifaces.find(l_Cell[i]);
        if (l_It != m_Multifaces.end() && l_It->second->Contains(in_Point))
            return l_It->second;
    }
    return NULL;
}

const GMultiface* GMultifaceView::Locate(REAL32 in_fX, REAL32 in_fY) const
{
    return Locate(GPoint(in_fX, in_fY));
}

void GMultifaceView::Load()
{
    CreateMultifaces();
    ReadMultifaces();
    ReadFaces();
    ReadPolygons();
    ReadEdges();
    ReadConnectingNodes();
    m_MultifaceIt = m_Multifaces.begin();
}

void GMultifaceView::Load(const vector<ID>& in_Multifaces)
{
    CreateMultifaces(in_Multifaces);
    ReadMultifaces();
    ReadFaces();
    ReadPolygons();
    ReadEdges();
    ReadConnectingNodes();
    m_MultifaceIt = m_Multifaces.begin();
}

void GMultifaceView::CreateMultifaces()
{
    const UINT32 l_iCount = static_cast<GMultifaceMap*>(m_pParentMap)->m_MultifaceStream.NbItems();
    for (ID i = 1; i <= l_iCount; ++i)
        m_Multifaces[i] = new GMultiface(i);
}

void GMultifaceView::CreateMultifaces(const vector<ID>& in_Multifaces)
{
    for (vector<ID>::const_iterator l_It = in_Multifaces.begin(); l_It != in_Multifaces.end(); ++l_It)
        m_Multifaces[*l_It] = new GMultiface(*l_It);
}

void GMultifaceView::ReadMultifaces()
{
    for (hash_map<ID, GMultiface*>::iterator l_It = m_Multifaces.begin(); l_It != m_Multifaces.end(); ++l_It)
    {
        GMultiface& l_Multiface = *l_It->second;
        GIndexedInputFileStream& l_Stream = static_cast<GMultifaceMap*>(m_pParentMap)->m_MultifaceStream;
        l_Stream.GoToItem(l_Multiface.m_iId - 1);
        l_Stream.Seek(e_SEEK_CUR, sizeof(ID));
        l_Stream.Read(&l_Multiface.m_BoundingBox, sizeof(GBox));

        UINT32 l_iCount;
        l_Stream.Read(&l_iCount, sizeof(l_iCount));
        if (!l_iCount)
            continue;
        l_Multiface.m_Faces.Init(l_iCount);
        for (UINT32 i = 0; i < l_iCount; ++i)
        {
            ID l_iFace;
            l_Stream.Read(&l_iFace, sizeof(l_iFace));
            if (m_Faces.count(l_iFace))
                l_Multiface.m_Faces[i] = m_Faces[l_iFace];
            else
            {
                GFace* l_pFace = new GFace(l_iFace);
                l_Multiface.m_Faces[i] = l_pFace;
                m_Faces[l_iFace] = l_pFace;
            }
        }
    }
}

void GMultifaceView::ReadFaces()
{
    for (hash_map<ID, GFace*>::iterator l_It = m_Faces.begin(); l_It != m_Faces.end(); ++l_It)
    {
        GFace& l_Face = *l_It->second;
        GIndexedInputFileStream& l_Stream = static_cast<GMultifaceMap*>(m_pParentMap)->m_FaceStream;
        l_Stream.GoToItem(l_Face.m_iId - 1);
        l_Stream.Seek(e_SEEK_CUR, sizeof(ID));

        ID l_iMultiface;
        l_Stream.Read(&l_iMultiface, sizeof(l_iMultiface));
        if (m_Multifaces.count(l_iMultiface))
            l_Face.m_pMultiface = m_Multifaces[l_iMultiface];

        ID l_iOuter;
        l_Stream.Read(&l_iOuter, sizeof(l_iOuter));
        if (m_Polygons.count(l_iOuter))
            l_Face.m_pOuterPolygon = m_Polygons[l_iOuter];
        else
        {
            GPolygon* l_pPolygon = new GPolygon(l_iOuter);
            l_Face.m_pOuterPolygon = l_pPolygon;
            m_Polygons[l_iOuter] = l_pPolygon;
        }

        UINT32 l_iCount;
        l_Stream.Read(&l_iCount, sizeof(l_iCount));
        if (!l_iCount)
            continue;
        l_Face.m_InnerPolygons.Init(l_iCount);
        for (UINT32 i = 0; i < l_iCount; ++i)
        {
            ID l_iInner;
            l_Stream.Read(&l_iInner, sizeof(l_iInner));
            if (m_Polygons.count(l_iInner))
                l_Face.m_InnerPolygons[i] = m_Polygons[l_iInner];
            else
            {
                GPolygon* l_pPolygon = new GPolygon(l_iInner);
                l_Face.m_InnerPolygons[i] = l_pPolygon;
                m_Polygons[l_iInner] = l_pPolygon;
            }
        }
    }
}

void GMultifaceView::ReadPolygons()
{
    for (hash_map<ID, GPolygon*>::iterator l_It = m_Polygons.begin(); l_It != m_Polygons.end(); ++l_It)
    {
        GPolygon& l_Polygon = *l_It->second;
        GIndexedInputFileStream& l_Stream = static_cast<GMultifaceMap*>(m_pParentMap)->m_PolygonStream;
        l_Stream.GoToItem(l_Polygon.m_iId - 1);
        l_Stream.Seek(e_SEEK_CUR, sizeof(ID));

        ID l_iFace;
        l_Stream.Read(&l_iFace, sizeof(l_iFace));
        if (m_Faces.count(l_iFace))
            l_Polygon.m_pInnerFace = m_Faces[l_iFace];
        l_Stream.Read(&l_iFace, sizeof(l_iFace));
        if (m_Faces.count(l_iFace))
            l_Polygon.m_pOuterFace = m_Faces[l_iFace];
        l_Stream.Read(&l_Polygon.m_BoundingBox, sizeof(GBox));

        UINT32 l_iCount;
        l_Stream.Read(&l_iCount, sizeof(l_iCount));
        if (l_iCount <= 0)
            continue;
        l_Polygon.m_Edges.Init(l_iCount);
        for (UINT32 i = 0; i < l_iCount; ++i)
        {
            ID l_iEdge;
            l_Stream.Read(&l_iEdge, sizeof(l_iEdge));
            if (m_Edges.count(l_iEdge))
                l_Polygon.m_Edges[i] = m_Edges[l_iEdge];
            else
            {
                GEdge* l_pEdge = new GEdge(l_iEdge);
                l_Polygon.m_Edges[i] = l_pEdge;
                m_Edges[l_iEdge] = l_pEdge;
            }
        }
    }
}

void GMultifaceView::ReadEdges()
{
    for (hash_map<ID, GEdge*>::iterator l_It = m_Edges.begin(); l_It != m_Edges.end(); ++l_It)
    {
        GEdge& l_Edge = *l_It->second;
        GIndexedInputFileStream& l_Stream = static_cast<GMultifaceMap*>(m_pParentMap)->m_EdgeStream;
        l_Stream.GoToItem(l_Edge.m_iId - 1);
        l_Stream.Seek(e_SEEK_CUR, sizeof(ID));
        l_Stream.Read(&l_Edge.m_BoundingBox, sizeof(GBox));

        ID l_iNode;
        l_Stream.Read(&l_iNode, sizeof(l_iNode));
        if (m_ConnectingNodes.count(l_iNode))
            l_Edge.m_pFromNode = m_ConnectingNodes[l_iNode];
        else
        {
            GConnectingNode* l_pConnectingNode = new GConnectingNode(l_iNode);
            l_Edge.m_pFromNode = l_pConnectingNode;
            m_ConnectingNodes[l_iNode] = l_pConnectingNode;
        }
        l_Stream.Read(&l_iNode, sizeof(l_iNode));
        if (m_ConnectingNodes.count(l_iNode))
            l_Edge.m_pToNode = m_ConnectingNodes[l_iNode];
        else
        {
            GConnectingNode* l_pConnectingNode = new GConnectingNode(l_iNode);
            l_Edge.m_pToNode = l_pConnectingNode;
            m_ConnectingNodes[l_iNode] = l_pConnectingNode;
        }

        ID l_iPolygon;
        l_Stream.Read(&l_iPolygon, sizeof(l_iPolygon));
        if (m_Polygons.count(l_iPolygon))
            l_Edge.m_pRightPolygon = m_Polygons[l_iPolygon];
        l_Stream.Read(&l_iPolygon, sizeof(l_iPolygon));
        if (m_Polygons.count(l_iPolygon))
            l_Edge.m_pLeftPolygon = m_Polygons[l_iPolygon];

        UINT32 l_iCount;
        l_Stream.Read(&l_iCount, sizeof(l_iCount));
        if (l_iCount)
        {
            l_Edge.m_Vertices.Init(l_iCount);
            l_Stream.Read(l_Edge.m_Vertices.Items, l_iCount * sizeof(GPoint));
        }
    }
}

void GMultifaceView::ReadConnectingNodes()
{
    for (hash_map<ID, GConnectingNode*>::iterator l_It = m_ConnectingNodes.begin(); l_It != m_ConnectingNodes.end(); ++l_It)
    {
        GConnectingNode& l_Node = *l_It->second;
        GIndexedInputFileStream& l_Stream = static_cast<GMultifaceMap*>(m_pParentMap)->m_ConnectingNodeStream;
        l_Stream.GoToItem(l_Node.m_iId - 1);
        l_Stream.Seek(e_SEEK_CUR, sizeof(ID));
        l_Stream.Read(&l_Node.m_Position, sizeof(GPoint));

        UINT32 l_iCount;
        l_Stream.Read(&l_iCount, sizeof(l_iCount));
        vector<GEdge*> l_Edges;
        for (UINT32 i = 0; i < l_iCount; ++i)
        {
            ID l_iEdge;
            l_Stream.Read(&l_iEdge, sizeof(l_iEdge));
            if (m_Edges.count(l_iEdge))
                l_Edges.push_back(m_Edges[l_iEdge]);
        }
        l_iCount = l_Edges.size();
        if (l_iCount > 0)
        {
            l_Node.ConnectedCurves.Init(l_iCount);
            for (UINT32 i = 0; i < l_Node.ConnectedCurves.NbItems; ++i)
                l_Node.ConnectedCurves[i] = l_Edges[i];
        }
    }
}

GBox GMultifaceView::ComputeBoundingBox(ID in_iMultifaceId) const
{
    return ComputeBoundingBox(vector<ID>(1, in_iMultifaceId));
}

GBox GMultifaceView::ComputeBoundingBox(const vector<ID>& in_MultifaceIdList) const
{
    GBox l_Result;
    bool l_bFirst = true;
    for (vector<ID>::const_iterator MultifaceIter = in_MultifaceIdList.begin(); MultifaceIter != in_MultifaceIdList.end(); ++MultifaceIter)
    {
        hash_map<ID, GMultiface*>::const_iterator l_Found = m_Multifaces.find(*MultifaceIter);
        if (l_Found == m_Multifaces.end())
            continue;
        if (l_bFirst)
        {
            l_Result = l_Found->second->BoundingBox();
            l_bFirst = false;
        }
        else
        {
            const GBox& l_Current = l_Found->second->BoundingBox();
            l_Result.Xmin = min(l_Result.Xmin, l_Current.Xmin);
            l_Result.Xmax = max(l_Result.Xmax, l_Current.Xmax);
            l_Result.Ymin = min(l_Result.Ymin, l_Current.Ymin);
            l_Result.Ymax = max(l_Result.Ymax, l_Current.Ymax);
        }
    }
    return l_Result;
}

GBox GMultifaceView::ComputeBoundingBox() const
{
    GBox l_Result;
    bool l_bFirst = true;
    for (hash_map<ID, GMultiface*>::const_iterator MultifaceIter = m_Multifaces.begin(); MultifaceIter != m_Multifaces.end(); ++MultifaceIter)
    {
        const GBox& l_Current = MultifaceIter->second->BoundingBox();
        if (l_bFirst)
        {
            l_Result = l_Current;
            l_bFirst = false;
        }
        else
        {
            // BUG: This overload takes the maximum of the lower bounds too.
            l_Result.Xmin = max(l_Result.Xmin, l_Current.Xmin);
            l_Result.Xmax = max(l_Result.Xmax, l_Current.Xmax);
            l_Result.Ymin = max(l_Result.Ymin, l_Current.Ymin);
            l_Result.Ymax = max(l_Result.Ymax, l_Current.Ymax);
        }
    }
    return l_Result;
}

void GMultifaceView::GroupNeighboringMultifaces(ID in_iMultiface,
                                                const vector<ID>& in_PotentialNeighbors,
                                                vector<const GMultiface*>& out_Neighbors) const
{
    hash_set<const GMultiface*> l_Potential;
    hash_set<const GMultiface*> l_Visited;
    for (vector<ID>::const_iterator l_It = in_PotentialNeighbors.begin(); l_It != in_PotentialNeighbors.end(); ++l_It)
    {
        hash_map<ID, GMultiface*>::const_iterator l_Found = m_Multifaces.find(*l_It);
        if (l_Found != m_Multifaces.end())
            l_Potential.insert(l_Found->second);
    }

    vector<const GMultiface*>().swap(out_Neighbors);
    hash_map<ID, GMultiface*>::const_iterator l_Start = m_Multifaces.find(in_iMultiface);
    if (l_Start != m_Multifaces.end())
    {
        out_Neighbors.push_back(l_Start->second);
        l_Visited.insert(l_Start->second);
    }
    for (UINT32 i = 0; i < out_Neighbors.size(); ++i)
    {
        vector<const GMultiface*> l_Neighbors;
        out_Neighbors[i]->Neighbors(l_Neighbors);
        for (vector<const GMultiface*>::const_iterator l_It = l_Neighbors.begin(); l_It != l_Neighbors.end(); ++l_It)
        {
            if (l_Potential.count(*l_It) && !l_Visited.count(*l_It))
            {
                out_Neighbors.push_back(*l_It);
                l_Visited.insert(*l_It);
            }
        }
    }
}

void GMultifaceView::BuildFaceList(ID in_iMultifaceId, Geometry::GShape& out_Shape,
                                   Geometry::GFaceList<Geometry::GPolygon>& out_Faces) const
{
    BuildFaceList(vector<ID>(1, in_iMultifaceId), out_Shape, out_Faces);
}

void GMultifaceView::BuildFaceList(const vector<ID>& in_MultifaceIdList, Geometry::GShape& out_Shape,
                                   Geometry::GFaceList<Geometry::GPolygon>& out_Faces) const
{
    vector<GMultiface*> l_Multifaces;
    l_Multifaces.reserve(in_MultifaceIdList.size());
    for (vector<ID>::const_iterator l_It = in_MultifaceIdList.begin(); l_It != in_MultifaceIdList.end(); ++l_It)
    {
        hash_map<ID, GMultiface*>::const_iterator l_Found = m_Multifaces.find(*l_It);
        if (l_Found != m_Multifaces.end())
            l_Multifaces.push_back(l_Found->second);
    }
    MultifacesToGeometryFaceList(l_Multifaces, out_Shape, out_Faces);
}

void GMultifaceView::BuildFaceList(Geometry::GShape& out_Shape,
                                   Geometry::GFaceList<Geometry::GPolygon>& out_Faces) const
{
    vector<GMultiface*> l_Multifaces;
    l_Multifaces.reserve(m_Multifaces.size());
    for (hash_map<ID, GMultiface*>::const_iterator l_It = m_Multifaces.begin(); l_It != m_Multifaces.end(); ++l_It)
        l_Multifaces.push_back(l_It->second);
    MultifacesToGeometryFaceList(l_Multifaces, out_Shape, out_Faces);
}

void GMultifaceView::BuildContours(ID in_iMultifaceId, Geometry::GShape& out_Shape,
                                   Geometry::GMultiFacetList& out_ExternalContours,
                                   Geometry::GMultiFacetList& out_InternalContours) const
{
    BuildContours(vector<ID>(1, in_iMultifaceId), out_Shape, out_ExternalContours, out_InternalContours);
}

void GMultifaceView::BuildContours(const vector<ID>& in_MultifaceIdList, Geometry::GShape& out_Shape,
                                   Geometry::GMultiFacetList& out_ExternalContours,
                                   Geometry::GMultiFacetList& out_InternalContours) const
{
    vector<GMultiface*> l_Multifaces;
    l_Multifaces.reserve(in_MultifaceIdList.size());
    for (vector<ID>::const_iterator l_It = in_MultifaceIdList.begin(); l_It != in_MultifaceIdList.end(); ++l_It)
    {
        hash_map<ID, GMultiface*>::const_iterator l_Found = m_Multifaces.find(*l_It);
        if (l_Found != m_Multifaces.end())
            l_Multifaces.push_back(l_Found->second);
    }
    MultifacesToGeometryContours(l_Multifaces, out_Shape, out_ExternalContours, out_InternalContours);
}

void GMultifaceView::BuildContours(Geometry::GShape& out_Shape,
                                   Geometry::GMultiFacetList& out_ExternalContours,
                                   Geometry::GMultiFacetList& out_InternalContours) const
{
    vector<GMultiface*> l_Multifaces;
    l_Multifaces.reserve(m_Multifaces.size());
    for (hash_map<ID, GMultiface*>::const_iterator l_It = m_Multifaces.begin(); l_It != m_Multifaces.end(); ++l_It)
        l_Multifaces.push_back(l_It->second);
    MultifacesToGeometryContours(l_Multifaces, out_Shape, out_ExternalContours, out_InternalContours);
}

UINT32 GMultifaceView::CountFaces(const vector<GMultiface*>& in_Multifaces)
{
    UINT32 l_iFaces = 0;
    for (vector<GMultiface*>::const_iterator l_It = in_Multifaces.begin(); l_It != in_Multifaces.end(); ++l_It)
        l_iFaces += (*l_It)->m_Faces.NbItems;
    return l_iFaces;
}

void GMultifaceView::GatherEdgeInfo(const vector<GMultiface*>& in_Multifaces,
                                     hash_map<GEdge*, GEdgeUsage>& out_EdgeUsageMap,
                                     UINT32& out_iNbVertices, bool in_bRepeatEdges)
{
    out_EdgeUsageMap.clear();
    out_iNbVertices = 0;
    for (vector<GMultiface*>::const_iterator it = in_Multifaces.begin(); it != in_Multifaces.end(); ++it)
    {
        GMultiface* pMultiface = *it;
        for (UINT32 iFace = 0; iFace < pMultiface->m_Faces.NbItems; ++iFace)
        {
            GFace* pFace = pMultiface->m_Faces[iFace];
            GPolygon* pOuter = pFace->m_pOuterPolygon;
            for (UINT32 iEdge = 0; iEdge < pOuter->m_Edges.NbItems; ++iEdge)
            {
                GEdge* pEdge = pOuter->m_Edges[iEdge];
                hash_map<GEdge*, GEdgeUsage>::iterator EdgeUsageIter = out_EdgeUsageMap.find(pEdge);
                if (EdgeUsageIter == out_EdgeUsageMap.end())
                {
                    GEdgeUsage& EdgeUsage = out_EdgeUsageMap[pEdge];
                    EdgeUsage.Frequency = 1;
                    EdgeUsage.Position = out_iNbVertices;
                    out_iNbVertices += pEdge->m_Vertices.NbItems;
                }
                else
                {
                    ++EdgeUsageIter->second.Frequency;
                    if (in_bRepeatEdges)
                        out_iNbVertices += pEdge->m_Vertices.NbItems;
                }
            }

            for (UINT32 iInner = 0; iInner < pFace->m_InnerPolygons.NbItems; ++iInner)
            {
                GPolygon* pInner = pFace->m_InnerPolygons[iInner];
                for (UINT32 iEdge = 0; iEdge < pInner->m_Edges.NbItems; ++iEdge)
                {
                    GEdge* pEdge = pInner->m_Edges[iEdge];
                    hash_map<GEdge*, GEdgeUsage>::iterator EdgeUsageIter = out_EdgeUsageMap.find(pEdge);
                    if (EdgeUsageIter == out_EdgeUsageMap.end())
                    {
                        GEdgeUsage& EdgeUsage = out_EdgeUsageMap[pEdge];
                        EdgeUsage.Frequency = 1;
                        EdgeUsage.Position = out_iNbVertices;
                        out_iNbVertices += pEdge->m_Vertices.NbItems;
                    }
                    else
                    {
                        ++EdgeUsageIter->second.Frequency;
                        if (in_bRepeatEdges)
                            out_iNbVertices += pEdge->m_Vertices.NbItems;
                    }
                }
            }
        }
    }
}

void GMultifaceView::SizeGeometryContours(const hash_map<GEdge*, GEdgeUsage>& in_EdgeUsageMap,
                                           Geometry::GMultiFacetList& out_ExternalContours,
                                           Geometry::GMultiFacetList& out_InternalContours)
{
    UINT32 l_iExternal = 0;
    UINT32 l_iInternal = 0;
    for (hash_map<GEdge*, GEdgeUsage>::const_iterator l_It = in_EdgeUsageMap.begin(); l_It != in_EdgeUsageMap.end(); ++l_It)
    {
        if (l_It->second.Frequency > 1)
            ++l_iInternal;
        else
            ++l_iExternal;
    }
    out_ExternalContours.NbFacetLists(l_iExternal);
    out_InternalContours.NbFacetLists(l_iInternal);
}

void GMultifaceView::SetGeometryContours(const hash_map<GEdge*, GEdgeUsage>& in_EdgeUsageMap,
                                          Geometry::GMultiFacetList& out_ExternalContours,
                                          Geometry::GMultiFacetList& out_InternalContours)
{
    SizeGeometryContours(in_EdgeUsageMap, out_ExternalContours, out_InternalContours);
    UINT32 l_iExternal = 0;
    UINT32 l_iInternal = 0;
    for (hash_map<GEdge*, GEdgeUsage>::const_iterator l_It = in_EdgeUsageMap.begin(); l_It != in_EdgeUsageMap.end(); ++l_It)
    {
        Geometry::GFacetList& l_Facet = l_It->second.Frequency > 1
            ? out_InternalContours.Facet_List(l_iInternal++)
            : out_ExternalContours.Facet_List(l_iExternal++);
        l_Facet.Type(Geometry::FACETS_LINE_STRIP, false);
        l_Facet.Start() = l_It->second.Position;
        l_Facet.Count() = l_It->first->m_Vertices.NbItems;
    }
}

void GMultifaceView::MultifacesToGeometryContours(const vector<GMultiface*>& in_Multifaces,
                                                   Geometry::GShape& out_Shape,
                                                   Geometry::GMultiFacetList& out_ExternalContours,
                                                   Geometry::GMultiFacetList& out_InternalContours)
{
    out_Shape.ClearAll();
    out_ExternalContours.NbFacetLists(0);
    out_InternalContours.NbFacetLists(0);
    hash_map<GEdge*, GEdgeUsage> l_Edges;
    UINT32 l_iVertices;
    GatherEdgeInfo(in_Multifaces, l_Edges, l_iVertices, false);
    SetGeometryContours(l_Edges, out_ExternalContours, out_InternalContours);
    out_Shape.NbPositions(l_iVertices);
    for (hash_map<GEdge*, GEdgeUsage>::const_iterator l_It = l_Edges.begin(); l_It != l_Edges.end(); ++l_It)
    {
        UINT32 l_iPosition = l_It->second.Position;
        WriteEdgeInShape(*l_It->first, out_Shape, l_iPosition, FORWARD);
    }
}

void GMultifaceView::MultifacesToGeometryFaceList(const vector<GMultiface*>& in_Multifaces,
                                                   Geometry::GShape& out_Shape,
                                                   Geometry::GFaceList<Geometry::GPolygon>& out_Faces)
{
    out_Shape.ClearAll();
    out_Faces.NbFaces(0);
    out_Faces.NbFaces(CountFaces(in_Multifaces));
    hash_map<GEdge*, GEdgeUsage> l_Edges;
    UINT32 l_iVertices;
    GatherEdgeInfo(in_Multifaces, l_Edges, l_iVertices, true);
    out_Shape.NbPositions(l_iVertices);
    UINT32 l_iPosition = 0;
    UINT32 l_iFace = 0;
    for (vector<GMultiface*>::const_iterator l_It = in_Multifaces.begin(); l_It != in_Multifaces.end(); ++l_It)
        AddMultifaceToGeometryFaceList(**l_It, out_Shape, out_Faces, l_iPosition, l_iFace, l_Edges);
}

void GMultifaceView::AddMultifaceToGeometryFaceList(const GMultiface& in_Multiface,
                                                     Geometry::GShape& out_Shape,
                                                     Geometry::GFaceList<Geometry::GPolygon>& out_Faces,
                                                     UINT32& io_iCurrentShapePosition,
                                                     UINT32& io_iCurrentFace,
                                                     hash_map<GEdge*, GEdgeUsage>& io_EdgeUsageMap)
{
    for (UINT32 i = 0; i < in_Multiface.m_Faces.NbItems; ++i)
    {
        const GFace& l_Face = *in_Multiface.m_Faces[i];
        Geometry::GFace<Geometry::GPolygon>& l_GeometryFace = out_Faces.Face(io_iCurrentFace++);
        FillGeometryPolygon(*l_Face.m_pOuterPolygon, l_GeometryFace.Outer(),
                            out_Shape, io_iCurrentShapePosition, io_EdgeUsageMap);
        l_GeometryFace.NbInners(l_Face.m_InnerPolygons.NbItems);
        for (UINT32 j = 0; j < l_Face.m_InnerPolygons.NbItems; ++j)
            FillGeometryPolygon(*l_Face.m_InnerPolygons[j], l_GeometryFace.Inner(j),
                                out_Shape, io_iCurrentShapePosition, io_EdgeUsageMap);
    }
}

void GMultifaceView::FillGeometryPolygon(const GPolygon& in_MapPolygon,
                                          Geometry::GPolygon& out_GeometryPolygon,
                                          Geometry::GShape& out_Shape,
                                          UINT32& io_iCurrentShapePosition,
                                          hash_map<GEdge*, GEdgeUsage>&)
{
    out_GeometryPolygon.Start() = io_iCurrentShapePosition;
    for (UINT32 i = 0; i < in_MapPolygon.m_Edges.NbItems; ++i)
    {
        const GEdge& l_Edge = *in_MapPolygon.m_Edges[i];
        if (l_Edge.m_pLeftPolygon && l_Edge.m_pLeftPolygon->m_iId == in_MapPolygon.m_iId)
            WriteEdgeInShape(l_Edge, out_Shape, io_iCurrentShapePosition, FORWARD);
        else
            WriteEdgeInShape(l_Edge, out_Shape, io_iCurrentShapePosition, REVERSE);
    }
    out_GeometryPolygon.NbIndexes() = io_iCurrentShapePosition - out_GeometryPolygon.Start();
}

void GMultifaceView::WriteEdgeInShape(const GEdge& in_Edge, Geometry::GShape& out_Shape,
                                       UINT32& io_iCurrentShapePosition, ETraverseDirection in_Direction)
{
    if (in_Direction == FORWARD)
    {
        for (UINT32 i = 0; i < in_Edge.m_Vertices.NbItems; ++i)
        {
            out_Shape.Position(io_iCurrentShapePosition++) =
                GVector3D<REAL32>(in_Edge.m_Vertices[i].X, in_Edge.m_Vertices[i].Y, 0.f);
        }
    }
    else
    {
        for (INT32 i = static_cast<INT32>(in_Edge.m_Vertices.NbItems) - 1; i >= 0; --i)
        {
            out_Shape.Position(io_iCurrentShapePosition++) =
                GVector3D<REAL32>(in_Edge.m_Vertices[i].X, in_Edge.m_Vertices[i].Y, 0.f);
        }
    }
}

void GMultifaceView::GatherVisibleFaces(const GBox& in_ViewPort, hash_set<const GFace*>& out_VisibleFaces) const
{
    for (hash_map<ID, GFace*>::const_iterator l_It = m_Faces.begin(); l_It != m_Faces.end(); ++l_It)
    {
        if (l_It->second->BoundingBox().Overlaps(in_ViewPort))
            out_VisibleFaces.insert(l_It->second);
    }
}

void GMultifaceView::GatherOutsideEdges(const hash_set<const GFace*>& in_Faces,
                                        hash_map<const GEdge*, ETraverseDirection>& out_Edges)
{
    for (hash_set<const GFace*>::const_iterator FaceIter = in_Faces.begin(); FaceIter != in_Faces.end(); ++FaceIter)
    {
        const GFace* pFace = *FaceIter;
        const GPolygon* pOuter = pFace->Outer();
        for (UINT32 iEdge = 0; iEdge < pOuter->NbEdges(); ++iEdge)
        {
            const GEdge* pEdge = pOuter->Edge(iEdge);
            if (!pEdge->RightFace() || !in_Faces.count(pEdge->RightFace()))
                out_Edges[pEdge] = FORWARD;
            else if (!pEdge->LeftFace() || !in_Faces.count(pEdge->LeftFace()))
                out_Edges[pEdge] = REVERSE;
        }

        for (UINT32 iInner = 0; iInner < pFace->NbInners(); ++iInner)
        {
            const GPolygon* pInner = pFace->Inner(iInner);
            for (UINT32 iEdge = 0; iEdge < pInner->NbEdges(); ++iEdge)
            {
                const GEdge* pEdge = pInner->Edge(iEdge);
                if (!pEdge->RightFace() || !in_Faces.count(pEdge->RightFace()))
                    out_Edges[pEdge] = FORWARD;
                else if (!pEdge->LeftFace() || !in_Faces.count(pEdge->LeftFace()))
                    out_Edges[pEdge] = REVERSE;
            }
        }
    }
}

bool GMultifaceView::FindNextEdge(const GEdge*& io_pCurrentEdge,
                                   ETraverseDirection& io_CurrentDirection,
                                   const hash_map<const GEdge*, ETraverseDirection>& in_Edges)
{
    const GConnectingNode* pNode;
    if (io_CurrentDirection == FORWARD)
        pNode = io_pCurrentEdge->ToNode();
    else
        pNode = io_pCurrentEdge->FromNode();
    REAL32 fMaxAngle = 0.f;
    bool bEdgeFound = false;
    G2DVector InVector;
    G2DVector OutVector;
    if (io_CurrentDirection == FORWARD)
        InVector.Set(*io_pCurrentEdge->VertexReverse(1), *io_pCurrentEdge->VertexReverse(0));
    else
        InVector.Set(*io_pCurrentEdge->Vertex(1), *io_pCurrentEdge->Vertex(0));

    for (UINT32 iEdge = 0; iEdge < pNode->NbConnectedCurves(); ++iEdge)
    {
        const GEdge* pEdge = static_cast<const GEdge*>(pNode->ConnectedCurve(iEdge));
        hash_map<const GEdge*, ETraverseDirection>::const_iterator EdgeIter = in_Edges.find(pEdge);
        if (EdgeIter == in_Edges.end())
            continue;

        const ETraverseDirection Direction = EdgeIter->second;
        if (Direction == FORWARD)
        {
            if (pEdge->ToNode() == pNode)
                continue;
            OutVector.Set(*pEdge->Vertex(0), *pEdge->Vertex(1));
        }
        else
        {
            if (Direction == REVERSE && pEdge->FromNode() == pNode)
                continue;
            OutVector.Set(*pEdge->VertexReverse(0), *pEdge->VertexReverse(1));
        }

        const REAL32 fAngle = G2DVector::Angle(InVector, OutVector);
        if (!bEdgeFound || fAngle > fMaxAngle)
        {
            fMaxAngle = fAngle;
            io_pCurrentEdge = pEdge;
            io_CurrentDirection = Direction;
            bEdgeFound = true;
        }
    }
    return bEdgeFound;
}

void GMultifaceView::BuildVisiblePolygons(const GBox& in_ViewPort,
                                           vector<GPointList*>& out_Outers,
                                           vector<GPointList*>& out_Inners) const
{
    hash_set<const GFace*> VisibleFaces;
    GatherVisibleFaces(in_ViewPort, VisibleFaces);
    hash_map<const GEdge*, ETraverseDirection> Edges;
    GatherOutsideEdges(VisibleFaces, Edges);

    while (!Edges.empty())
    {
        const GEdge* pCurrentEdge = Edges.begin()->first;
        ETraverseDirection CurrentDirection = Edges.begin()->second;
        GPointList* pPointList = new GPointList;
        do
        {
            pCurrentEdge->AddToPointList(*pPointList, CurrentDirection);
            Edges.erase(pCurrentEdge);
        }
        while (pPointList->front() != pPointList->back() && FindNextEdge(pCurrentEdge, CurrentDirection, Edges));

        if (pPointList->front() == pPointList->back())
        {
            if (RotationDirection(*pPointList) == CLOCKWISE)
                out_Inners.push_back(pPointList);
            else
                out_Outers.push_back(pPointList);
        }
        else
            delete pPointList;
    }
}

void GMultifaceView::ClipOuterLimitsInRectangle(REAL32 in_fCenterX, REAL32 in_fCenterY,
                                                REAL32 in_fWidth, REAL32 in_fHeight,
                                                Geometry::GShape& out_Shape,
                                                Geometry::GFaceList<Geometry::GPolygon>& out_Outers,
                                                Geometry::GFaceList<Geometry::GPolygon>& out_Inners) const
{
    ClipOuterLimitsInRectangle(GPoint(in_fCenterX, in_fCenterY), in_fWidth, in_fHeight,
                               out_Shape, out_Outers, out_Inners);
}

void GMultifaceView::ClipOuterLimitsInRectangle(const GPoint& in_Center,
                                                REAL32 in_fWidth, REAL32 in_fHeight,
                                                Geometry::GShape& out_Shape,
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

        vector<GPointList*> Outers;
        vector<GPointList*> Inners;
        BuildVisiblePolygons(*RectangleIter, Outers, Inners);
        for (vector<GPointList*>::const_iterator l_It = Outers.begin(); l_It != Outers.end(); ++l_It)
            Clip(**l_It, POLYGON, ClippingRectangle, ClippedOuters);
        for (vector<GPointList*>::const_iterator l_It = Inners.begin(); l_It != Inners.end(); ++l_It)
            Clip(**l_It, POLYGON, ClippingRectangle, ClippedInners);
        DeepCleanVector(Outers);
        DeepCleanVector(Inners);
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
        PointListToGeometryPolygon(*ClippedOuters[i], out_Outers.Face(i).Outer(), out_Shape, iCurrentShapePosition, FORWARD);
    for (UINT32 i = 0; i < ClippedInners.size(); ++i)
        PointListToGeometryPolygon(*ClippedInners[i], out_Inners.Face(i).Outer(), out_Shape, iCurrentShapePosition, REVERSE);
    DeepCleanVector(ClippedOuters);
    DeepCleanVector(ClippedInners);
}

void GMultifaceView::WritePolygonPoints(const GString& in_sFileName, const GString& in_sSeparator) const
{
    ofstream l_File((const char*)GSString(in_sFileName));
    for (hash_map<ID, GPolygon*>::const_iterator l_It = m_Polygons.begin(); l_It != m_Polygons.end(); ++l_It)
    {
        l_File << GSString(in_sSeparator) << endl;
        const GPolygon& l_Polygon = *l_It->second;
        for (UINT32 i = 0; i < l_Polygon.m_Edges.NbItems; ++i)
        {
            const GEdge& l_Edge = *l_Polygon.m_Edges[i];
            if (l_Edge.m_pLeftPolygon == &l_Polygon)
            {
                for (UINT32 j = 0; j < l_Edge.m_Vertices.NbItems; ++j)
                {
                    const GPoint& l_Point = l_Edge.m_Vertices[j];
                    l_File << setprecision(10) << l_Point.X << "   "
                           << setprecision(10) << -l_Point.Y << endl;
                }
            }
            else
            {
                for (INT32 j = static_cast<INT32>(l_Edge.m_Vertices.NbItems) - 1; j >= 0; --j)
                {
                    const GPoint& l_Point = l_Edge.m_Vertices[j];
                    l_File << setprecision(10) << l_Point.X << "   "
                           << setprecision(10) << -l_Point.Y << endl;
                }
            }
        }
    }
}

}
