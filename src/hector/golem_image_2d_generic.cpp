#include "golem_pch.hpp"
#include "includes/Hector/golem_image_2d_generic.h"
#include <malloc.h>

namespace Hector
{
   GImage2DGeneric::GImage2DGeneric()
      : m_pPixels(NULL)
      , m_iWidth(0)
      , m_iHeight(0)
      , m_iPitch(0)
      , m_ColorFormat(PIXELFMT_UNKNOWN)
      , m_pPaletteColors(NULL)
      , m_iNbPaletteColors(0)
   {
      m_PaletteFormat = PIXELFMT_UNKNOWN;
      m_bAttachedPixelBuffer = true;
      m_bAttachedPaletteBuffer = true;
   }

   GImage2DGeneric::~GImage2DGeneric()
   {
      if(m_bAttachedPixelBuffer)
         SAFE_DELETE_ARRAY(m_pPixels);
      if(m_bAttachedPaletteBuffer)
         SAFE_DELETE_ARRAY(m_pPaletteColors);
   }

   bool GImage2DGeneric::Create(const GVector2D<UINT32>& in_Size,
                                EPixelFormat in_Format, UINT32 in_iPitch)
   {
      if(!in_Size.x || !in_Size.y)
         return false;

      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(in_Format);
      if(!l_iPixelSize)
         return false;

      const UINT32 l_RowPitch = l_iPixelSize * in_Size.x;
      if(in_iPitch < l_RowPitch)
         return false;

      if(in_iPitch == UINT32(-1))
         in_iPitch = l_RowPitch;

      if(m_bAttachedPixelBuffer)
         SAFE_DELETE_ARRAY(m_pPixels);

      m_pPixels = new UINT8[in_iPitch * in_Size.y];
      if(!m_pPixels)
         return false;

      m_iPitch = in_iPitch;
      m_iWidth = in_Size.x;
      m_iHeight = in_Size.y;
      m_ColorFormat = in_Format;
      m_bAttachedPixelBuffer = true;
      return true;
   }

   bool GImage2DGeneric::AttachPixelBuffer(const GVector2D<UINT32>& in_Size,
                                           EPixelFormat in_Format, UINT32 in_iPitch,
                                           const void* in_pPixels)
   {
      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(in_Format);
      if(!in_Size.x || !in_Size.y || !l_iPixelSize || !in_pPixels ||
         in_iPitch < l_iPixelSize * in_Size.x)
         return false;

      if(m_bAttachedPixelBuffer)
         SAFE_DELETE_ARRAY(m_pPixels);

      m_pPixels = const_cast<UINT8*>(static_cast<const UINT8*>(in_pPixels));
      m_iPitch = in_iPitch;
      m_iWidth = in_Size.x;
      m_iHeight = in_Size.y;
      m_ColorFormat = in_Format;
      m_bAttachedPixelBuffer = false;
      return true;
   }

   bool GImage2DGeneric::ReleasePixelBuffer()
   {
      if(!m_bAttachedPixelBuffer)
      {
         m_pPixels = NULL;
         m_iWidth = 0;
         m_iHeight = 0;
         m_iPitch = 0;
         m_ColorFormat = PIXELFMT_UNKNOWN;
         m_bAttachedPixelBuffer = true;
         return true;
      }
      return false;
   }

   bool GImage2DGeneric::CreatePalette(EPixelFormat in_Format, UINT32 in_iNbPaletteColors)
   {
      if(!in_iNbPaletteColors)
         return false;

      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(in_Format);
      if(!l_iPixelSize)
         return false;

      if(m_bAttachedPaletteBuffer)
         SAFE_DELETE_ARRAY(m_pPaletteColors);

      m_pPaletteColors = new UINT8[l_iPixelSize * in_iNbPaletteColors];
      if(!m_pPaletteColors)
         return false;

      // Palette allocation retains the current palette format.
      m_iNbPaletteColors = in_iNbPaletteColors;
      m_bAttachedPaletteBuffer = true;
      return true;
   }

   bool GImage2DGeneric::AttachPaletteBuffer(EPixelFormat in_Format,
                                             const void* in_pPaletteColors,
                                             UINT32 in_iNbPaletteColors)
   {
      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(in_Format);
      if(!in_iNbPaletteColors || !in_pPaletteColors || !l_iPixelSize)
         return false;

      if(m_bAttachedPaletteBuffer)
         SAFE_DELETE_ARRAY(m_pPaletteColors);

      m_PaletteFormat = in_Format;
      m_pPaletteColors = const_cast<UINT8*>(static_cast<const UINT8*>(in_pPaletteColors));
      m_iNbPaletteColors = in_iNbPaletteColors;
      m_bAttachedPaletteBuffer = false;
      return true;
   }

   bool GImage2DGeneric::ReleasePaletteBuffer()
   {
      if(!m_bAttachedPaletteBuffer)
      {
         m_pPaletteColors = NULL;
         m_PaletteFormat = PIXELFMT_UNKNOWN;
         m_bAttachedPaletteBuffer = true;
         return true;
      }
      return false;
   }

   UINT32 GImage2DGeneric::Width() const
   {
      return m_iWidth;
   }

   UINT32 GImage2DGeneric::Height() const
   {
      return m_iHeight;
   }

   UINT32 GImage2DGeneric::Pitch() const
   {
      return m_iPitch;
   }

   EPixelFormat GImage2DGeneric::ColorFormat() const
   {
      return m_ColorFormat;
   }

   EPixelFormat GImage2DGeneric::PaletteFormat() const
   {
      return m_PaletteFormat;
   }

   bool GImage2DGeneric::Resize(const GVector2D<UINT32>& in_Size, EImageResizeType in_ResizeType)
   {
      // The original keeps a shallow copy while recreating this image.
      GImage2DGeneric l_SourceImage(*this);
      m_bAttachedPixelBuffer = true;
      if(Resize(*this, in_Size, in_ResizeType))
      {
         l_SourceImage.m_bAttachedPaletteBuffer = true;
         return true;
      }

      m_bAttachedPixelBuffer = l_SourceImage.m_bAttachedPixelBuffer;
      return false;
   }

   bool GImage2DGeneric::Resize(GImage2D& io_DestImage, const GVector2D<UINT32>& in_Size,
                                EImageResizeType in_ResizeType) const
   {
      if(!in_Size.x || !in_Size.y || in_ResizeType >= IMRESIZE_COUNT ||
         !m_pPixels || in_ResizeType != IMRESIZE_NO_STRETCH ||
         !io_DestImage.Create(in_Size, m_ColorFormat))
         return false;

      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
      UINT8* l_pEmpty = NULL;
      if(in_Size.y > m_iHeight)
      {
         l_pEmpty = static_cast<UINT8*>(_alloca(in_Size.x * l_iPixelSize));
         memset(l_pEmpty, 0, in_Size.x * l_iPixelSize);
      }

      if(in_Size.x > m_iWidth)
      {
         if(!l_pEmpty)
         {
            l_pEmpty = static_cast<UINT8*>(_alloca((in_Size.x - m_iWidth) * l_iPixelSize));
            memset(l_pEmpty, 0, (in_Size.x - m_iWidth) * l_iPixelSize);
         }

         const UINT32 l_CopyHeight = min(in_Size.y, m_iHeight);
         GVector2D<UINT32> l_CurrentCoord;
         l_CurrentCoord.x = 0;
         const GVector2D<UINT32> l_RowOffset(m_iWidth, 0);
         for(l_CurrentCoord.y = 0; l_CurrentCoord.y < l_CopyHeight; ++l_CurrentCoord.y)
         {
            io_DestImage.WriteRow(l_CurrentCoord, m_iWidth, m_ColorFormat, PixelAt(l_CurrentCoord));
            io_DestImage.WriteRow(l_RowOffset + l_CurrentCoord, in_Size.x - m_iWidth, m_ColorFormat, l_pEmpty);
         }
         for(l_CurrentCoord.y = l_CopyHeight; l_CurrentCoord.y < in_Size.y; ++l_CurrentCoord.y)
            io_DestImage.WriteRow(l_CurrentCoord, in_Size.x, m_ColorFormat, l_pEmpty);
      }
      else
      {
         const UINT32 l_CopyHeight = min(in_Size.y, m_iHeight);
         GVector2D<UINT32> l_CurrentCoord;
         l_CurrentCoord.x = 0;
         for(l_CurrentCoord.y = 0; l_CurrentCoord.y < l_CopyHeight; ++l_CurrentCoord.y)
            io_DestImage.WriteRow(l_CurrentCoord, in_Size.x, m_ColorFormat, PixelAt(l_CurrentCoord));
         for(l_CurrentCoord.y = l_CopyHeight; l_CurrentCoord.y < in_Size.y; ++l_CurrentCoord.y)
            io_DestImage.WriteRow(l_CurrentCoord, in_Size.x, m_ColorFormat, l_pEmpty);
      }

      return true;
   }

   void* GImage2DGeneric::Pixels() const
   {
      return m_pPixels;
   }

   void* GImage2DGeneric::PixelAt(const GVector2D<UINT32>& in_Coord) const
   {
      if(in_Coord.x < m_iWidth && in_Coord.y < m_iHeight && m_pPixels)
      {
         const UINT32 l_PixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
         const UINT32 l_OffsetX = in_Coord.x * l_PixelSize;
         const UINT32 l_OffsetY = in_Coord.y * m_iPitch;
         return m_pPixels + l_OffsetX + l_OffsetY;
      }
      return NULL;
   }

   bool GImage2DGeneric::ReadRow(const GVector2D<UINT32>& in_Coord, UINT32 in_iWidth,
                                 EPixelFormat in_Format, void* out_pRowPixels)
   {
      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(in_Format);
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || in_Coord.x + in_iWidth >= m_iWidth ||
         !l_iPixelSize || !out_pRowPixels || !m_pPixels)
         return false;

      GVector2D<UINT32> l_CurrentCoord(in_Coord);
      for(UINT32 i = 0; i < in_iWidth; ++i)
      {
         if(!GPixelManager::ConvertToPixelFormat(m_ColorFormat, PixelAt(l_CurrentCoord),
                                                 m_PaletteFormat, m_pPaletteColors, m_iNbPaletteColors,
                                                 in_Format, static_cast<UINT8*>(out_pRowPixels) + i * l_iPixelSize))
            return false;
         ++l_CurrentCoord.x;
      }
      return true;
   }

   bool GImage2DGeneric::WriteRow(const GVector2D<UINT32>& in_Coord, UINT32 in_iWidth,
                                  EPixelFormat in_Format, const void* in_pRowPixels)
   {
      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(in_Format);
      if(in_Coord.x >= m_iWidth)
         return false;
      if(in_Coord.y >= m_iHeight)
         return false;
      if(in_Coord.x + in_iWidth > m_iWidth)
         return false;
      if(!l_iPixelSize)
         return false;
      if(!in_pRowPixels)
         return false;
      if(!m_pPixels)
         return false;

      GVector2D<UINT32> l_CurrentCoord(in_Coord);
      for(UINT32 i = 0; i < in_iWidth; ++i)
      {
         if(!GPixelManager::ConvertToPixelFormat(in_Format,
                                                 static_cast<UINT8*>(const_cast<void*>(in_pRowPixels)) + i * l_iPixelSize,
                                                 m_PaletteFormat, m_pPaletteColors, m_iNbPaletteColors,
                                                 m_ColorFormat, PixelAt(l_CurrentCoord)))
            return false;
         ++l_CurrentCoord.x;
      }
      return true;
   }

   bool GImage2DGeneric::ReadColor(const GVector2D<UINT32>& in_Coord, GColorRGBReal& out_Color)
   {
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || !m_pPixels)
         return false;

      const UINT32 l_PixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
      return GPixelManager::ConvertToRGBReal(m_ColorFormat, m_pPixels + in_Coord.x * l_PixelSize + in_Coord.y * m_iPitch,
                                             m_PaletteFormat,
                                             m_pPaletteColors, m_iNbPaletteColors, out_Color);
   }

   bool GImage2DGeneric::ReadColor(const GVector2D<UINT32>& in_Coord, GColorRGBInt& out_Color)
   {
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || !m_pPixels)
         return false;

      const UINT32 l_PixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
      return GPixelManager::ConvertToRGBInt(m_ColorFormat, m_pPixels + in_Coord.x * l_PixelSize + in_Coord.y * m_iPitch,
                                            m_PaletteFormat,
                                            m_pPaletteColors, m_iNbPaletteColors, out_Color);
   }

   bool GImage2DGeneric::WriteColor(const GVector2D<UINT32>& in_Coord, const GColorRGBReal& in_Color)
   {
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || !m_pPixels)
         return false;

      const UINT32 l_PixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
      return GPixelManager::ConvertFromRGBReal(in_Color, m_PaletteFormat, m_pPaletteColors,
                                               m_iNbPaletteColors, m_ColorFormat,
                                               m_pPixels + in_Coord.x * l_PixelSize + in_Coord.y * m_iPitch);
   }

   bool GImage2DGeneric::WriteColor(const GVector2D<UINT32>& in_Coord, const GColorRGBInt& in_Color)
   {
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || !m_pPixels)
         return false;

      const UINT32 l_PixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
      return GPixelManager::ConvertFromRGBInt(in_Color, m_PaletteFormat, m_pPaletteColors,
                                              m_iNbPaletteColors, m_ColorFormat,
                                              m_pPixels + in_Coord.x * l_PixelSize + in_Coord.y * m_iPitch);
   }

   bool GImage2DGeneric::ReadRowColor(const GVector2D<UINT32>& in_Coord, UINT32 in_iWidth,
                                      GColorRGBReal* out_pRowColors)
   {
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || in_Coord.x + in_iWidth >= m_iWidth ||
         !out_pRowColors || !m_pPixels)
         return false;

      GVector2D<UINT32> l_CurrentCoord(in_Coord);
      for(UINT32 i = 0; i < in_iWidth; ++i, ++l_CurrentCoord.x)
      {
         if(!ReadColor(l_CurrentCoord, out_pRowColors[i]))
            return false;
      }
      return true;
   }

   bool GImage2DGeneric::ReadRowColor(const GVector2D<UINT32>& in_Coord, UINT32 in_iWidth,
                                      GColorRGBInt* out_pRowColors)
   {
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || in_Coord.x + in_iWidth >= m_iWidth ||
         !out_pRowColors || !m_pPixels)
         return false;

      GVector2D<UINT32> l_CurrentCoord(in_Coord);
      for(UINT32 i = 0; i < in_iWidth; ++i, ++l_CurrentCoord.x)
      {
         if(!ReadColor(l_CurrentCoord, out_pRowColors[i]))
            return false;
      }
      return true;
   }

   bool GImage2DGeneric::WriteRowColor(const GVector2D<UINT32>& in_Coord, UINT32 in_iWidth,
                                       const GColorRGBReal* in_pRowColors)
   {
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || in_Coord.x + in_iWidth >= m_iWidth ||
         !in_pRowColors || !m_pPixels)
         return false;

      GVector2D<UINT32> l_CurrentCoord(in_Coord);
      for(UINT32 i = 0; i < in_iWidth; ++i, ++l_CurrentCoord.x)
      {
         if(!WriteColor(l_CurrentCoord, in_pRowColors[i]))
            return false;
      }
      return true;
   }

   bool GImage2DGeneric::WriteRowColor(const GVector2D<UINT32>& in_Coord, UINT32 in_iWidth,
                                       const GColorRGBInt* in_pRowColors)
   {
      if(in_Coord.x >= m_iWidth || in_Coord.y >= m_iHeight || in_Coord.x + in_iWidth >= m_iWidth ||
         !in_pRowColors || !m_pPixels)
         return false;

      GVector2D<UINT32> l_CurrentCoord(in_Coord);
      for(UINT32 i = 0; i < in_iWidth; ++i, ++l_CurrentCoord.x)
      {
         if(!WriteColor(l_CurrentCoord, in_pRowColors[i]))
            return false;
      }
      return true;
   }

   UINT32 GImage2DGeneric::NbPaletteColors()
   {
      return m_iNbPaletteColors;
   }

   bool GImage2DGeneric::ReadPaletteColor(UINT32 in_iIndex, GColorRGBReal& out_Color)
   {
      if(in_iIndex >= m_iNbPaletteColors || !m_pPaletteColors)
         return false;

      UINT8* l_pColor = m_pPaletteColors + in_iIndex * GPixelManager::GetPixelSize(m_PaletteFormat);
      GPixelManager::ConvertToRGBReal(m_PaletteFormat, l_pColor, PIXELFMT_UNKNOWN, NULL, 0, out_Color);
      return true;
   }

   bool GImage2DGeneric::ReadPaletteColor(UINT32 in_iIndex, GColorRGBInt& out_Color)
   {
      if(in_iIndex >= m_iNbPaletteColors || !m_pPaletteColors)
         return false;

      UINT8* l_pColor = m_pPaletteColors + in_iIndex * GPixelManager::GetPixelSize(m_PaletteFormat);
      GPixelManager::ConvertToRGBInt(m_PaletteFormat, l_pColor, PIXELFMT_UNKNOWN, NULL, 0, out_Color);
      return true;
   }

   bool GImage2DGeneric::WritePaletteColor(UINT32 in_iIndex, const GColorRGBReal& in_Color)
   {
      if(in_iIndex >= m_iNbPaletteColors || !m_pPaletteColors)
         return false;

      UINT8* l_pColor = m_pPaletteColors + in_iIndex * GPixelManager::GetPixelSize(m_PaletteFormat);
      GPixelManager::ConvertFromRGBReal(in_Color, PIXELFMT_UNKNOWN, NULL, 0, m_PaletteFormat, l_pColor);
      return true;
   }

   bool GImage2DGeneric::WritePaletteColor(UINT32 in_iIndex, const GColorRGBInt& in_Color)
   {
      if(in_iIndex >= m_iNbPaletteColors || !m_pPaletteColors)
         return false;

      UINT8* l_pColor = m_pPaletteColors + in_iIndex * GPixelManager::GetPixelSize(m_PaletteFormat);
      GPixelManager::ConvertFromRGBInt(in_Color, PIXELFMT_UNKNOWN, NULL, 0, m_PaletteFormat, l_pColor);
      return true;
   }

   void* GImage2DGeneric::PaletteColors() const
   {
      return m_pPaletteColors;
   }

   bool GImage2DGeneric::Clear()
   {
      if(!m_pPixels)
         return false;

      const UINT32 l_iRowSize = m_iWidth * GPixelManager::GetPixelSize(m_ColorFormat);
      UINT8* l_pRow = m_pPixels;
      for(UINT32 y = 0; y < m_iHeight; ++y, l_pRow += m_iPitch)
         memset(l_pRow, 0, l_iRowSize);
      return true;
   }

   bool GImage2DGeneric::Clear(const void* in_pPixelValue)
   {
      if(!m_pPixels)
         return false;

      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
      if(l_iPixelSize == 1)
      {
         Clear8(in_pPixelValue);
      }
      else if(l_iPixelSize == 2)
      {
         Clear16(in_pPixelValue);
      }
      else if(l_iPixelSize == 4)
      {
         Clear32(in_pPixelValue);
      }
      else
      {
         const UINT32 l_iPitchOffset = m_iPitch - l_iPixelSize * m_iWidth;
         UINT8* l_pData = m_pPixels;
         for(UINT32 y = 0; y < m_iHeight; ++y)
         {
            for(UINT32 x = 0; x < m_iWidth; ++x)
            {
               memcpy(l_pData, in_pPixelValue, l_iPixelSize);
               l_pData += l_iPixelSize;
            }
            l_pData += l_iPitchOffset;
         }
      }
      return true;
   }

   void GImage2DGeneric::Clear8(const void* in_pPixelValue)
   {
      UINT8* l_pRow = m_pPixels;
      for(UINT32 y = 0; y < m_iHeight; ++y, l_pRow += m_iPitch)
         memset(l_pRow, *static_cast<const UINT8*>(in_pPixelValue), m_iWidth);
   }

   void GImage2DGeneric::Clear16(const void* in_pPixelValue)
   {
      UINT8* l_pData = m_pPixels;
      const UINT32 l_iWidth = m_iWidth;
      for(UINT32 y = 0; y < m_iHeight; ++y)
      {
         __asm
         {
            mov edx, in_pPixelValue
            mov ax, [edx]
            mov ecx, l_iWidth
            mov edi, l_pData
            rep stosw
         }
         l_pData += m_iPitch;
      }
   }

   void GImage2DGeneric::Clear32(const void* in_pPixelValue)
   {
      UINT8* l_pData = m_pPixels;
      const UINT32 l_iWidth = m_iWidth;
      for(UINT32 y = 0; y < m_iHeight; ++y)
      {
         __asm
         {
            mov edx, in_pPixelValue
            mov eax, [edx]
            mov ecx, l_iWidth
            mov edi, l_pData
            rep stosd
         }
         l_pData += m_iPitch;
      }
   }

   bool GImage2DGeneric::FlipVertical()
   {
      if(!m_pPixels)
         return false;

      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
      void* l_pTemp = _alloca(l_iPixelSize * m_iWidth);
      GVector2D<UINT32> l_CurrentTopRow;
      l_CurrentTopRow.x = 0;
      GVector2D<UINT32> l_CurrentBottomRow(0, m_iHeight - 1);
      for(l_CurrentTopRow.y = 0; l_CurrentTopRow.y < m_iHeight / 2; ++l_CurrentTopRow.y, --l_CurrentBottomRow.y)
      {
         memcpy(l_pTemp, PixelAt(l_CurrentTopRow), l_iPixelSize * m_iWidth);
         memcpy(PixelAt(l_CurrentTopRow), PixelAt(l_CurrentBottomRow), l_iPixelSize * m_iWidth);
         memcpy(PixelAt(l_CurrentBottomRow), l_pTemp, l_iPixelSize * m_iWidth);
      }
      return true;
   }

   bool GImage2DGeneric::FlipHorizontal()
   {
      if(!m_pPixels)
         return false;

      const UINT32 l_iPixelSize = GPixelManager::GetPixelSize(m_ColorFormat);
      void* l_pTemp = _alloca(l_iPixelSize);
      GVector2D<UINT32> l_CurrentLeftCol(0, 0);
      GVector2D<UINT32> l_CurrentRightCol(m_iWidth - 1, 0);
      for(; l_CurrentLeftCol.y < m_iHeight; ++l_CurrentLeftCol.y, ++l_CurrentRightCol.y)
      {
         // The original starts the left cursor at the last column, skipping the swaps.
         l_CurrentLeftCol.x = m_iWidth - 1;
         while(l_CurrentLeftCol.x < m_iWidth / 2)
         {
            memcpy(l_pTemp, PixelAt(l_CurrentLeftCol), l_iPixelSize);
            memcpy(PixelAt(l_CurrentLeftCol), PixelAt(l_CurrentRightCol), l_iPixelSize);
            memcpy(PixelAt(l_CurrentRightCol), l_pTemp, l_iPixelSize);
         }
      }
      return true;
   }

   bool GImage2DGeneric::Copy(GImage2D& in_Image)
   {
      if(m_pPixels)
      {
         GVector2D<UINT32> l_CurrentCoord(m_iWidth, m_iHeight);
         if(in_Image.Create(l_CurrentCoord, m_ColorFormat))
         {
            l_CurrentCoord.x = 0;
            l_CurrentCoord.y = 0;
            for(; l_CurrentCoord.y < m_iHeight; ++l_CurrentCoord.y)
               in_Image.WriteRow(l_CurrentCoord, m_iWidth, m_ColorFormat, PixelAt(l_CurrentCoord));
            return true;
         }
      }
      return false;
   }

   bool GImage2DGeneric::Blit(GImage2D& io_DestImage, const Geometry::GRectangle<UINT32>& in_SourceRect,
                              const GVector2D<UINT32>& in_DestPos) const
   {
      if(in_SourceRect.Right() > m_iWidth || in_SourceRect.Bottom() > m_iHeight ||
         in_DestPos.x + in_SourceRect.m_Width > io_DestImage.Width() ||
         in_DestPos.y + in_SourceRect.m_Height > io_DestImage.Height() || !m_pPixels)
         return false;

      GVector2D<UINT32> l_CurrentSourceCoord(in_SourceRect.Top(), in_SourceRect.Left());
      GVector2D<UINT32> l_CurrentDestCoord(in_DestPos);
      for(; l_CurrentSourceCoord.y < in_SourceRect.m_Height; ++l_CurrentSourceCoord.y, ++l_CurrentDestCoord.y)
      {
         io_DestImage.WriteRow(l_CurrentDestCoord, in_SourceRect.m_Width, m_ColorFormat,
                               PixelAt(l_CurrentSourceCoord));
      }
      return true;
   }
}
