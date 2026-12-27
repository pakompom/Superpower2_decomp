#include "golem_pch.hpp"
#include "../includes/MapEngine/map_globals.h"
#include "../includes/MapEngine/CRasterTile.h"

namespace Map
{

GRasterTile::GRasterTile(const GPixelCoord& in_Position, UINT32 in_iNumRows, UINT32 in_iNumCols)
{
    m_Position = in_Position;
    m_iNumRows = in_iNumRows;
    m_iNumCols = in_iNumCols;
    m_iRefCount = 0;
    m_pPixels = new UINT8[in_iNumRows * in_iNumCols];
}

GRasterTile::~GRasterTile()
{
    delete[] m_pPixels;
}

void GRasterTile::IncrementRefCount()
{
    ++m_iRefCount;
}

void GRasterTile::DecrementRefCount()
{
    --m_iRefCount;
}

const UINT8* GRasterTile::operator[](UINT32 in_iRow) const
{
    return m_pPixels + in_iRow * m_iNumCols;
}

UINT8 GRasterTile::Pixel(const GPixelCoord& in_PixelCoord) const
{
    return m_pPixels[in_PixelCoord.Row * m_iNumCols + in_PixelCoord.Col];
}

UINT8 GRasterTile::PixelAbsolute(const GPixelCoord& in_PixelCoord) const
{
    return Pixel(in_PixelCoord - m_Position);
}

UINT32 GRasterTile::NumRows() const
{
    return m_iNumRows;
}

UINT32 GRasterTile::NumCols() const
{
    return m_iNumCols;
}

UINT32 GRasterTile::RefCount() const
{
    return m_iRefCount;
}

const GPixelCoord& GRasterTile::Position() const
{
    return m_Position;
}

void GRasterTile::ReadFromFile(GFile& in_File)
{
    UINT8* l_pPixel = m_pPixels;
    const UINT8* l_pEnd = l_pPixel + m_iNumRows * m_iNumCols;
    INT32 l_iCompressedSize;
    in_File.Read(&l_iCompressedSize, sizeof(l_iCompressedSize));
    GSequenceRLE* l_pRuns = (GSequenceRLE*)_alloca(l_iCompressedSize);
    in_File.Read(l_pRuns, l_iCompressedSize);
    while (l_pPixel < l_pEnd)
    {
        memset(l_pPixel, l_pRuns->Value, l_pRuns->Length);
        l_pPixel += l_pRuns->Length;
        ++l_pRuns;
    }
}

}
