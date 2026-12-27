#include "golem_pch.hpp"

UINT8 Clamp(int in_iValue)
{
   return in_iValue > 255 ? 255 : (in_iValue < 0 ? 0 : in_iValue);
}

namespace Hector
{
   GColorRGBInt::GColorRGBInt(const GColorRGBInt& in_Other)
   {
      R = in_Other.R;
      G = in_Other.G;
      B = in_Other.B;
      A = in_Other.A;
   }

   GColorRGBInt::GColorRGBInt(UINT8 in_iRed, UINT8 in_iGreen, UINT8 in_iBlue, UINT8 in_iAlpha)
   {
      R = in_iRed;
      G = in_iGreen;
      B = in_iBlue;
      A = in_iAlpha;
   }

   GColorRGBInt GColorRGBInt::operator+(const GColorRGBInt& in_Other) const
   {
      return GColorRGBInt(::Clamp(R + in_Other.R), ::Clamp(G + in_Other.G),
                          ::Clamp(B + in_Other.B), ::Clamp(A + in_Other.A));
   }

   GColorRGBInt GColorRGBInt::operator-(const GColorRGBInt& in_Other) const
   {
      return GColorRGBInt(::Clamp(R - in_Other.R), ::Clamp(G - in_Other.G),
                          ::Clamp(B - in_Other.B), ::Clamp(A - in_Other.A));
   }

   GColorRGBInt GColorRGBInt::operator*(const GColorRGBInt& in_Other) const
   {
      GColorRGBInt l_Result;
      l_Result.R = static_cast<UINT8>(R * in_Other.R / 255);
      l_Result.G = static_cast<UINT8>(G * in_Other.G / 255);
      l_Result.B = static_cast<UINT8>(B * in_Other.B / 255);
      l_Result.A = static_cast<UINT8>(A * in_Other.A / 255);
      return l_Result;
   }

   GColorRGBInt GColorRGBInt::operator*(UINT8 in_iValue) const
   {
      GColorRGBInt l_Result;
      l_Result.R = static_cast<UINT8>(R * in_iValue / 255);
      l_Result.G = static_cast<UINT8>(G * in_iValue / 255);
      l_Result.B = static_cast<UINT8>(B * in_iValue / 255);
      l_Result.A = static_cast<UINT8>(A * in_iValue / 255);
      return l_Result;
   }

   GColorRGBInt& GColorRGBInt::operator=(const GColorRGBInt& in_Other)
   {
      R = in_Other.R;
      G = in_Other.G;
      B = in_Other.B;
      A = in_Other.A;
      return *this;
   }

   GColorRGBInt& GColorRGBInt::operator+=(const GColorRGBInt& in_Other)
   {
      R = ::Clamp(R + in_Other.R);
      G = ::Clamp(G + in_Other.G);
      B = ::Clamp(B + in_Other.B);
      A = ::Clamp(A + in_Other.A);
      return *this;
   }

   GColorRGBInt& GColorRGBInt::operator-=(const GColorRGBInt& in_Other)
   {
      R = ::Clamp(R - in_Other.R);
      G = ::Clamp(G - in_Other.G);
      B = ::Clamp(B - in_Other.B);
      A = ::Clamp(A - in_Other.A);
      return *this;
   }

   GColorRGBInt& GColorRGBInt::operator*=(const GColorRGBInt& in_Other)
   {
      R = static_cast<UINT8>(R * in_Other.R / 255);
      G = static_cast<UINT8>(G * in_Other.G / 255);
      B = static_cast<UINT8>(B * in_Other.B / 255);
      A = static_cast<UINT8>(A * in_Other.A / 255);
      return *this;
   }

   GColorRGBInt& GColorRGBInt::operator*=(UINT8 in_iValue)
   {
      R = static_cast<UINT8>(R * in_iValue / 255);
      G = static_cast<UINT8>(G * in_iValue / 255);
      B = static_cast<UINT8>(B * in_iValue / 255);
      A = static_cast<UINT8>(A * in_iValue / 255);
      return *this;
   }

   bool GColorRGBInt::operator==(const GColorRGBInt& in_Other) const
   {
      return in_Other.R == R && in_Other.G == G && in_Other.B == B && in_Other.A == A;
   }

   bool GColorRGBInt::operator!=(const GColorRGBInt& in_Other) const
   {
      return in_Other.R != R || in_Other.G != G || in_Other.B != B || in_Other.A != A;
   }

   GColorRGBReal::GColorRGBReal(const GColorRGBReal& in_Other)
      : R(in_Other.R), G(in_Other.G), B(in_Other.B), A(in_Other.A)
   {
   }

   GColorRGBReal::GColorRGBReal(const GColorRGBInt& in_Other)
      : R(static_cast<REAL32>(in_Other.R / 255.0)),
        G(static_cast<REAL32>(in_Other.G / 255.0)),
        B(static_cast<REAL32>(in_Other.B / 255.0)),
        A(static_cast<REAL32>(in_Other.A / 255.0))
   {
   }

   GColorRGBReal::GColorRGBReal(REAL32 in_fRed, REAL32 in_fGreen, REAL32 in_fBlue, REAL32 in_fAlpha)
      : R(in_fRed), G(in_fGreen), B(in_fBlue), A(in_fAlpha)
   {
   }

   GColorRGBReal::GColorRGBReal(REAL32 in_fValue)
      : R(in_fValue), G(in_fValue), B(in_fValue), A(in_fValue)
   {
   }

   GColorRGBReal::operator GColorRGBInt() const
   {
      GColorRGBReal l_Color(*this);
      l_Color.Clamp();
      GColorRGBInt l_Result;
      l_Result.R = static_cast<UINT8>(static_cast<int>(l_Color.R * 255.0));
      l_Result.G = static_cast<UINT8>(static_cast<int>(l_Color.G * 255.0));
      l_Result.B = static_cast<UINT8>(static_cast<int>(l_Color.B * 255.0));
      l_Result.A = static_cast<UINT8>(static_cast<int>(l_Color.A * 255.0));
      return l_Result;
   }

   void GColorRGBReal::Clamp()
   {
      if(R > 1.0f) R = 1.0f;
      else if(R < 0.0f) R = 0.0f;
      if(G > 1.0f) G = 1.0f;
      if(G < 0.0f) G = 0.0f;
      if(B > 1.0f) B = 1.0f;
      if(B < 0.0f) B = 0.0f;
      if(A > 1.0f) A = 1.0f;
      if(A < 0.0f) A = 0.0f;
   }

   GColorRGBReal GColorRGBReal::operator+(const GColorRGBReal& in_Other) const
   {
      return GColorRGBReal(R + in_Other.R, G + in_Other.G, B + in_Other.B, A + in_Other.A);
   }

   GColorRGBReal GColorRGBReal::operator-(const GColorRGBReal& in_Other) const
   {
      return GColorRGBReal(R - in_Other.R, G - in_Other.G, B - in_Other.B, A - in_Other.A);
   }

   GColorRGBReal GColorRGBReal::operator*(const GColorRGBReal& in_Other) const
   {
      return GColorRGBReal(R * in_Other.R, G * in_Other.G, B * in_Other.B, A * in_Other.A);
   }

   GColorRGBReal GColorRGBReal::operator*(REAL32 in_fFactor) const
   {
      return GColorRGBReal(R * in_fFactor, G * in_fFactor, B * in_fFactor, A * in_fFactor);
   }

   GColorRGBReal& GColorRGBReal::operator=(const GColorRGBReal& in_Other)
   {
      R = in_Other.R;
      G = in_Other.G;
      B = in_Other.B;
      A = in_Other.A;
      return *this;
   }

   GColorRGBReal& GColorRGBReal::operator+=(const GColorRGBReal& in_Other)
   {
      R += in_Other.R;
      G += in_Other.G;
      B += in_Other.B;
      A += in_Other.A;
      return *this;
   }

   GColorRGBReal& GColorRGBReal::operator-=(const GColorRGBReal& in_Other)
   {
      R -= in_Other.R;
      G -= in_Other.G;
      B -= in_Other.B;
      A -= in_Other.A;
      return *this;
   }

   GColorRGBReal& GColorRGBReal::operator*=(const GColorRGBReal& in_Other)
   {
      R *= in_Other.R;
      G *= in_Other.G;
      B *= in_Other.B;
      A *= in_Other.A;
      return *this;
   }

   GColorRGBReal& GColorRGBReal::operator*=(REAL32 in_fFactor)
   {
      R *= in_fFactor;
      G *= in_fFactor;
      B *= in_fFactor;
      A *= in_fFactor;
      return *this;
   }

   REAL32& GColorRGBReal::operator[](UINT32 in_iIndex)
   {
      return (&R)[in_iIndex];
   }

   bool GColorRGBReal::operator==(const GColorRGBReal& in_Other) const
   {
      return in_Other.A == A && in_Other.R == R && in_Other.G == G && in_Other.B == B;
   }

   bool GColorRGBReal::operator!=(const GColorRGBReal& in_Other) const
   {
      return !(in_Other == *this);
   }

   GColorHSBReal::GColorHSBReal(REAL32 in_fHue, REAL32 in_fSaturation, REAL32 in_fBrillance)
      : H(in_fHue), S(in_fSaturation), B(in_fBrillance)
   {
   }

   REAL32 GColorHSBReal::HueToRGB(REAL32 in_fNumber1, REAL32 in_fNumber2, REAL32 in_fHue) const
   {
      while(in_fHue < 0.0f)
         in_fHue += 1.0f;
      while(in_fHue > 1.0f)
         in_fHue -= 1.0f;

      if(in_fHue < 1.0f / 6.0f)
         return in_fNumber1 + in_fHue * (in_fNumber2 - in_fNumber1) * 6.0f;
      if(in_fHue < 0.5f)
         return in_fNumber2;
      if(in_fHue < 2.0f / 3.0f)
         return in_fNumber1 + (in_fNumber2 - in_fNumber1) * (4.0f - in_fHue * 6.0f);
      return in_fNumber1;
   }

   GColorHSBReal::operator GColorRGBInt() const
   {
      GColorRGBInt l_Result;
      l_Result.A = 255;

      const REAL32 rH = static_cast<REAL32>(H / 360.0);
      const REAL32 rS = static_cast<REAL32>(S / 100.0);
      const REAL32 rB = static_cast<REAL32>(B / 100.0);

      if(rS == 0.0f)
      {
         l_Result.R = static_cast<UINT8>(rB * 255.0);
         l_Result.G = l_Result.R;
         l_Result.B = l_Result.R;
      }
      else
      {
         REAL32 magic2;
         if(rB > 0.5f)
            magic2 = 1.0f - rB;
         else
            magic2 = rB;
         magic2 = rB + rS * magic2;
         const REAL32 magic1 = 2.0f * rB - magic2;
         l_Result.R = static_cast<UINT8>(HueToRGB(magic1, magic2, rH + 1.0f / 3.0f) * 255.0);
         l_Result.G = static_cast<UINT8>(HueToRGB(magic1, magic2, rH) * 255.0);
         l_Result.B = static_cast<UINT8>(HueToRGB(magic1, magic2, rH - 1.0f / 3.0f) * 255.0);
      }
      return l_Result;
   }

   GColorHSReal::GColorHSReal(REAL32 in_fHue, REAL32 in_fSaturation)
      : H(in_fHue), S(in_fSaturation)
   {
   }

   GColorHSReal::operator GColorRGBInt() const
   {
      return GColorHSBReal(H, S, 50.0f);
   }

   GColor::GColor(GColorRGBReal in_Color)
      : m_RGBColor(in_Color), m_Type(EColorType::COLOR_RGB)
   {
   }

   GColor::GColor(GColorHSBReal in_Color)
   {
      m_Type = EColorType::COLOR_HSB;
      m_HSBColor = in_Color;
   }

   GColor::GColor(GColorHSReal in_Color)
   {
      m_Type = EColorType::COLOR_HS;
      m_HSColor = in_Color;
   }

   EColorType::ENUM GColor::Type()
   {
      return m_Type;
   }

   GColorRGBInt GColor::ConvertToInt()
   {
      switch(m_Type)
      {
      case EColorType::COLOR_RGB:
         return m_RGBColor;
      case EColorType::COLOR_HSB:
         return m_HSBColor;
      case EColorType::COLOR_HS:
         return m_HSColor;
      default:
         return GColorRGBInt(255, 0, 255, 255);
      }
   }

   GColorRGBReal GColor::ConvertToReal()
   {
      if(m_Type == EColorType::COLOR_RGB)
         return m_RGBColor;
      return GColorRGBReal(ConvertToInt());
   }
}
