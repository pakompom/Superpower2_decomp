#include "golem_pch.hpp"

// Reconstruction adapters called by the native object in hector/map_native.cpp.
extern "C" void CloseVectorMapViews(Map::GVectorMap* in_pMap)
{
    in_pMap->CloseAllViews();
}

extern "C" void CloseRasterMapViews(Map::GRasterMap* in_pMap)
{
    in_pMap->CloseAllViews();
}

extern "C" Map::GMultifaceMap* ConstructMultifaceMap(Map::GMultifaceMap* in_pMap)
{
    return new(in_pMap) Map::GMultifaceMap;
}

extern "C" Map::GLoneAreaMap* ConstructLoneAreaMap(Map::GLoneAreaMap* in_pMap)
{
    return new(in_pMap) Map::GLoneAreaMap;
}

extern "C" Map::GCurveMap* ConstructCurveMap(Map::GCurveMap* in_pMap)
{
    return new(in_pMap) Map::GCurveMap;
}

extern "C" void DestructMultifaceMap(Map::GMultifaceMap* in_pMap)
{
    in_pMap->GMultifaceMap::~GMultifaceMap();
}

extern "C" void DestructLoneAreaMap(Map::GLoneAreaMap* in_pMap)
{
    in_pMap->GLoneAreaMap::~GLoneAreaMap();
}

extern "C" void DestructCurveMap(Map::GCurveMap* in_pMap)
{
    in_pMap->GCurveMap::~GCurveMap();
}

extern "C" void DestructContinuousRasterMap(Map::GContinuousRasterMap* in_pMap)
{
    in_pMap->GContinuousRasterMap::~GContinuousRasterMap();
}

extern "C" UINT32 MapGFaceNbInnersFromNative(const Map::GFace* in_pObject)
{
    return in_pObject->NbInners();
}

extern "C" const Map::GPolygon* MapGFaceOuterFromNative(const Map::GFace* in_pObject)
{
    return in_pObject->Outer();
}

extern "C" const Map::GBox* MapGFaceBoundingBoxFromNative(const Map::GFace* in_pObject)
{
    return &in_pObject->BoundingBox();
}

extern "C" UINT32 MapGMultifaceNbFacesFromNative(const Map::GMultiface* in_pObject)
{
    return in_pObject->NbFaces();
}

extern "C" Map::ID MapGMultifaceIdFromNative(const Map::GMultiface* in_pObject)
{
    return in_pObject->Id();
}

extern "C" bool MapFaceContainsFromNative(const Map::GFace* in_pFace, const Map::GPoint& in_Point)
{
    return in_pFace->Contains(in_Point);
}
