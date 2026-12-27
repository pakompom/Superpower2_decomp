#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_texture_itf.h"

namespace SDK
{
namespace GUI
{
   namespace
   {
      void SetButtonTexture(CGFX_Texture_Itf*& in_OutTexture, bool& in_OutUseTexture,
                            CGFX_Texture_Itf* in_pTexture)
      {
         CGFX_Texture_Itf* l_pOld = in_OutTexture;
         if(in_pTexture)
         {
            in_pTexture->Inc_Ref();
            in_OutUseTexture = true;
         }
         else
            in_OutUseTexture = false;
         in_OutTexture = in_pTexture;
         if(l_pOld)
            l_pOld->Release();
      }
   }

   const GString GButton::TypeName(L"g_def_buttn");
   const GString GToggle::TypeName(L"g_def_toggl");
   GToggleMMSet GToggle::m_StaticToggleSets;

   GButton::GButton()
      : m_PictureHighlight(NULL), m_PictureHighlightDown(NULL), m_PictureDisabledDown(NULL), m_PictureDown(NULL),
        m_bStateMouseDown(false), m_bStateOver(false), m_bStatePushed(false),
        m_bUseColorHighlight(false), m_bUseColorHighlightDown(false), m_bUseColorDisabledDown(false), m_bUseColorDown(false),
        m_bUsePictureHighlight(false), m_bUsePictureHighlightDown(false), m_bUsePictureDisabledDown(false), m_bUsePictureDown(false),
        m_bUseFontColorHighlight(false), m_bUseFontColorHighlightDown(false), m_bUseFontColorDisabledDown(false), m_bUseFontColorDown(false)
   {
   }

   GButton::~GButton()
   {
   }

   GBaseObject* GButton::New()
   {
      return new GButton;
   }

   bool GButton::OnCreate()
   {
      GLabel::OnCreate();
      PictureHighlight(g_Joshua.Client()->location() + Property(DIALOG_PICTURE_HIGH), false);
      PictureHighlightDown(g_Joshua.Client()->location() + Property(DIALOG_PICTURE_HIGH_DOWN), false);
      PictureDisabledDown(g_Joshua.Client()->location() + Property(DIALOG_PICTURE_DISABLED_DOWN), false);
      PictureDown(g_Joshua.Client()->location() + Property(DIALOG_PICTURE_DOWN), false);

      GColor l_Color = GetColorFromString(Property(DIALOG_COLOR_HIGH), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ColorHighlight(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(DIALOG_COLOR_HIGH_DOWN), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ColorHighlightDown(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(DIALOG_COLOR_DISABLED_DOWN), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ColorDisabledDown(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(DIALOG_COLOR_DOWN), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ColorDown(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(DIALOG_TEXT_COLOR_HIGH), GString(255));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         FontColorHighlight(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(DIALOG_TEXT_COLOR_HIGH_DOWN), GString(255));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         FontColorHighlightDown(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(DIALOG_TEXT_COLOR_DISABLED_DOWN), GString(255));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         FontColorDisabledDown(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(DIALOG_TEXT_COLOR_DOWN), GString(255));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         FontColorDown(l_Color.ConvertToInt(), false);

      Focusable(true);
      Update();
      return true;
   }

   bool GButton::OnDestroy()
   {
      SAFE_RELEASE(m_PictureHighlight);
      SAFE_RELEASE(m_PictureHighlightDown);
      SAFE_RELEASE(m_PictureDisabledDown);
      SAFE_RELEASE(m_PictureDown);
      return GLabel::OnDestroy();
   }

   bool GButton::Update()
   {
      const bool l_bHighlighted = m_bStateOver || m_bStateMouseDown;
      const bool l_bPressed = (m_bStateOver && m_bStateMouseDown) ^ m_bStatePushed;
      if(Enabled())
      {
         if(l_bPressed)
         {
            if(m_bUsePictureHighlightDown)
               PictureBackground(m_PictureHighlightDown);
            else if(m_bUsePictureDown)
               PictureBackground(m_PictureDown);
            else if(m_bUsePictureHighlight)
               PictureBackground(m_PictureHighlight);
            else if(m_bUsePictureNormal)
               PictureBackground(m_PictureNormal);
            if(m_bUseColorHighlightDown)
               ColorBackground(m_ColorHighlightDown);
            else if(m_bUseColorDown)
               ColorBackground(m_ColorDown);
            else if(m_bUseColorHighlight)
               ColorBackground(m_ColorHighlight);
            else
               ColorBackground(m_ColorNormal);
            if(m_bUseFontColorHighlightDown)
               FontColor(m_FontColorHighlightDown);
            else if(m_bUseFontColorDown)
               FontColor(m_FontColorDown);
            else if(m_bUseFontColorHighlight)
               FontColor(m_FontColorHighlight);
            else
               FontColor(m_FontColorNormal);
         }
         else if(l_bHighlighted)
         {
            if(m_bUsePictureHighlight)
               PictureBackground(m_PictureHighlight);
            else if(m_bUsePictureNormal)
               PictureBackground(m_PictureNormal);
            if(m_bUseColorHighlight)
               ColorBackground(m_ColorHighlight);
            else
               ColorBackground(m_ColorNormal);
            if(m_bUseFontColorHighlight)
               FontColor(m_FontColorHighlight);
            else
               FontColor(m_FontColorNormal);
         }
         else
         {
            if(m_bUsePictureNormal)
               PictureBackground(m_PictureNormal);
            else
               ColorBackground(m_ColorNormal);
            FontColor(m_FontColorNormal);
         }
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
         if(m_bUseFontColorDisabled)
            FontColor(m_FontColorDisabled);
         else
            FontColor(m_FontColorNormal);
      }
      return true;
   }

   void GButton::Enabled(bool in_bEnabled)
   {
      m_bEnabled = in_bEnabled;
      Update();
   }

   EEventStatus::Enum GButton::OnMouseOver(const GEventData&, GBaseObject*)
   {
      m_bStateOver = true;
      Update();
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GButton::OnMouseOut(const GEventData&, GBaseObject*)
   {
      m_bStateOver = false;
      Update();
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GButton::OnMouseDown(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      GFrame::OnMouseDown(in_Data, in_pCaller);
      m_bStateMouseDown = in_Data.Mouse.Down.Bits.Left != 0;
      Update();
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GButton::OnMouseUp(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      GFrame::OnMouseUp(in_Data, in_pCaller);
      m_bStateMouseDown = in_Data.Mouse.Down.Bits.Left != 0;
      Update();
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GButton::OnMouseClick(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      GFrame::OnMouseClick(in_Data, in_pCaller);
      return Enabled() ? EEventStatus::Callback : EEventStatus::NotHandled;
   }

   void GButton::PictureHighlight(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      SetButtonTexture(m_PictureHighlight, m_bUsePictureHighlight, in_pTexture);
      if(in_bUpdate)
         Update();
   }

   bool GButton::PictureHighlight(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      PictureHighlight(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }

   void GButton::PictureHighlightDown(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      SetButtonTexture(m_PictureHighlightDown, m_bUsePictureHighlightDown, in_pTexture);
      if(in_bUpdate)
         Update();
   }

   bool GButton::PictureHighlightDown(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      PictureHighlightDown(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }

   void GButton::PictureDisabledDown(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      SetButtonTexture(m_PictureDisabledDown, m_bUsePictureDisabledDown, in_pTexture);
      if(in_bUpdate)
         Update();
   }

   bool GButton::PictureDisabledDown(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      PictureDisabledDown(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }

   void GButton::PictureDown(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      SetButtonTexture(m_PictureDown, m_bUsePictureDown, in_pTexture);
      if(in_bUpdate)
         Update();
   }

   bool GButton::PictureDown(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      PictureDown(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }

   GColorRGBInt GButton::ColorHighlight()
   {
      return m_ColorHighlight;
   }

   void GButton::ColorHighlight(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ColorHighlight = in_Color;
      m_bUseColorHighlight = true;
      if(in_bUpdate)
         Update();
   }

   bool GButton::ColorHighlight(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ColorHighlight(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseColorHighlight = false;
      return false;
   }

   void GButton::ColorHighlight(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ColorHighlight(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GButton::ColorHighlightDown()
   {
      return m_ColorHighlightDown;
   }

   void GButton::ColorHighlightDown(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ColorHighlightDown = in_Color;
      m_bUseColorHighlightDown = true;
      if(in_bUpdate)
         Update();
   }

   bool GButton::ColorHighlightDown(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ColorHighlightDown(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseColorHighlightDown = false;
      return false;
   }

   void GButton::ColorHighlightDown(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ColorHighlightDown(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GButton::ColorDisabledDown()
   {
      return m_ColorDisabledDown;
   }

   void GButton::ColorDisabledDown(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_FontColorDisabledDown = in_Color;
      m_bUseFontColorDisabledDown = true;
      if(in_bUpdate)
         Update();
   }

   bool GButton::ColorDisabledDown(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ColorDisabledDown(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseColorDisabledDown = false;
      return false;
   }

   void GButton::ColorDisabledDown(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ColorDisabledDown(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GButton::ColorDown()
   {
      return m_ColorDown;
   }

   void GButton::ColorDown(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ColorDown = in_Color;
      m_bUseColorDown = true;
      if(in_bUpdate)
         Update();
   }

   bool GButton::ColorDown(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ColorDown(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseColorDown = false;
      return false;
   }

   void GButton::ColorDown(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ColorDown(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GButton::FontColorHighlight()
   {
      return m_FontColorHighlight;
   }

   void GButton::FontColorHighlight(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_FontColorHighlight = in_Color;
      m_bUseFontColorHighlight = true;
      if(in_bUpdate)
         Update();
   }

   bool GButton::FontColorHighlight(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         FontColorHighlight(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseFontColorHighlight = false;
      return false;
   }

   void GButton::FontColorHighlight(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      FontColorHighlight(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GButton::FontColorHighlightDown()
   {
      return m_FontColorHighlightDown;
   }

   void GButton::FontColorHighlightDown(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_FontColorHighlightDown = in_Color;
      m_bUseFontColorHighlightDown = true;
      if(in_bUpdate)
         Update();
   }

   bool GButton::FontColorHighlightDown(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         FontColorHighlightDown(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseFontColorHighlightDown = false;
      return false;
   }

   void GButton::FontColorHighlightDown(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      FontColorHighlightDown(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GButton::FontColorDisabledDown()
   {
      return m_FontColorDisabledDown;
   }

   void GButton::FontColorDisabledDown(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_FontColorDisabledDown = in_Color;
      m_bUseFontColorDisabledDown = true;
      if(in_bUpdate)
         Update();
   }

   bool GButton::FontColorDisabledDown(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         FontColorDisabledDown(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseFontColorDisabledDown = false;
      return false;
   }

   void GButton::FontColorDisabledDown(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      FontColorDisabledDown(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GButton::FontColorDown()
   {
      return m_FontColorDown;
   }

   void GButton::FontColorDown(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_FontColorDown = in_Color;
      m_bUseFontColorDown = true;
      if(in_bUpdate)
         Update();
   }

   bool GButton::FontColorDown(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         FontColorDown(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseFontColorDown = false;
      return false;
   }

   void GButton::FontColorDown(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      FontColorDown(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GToggle::GToggle()
   {
   }

   GToggle::~GToggle()
   {
   }

   GBaseObject* GToggle::New()
   {
      return new GToggle;
   }

   bool GToggle::OnCreate()
   {
      GButton::OnCreate();
      m_iToggleGroup = Property(TOGGLE_GROUP).ToINT32();
      m_StaticToggleSets.insert(GToggleMMSetPair(GToggleMMSetKey(m_iToggleGroup, Owner()), this));
      m_bStatePushed = Property(TOGGLE_STATE) == DIALOG_BOOL_TRUE;
      Update();
      Focusable(true);
      return true;
   }

   bool GToggle::OnDestroy()
   {
      const GToggleMMSetKey l_Key(m_iToggleGroup, Owner());
      for(GToggleMMSet::iterator l_It = m_StaticToggleSets.find(l_Key);
          l_It != m_StaticToggleSets.end() && l_It->first == l_Key; ++l_It)
      {
         if(l_It->second == this)
         {
            m_StaticToggleSets.erase(l_It);
            break;
         }
      }
      return GButton::OnDestroy();
   }

   bool GToggle::Update()
   {
      const bool l_bHighlighted = m_bStateOver || m_bStateMouseDown;
      const bool l_bPressed = (m_bStateOver && m_bStateMouseDown) ^ m_bStatePushed;
      if(Enabled())
      {
         if(l_bPressed)
         {
            if(m_bUsePictureHighlightDown)
               PictureBackground(m_PictureHighlightDown);
            else if(m_bUsePictureDown)
               PictureBackground(m_PictureDown);
            else if(m_bUsePictureHighlight)
               PictureBackground(m_PictureHighlight);
            else if(m_bUsePictureNormal)
               PictureBackground(m_PictureNormal);
            if(m_bUseColorHighlightDown)
               ColorBackground(m_ColorHighlightDown);
            else if(m_bUseColorDown)
               ColorBackground(m_ColorDown);
            else if(m_bUseColorHighlight)
               ColorBackground(m_ColorHighlight);
            else
               ColorBackground(m_ColorNormal);
            if(m_bUseFontColorHighlightDown)
               FontColor(m_FontColorHighlightDown);
            else if(m_bUseFontColorDown)
               FontColor(m_FontColorDown);
            else if(m_bUseFontColorHighlight)
               FontColor(m_FontColorHighlight);
            else
               FontColor(m_FontColorNormal);
         }
         else if(l_bHighlighted)
         {
            if(m_bUsePictureHighlight)
               PictureBackground(m_PictureHighlight);
            else if(m_bUsePictureNormal)
               PictureBackground(m_PictureNormal);
            if(m_bUseColorHighlight)
               ColorBackground(m_ColorHighlight);
            else
               ColorBackground(m_ColorNormal);
            if(m_bUseFontColorHighlight)
               FontColor(m_FontColorHighlight);
            else
               FontColor(m_FontColorNormal);
         }
         else
         {
            if(m_bUsePictureNormal)
               PictureBackground(m_PictureNormal);
            else
               ColorBackground(m_ColorNormal);
            FontColor(m_FontColorNormal);
         }
      }
      else if(l_bPressed)
      {
         if(m_bUsePictureDisabledDown)
            PictureBackground(m_PictureDisabledDown);
         else if(m_bUsePictureDisabled)
            PictureBackground(m_PictureDisabled);
         else if(m_bUsePictureDown)
            PictureBackground(m_PictureDown);
         else if(m_bUsePictureNormal)
            PictureBackground(m_PictureNormal);
         if(m_bUseColorDisabledDown)
            ColorDisabledDown(m_ColorDisabledDown);
         else if(m_bUseColorDisabled)
            ColorBackground(m_ColorDisabled);
         else if(m_bUseColorDown)
            ColorBackground(m_ColorDown);
         else
            ColorBackground(m_ColorNormal);
         if(m_bUseFontColorDisabledDown)
            FontColor(m_FontColorDisabledDown);
         else if(m_bUseFontColorDisabled)
            FontColor(m_FontColorDisabled);
         else if(m_bUseFontColorDown)
            FontColor(m_FontColorDown);
         else
            FontColor(m_FontColorNormal);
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
         if(m_bUseFontColorDisabled)
            FontColor(m_FontColorDisabled);
         else
            FontColor(m_FontColorNormal);
      }
      return true;
   }

   void GToggle::Enabled(bool in_bEnabled)
   {
      m_bEnabled = in_bEnabled;
      Update();
   }

   bool GToggle::ToggleState()
   {
      return m_bStatePushed;
   }

   void GToggle::ToggleState(bool in_bToggled)
   {
      m_bStatePushed = in_bToggled;
      Update();
   }

   INT32 GToggle::ToggleGroup()
   {
      return m_iToggleGroup;
   }

   EEventStatus::Enum GToggle::OnMouseClick(const GEventData& in_Data, GBaseObject*)
   {
      if(!Enabled())
         return EEventStatus::NotHandled;
      if(in_Data.Mouse.Actor.Bits.Left || in_Data.Mouse.Down.Bits.Left)
      {
         const GToggleMMSetKey l_Key(m_iToggleGroup, Owner());
         if(m_StaticToggleSets.count(l_Key) > 1)
         {
            for(GToggleMMSet::iterator l_It = m_StaticToggleSets.find(l_Key);
                l_It != m_StaticToggleSets.end() && l_It->first == l_Key; ++l_It)
            {
               GToggle* l_pButton = l_It->second;
               if(l_pButton != this && l_pButton->ToggleState())
               {
                  l_pButton->ToggleState(false);
                  l_It->second->Update();
               }
            }
            m_bStatePushed = true;
         }
         else
            m_bStatePushed = !m_bStatePushed;
         Update();
         Update();
      }
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GToggle::OnMouseDown(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GToggle::OnMouseUp(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GToggle::OnMouseOver(const GEventData&, GBaseObject*)
   {
      m_bStateOver = true;
      Update();
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GToggle::OnMouseOut(const GEventData&, GBaseObject*)
   {
      m_bStateOver = false;
      Update();
      return EEventStatus::Callback;
   }
}
}
