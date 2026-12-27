#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/GDiscreteRasterMap.h"

namespace Map
{

GDiscreteRasterView* GDiscreteRasterMap::OpenView(REAL32 in_fCenterX, REAL32 in_fCenterY,
                                                   REAL32 in_fWidth, REAL32 in_fHeight)
{
    return static_cast<GDiscreteRasterView*>(GRasterMap::OpenView(
        in_fCenterX, in_fCenterY, in_fWidth, in_fHeight));
}

GDiscreteRasterView* GDiscreteRasterMap::OpenView(const GPoint& in_CenterPoint,
                                                   REAL32 in_fWidth, REAL32 in_fHeight)
{
    return static_cast<GDiscreteRasterView*>(GRasterMap::OpenView(in_CenterPoint, in_fWidth, in_fHeight));
}

GDiscreteRasterView* GDiscreteRasterMap::CreateView()
{
    return new GDiscreteRasterView(this);
}

}
