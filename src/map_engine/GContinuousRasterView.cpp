#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/GContinuousRasterMap.h"
#include <float.h>

namespace Map
{

GContinuousRasterView::GContinuousRasterView(GContinuousRasterMap* in_pParentMap,
                                               const GRasterCoord& in_ULCorner,
                                               const GRasterCoord& in_LRCorner)
    : GRasterView(in_pParentMap, in_ULCorner, in_LRCorner)
{
}

REAL32 GContinuousRasterView::Value(const GPoint& in_Point) const
{
    const GContinuousRasterMap* l_pMap = static_cast<const GContinuousRasterMap*>(m_pParentMap);
    const GRasterCoord l_RasterCoord = l_pMap->PointToRasterCoord(in_Point);
    const GPixelCoord l_Pixel = l_pMap->RasterCoordToPixelCoord(l_RasterCoord);
    GPixelCoord l_WrappedPixel = l_Pixel;
    if (l_WrappedPixel.Col < m_ULCorner.Col)
    {
        l_WrappedPixel.Col += l_pMap->m_iNumCols;
        if (l_WrappedPixel.Col >= m_LRCorner.Col - 1)
            return 0.f;
    }

    if (l_WrappedPixel.Row < m_ULCorner.Row)
    {
        l_WrappedPixel.Row += l_pMap->m_iNumRows;
        if (l_WrappedPixel.Row >= m_LRCorner.Row - 1)
            return 0.f;
    }

    const REAL64 l_fCol = (REAL64)l_RasterCoord.HPos - l_Pixel.Col;
    const REAL64 l_fRow = (REAL64)l_RasterCoord.VPos - l_Pixel.Row;
    const UINT8* l_pTop = m_pRaster + (l_WrappedPixel.Row - m_ULCorner.Row) * m_iPitch
                          + (l_WrappedPixel.Col - m_ULCorner.Col);
    const UINT8* l_pBottom = l_pTop + m_iPitch;
    const REAL32* l_pLevels = l_pMap->m_pLookupTable;

    return (REAL32)((1.0 - l_fRow) * l_pLevels[l_pTop[1]] * l_fCol
        + l_fRow * l_pLevels[l_pBottom[1]] * l_fCol
        + (1.0 - l_fCol) * l_pLevels[l_pBottom[0]] * l_fRow
        + (1.0 - l_fRow) * l_pLevels[l_pTop[0]] * (1.0 - l_fCol));
}

REAL32 GContinuousRasterView::Value(REAL32 in_X, REAL32 in_Y) const
{
    return Value(GPoint(in_X, in_Y));
}

void GContinuousRasterView::FillRectangularGrid(REAL32 in_fCenterX, REAL32 in_fCenterY,
                                                 REAL32 in_fWidth, REAL32 in_fHeight,
                                                 UINT32 in_iSamplingX, UINT32 in_iSamplingY,
                                                 REAL32* out_pBuffer) const
{
    if (!in_iSamplingX || !in_iSamplingY)
        return;

    const GContinuousRasterMap* l_pMap = static_cast<const GContinuousRasterMap*>(m_pParentMap);
    const GBox& l_Domain = l_pMap->m_GeoDomain;
    const GPoint l_ULPoint(in_fCenterX - in_fWidth * 0.5f, in_fCenterY + in_fHeight * 0.5f);
    GRasterCoord l_ULRaster;
    l_ULRaster.HPos = (REAL32)((l_ULPoint.X - l_Domain.Xmin) / l_pMap->m_fPixelWidth);
    l_ULRaster.VPos = (REAL32)((l_Domain.Ymax - l_ULPoint.Y) / l_pMap->m_fPixelHeight);
    if (l_ULRaster.VPos < m_ULCorner.Row)
        l_ULRaster.VPos += l_pMap->m_iNumRows;
    if (l_ULRaster.HPos < m_ULCorner.Col)
        l_ULRaster.HPos += l_pMap->m_iNumCols;

    l_ULRaster.HPos = min(max(l_ULRaster.HPos, (REAL32)m_ULCorner.Col), (REAL32)m_LRCorner.Col - 1.f);
    l_ULRaster.VPos = min(max(l_ULRaster.VPos, (REAL32)m_ULCorner.Row), (REAL32)m_LRCorner.Row - 1.f);

    const GPoint l_LRPoint(in_fCenterX + in_fWidth * 0.5f, in_fCenterY - in_fHeight * 0.5f);
    GRasterCoord l_LRRaster;
    l_LRRaster.HPos = (REAL32)((l_LRPoint.X - l_Domain.Xmin) / l_pMap->m_fPixelWidth);
    l_LRRaster.VPos = (REAL32)((l_Domain.Ymax - l_LRPoint.Y) / l_pMap->m_fPixelHeight);
    l_LRRaster.HPos = min(max(l_LRRaster.HPos, (REAL32)m_ULCorner.Col), (REAL32)m_LRCorner.Col - 1.f);
    l_LRRaster.VPos = min(max(l_LRRaster.VPos, (REAL32)m_ULCorner.Row), (REAL32)m_LRCorner.Row - 1.f);

    const REAL64 l_fSubXInc = ((REAL64)l_LRRaster.HPos - l_ULRaster.HPos) * in_iSamplingX
                               / (in_iSamplingX - 1) / in_iSamplingX;
    const REAL64 l_fSubYInc = ((REAL64)l_LRRaster.VPos - l_ULRaster.VPos) * in_iSamplingY
                               / (in_iSamplingY - 1) / in_iSamplingY;
    l_ULRaster.HPos -= m_ULCorner.Col;
    l_ULRaster.VPos -= m_ULCorner.Row;
    const REAL32* l_pLevels = l_pMap->m_pLookupTable;

    _control87(_MCW_RC, _RC_DOWN);
    REAL64 l_fSubY = l_ULRaster.VPos;
    for (UINT32 i = 0; i < in_iSamplingY; ++i)
    {
        const UINT32 l_iRow = Hector::RoundToInt(l_fSubY);
        const REAL64 l_fDeltaY = l_fSubY - l_iRow;
        const UINT8* l_pTop = m_pRaster + l_iRow * m_iPitch;
        const UINT8* l_pBottom = l_pTop + m_iPitch;
        REAL64 l_fSubX = l_ULRaster.HPos;
        for (UINT32 j = 0; j < in_iSamplingX; ++j)
        {
            const UINT32 l_iCol = Hector::RoundToInt(l_fSubX);
            const REAL64 l_fDeltaX = l_fSubX - l_iCol;
            *out_pBuffer++ = (REAL32)(
                l_pLevels[l_pTop[l_iCol + 1]] * l_fDeltaX * (1.0 - l_fDeltaY)
                + l_pLevels[l_pTop[l_iCol]] * (1.0 - l_fDeltaX) * (1.0 - l_fDeltaY)
                + l_pLevels[l_pBottom[l_iCol]] * (1.0 - l_fDeltaX) * l_fDeltaY
                + l_pLevels[l_pBottom[l_iCol + 1]] * l_fDeltaX * l_fDeltaY);
            l_fSubX += l_fSubXInc;
        }
        l_fSubY += l_fSubYInc;
    }
    _control87(_CW_DEFAULT, 0xFFFFF);
}

}
