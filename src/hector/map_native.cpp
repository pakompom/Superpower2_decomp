#include "golem_pch.hpp"

extern "C" void CloseVectorMapViews(Map::GVectorMap* in_pMap);
extern "C" void CloseRasterMapViews(Map::GRasterMap* in_pMap);
extern "C" Map::GMultifaceMap* ConstructMultifaceMap(Map::GMultifaceMap* in_pMap);
extern "C" Map::GLoneAreaMap* ConstructLoneAreaMap(Map::GLoneAreaMap* in_pMap);
extern "C" Map::GCurveMap* ConstructCurveMap(Map::GCurveMap* in_pMap);
extern "C" void DestructMultifaceMap(Map::GMultifaceMap* in_pMap);
extern "C" void DestructLoneAreaMap(Map::GLoneAreaMap* in_pMap);
extern "C" void DestructCurveMap(Map::GCurveMap* in_pMap);
extern "C" void DestructContinuousRasterMap(Map::GContinuousRasterMap* in_pMap);
extern "C" UINT32 MapGFaceNbInnersFromNative(const Map::GFace* in_pObject);
extern "C" const Map::GPolygon* MapGFaceOuterFromNative(const Map::GFace* in_pObject);
extern "C" const Map::GBox* MapGFaceBoundingBoxFromNative(const Map::GFace* in_pObject);
extern "C" UINT32 MapGMultifaceNbFacesFromNative(const Map::GMultiface* in_pObject);
extern "C" Map::ID MapGMultifaceIdFromNative(const Map::GMultiface* in_pObject);
extern "C" bool MapFaceContainsFromNative(const Map::GFace* in_pFace, const Map::GPoint& in_Point);

#ifndef SP2_SOURCE_VECTOR_MAP
void Map::GVectorMap::CloseAllViews()
{
    CloseVectorMapViews(this);
}
#endif

#ifndef SP2_SOURCE_RASTER_MAP
void Map::GRasterMap::CloseAllViews()
{
    CloseRasterMapViews(this);
}
#endif

extern "C" Map::GMultifaceMap* __fastcall ConstructMultifaceMapNative(Map::GMultifaceMap* in_pMap)
{
    return ConstructMultifaceMap(in_pMap);
}

extern "C" Map::GLoneAreaMap* __fastcall ConstructLoneAreaMapNative(Map::GLoneAreaMap* in_pMap)
{
    return ConstructLoneAreaMap(in_pMap);
}

extern "C" Map::GCurveMap* __fastcall ConstructCurveMapNative(Map::GCurveMap* in_pMap)
{
    return ConstructCurveMap(in_pMap);
}

extern "C" void __fastcall DestructMultifaceMapNative(Map::GMultifaceMap* in_pMap)
{
    DestructMultifaceMap(in_pMap);
}

extern "C" void __fastcall DestructLoneAreaMapNative(Map::GLoneAreaMap* in_pMap)
{
    DestructLoneAreaMap(in_pMap);
}

extern "C" void __fastcall DestructCurveMapNative(Map::GCurveMap* in_pMap)
{
    DestructCurveMap(in_pMap);
}

extern "C" void __fastcall DestructContinuousRasterMapNative(Map::GContinuousRasterMap* in_pMap)
{
    DestructContinuousRasterMap(in_pMap);
}

#ifndef SP2_SOURCE_MAP_FACE
UINT32 Map::GFace::NbInners() const
{
    return MapGFaceNbInnersFromNative(this);
}

const Map::GPolygon* Map::GFace::Outer() const
{
    return MapGFaceOuterFromNative(this);
}

const Map::GBox& Map::GFace::BoundingBox() const
{
    return *MapGFaceBoundingBoxFromNative(this);
}

bool Map::GFace::Contains(const Map::GPoint& in_Point) const
{
    return MapFaceContainsFromNative(this, in_Point);
}
#endif

#ifndef SP2_SOURCE_MULTIFACE
UINT32 Map::GMultiface::NbFaces() const
{
    return MapGMultifaceNbFacesFromNative(this);
}

Map::ID Map::GMultiface::Id() const
{
    return MapGMultifaceIdFromNative(this);
}
#endif
