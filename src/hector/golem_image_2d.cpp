#include "golem_pch.hpp"
#include "includes/Hector/golem_image_2d_generic.h"

namespace Hector
{
   GImage2D::~GImage2D()
   {
   }

   GImage2D* GImage2D::AllocObject()
   {
      return new GImage2DGeneric;
   }

   void GImage2D::FreeObject(GImage2D* in_Object)
   {
      delete in_Object;
   }

   void GImage2D::SaveColorBitmap(HANDLE in_hFile, RGBTRIPLE* in_pData, int in_iSizeX, int in_iSizeY)
   {
      DWORD l_WriteSize = 0;
      static BITMAPFILEHEADER l_FileHeader =
      {
         0x4d42, 0, 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)
      };
      static BITMAPINFOHEADER l_InfoHeader =
      {
         sizeof(BITMAPINFOHEADER), 0, 0, 1, 24, BI_RGB, 0, 0, 0, 0, 0
      };

      l_InfoHeader.biWidth = in_iSizeX;
      l_InfoHeader.biHeight = in_iSizeY;
      if((in_iSizeX & 3) == 0)
      {
         l_InfoHeader.biSizeImage = in_iSizeX * sizeof(RGBTRIPLE) * in_iSizeY;
         l_FileHeader.bfSize = l_FileHeader.bfOffBits + l_InfoHeader.biSizeImage;

         WriteFile(in_hFile, &l_FileHeader, sizeof(l_FileHeader), &l_WriteSize, NULL);
         WriteFile(in_hFile, &l_InfoHeader, sizeof(l_InfoHeader), &l_WriteSize, NULL);
         for(int y = in_iSizeY - 1; y >= 0; --y)
            WriteFile(in_hFile, in_pData + y * in_iSizeX, in_iSizeX * sizeof(RGBTRIPLE), &l_WriteSize, NULL);
      }
      else
      {
         int l_Zero = 0;
         int l_RowSize = in_iSizeX * sizeof(RGBTRIPLE);
         int l_Pitch = (l_RowSize + 3) & ~3;
         int l_Pad = l_Pitch - l_RowSize;
         l_InfoHeader.biSizeImage = l_Pitch * in_iSizeY;
         l_FileHeader.bfSize = l_FileHeader.bfOffBits + l_InfoHeader.biSizeImage;

         WriteFile(in_hFile, &l_FileHeader, sizeof(l_FileHeader), &l_WriteSize, NULL);
         WriteFile(in_hFile, &l_InfoHeader, sizeof(l_InfoHeader), &l_WriteSize, NULL);
         for(int y = in_iSizeY - 1; y >= 0; --y)
         {
            WriteFile(in_hFile, in_pData + y * in_iSizeX, l_Pitch - l_Pad, &l_WriteSize, NULL);
            WriteFile(in_hFile, &l_Zero, l_Pad, &l_WriteSize, NULL);
         }
      }
   }

   void GImage2D::SaveGrayscaleBitmap(HANDLE in_hFile, BYTE* in_pData, int in_iSizeX, int in_iSizeY)
   {
      DWORD l_WriteSize = 0;
      static RGBQUAD l_Monochrome[256];
      static bool l_bMonoInit = false;
      static BITMAPFILEHEADER l_FileHeader =
      {
         0x4d42, 0, 0, 0, sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + sizeof(l_Monochrome)
      };
      static BITMAPINFOHEADER l_InfoHeader =
      {
         sizeof(BITMAPINFOHEADER), 0, 0, 1, 8, BI_RGB, 0, 0, 0, 0, 0
      };

      // BUG: l_bMonoInit never becomes true, so the palette is rebuilt on every save.
      if(!l_bMonoInit)
      {
         for(int i = 0; i < 256; ++i)
         {
            l_Monochrome[i].rgbRed = static_cast<BYTE>(i);
            l_Monochrome[i].rgbGreen = static_cast<BYTE>(i);
            l_Monochrome[i].rgbBlue = static_cast<BYTE>(i);
            l_Monochrome[i].rgbReserved = 0;
         }
      }

      l_InfoHeader.biWidth = in_iSizeX;
      l_InfoHeader.biHeight = in_iSizeY;
      if((in_iSizeX & 3) == 0)
      {
         l_InfoHeader.biSizeImage = in_iSizeX * in_iSizeY;
         l_FileHeader.bfSize = l_FileHeader.bfOffBits + l_InfoHeader.biSizeImage;

         WriteFile(in_hFile, &l_FileHeader, sizeof(l_FileHeader), &l_WriteSize, NULL);
         WriteFile(in_hFile, &l_InfoHeader, sizeof(l_InfoHeader), &l_WriteSize, NULL);
         WriteFile(in_hFile, l_Monochrome, sizeof(l_Monochrome), &l_WriteSize, NULL);
         for(int y = in_iSizeY - 1; y >= 0; --y)
            WriteFile(in_hFile, in_pData + y * in_iSizeX, in_iSizeX, &l_WriteSize, NULL);
      }
      else
      {
         int l_Pitch = (in_iSizeX + 3) & ~3;
         int l_Pad = l_Pitch - in_iSizeX;
         int l_Zero = 0;
         l_InfoHeader.biSizeImage = l_Pitch * in_iSizeY;
         l_FileHeader.bfSize = l_FileHeader.bfOffBits + l_InfoHeader.biSizeImage;

         WriteFile(in_hFile, &l_FileHeader, sizeof(l_FileHeader), &l_WriteSize, NULL);
         WriteFile(in_hFile, &l_InfoHeader, sizeof(l_InfoHeader), &l_WriteSize, NULL);
         WriteFile(in_hFile, l_Monochrome, sizeof(l_Monochrome), &l_WriteSize, NULL);
         for(int y = in_iSizeY - 1; y >= 0; --y)
         {
            WriteFile(in_hFile, in_pData + y * in_iSizeX, in_iSizeX, &l_WriteSize, NULL);
            WriteFile(in_hFile, &l_Zero, l_Pad, &l_WriteSize, NULL);
         }
      }
   }

   void GImage2D::SaveColorBitmap(const GString& in_sFileName)
   {
      RGBTRIPLE* l_RGBData = new RGBTRIPLE[Width() * Height()];
      RGBTRIPLE* l_pPixel = l_RGBData;
      GColorRGBInt l_Color;
      for(UINT32 y = 0, l_iSourceY = Height() - 1; y < Height(); ++y, --l_iSourceY)
      {
         for(UINT32 x = 0; x < Width(); ++l_pPixel, ++x)
         {
            ReadColor(GVector2D<UINT32>(x, l_iSourceY), l_Color);
            l_pPixel->rgbtBlue = l_Color.B;
            l_pPixel->rgbtGreen = l_Color.G;
            l_pPixel->rgbtRed = l_Color.R;
         }
      }

      HANDLE l_hFile = CreateFileA(GSString(static_cast<const wstring&>(in_sFileName)).c_str(),
                                   GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS,
                                   FILE_ATTRIBUTE_NORMAL, NULL);
      SaveColorBitmap(l_hFile, l_RGBData, Width(), Height());
      CloseHandle(l_hFile);
      // BUG: The SDK frees the RGBTRIPLE array with scalar delete.
      delete l_RGBData;
   }
}
