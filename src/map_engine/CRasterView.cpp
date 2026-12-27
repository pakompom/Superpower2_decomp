#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/CRasterMap.h"

namespace Map
{

GRasterView::GRasterView(GRasterMap* in_pParentMap, const GRasterCoord& in_ULCorner,
                         const GRasterCoord& in_LRCorner)
{
    m_pParentMap = in_pParentMap;
    m_ULCorner.Col = (UINT32)floor(in_ULCorner.HPos);
    m_ULCorner.Row = (UINT32)floor(in_ULCorner.VPos);
    m_LRCorner.Col = (UINT32)ceil(in_LRCorner.HPos + 1.f);
    m_LRCorner.Row = (UINT32)ceil(in_LRCorner.VPos + 1.f);
    if (m_LRCorner.Row < m_ULCorner.Row)
        m_LRCorner.Row += in_pParentMap->m_iNumRows;
    if (m_LRCorner.Col < m_ULCorner.Col)
        m_LRCorner.Col += in_pParentMap->m_iNumCols;

    m_iPitch = (m_LRCorner.Col - m_ULCorner.Col + 15) & ~15;
    m_pRaster = new UINT8[m_iPitch * (m_LRCorner.Row - m_ULCorner.Row)];
}

GRasterView::~GRasterView()
{
    for (size_t i = 0; i < m_vRefTiles.size(); ++i)
    {
        m_vRefTiles[i]->DecrementRefCount();
        m_pParentMap->DeleteTile(m_vRefTiles[i]);
    }
    delete[] m_pRaster;
}

void GRasterView::CopyTile(GRasterTile& in_Tile, const GPixelCoord& in_ULCopy,
                           const GPixelCoord& in_LRCopy, const GPixelCoord& in_ULDest)
{
    if (in_LRCopy.Row <= in_ULCopy.Row || in_LRCopy.Col <= in_ULCopy.Col)
        return;

    const UINT32 l_iNbCols = in_LRCopy.Col - in_ULCopy.Col;
    const UINT32 l_iTilePitch = in_Tile.NumCols();
    UINT8* l_pDestination = m_pRaster + in_ULDest.Row * m_iPitch + in_ULDest.Col;
    const UINT8* l_pSource = in_Tile[in_ULCopy.Row - in_Tile.Position().Row]
                           + (in_ULCopy.Col - in_Tile.Position().Col);
    for (UINT32 i = in_ULCopy.Row; i < in_LRCopy.Row; ++i)
    {
        memcpy(l_pDestination, l_pSource, l_iNbCols);
        l_pDestination += m_iPitch;
        l_pSource += l_iTilePitch;
    }
}

void GRasterView::AddTile(GRasterTile* io_pTile)
{
    io_pTile->IncrementRefCount();
    m_vRefTiles.push_back(io_pTile);

    GPixelCoord l_ULCopy, l_LRCopy, l_ULDest;
    const GPixelCoord& l_ULTile = io_pTile->Position();
    GPixelCoord l_LRTile = l_ULTile;
    l_LRTile.Row += io_pTile->NumRows();
    l_LRTile.Col += io_pTile->NumCols();

    l_ULCopy.Row = max(m_ULCorner.Row, l_ULTile.Row);
    l_ULCopy.Col = max(m_ULCorner.Col, l_ULTile.Col);
    l_LRCopy.Row = min(m_LRCorner.Row, l_LRTile.Row);
    l_LRCopy.Col = min(m_LRCorner.Col, l_LRTile.Col);
    l_ULDest.Row = l_ULCopy.Row - m_ULCorner.Row;
    l_ULDest.Col = l_ULCopy.Col - m_ULCorner.Col;
    CopyTile(*io_pTile, l_ULCopy, l_LRCopy, l_ULDest);

    if (m_pParentMap->PeriodicY() && m_LRCorner.Row > m_pParentMap->m_iNumRows
        && l_ULTile.Row + m_pParentMap->m_iNumRows < m_LRCorner.Row)
    {
        GPixelCoord l_ULCopyPerY = l_ULCopy;
        GPixelCoord l_LRCopyPerY = l_LRCopy;
        l_ULCopyPerY.Row = l_ULTile.Row;
        l_LRCopyPerY.Row = min(m_LRCorner.Row - m_pParentMap->m_iNumRows, l_LRTile.Row);
        l_ULDest.Row = l_ULCopyPerY.Row - m_ULCorner.Row + m_pParentMap->m_iNumRows;
        l_ULDest.Col = l_ULCopyPerY.Col - m_ULCorner.Col;
        CopyTile(*io_pTile, l_ULCopyPerY, l_LRCopyPerY, l_ULDest);
    }

    if (m_pParentMap->PeriodicX() && m_LRCorner.Col > m_pParentMap->m_iNumCols
        && l_ULTile.Col + m_pParentMap->m_iNumCols < m_LRCorner.Col)
    {
        GPixelCoord l_ULCopyPerX = l_ULCopy;
        GPixelCoord l_LRCopyPerX = l_LRCopy;
        l_ULCopyPerX.Col = l_ULTile.Col;
        l_LRCopyPerX.Col = min(m_LRCorner.Col - m_pParentMap->m_iNumCols, l_LRTile.Col);
        l_ULDest.Row = l_ULCopyPerX.Row - m_ULCorner.Row;
        l_ULDest.Col = l_ULCopyPerX.Col - m_ULCorner.Col + m_pParentMap->m_iNumCols;
        CopyTile(*io_pTile, l_ULCopyPerX, l_LRCopyPerX, l_ULDest);
    }

    if (m_pParentMap->PeriodicX() && m_LRCorner.Row > m_pParentMap->m_iNumRows
        && l_ULTile.Row + m_pParentMap->m_iNumRows < m_LRCorner.Row
        && m_pParentMap->PeriodicY() && m_LRCorner.Col > m_pParentMap->m_iNumCols
        && l_ULTile.Col + m_pParentMap->m_iNumCols < m_LRCorner.Col)
    {
        l_ULCopy = l_ULTile;
        l_LRCopy.Row = min(m_LRCorner.Row - m_pParentMap->m_iNumRows, l_LRTile.Row);
        l_LRCopy.Col = min(m_LRCorner.Col - m_pParentMap->m_iNumCols, l_LRTile.Col);
        l_ULDest.Row = l_ULCopy.Row - m_ULCorner.Row + m_pParentMap->m_iNumRows;
        l_ULDest.Col = l_ULCopy.Col - m_ULCorner.Col + m_pParentMap->m_iNumCols;
        CopyTile(*io_pTile, l_ULCopy, l_LRCopy, l_ULDest);
    }
}

}
