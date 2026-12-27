#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_text_2d_itf.h"
#include "../includes/GFX/golem_gfx_transform_2d_itf.h"
#include "../includes/GFX/golem_gfx_window_itf.h"

namespace SDK
{
namespace GUI
{
   namespace
   {
      const GColorRGBInt DEFAULT_LABEL_COLOR(255, 0, 255, 255);
   }

   const GString GLabel::TypeName(L"g_def_label");

   GLabel::GLabel()
   {
      m_pTextModel = NULL;
      m_pText2D = NULL;
      m_iFontSize = DEFAULT_FONT_SIZE;
      m_TextOffset = GVector2D<INT32>(0, 0);
      m_bUseFontColorDisabled = false;
      m_bMultiline = false;
   }

   GLabel::~GLabel()
   {
   }

   GBaseObject* GLabel::New()
   {
      return new GLabel;
   }

   bool GLabel::OnCreate()
   {
      GFrame::OnCreate();
      Focusable(false);

      m_sFontName = Property(DIALOG_FONT_NAME_NODE) != "" ? Property(DIALOG_FONT_NAME_NODE) : GString(DEFAULT_FONT_NAME);
      m_iFontSize = Property(DIALOG_FONT_SIZE_NODE) != "" ? Property(DIALOG_FONT_SIZE_NODE).ToINT32() : DEFAULT_FONT_SIZE;
      m_bMultiline = Property(DIALOG_MULTILINE_NODE) == DIALOG_BOOL_TRUE;
      const GString l_Offset = Property(DIALOG_TEXT_OFFSET_NODE);
      const size_t l_Comma = l_Offset.find(COLOR_SEPARATOR);
      m_TextOffset.Set(GString(l_Offset.substr(0, l_Comma)).ToINT32(),
                       GString(l_Offset.substr(l_Comma + 1, l_Offset.length())).ToINT32());
      m_eTextAlignment = GetTextAlignmentFromString(Property(DIALOG_TEXT_ALIGN_NODE));

      m_pText2D = g_Joshua.Renderer()->Create_Text_2D();
      m_pTextModel = g_Joshua.Renderer()->Create_Model();
      m_pTextModel->Set_Primitive(m_pText2D);
      m_pTextModel->Set_Transform(g_Joshua.Renderer()->Create_Transform_2D());
      m_pModel->Add_Child(m_pTextModel);
      static_cast<GFX::GWindow*>(m_pModel->Get_Primitive())->ClipChildren(true);

      g_Joshua.StringTable()->Get_String(Property(DIALOG_TEXT_NODE).ToINT32(), m_sText);

      GColor l_Color = GetColorFromString(Property(DIALOG_TEXT_COLOR_NORMAL), GString(255));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         m_FontColorNormal = l_Color.ConvertToInt();
      else
         m_FontColorNormal = DEFAULT_LABEL_COLOR;
      l_Color = GetColorFromString(Property(DIALOG_TEXT_COLOR_DISABLED), GString(255));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
      {
         m_FontColorDisabled = l_Color.ConvertToInt();
         m_bUseFontColorDisabled = true;
      }

      Font(m_sFontName, m_iFontSize);
      Update();
      return true;
   }

   bool GLabel::OnDestroy()
   {
      GFrame::OnDestroy();
      if(m_pTextModel)
      {
         m_pTextModel->Get_Transform()->Release();
         m_pTextModel->Release();
      }
      if(m_pText2D)
         m_pText2D->Release();
      return true;
   }

   bool GLabel::Update()
   {
      GFrame::Update();
      if(m_iFontSize <= 0)
         m_iFontSize = DEFAULT_FONT_SIZE;
      if(!m_pText2D)
         return false;

      m_pText2D->Init(m_sFontName, m_iFontSize, m_bMultiline);
      if(Enabled())
         FontColor(m_FontColorNormal);
      else if(m_bUseFontColorDisabled)
         FontColor(m_FontColorDisabled);
      else
         FontColor(m_FontColorNormal);

      CGFX_Transform_2D_Itf* l_pTransform = static_cast<CGFX_Transform_2D_Itf*>(m_pTextModel->Get_Transform());
      if(m_sText == L"")
      {
         const INT32 l_LineWidth = Width() - m_TextOffset.x;
         m_pText2D->Text(m_sText, l_LineWidth);
         l_pTransform->Position().X = 0.f;
         l_pTransform->Position().Y = 0.f;
         return true;
      }

      const INT32 l_LineWidth = Width() - m_TextOffset.x;
      m_pText2D->Text(m_sText, l_LineWidth);
      const INT32 l_TextWidth = m_pText2D->Width();
      const INT32 l_TextHeight = m_pText2D->Height();
      const REAL32 l_fWidth = static_cast<REAL32>(Width()) - m_TextOffset.x;
      l_pTransform->Size().X = l_fWidth;
      const REAL32 l_fTextHeight = static_cast<REAL32>(l_TextHeight);
      const REAL32 l_fHeight = l_fTextHeight - m_TextOffset.y;
      l_pTransform->Size().Y = l_fHeight;

      const REAL32 l_Left = static_cast<REAL32>(m_TextOffset.x);
      const REAL32 l_Center = (Width() - l_TextWidth) / 2 + static_cast<REAL32>(m_TextOffset.x);
      const REAL32 l_Right = Width() - l_TextWidth + static_cast<REAL32>(m_TextOffset.x);
      const REAL32 l_Top = Height() < l_TextHeight && l_TextHeight ?
         Height() - l_fTextHeight + static_cast<REAL32>(m_TextOffset.y) : static_cast<REAL32>(m_TextOffset.y);
      const REAL32 l_Middle = (Height() < l_TextHeight && l_TextHeight ?
         Height() - l_fTextHeight : static_cast<REAL32>(floor(static_cast<REAL64>((Height() - l_TextHeight) / 2)))) +
         static_cast<REAL32>(m_TextOffset.y);
      const REAL32 l_Bottom = (Height() < l_TextHeight && l_TextHeight ?
         Height() - l_fTextHeight : static_cast<REAL32>(Height() - l_TextHeight)) + static_cast<REAL32>(m_TextOffset.y);

      switch(m_eTextAlignment)
      {
      case ETextAlignment::TopLeft:
         l_pTransform->Position().X = l_Left;
         l_pTransform->Position().Y = l_Top;
         break;
      case ETextAlignment::TopCenter:
         l_pTransform->Position().X = l_Center;
         l_pTransform->Position().Y = l_Top;
         break;
      case ETextAlignment::TopRight:
         l_pTransform->Position().X = l_Right;
         l_pTransform->Position().Y = l_Top;
         break;
      case ETextAlignment::MiddleLeft:
         l_pTransform->Position().X = l_Left;
         l_pTransform->Position().Y = l_Middle;
         break;
      case ETextAlignment::MiddleRight:
         l_pTransform->Position().X = l_Right;
         l_pTransform->Position().Y = l_Middle;
         break;
      case ETextAlignment::BottomLeft:
         l_pTransform->Position().X = l_Left;
         l_pTransform->Position().Y = l_Bottom;
         break;
      case ETextAlignment::BottomCenter:
         l_pTransform->Position().X = l_Center;
         l_pTransform->Position().Y = l_Bottom;
         break;
      case ETextAlignment::BottomRight:
         l_pTransform->Position().X = l_Right;
         l_pTransform->Position().Y = l_Bottom;
         break;
      case ETextAlignment::MiddleCenter:
      default:
         l_pTransform->Position().X = l_Center;
         l_pTransform->Position().Y = l_Middle;
         break;
      }
      return true;
   }

   void GLabel::Enabled(bool in_bEnabled)
   {
      GFrame::Enabled(in_bEnabled);
      Update();
   }

   void GLabel::Position(INT32 in_iLeft, INT32 in_iTop)
   {
      GBaseObject::Position(in_iLeft, in_iTop);
      Update();
   }

   void GLabel::Size(INT32 in_iWidth, INT32 in_iHeight)
   {
      GBaseObject::Size(in_iWidth, in_iHeight);
      Update();
   }

   bool GLabel::Multiline() const
   {
      return m_bMultiline;
   }

   void GLabel::Multiline(bool in_bMultiline)
   {
      if(in_bMultiline != m_bMultiline)
      {
         m_bMultiline = in_bMultiline;
         Update();
      }
   }

   const GString& GLabel::Text() const
   {
      return m_sText;
   }

   bool GLabel::Text(const GString& in_Text)
   {
      m_sText = in_Text;
      Update();
      return true;
   }

   bool GLabel::Text(const GString& in_Text, const GString& in_Font, INT32 in_iSize,
                     const GString&, const GString&, const GString& in_Alignment)
   {
      m_sText = in_Text;
      m_eTextAlignment = GetTextAlignmentFromString(in_Alignment);
      Font(in_Font, in_iSize);
      Update();
      return true;
   }

   bool GLabel::Font(const GString& in_Font, INT32 in_iSize)
   {
      if(in_Font != L"")
         m_sFontName = in_Font;
      if(in_iSize >= 0)
         m_iFontSize = in_iSize;
      return Update();
   }

   GString GLabel::FontName()
   {
      return m_sFontName;
   }

   void GLabel::FontName(const GString& in_Font, bool in_bUpdate)
   {
      m_sFontName = in_Font;
      if(in_bUpdate)
         Update();
   }

   INT32 GLabel::FontSize()
   {
      return m_iFontSize;
   }

   void GLabel::FontSize(INT32 in_iSize, bool in_bUpdate)
   {
      m_iFontSize = in_iSize;
      if(in_bUpdate)
         Update();
   }

   ETextAlignment::Enum GLabel::GetTextAlignmentFromString(const GString& in_Alignment)
   {
      if(in_Alignment == L"TopLeft")
         return ETextAlignment::TopLeft;
      if(in_Alignment == L"TopCenter")
         return ETextAlignment::TopCenter;
      if(in_Alignment == L"TopRight")
         return ETextAlignment::TopRight;
      if(in_Alignment == L"MiddleLeft")
         return ETextAlignment::MiddleLeft;
      if(in_Alignment == L"MiddleCenter")
         return ETextAlignment::MiddleCenter;
      if(in_Alignment == L"MiddleRight")
         return ETextAlignment::MiddleRight;
      if(in_Alignment == L"BottomLeft")
         return ETextAlignment::BottomLeft;
      if(in_Alignment == L"BottomCenter")
         return ETextAlignment::BottomCenter;
      if(in_Alignment == L"BottomRight")
         return ETextAlignment::BottomRight;
      return ETextAlignment::Unknown;
   }

   void GLabel::TextAlignment(GString in_Alignment, bool in_bUpdate)
   {
      m_eTextAlignment = GetTextAlignmentFromString(in_Alignment);
      if(in_bUpdate)
         Update();
   }

   GVector2D<INT32> GLabel::TextOffset()
   {
      return m_TextOffset;
   }

   void GLabel::TextOffset(INT16 in_iX, INT16 in_iY)
   {
      m_TextOffset.Set(in_iX, in_iY);
   }

   void GLabel::TextOffset(const GVector2D<INT32>& in_Offset, bool in_bUpdate)
   {
      m_TextOffset = in_Offset;
      if(in_bUpdate)
         Update();
   }

   CGFX_Text_2D_Itf* GLabel::Text2D()
   {
      return m_pText2D;
   }

   GColorRGBInt GLabel::FontColor()
   {
      if(m_pText2D)
      {
         GColor l_Color(m_pText2D->Color());
         return l_Color.ConvertToInt();
      }
      return DEFAULT_LABEL_COLOR;
   }

   void GLabel::FontColor(const GColorRGBInt& in_Color)
   {
      if(m_pText2D)
         m_pText2D->Color() = in_Color;
   }

   GColorRGBInt GLabel::FontColorNormal()
   {
      return m_FontColorNormal;
   }

   void GLabel::FontColorNormal(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_FontColorNormal = in_Color;
      if(in_bUpdate)
         Update();
   }

   bool GLabel::FontColorNormal(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         FontColorNormal(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      return false;
   }

   void GLabel::FontColorNormal(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      FontColorNormal(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GLabel::FontColorDisabled()
   {
      return m_FontColorDisabled;
   }

   void GLabel::FontColorDisabled(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_FontColorDisabled = in_Color;
      m_bUseFontColorDisabled = true;
      if(in_bUpdate)
         Update();
   }

   bool GLabel::FontColorDisabled(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
   {
      if(in_Alpha == L"")
         m_iFontAlpha = 255;
      else
         m_iFontAlpha = static_cast<UINT8>(in_Alpha.ToINT32());

      if(in_Color != L"" && in_Color != INEXISTANT_VALUE)
      {
         GString l_Color;
         l_Color += in_Color;
         l_Color += COLOR_SEPARATOR;
         l_Color += in_Alpha;
         FontColorDisabled(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseFontColorDisabled = false;
      return false;
   }

   void GLabel::FontColorDisabled(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      FontColorDisabled(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   EEventStatus::Enum GLabel::OnMouseOver(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseOver(in_Data, in_pCaller);
   }

   EEventStatus::Enum GLabel::OnMouseOut(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseOut(in_Data, in_pCaller);
   }
}
}
