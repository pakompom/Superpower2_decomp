#include "golem_pch.hpp"
#include "../includes/MapEngine/C2DVector.h"

#include <fstream>
#include <iomanip>

namespace Map
{
GVectorView::GVectorView(GVectorMap* in_pParentMap)
    : m_pParentMap(in_pParentMap)
{
}

GVectorView::~GVectorView()
{
}

void GVectorView::PointListToGeometryPolygon(const GPointList& in_PointList,
                                             Geometry::GPolygon& out_Polygon,
                                             Geometry::GShape& out_Shape,
                                             UINT32& io_iShapePosition,
                                             ETraverseDirection in_TraverseDirection)
{
    out_Polygon.Start() = io_iShapePosition;
    out_Polygon.NbIndexes() = static_cast<UINT32>(in_PointList.size());

    if (in_TraverseDirection == FORWARD)
    {
        for (GPointList::const_iterator l_It = in_PointList.begin(); l_It != in_PointList.end(); ++l_It)
            out_Shape.Position(io_iShapePosition++) = GVector3D<REAL32>(l_It->X, l_It->Y, 0.f);
    }
    else
    {
        for (GPointList::const_reverse_iterator l_It = in_PointList.rbegin(); l_It != in_PointList.rend(); ++l_It)
            out_Shape.Position(io_iShapePosition++) = GVector3D<REAL32>(l_It->X, l_It->Y, 0.f);
    }
}

void GVectorView::PointListToGeometryFacetList(const GPointList& in_PointList,
                                               Geometry::GFacetList& out_FacetList,
                                               Geometry::GShape& out_Shape,
                                               UINT32& io_iShapePosition,
                                               ETraverseDirection in_TraverseDirection)
{
    out_FacetList.Type(Geometry::FACETS_LINE_STRIP, false);
    out_FacetList.Start() = io_iShapePosition;
    out_FacetList.Count() = static_cast<UINT32>(in_PointList.size());

    if (in_TraverseDirection == FORWARD)
    {
        for (GPointList::const_iterator l_It = in_PointList.begin(); l_It != in_PointList.end(); ++l_It)
            out_Shape.Position(io_iShapePosition++) = GVector3D<REAL32>(l_It->X, l_It->Y, 0.f);
    }
    else
    {
        for (GPointList::const_reverse_iterator l_It = in_PointList.rbegin(); l_It != in_PointList.rend(); ++l_It)
            out_Shape.Position(io_iShapePosition++) = GVector3D<REAL32>(l_It->X, l_It->Y, 0.f);
    }
}

EOrientation GVectorView::RotationDirection(const GPointList& in_PointList)
{
    REAL32 fTotalAngle = 0.f;
    GCircularIterator<GPoint> Iter1, Iter2, Iter3;
    Iter1 = GCircularIterator<GPoint>::Begin(in_PointList);
    Iter2 = Iter1.NextDistinct();
    Iter3 = Iter2.NextDistinct();
    do
    {
        fTotalAngle += G2DVector::Angle(G2DVector(*Iter1, *Iter2), G2DVector(*Iter2, *Iter3));
        Iter1 = Iter2;
        Iter2 = Iter3;
        Iter3 = Iter3.NextDistinct();
    }
    while (*Iter1 != in_PointList.front());
    return fTotalAngle > 0.f ? COUNTERCLOCKWISE : CLOCKWISE;
}

REAL32 GVectorView::ProjectionOnClippingSegment(const GLineSegment& in_ClippingSegment,
                                                const GPoint& in_Point)
{
    return G2DVector::InnerProduct(G2DVector(in_ClippingSegment.Point1, in_ClippingSegment.Point2),
                                   G2DVector(in_ClippingSegment.Point1, in_Point));
}

void GVectorView::SortPointLists(vector<GPointList*>& io_PointLists,
                                 const GLineSegment& in_ClippingSegment)
{
    for (UINT32 i = 0; i < io_PointLists.size(); ++i)
    {
        REAL32 fTargetProjection = min(
            ProjectionOnClippingSegment(in_ClippingSegment, io_PointLists[i]->front()),
            ProjectionOnClippingSegment(in_ClippingSegment, io_PointLists[i]->back()));
        for (UINT32 j = i + 1; j < io_PointLists.size(); ++j)
        {
            REAL32 fCandidateProjection = min(
                ProjectionOnClippingSegment(in_ClippingSegment, io_PointLists[j]->front()),
                ProjectionOnClippingSegment(in_ClippingSegment, io_PointLists[j]->back()));
            if (fCandidateProjection < fTargetProjection)
            {
                swap(io_PointLists[i], io_PointLists[j]);
                fTargetProjection = fCandidateProjection;
            }
            else if (fCandidateProjection == fTargetProjection)
            {
                REAL32 fTargetWidthSquared = G2DVector(io_PointLists[i]->front(), io_PointLists[i]->back()).MagnitudeSquared();
                REAL32 fCandidateWidthSquared = G2DVector(io_PointLists[j]->front(), io_PointLists[j]->back()).MagnitudeSquared();
                if (fCandidateWidthSquared > fTargetWidthSquared)
                    swap(io_PointLists[i], io_PointLists[j]);
            }
        }
    }
}

bool GVectorView::PointListsOverlap(const GPointList* in_pWidePointList,
                                    const GPointList* in_pNarrowPointList)
{
    GLineSegment WideSegment(in_pWidePointList->front(), in_pWidePointList->back());
    GLineSegment NarrowSegment(in_pNarrowPointList->front(), in_pNarrowPointList->back());
    return NumberIsBetween(NarrowSegment.Point1.X, WideSegment.Point1.X, WideSegment.Point2.X)
        && NumberIsBetween(NarrowSegment.Point2.X, WideSegment.Point1.X, WideSegment.Point2.X)
        && NumberIsBetween(NarrowSegment.Point1.Y, WideSegment.Point1.Y, WideSegment.Point2.Y)
        && NumberIsBetween(NarrowSegment.Point2.Y, WideSegment.Point1.Y, WideSegment.Point2.Y);
}

GPointList* GVectorView::MergeOverlappingPointLists(GPointList* io_pWidePointList,
                                                   GPointList* io_pNarrowPointList,
                                                   const GLineSegment& in_ClippingSegment)
{
    REAL32 fWideFrontProjection = ProjectionOnClippingSegment(in_ClippingSegment, io_pWidePointList->front());
    REAL32 fWideBackProjection = ProjectionOnClippingSegment(in_ClippingSegment, io_pWidePointList->back());
    if (fWideFrontProjection > fWideBackProjection)
    {
        io_pWidePointList->insert(io_pWidePointList->end(),
            io_pNarrowPointList->begin(), io_pNarrowPointList->end());
        delete io_pNarrowPointList;
        return io_pWidePointList;
    }
    else
    {
        io_pNarrowPointList->insert(io_pNarrowPointList->end(),
            io_pWidePointList->begin(), io_pWidePointList->end());
        delete io_pWidePointList;
        return io_pNarrowPointList;
    }
}

void GVectorView::ClipCurve(const GPointList& in_CurveToClip,
                            const GLineSegment& in_ClippingSegment,
                            vector<GPointList*>& out_ClippedCurves)
{
    for (GPointList::const_iterator it = in_CurveToClip.begin(); it != in_CurveToClip.end() - 1; ++it)
    {
        GLineSegment CurveSegment(*it, *(it + 1));
        EOrientation Orientation1 = Orientation(in_ClippingSegment.Point1, in_ClippingSegment.Point2, CurveSegment.Point1);
        EOrientation Orientation2 = Orientation(in_ClippingSegment.Point1, in_ClippingSegment.Point2, CurveSegment.Point2);
        if (Orientation1 != COUNTERCLOCKWISE)
        {
            if (Orientation2 == COUNTERCLOCKWISE)
            {
                out_ClippedCurves.push_back(new GPointList);
                switch (Orientation1)
                {
                case COLLINEAR:
                    out_ClippedCurves.back()->push_back(CurveSegment.Point1);
                    out_ClippedCurves.back()->push_back(CurveSegment.Point2);
                    break;
                case CLOCKWISE:
                    out_ClippedCurves.back()->push_back(LineIntersection(in_ClippingSegment.Point1,
                        in_ClippingSegment.Point2, CurveSegment.Point1, CurveSegment.Point2));
                    out_ClippedCurves.back()->push_back(CurveSegment.Point2);
                    break;
                }
            }
        }
        else
        {
            if (it == in_CurveToClip.begin())
            {
                out_ClippedCurves.push_back(new GPointList);
                out_ClippedCurves.back()->push_back(CurveSegment.Point1);
            }

            switch (Orientation2)
            {
            case CLOCKWISE:
                out_ClippedCurves.back()->push_back(LineIntersection(in_ClippingSegment.Point1,
                    in_ClippingSegment.Point2, CurveSegment.Point1, CurveSegment.Point2));
                break;
            case COUNTERCLOCKWISE:
            case COLLINEAR:
                out_ClippedCurves.back()->push_back(CurveSegment.Point2);
                break;
            }
        }
    }
}

void GVectorView::ClipPolygon(const GPointList& in_PolygonToClip,
                              const GLineSegment& in_ClippingSegment,
                              vector<GPointList*>& out_ClippedPolygons)
{
    bool bExteriorPointFound = false;
    GCircularIterator<GPoint> StartIter(in_PolygonToClip);
    do
    {
        if (Orientation(in_ClippingSegment.Point1, in_ClippingSegment.Point2, *StartIter) == CLOCKWISE)
        {
            bExteriorPointFound = true;
            break;
        }
        StartIter--;
    }
    while (StartIter != GCircularIterator<GPoint>::Begin(in_PolygonToClip));

    if (!bExteriorPointFound)
    {
        out_ClippedPolygons.push_back(new GPointList(in_PolygonToClip));
        return;
    }

    vector<GPointList*> ClippedPolygons;
    GCircularIterator<GPoint> Iter = StartIter;
    do
    {
        GLineSegment PolygonSegment(*Iter, *Iter.Next());
        EOrientation Orientation1 = Orientation(in_ClippingSegment.Point1, in_ClippingSegment.Point2, PolygonSegment.Point1);
        EOrientation Orientation2 = Orientation(in_ClippingSegment.Point1, in_ClippingSegment.Point2, PolygonSegment.Point2);
        if ((Orientation1 == CLOCKWISE || Orientation1 == COLLINEAR) && Orientation2 == COUNTERCLOCKWISE)
        {
            ClippedPolygons.push_back(new GPointList);
            if (Orientation1 == COLLINEAR)
            {
                ClippedPolygons.back()->push_back(PolygonSegment.Point1);
                ClippedPolygons.back()->push_back(PolygonSegment.Point2);
            }
            else
            {
                ClippedPolygons.back()->push_back(LineIntersection(in_ClippingSegment.Point1,
                    in_ClippingSegment.Point2, PolygonSegment.Point1, PolygonSegment.Point2));
                ClippedPolygons.back()->push_back(PolygonSegment.Point2);
            }
        }
        else if (Orientation1 == COUNTERCLOCKWISE)
        {
            switch (Orientation2)
            {
            case CLOCKWISE:
                ClippedPolygons.back()->push_back(LineIntersection(in_ClippingSegment.Point1,
                    in_ClippingSegment.Point2, PolygonSegment.Point1, PolygonSegment.Point2));
                break;
            case COUNTERCLOCKWISE:
            case COLLINEAR:
                ClippedPolygons.back()->push_back(PolygonSegment.Point2);
                break;
            }
        }
        Iter++;
    }
    while (Iter != StartIter);

    SortPointLists(ClippedPolygons, in_ClippingSegment);
    while (!ClippedPolygons.empty())
    {
        GPointList* pCurrentPointList = ClippedPolygons.front();
        ClippedPolygons.erase(ClippedPolygons.begin());
        UINT32 i = 0;
        while (i < ClippedPolygons.size())
        {
            if (PointListsOverlap(pCurrentPointList, ClippedPolygons[i]))
            {
                pCurrentPointList = MergeOverlappingPointLists(pCurrentPointList, ClippedPolygons[i], in_ClippingSegment);
                ClippedPolygons.erase(ClippedPolygons.begin() + i);
            }
            else
                ++i;
        }
        out_ClippedPolygons.push_back(pCurrentPointList);
    }
}

void GVectorView::Clip(const GPointList& in_FeatureToClip, EFeatureType in_FeatureType,
                       const GPointList& in_ClippingPolygon, vector<GPointList*>& out_ClippedFeatures)
{
    vector<GPointList*> InputFeatures;
    vector<GPointList*> OutputFeatures;
    OutputFeatures.push_back(new GPointList(in_FeatureToClip));
    GCircularIterator<GPoint> Iter(in_ClippingPolygon);
    do
    {
        GLineSegment ClippingSegment(*Iter, *Iter.Next());
        if (ClippingSegment.Point1 != ClippingSegment.Point2)
        {
            InputFeatures.swap(OutputFeatures);
            for (vector<GPointList*>::iterator it = InputFeatures.begin(); it != InputFeatures.end(); ++it)
            {
                switch (in_FeatureType)
                {
                case POLYGON:
                    ClipPolygon(**it, ClippingSegment, OutputFeatures);
                    break;
                case CURVE:
                    ClipCurve(**it, ClippingSegment, OutputFeatures);
                    break;
                }
            }
            DeepCleanVector(InputFeatures);
        }
        Iter++;
    }
    while (Iter != GCircularIterator<GPoint>::Begin(in_ClippingPolygon));
    out_ClippedFeatures.insert(out_ClippedFeatures.end(), OutputFeatures.begin(), OutputFeatures.end());
}

void GVectorView::PrintPointLists(const vector<GPointList*>& in_PointLists,
                                  const GString& in_sFileName, const GString& in_sSeparator)
{
    std::ofstream OutFile(static_cast<const char*>(GSString(in_sFileName)));
    for (UINT32 i = 0; i < in_PointLists.size(); ++i)
    {
        OutFile << GSString(in_sSeparator) << std::endl;
        const GPointList& PointList = *in_PointLists[i];
        for (UINT32 j = 0; j < PointList.size(); ++j)
        {
            OutFile << std::setw(10) << std::setprecision(8) << PointList[j].X << "   "
                     << std::setw(10) << std::setprecision(10) << -PointList[j].Y << std::endl;
        }
    }
}
}
