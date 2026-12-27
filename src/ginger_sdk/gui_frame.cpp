#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_texture_itf.h"
#include "../includes/GFX/golem_gfx_texture_manager_itf.h"
#include "../includes/GFX/golem_gfx_window_itf.h"

namespace SDK
{
namespace GUI
{
   namespace
   {
      const GColorRGBInt DEFAULT_FRAME_COLOR(255, 0, 255, 255);

      EEventStatus::Enum FrameMouseStatus(const GBaseObject* in_pFrame, const GBaseObject* in_pCaller)
      {
         for(const GBaseObject* l_pObject = in_pFrame; l_pObject; l_pObject = l_pObject->Owner())
         {
            if(!l_pObject->Enabled())
               return EEventStatus::NotHandled;
         }
         return in_pCaller ? EEventStatus::Callback : EEventStatus::NotHandled;
      }
   }

   const GString GFrame::TypeName("g_def_frame");
   const GString GSequenceBox::TypeName(L"g_def_seqbx");

   GFrame::GFrame()
   {
      m_PictureNormal = NULL;
      m_PictureDisabled = NULL;
      m_iAlpha = 0;
      m_bUseColorNormal = false;
      m_bUseColorDisabled = false;
      m_bUsePictureNormal = false;
      m_bUsePictureDisabled = false;
   }

   GFrame::~GFrame()
   {
   }

   GBaseObject* GFrame::New()
   {
      return new GFrame;
   }

   bool GFrame::OnCreate()
   {
      GUIContainer::OnCreate();
      GFX::GWindow* l_pWindow = g_Joshua.Renderer()->CreateWindow();
      l_pWindow->BackgroundType(GFX::EBgndType::Border);
      m_pModel->Set_Primitive(l_pWindow);

      m_Borders = GBorders(Property(DIALOG_BORDERS_NODE));
      m_iAlpha = static_cast<UINT8>(Property(DIALOG_ALPHA).ToINT32());
      GColor l_Color = GetColorFromString(Property(DIALOG_COLOR_NORMAL), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ColorNormal(l_Color.ConvertToInt(), false);
      else
         ColorNormal(DEFAULT_FRAME_COLOR, false);
      l_Color = GetColorFromString(Property(DIALOG_COLOR_DISABLED), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ColorDisabled(l_Color.ConvertToInt(), false);

      PictureNormal(g_Joshua.Client()->location() + Property(DIALOG_PICTURE_NORMAL), false);
      PictureDisabled(g_Joshua.Client()->location() + Property(DIALOG_PICTURE_DISABLED), false);

      Update();
      l_pWindow->Release();
      return true;
   }

   bool GFrame::OnDestroy()
   {
      SAFE_RELEASE(m_PictureDisabled);
      SAFE_RELEASE(m_PictureNormal);
      return GBaseObject::OnDestroy();
   }

   UINT8 GFrame::Alpha()
   {
      return m_iAlpha;
   }

   void GFrame::Enabled(bool in_bEnabled)
   {
      m_bEnabled = in_bEnabled;
      Update();
   }

   void GFrame::Borders(const GBorders& in_Borders)
   {
      m_Borders = in_Borders;
      GFX::GWindow* l_pWindow = static_cast<GFX::GWindow*>(m_pModel->Get_Primitive());
      l_pWindow->BackgroundType(GFX::EBgndType::Border);
      l_pWindow->BorderBottom() = static_cast<REAL32>(m_Borders.m_iBorderBottom);
      l_pWindow->BorderTop() = static_cast<REAL32>(m_Borders.m_iBorderTop);
      l_pWindow->BorderLeft() = static_cast<REAL32>(m_Borders.m_iBorderLeft);
      l_pWindow->BorderRight() = static_cast<REAL32>(m_Borders.m_iBorderRight);
   }

   bool GFrame::PictureBackground(CGFX_Texture_Itf* in_pTexture)
   {
      GFX::GWindow* l_pWindow = static_cast<GFX::GWindow*>(m_pModel->Get_Primitive());
      const bool l_bSet = l_pWindow->SetImage(in_pTexture);
      if(l_pWindow->BackgroundType() == GFX::EBgndType::Border)
         Borders(m_Borders);
      return l_bSet;
   }

   bool GFrame::PictureClear()
   {
      GFX::GWindow* l_pWindow = static_cast<GFX::GWindow*>(m_pModel->Get_Primitive());
      if(!l_pWindow)
         return false;
      return l_pWindow->SetImage(static_cast<CGFX_Texture_Itf*>(NULL));
   }

   bool GFrame::ColorBackground(const GColorRGBInt& in_Color)
   {
      GFX::GWindow* l_pWindow = static_cast<GFX::GWindow*>(Model()->Get_Primitive());
      if(!l_pWindow)
         return false;
      l_pWindow->Color() = in_Color;
      return true;
   }

   bool GFrame::Update()
   {
      if(m_bEnabled)
      {
         if(m_bUsePictureNormal)
            PictureBackground(m_PictureNormal);
         ColorBackground(m_ColorNormal);
      }
      else
      {
         if(m_bUsePictureDisabled)
            PictureBackground(m_PictureDisabled);
         else if(m_bUsePictureNormal)
            PictureBackground(m_PictureNormal);
         if(m_bUseColorDisabled)
            ColorBackground(m_ColorDisabled);
         else
            ColorBackground(m_ColorNormal);
      }
      return true;
   }

   bool GFrame::IsNoValue(const GString& in_Text)
   {
      const bool l_bNoValue = in_Text == INEXISTANT_VALUE || in_Text.empty();
      for(size_t l_Index = 0;; ++l_Index)
      {
         if(l_Index >= in_Text.size())
         {
            if(!l_bNoValue && in_Text.ToINT32() != 0)
               return false;
            return true;
         }
         if(!iswdigit(in_Text[l_Index]))
            break;
      }
      return l_bNoValue;
   }

   void GFrame::ReplaceIfValid(GString& in_OutValue, const GString& in_Text)
   {
      if(!IsNoValue(in_Text))
         in_OutValue = in_Text;
   }

   GColor GFrame::GetColorFromString(GString in_Text)
   {
      if(in_Text == L"" || in_Text == INEXISTANT_VALUE)
         return GColor(GColorRGBReal(GColorRGBInt(255, 255, 255, 255)));

      if(in_Text.find(RGB_IDENTIFIER) != GString::npos)
      {
         {
            const GString l_Prefix(RGB_IDENTIFIER);
            in_Text = in_Text.substr(l_Prefix.length());
         }
         const GString l_Red = in_Text.substr(0, in_Text.find_first_of(COLOR_SEPARATOR));
         in_Text = in_Text.substr(in_Text.find_first_of(COLOR_SEPARATOR) + 1);
         const GString l_Green = in_Text.substr(0, in_Text.find_first_of(COLOR_SEPARATOR));
         in_Text = in_Text.substr(in_Text.find_first_of(COLOR_SEPARATOR) + 1);
         const GString l_Blue = in_Text.substr(0, in_Text.find_first_of(COLOR_SEPARATOR));
         in_Text = in_Text.substr(in_Text.find_first_of(COLOR_SEPARATOR) + 1);
         const GString l_Alpha = in_Text;

         const UINT8 l_iRed = static_cast<UINT8>(l_Red.ToINT32());
         const UINT8 l_iGreen = static_cast<UINT8>(l_Green.ToINT32());
         const UINT8 l_iBlue = static_cast<UINT8>(l_Blue.ToINT32());
         const UINT8 l_iAlpha = static_cast<UINT8>(l_Alpha.ToINT32());
         return GColor(GColorRGBReal(GColorRGBInt(l_iRed, l_iGreen, l_iBlue, l_iAlpha)));
      }
      if(in_Text.find(HS_IDENTIFIER) != GString::npos)
      {
         {
            const GString l_Prefix(HS_IDENTIFIER);
            in_Text = in_Text.substr(l_Prefix.length());
         }
         const GString l_Hue = in_Text.substr(0, in_Text.find_first_of(COLOR_SEPARATOR));
         in_Text = in_Text.substr(in_Text.find_first_of(COLOR_SEPARATOR) + 1);
         const GString l_Saturation = in_Text.substr(0, in_Text.length() - 1);
         return GColor(GColorHSReal(l_Hue.ToREAL32(), l_Saturation.ToREAL32()));
      }
      if(in_Text.find(HSB_IDENTIFIER) != GString::npos)
      {
         {
            const GString l_Prefix(HSB_IDENTIFIER);
            in_Text = in_Text.substr(l_Prefix.length());
         }
         const GString l_Hue = in_Text.substr(0, in_Text.find_first_of(COLOR_SEPARATOR));
         in_Text = in_Text.substr(in_Text.find_first_of(COLOR_SEPARATOR) + 1);
         const GString l_Saturation = in_Text.substr(0, in_Text.find_first_of(COLOR_SEPARATOR) - 1);
         in_Text = in_Text.substr(in_Text.find_first_of(COLOR_SEPARATOR) + 1);
         const GString l_Brilliance = in_Text.substr(0, in_Text.length() - 1);
         return GColor(GColorHSBReal(l_Hue.ToREAL32(), l_Saturation.ToREAL32(), l_Brilliance.ToREAL32()));
      }

      return GColor(GColorRGBReal(DEFAULT_FRAME_COLOR));
   }

   GColor GFrame::GetColorFromString(GString in_Color, GString in_Alpha)
   {
      if(in_Color == "" || in_Color == INEXISTANT_VALUE)
         return GColor();

      if(in_Alpha == "" || in_Alpha == INEXISTANT_VALUE)
      {
         in_Alpha += COLOR_SEPARATOR;
         in_Alpha += L"255";
      }
      in_Color += COLOR_SEPARATOR;
      in_Color += in_Alpha;
      return GetColorFromString(in_Color);
   }

   GColorRGBInt GFrame::ColorNormal()
   {
      return m_ColorNormal;
   }

   void GFrame::ColorNormal(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ColorNormal = in_Color;
      m_bUseColorNormal = true;
      if(in_bUpdate)
         Update();
   }

   bool GFrame::ColorNormal(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
   {
      if(in_Alpha == L"")
         m_iAlpha = 255;
      else
         m_iAlpha = static_cast<UINT8>(in_Alpha.ToINT32());

      if(in_Color != L"" && in_Color != INEXISTANT_VALUE)
      {
         GString l_Color;
         l_Color += in_Color;
         l_Color += COLOR_SEPARATOR;
         l_Color += in_Alpha;
         ColorNormal(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseColorNormal = false;
      return false;
   }

   void GFrame::ColorNormal(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ColorNormal(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GFrame::ColorDisabled()
   {
      return m_ColorDisabled;
   }

   void GFrame::ColorDisabled(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ColorDisabled = in_Color;
      m_bUseColorDisabled = true;
      if(in_bUpdate)
         Update();
   }

   bool GFrame::ColorDisabled(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
   {
      if(in_Alpha == L"")
         m_iAlpha = 255;
      else
         m_iAlpha = static_cast<UINT8>(in_Alpha.ToINT32());

      if(in_Color != L"" && in_Color != INEXISTANT_VALUE)
      {
         GString l_Color;
         l_Color += in_Color;
         l_Color += COLOR_SEPARATOR;
         l_Color += in_Alpha;
         ColorDisabled(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseColorDisabled = false;
      return false;
   }

   void GFrame::ColorDisabled(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ColorDisabled(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   CGFX_Texture_Itf* GFrame::GetTextureFromFilename(const GString& in_Filename)
   {
      if(in_Filename != "" && in_Filename != INEXISTANT_VALUE && in_Filename != "0")
      {
         GFile l_File;
         bool l_bFound;
         if(isINT32(in_Filename))
            l_bFound = g_Joshua.FileManager()->FileByRessourceId(in_Filename.ToINT32(), l_File);
         else
            l_bFound = g_Joshua.FileManager()->File(in_Filename, l_File);

         if(l_bFound)
            return g_Joshua.Renderer()->TextureManager()->Create_Texture(l_File, true, l_File.Name());

         if(in_Filename != INEXISTANT_VALUE)
            g_Joshua.Log("File " + in_Filename + " was not found", MSGTYPE_WARNING);
      }
      return NULL;
   }

   CGFX_Texture_Itf* GFrame::PictureNormal()
   {
      return m_PictureNormal;
   }

   void GFrame::PictureNormal(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pOld = m_PictureNormal;
      if(in_pTexture)
      {
         in_pTexture->Inc_Ref();
         m_bUsePictureNormal = true;
      }
      else
         m_bUsePictureNormal = false;
      m_PictureNormal = in_pTexture;
      if(l_pOld)
         l_pOld->Release();
      if(in_bUpdate)
         Update();
   }

   bool GFrame::PictureNormal(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      PictureNormal(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }

   CGFX_Texture_Itf* GFrame::PictureDisabled()
   {
      return m_PictureDisabled;
   }

   void GFrame::PictureDisabled(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pOld = m_PictureDisabled;
      if(in_pTexture)
      {
         in_pTexture->Inc_Ref();
         m_bUsePictureDisabled = true;
      }
      else
         m_bUsePictureDisabled = false;
      m_PictureDisabled = in_pTexture;
      if(l_pOld)
         l_pOld->Release();
      if(in_bUpdate)
         Update();
   }

   void GFrame::PictureDisabled(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      PictureDisabled(l_pTexture, in_bUpdate);
      if(l_pTexture)
         l_pTexture->Release();
   }

   EEventStatus::Enum GFrame::OnMouseClick(const GEventData&, GBaseObject* in_pCaller)
   {
      return FrameMouseStatus(this, in_pCaller);
   }

   EEventStatus::Enum GFrame::OnMouseDown(const GEventData&, GBaseObject* in_pCaller)
   {
      return FrameMouseStatus(this, in_pCaller);
   }

   EEventStatus::Enum GFrame::OnMouseUp(const GEventData&, GBaseObject* in_pCaller)
   {
      return FrameMouseStatus(this, in_pCaller);
   }

   EEventStatus::Enum GFrame::OnMouseWheel(const GEventData&, GBaseObject* in_pCaller)
   {
      return in_pCaller ? EEventStatus::Callback : EEventStatus::NotHandled;
   }

   EEventStatus::Enum GFrame::OnMouseOver(const GEventData&, GBaseObject* in_pCaller)
   {
      return in_pCaller ? EEventStatus::Callback : EEventStatus::Handled;
   }

   EEventStatus::Enum GFrame::OnMouseOut(const GEventData&, GBaseObject* in_pCaller)
   {
      return in_pCaller ? EEventStatus::Callback : EEventStatus::Handled;
   }
}
}
