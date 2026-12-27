#include "golem_pch.hpp"
#include "includes/Hector/golem_pixel.h"

namespace Hector
{
   UINT32 GPixelManager::GetPixelSize(EPixelFormat in_Format)
   {
      switch(in_Format)
      {
      case PIXELFMT_R8G8B8: return 3;
      case PIXELFMT_A8R8G8B8: return 4;
      case PIXELFMT_X8R8G8B8: return 4;
      case PIXELFMT_R5G6B5: return 2;
      case PIXELFMT_X1R5G5B5: return 2;
      case PIXELFMT_A1R5G5B5: return 2;
      case PIXELFMT_A4R4G4B4: return 2;
      case PIXELFMT_R3G3B2: return 1;
      case PIXELFMT_A8: return 1;
      case PIXELFMT_A8R3G3B2: return 2;
      case PIXELFMT_X4R4G4B4: return 2;
      case PIXELFMT_A2B10G10R10: return 4;
      case PIXELFMT_A8B8G8R8: return 4;
      case PIXELFMT_X8B8G8R8: return 4;
      case PIXELFMT_G16R16: return 4;
      case PIXELFMT_A2R10G10B10: return 4;
      case PIXELFMT_A16B16G16R16: return 8;
      case PIXELFMT_A8P8: return 2;
      case PIXELFMT_P8: return 1;
      case PIXELFMT_L8: return 1;
      case PIXELFMT_L16: return 2;
      case PIXELFMT_A8L8: return 2;
      case PIXELFMT_A4L4: return 1;
      case PIXELFMT_V8U8: return 2;
      case PIXELFMT_Q8W8V8U8: return 4;
      case PIXELFMT_V16U16: return 4;
      case PIXELFMT_Q16W16V16U16: return 8;
      case PIXELFMT_CxV8U8: return 2;
      case PIXELFMT_L6V5U5: return 2;
      case PIXELFMT_X8L8V8U8: return 4;
      case PIXELFMT_A2W10V10U10: return 4;
      case PIXELFMT_R16F: return 2;
      case PIXELFMT_G16R16F: return 4;
      case PIXELFMT_A16B16G16R16F: return 8;
      case PIXELFMT_R32F: return 4;
      case PIXELFMT_G32R32F: return 8;
      case PIXELFMT_A32B32G32R32F: return 16;
      default: return 0;
      }
   }

   bool GPixelManager::ConvertToRGBReal(EPixelFormat in_ColorFormat, void* in_pPixel,
                                        GColorRGBReal& out_Color)
   {
      switch(in_ColorFormat)
      {
      case PIXELFMT_X8R8G8B8:
      {
         const GPixelX8R8G8B8& l_Pixel = *static_cast<const GPixelX8R8G8B8*>(in_pPixel);
         out_Color.R = l_Pixel.R / 255.0f;
         out_Color.G = l_Pixel.G / 255.0f;
         out_Color.B = l_Pixel.B / 255.0f;
         out_Color.A = 1.0f;
         break;
      }

      case PIXELFMT_X8B8G8R8:
      {
         const GPixelX8B8G8R8& l_Pixel = *static_cast<const GPixelX8B8G8R8*>(in_pPixel);
         out_Color.R = l_Pixel.R / 255.0f;
         out_Color.G = l_Pixel.G / 255.0f;
         out_Color.B = l_Pixel.B / 255.0f;
         out_Color.A = 1.0f;
         break;
      }

      case PIXELFMT_A8R8G8B8:
      {
         const GPixelA8R8G8B8& l_Pixel = *static_cast<const GPixelA8R8G8B8*>(in_pPixel);
         out_Color.R = l_Pixel.R / 255.0f;
         out_Color.G = l_Pixel.G / 255.0f;
         out_Color.B = l_Pixel.B / 255.0f;
         out_Color.A = l_Pixel.A / 255.0f;
         break;
      }

      case PIXELFMT_A8B8G8R8:
      {
         const GPixelA8B8G8R8& l_Pixel = *static_cast<const GPixelA8B8G8R8*>(in_pPixel);
         out_Color.R = l_Pixel.R / 255.0f;
         out_Color.G = l_Pixel.G / 255.0f;
         out_Color.B = l_Pixel.B / 255.0f;
         out_Color.A = l_Pixel.A / 255.0f;
         break;
      }

      default:
         return false;
      }
      return true;
   }

   // The palette overloads in this library delegate to the direct converters.
   bool GPixelManager::ConvertToRGBReal(EPixelFormat in_ColorFormat, void* in_pPixel,
                                        EPixelFormat, void*, UINT32, GColorRGBReal& out_Color)
   {
      return ConvertToRGBReal(in_ColorFormat, in_pPixel, out_Color);
   }

   bool GPixelManager::ConvertToRGBInt(EPixelFormat in_ColorFormat, void* in_pPixel,
                                       GColorRGBInt& out_Color)
   {
      const UINT8* l_pPixel = static_cast<const UINT8*>(in_pPixel);
      switch(in_ColorFormat)
      {
      case PIXELFMT_X8R8G8B8:
         out_Color.R = l_pPixel[2];
         out_Color.G = l_pPixel[1];
         out_Color.B = l_pPixel[0];
         out_Color.A = 255;
         return true;

      case PIXELFMT_X8B8G8R8:
         out_Color.R = l_pPixel[0];
         out_Color.G = l_pPixel[1];
         out_Color.B = l_pPixel[2];
         out_Color.A = 255;
         return true;

      case PIXELFMT_A8R8G8B8:
         out_Color.R = l_pPixel[2];
         out_Color.G = l_pPixel[1];
         out_Color.B = l_pPixel[0];
         out_Color.A = l_pPixel[3];
         return true;

      case PIXELFMT_A8B8G8R8:
         out_Color.R = l_pPixel[0];
         out_Color.G = l_pPixel[1];
         out_Color.B = l_pPixel[2];
         out_Color.A = l_pPixel[3];
         return true;

      default:
         return false;
      }
   }

   bool GPixelManager::ConvertToRGBInt(EPixelFormat in_ColorFormat, void* in_pPixel,
                                       EPixelFormat, void*, UINT32, GColorRGBInt& out_Color)
   {
      return ConvertToRGBInt(in_ColorFormat, in_pPixel, out_Color);
   }

   bool GPixelManager::ConvertFromRGBInt(const GColorRGBInt& in_Color,
                                         EPixelFormat in_ColorFormat, void* out_pPixel)
   {
      UINT8* l_pPixel = static_cast<UINT8*>(out_pPixel);
      const UINT8 l_iRed = in_Color.R;
      const UINT8 l_Luminance = static_cast<UINT8>((in_Color.B + 2u * in_Color.G + l_iRed) >> 2);
      switch(in_ColorFormat)
      {
      case PIXELFMT_X8R8G8B8:
         l_pPixel[2] = l_iRed;
         l_pPixel[1] = in_Color.G;
         l_pPixel[0] = in_Color.B;
         l_pPixel[3] = 0;
         return true;

      case PIXELFMT_X8B8G8R8:
         l_pPixel[0] = l_iRed;
         l_pPixel[1] = in_Color.G;
         l_pPixel[2] = in_Color.B;
         l_pPixel[3] = 0;
         return true;

      case PIXELFMT_A8R8G8B8:
         l_pPixel[2] = l_iRed;
         l_pPixel[1] = in_Color.G;
         l_pPixel[0] = in_Color.B;
         l_pPixel[3] = in_Color.A;
         return true;

      case PIXELFMT_A8B8G8R8:
         l_pPixel[0] = l_iRed;
         l_pPixel[1] = in_Color.G;
         l_pPixel[2] = in_Color.B;
         l_pPixel[3] = in_Color.A;
         return true;

      case PIXELFMT_L8:
         l_pPixel[0] = l_Luminance;
         return true;

      default:
         return false;
      }
   }

   bool GPixelManager::ConvertFromRGBInt(const GColorRGBInt& in_Color, EPixelFormat,
                                         void*, UINT32, EPixelFormat in_ColorFormat, void* out_pPixel)
   {
      return ConvertFromRGBInt(in_Color, in_ColorFormat, out_pPixel);
   }

   bool GPixelManager::ConvertFromRGBReal(const GColorRGBReal& in_Color,
                                          EPixelFormat in_ColorFormat, void* out_pPixel)
   {
      GColorRGBReal l_Temp(in_Color);
      l_Temp.Clamp();
      const REAL32 l_Luminance = l_Temp.R * 0.3f + l_Temp.G * 0.6f + l_Temp.B * 0.1f;

      switch(in_ColorFormat)
      {
      case PIXELFMT_R8G8B8:
         {
            GPixelR8G8B8* l_pPixel = static_cast<GPixelR8G8B8*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 255.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 255.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 255.0f));
            break;
         }

      case PIXELFMT_A8R8G8B8:
         {
            GPixelA8R8G8B8* l_pPixel = static_cast<GPixelA8R8G8B8*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 255.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 255.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 255.0f));
            l_pPixel->A = static_cast<UINT8>(RoundToInt(l_Temp.A * 255.0f));
            break;
         }

      case PIXELFMT_X8R8G8B8:
         {
            GPixelX8R8G8B8* l_pPixel = static_cast<GPixelX8R8G8B8*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 255.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 255.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 255.0f));
            l_pPixel->X = 0;
            break;
         }

      case PIXELFMT_R5G6B5:
         {
            GPixelR5G6B5* l_pPixel = static_cast<GPixelR5G6B5*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 31.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 63.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 31.0f));
            break;
         }

      case PIXELFMT_X1R5G5B5:
         {
            GPixelX1R5G5B5* l_pPixel = static_cast<GPixelX1R5G5B5*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 31.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 31.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 31.0f));
            l_pPixel->X = 0;
            break;
         }

      case PIXELFMT_A1R5G5B5:
         {
            GPixelA1R5G5B5* l_pPixel = static_cast<GPixelA1R5G5B5*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 31.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 31.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 31.0f));
            l_pPixel->A = static_cast<UINT8>(RoundToInt(l_Temp.A));
            break;
         }

      case PIXELFMT_A4R4G4B4:
         {
            GPixelA4R4G4B4* l_pPixel = static_cast<GPixelA4R4G4B4*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 15.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 15.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 15.0f));
            l_pPixel->A = static_cast<UINT8>(RoundToInt(l_Temp.A * 15.0f));
            break;
         }

      case PIXELFMT_R3G3B2:
         {
            GPixelR3G3B2* l_pPixel = static_cast<GPixelR3G3B2*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 7.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 7.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 3.0f));
            break;
         }

      case PIXELFMT_A8:
         static_cast<GPixelA8*>(out_pPixel)->A = static_cast<UINT8>(RoundToInt(l_Temp.A * 255.0f));
         break;

      case PIXELFMT_A8R3G3B2:
         {
            GPixelA8R3G3B2* l_pPixel = static_cast<GPixelA8R3G3B2*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 7.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 7.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 3.0f));
            l_pPixel->A = static_cast<UINT8>(RoundToInt(l_Temp.A * 255.0f));
            break;
         }

      case PIXELFMT_X4R4G4B4:
         {
            GPixelX4R4G4B4* l_pPixel = static_cast<GPixelX4R4G4B4*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 15.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 15.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 15.0f));
            l_pPixel->X = 0;
            break;
         }

      case PIXELFMT_A2B10G10R10:
         {
            GPixelA2B10G10R108* l_pPixel = static_cast<GPixelA2B10G10R108*>(out_pPixel);
            l_pPixel->R = static_cast<UINT16>(RoundToInt(l_Temp.R * 1023.0f));
            l_pPixel->G = static_cast<UINT16>(RoundToInt(l_Temp.G * 1023.0f));
            l_pPixel->B = static_cast<UINT16>(RoundToInt(l_Temp.B * 1023.0f));
            l_pPixel->A = static_cast<UINT8>(RoundToInt(l_Temp.A * 3.0f));
            break;
         }

      case PIXELFMT_A8B8G8R8:
         {
            GPixelA8B8G8R8* l_pPixel = static_cast<GPixelA8B8G8R8*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 255.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 255.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 255.0f));
            l_pPixel->A = static_cast<UINT8>(RoundToInt(l_Temp.A * 255.0f));
            break;
         }

      case PIXELFMT_X8B8G8R8:
         {
            GPixelX8B8G8R8* l_pPixel = static_cast<GPixelX8B8G8R8*>(out_pPixel);
            l_pPixel->R = static_cast<UINT8>(RoundToInt(l_Temp.R * 255.0f));
            l_pPixel->G = static_cast<UINT8>(RoundToInt(l_Temp.G * 255.0f));
            l_pPixel->B = static_cast<UINT8>(RoundToInt(l_Temp.B * 255.0f));
            l_pPixel->X = 0;
            break;
         }

      case PIXELFMT_G16R16:
         {
            GPixelG16R16* l_pPixel = static_cast<GPixelG16R16*>(out_pPixel);
            l_pPixel->R = static_cast<UINT16>(RoundToInt(l_Temp.R * 65535.0f));
            l_pPixel->G = static_cast<UINT16>(RoundToInt(l_Temp.G * 65535.0f));
            break;
         }

      case PIXELFMT_A2R10G10B10:
         {
            GPixelA2R10G10B10* l_pPixel = static_cast<GPixelA2R10G10B10*>(out_pPixel);
            l_pPixel->R = static_cast<UINT16>(RoundToInt(l_Temp.R * 1023.0f));
            l_pPixel->G = static_cast<UINT16>(RoundToInt(l_Temp.G * 1023.0f));
            l_pPixel->B = static_cast<UINT16>(RoundToInt(l_Temp.B * 1023.0f));
            l_pPixel->A = static_cast<UINT16>(RoundToInt(l_Temp.A * 3.0f));
            break;
         }

      case PIXELFMT_A16B16G16R16:
         {
            GPixelA16B16G16R16* l_pPixel = static_cast<GPixelA16B16G16R16*>(out_pPixel);
            l_pPixel->R = static_cast<UINT16>(RoundToInt(l_Temp.R * 65535.0f));
            l_pPixel->G = static_cast<UINT16>(RoundToInt(l_Temp.G * 65535.0f));
            l_pPixel->B = static_cast<UINT16>(RoundToInt(l_Temp.B * 65535.0f));
            l_pPixel->A = static_cast<UINT16>(RoundToInt(l_Temp.A * 65535.0f));
            break;
         }

      case PIXELFMT_L8:
         static_cast<GPixelL8*>(out_pPixel)->L = static_cast<UINT8>(RoundToInt(l_Luminance * 255.0f));
         break;

      case PIXELFMT_L16:
         static_cast<GPixelL16*>(out_pPixel)->L = static_cast<UINT16>(RoundToInt(l_Luminance * 65535.0f));
         break;

      case PIXELFMT_A8L8:
         {
            GPixelA8L8* l_pPixel = static_cast<GPixelA8L8*>(out_pPixel);
            l_pPixel->L = static_cast<UINT8>(RoundToInt(l_Luminance * 255.0f));
            l_pPixel->A = static_cast<UINT8>(RoundToInt(l_Temp.A * 255.0f));
            break;
         }

      case PIXELFMT_A4L4:
         {
            GPixelA4L4* l_pPixel = static_cast<GPixelA4L4*>(out_pPixel);
            l_pPixel->L = static_cast<UINT8>(RoundToInt(l_Luminance * 15.0f));
            l_pPixel->A = static_cast<UINT8>(RoundToInt(l_Temp.A * 15.0f));
            break;
         }

      case PIXELFMT_R16F:
         static_cast<GPixelR16F*>(out_pPixel)->R = in_Color.R;
         break;

      case PIXELFMT_G16R16F:
         {
            GPixelG16R16F* l_pPixel = static_cast<GPixelG16R16F*>(out_pPixel);
            l_pPixel->R = in_Color.R;
            l_pPixel->G = in_Color.G;
            break;
         }

      case PIXELFMT_A16B16G16R16F:
         {
            GPixelA16B16G16R16F* l_pPixel = static_cast<GPixelA16B16G16R16F*>(out_pPixel);
            l_pPixel->R = in_Color.R;
            l_pPixel->G = in_Color.G;
            l_pPixel->B = in_Color.B;
            l_pPixel->A = in_Color.A;
            break;
         }

      case PIXELFMT_R32F:
         static_cast<GPixelR32F*>(out_pPixel)->R = in_Color.R;
         break;

      case PIXELFMT_G32R32F:
         {
            GPixelG32R32F* l_pPixel = static_cast<GPixelG32R32F*>(out_pPixel);
            l_pPixel->R = in_Color.R;
            l_pPixel->G = in_Color.G;
            break;
         }

      case PIXELFMT_A32B32G32R32F:
         {
            GPixelA32B32G32R32F* l_pPixel = static_cast<GPixelA32B32G32R32F*>(out_pPixel);
            l_pPixel->R = in_Color.R;
            l_pPixel->G = in_Color.G;
            l_pPixel->B = in_Color.B;
            l_pPixel->A = in_Color.A;
            break;
         }

      default:
         return false;
      }
      return true;
   }

   bool GPixelManager::ConvertFromRGBReal(const GColorRGBReal& in_Color, EPixelFormat,
                                          void*, UINT32, EPixelFormat in_ColorFormat, void* out_pPixel)
   {
      return ConvertFromRGBReal(in_Color, in_ColorFormat, out_pPixel);
   }

   bool GPixelManager::ConvertToPixelFormat(EPixelFormat in_SourceFormat, void* in_pSourcePixel,
                                            EPixelFormat in_DestFormat, void* out_pDestPixel)
   {
      if(in_SourceFormat == in_DestFormat)
      {
         memcpy(out_pDestPixel, in_pSourcePixel, GetPixelSize(in_SourceFormat));
         return true;
      }
      GColorRGBReal l_TempColor;
      if(ConvertToRGBReal(in_SourceFormat, in_pSourcePixel, l_TempColor) &&
         ConvertFromRGBReal(l_TempColor, in_DestFormat, out_pDestPixel))
         return true;
      return false;
   }

   bool GPixelManager::ConvertToPixelFormat(EPixelFormat in_SourceFormat, void* in_pSourcePixel,
                                            EPixelFormat, void*, UINT32, EPixelFormat in_DestFormat,
                                            void* out_pDestPixel)
   {
      return ConvertToPixelFormat(in_SourceFormat, in_pSourcePixel, in_DestFormat, out_pDestPixel);
   }
}
