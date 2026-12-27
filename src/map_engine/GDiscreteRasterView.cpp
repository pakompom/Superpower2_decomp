#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/GDiscreteRasterMap.h"

namespace Map
{

UINT8 GDiscreteRasterView::Value(const GPoint& in_Point) const
{
    const GDiscreteRasterMap* l_pMap = static_cast<const GDiscreteRasterMap*>(m_pParentMap);
    GPixelCoord l_Pixel = l_pMap->PointToPixelCoord(in_Point);
    if (l_Pixel.Col < m_ULCorner.Col)
        return 0;

    if (l_Pixel.Row < m_ULCorner.Row)
    {
        l_Pixel.Row += l_pMap->m_iNumRows;
        if (l_Pixel.Row >= m_LRCorner.Row)
            return 0;
    }

    return m_pRaster[(l_Pixel.Row - m_ULCorner.Row) * m_iPitch + l_Pixel.Col - m_ULCorner.Col];
}

UINT8 GDiscreteRasterView::Value(REAL32 in_X, REAL32 in_Y) const
{
    return Value(GPoint(in_X, in_Y));
}

}
