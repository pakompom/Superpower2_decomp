#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_action_itf.h"
#include "../includes/GFX/golem_gfx_animation_constant_itf.h"
#include "../includes/GFX/golem_gfx_animation_system_itf.h"
#include "../includes/GFX/golem_gfx_text_2d_itf.h"
#include "../includes/GFX/golem_gfx_track_itf.h"
#include "../includes/GFX/golem_gfx_transform_2d_itf.h"
#include "../includes/GFX/golem_gfx_window_itf.h"

namespace SDK
{
namespace GUI
{
   const GString GEditBox::TypeName(L"g_def_edtbx");
   CGFX_Track_Itf* GEditBox::m_CaretTrack = NULL;
   GFX::GWindow* GEditBox::m_Caret = NULL;
   CGFX_Transform_2D_Itf* GEditBox::m_CaretTransform = NULL;
   CGFX_Model_Itf* GEditBox::m_CaretModel = NULL;

   GEditBox::GEditBox()
   {
      m_iCaretPositionX = m_TextOffset.x;
      m_pHDC = NULL;
      m_pFont = NULL;
      m_pRegHotKeyObject = NULL;
      m_iCaretHeight = 0;
      m_iLineHeight = 0;
      m_iPosInString = 0;
      m_iDisplayStart = 0;
      if(m_Caret)
         return;

      m_Caret = g_Joshua.Renderer()->CreateWindow();
      m_Caret->BackgroundType(GFX::EBgndType::Normal);
      m_Caret->Color() = GColorRGBInt(255, 255, 255, 255);
      m_Caret->ChangeBlending(GFX::BLEND_INVDESTCOLOR, GFX::BLEND_ZERO);

      CGFX_Model_Itf* l_pCaretWindow = g_Joshua.Renderer()->Create_Model();
      m_CaretModel = g_Joshua.Renderer()->Create_Model();
      m_CaretTransform = g_Joshua.Renderer()->Create_Transform_2D();
      m_CaretTransform->Size().X = 1.f;
      m_CaretTransform->Size().Y = 15.f;
      m_CaretTransform->Position().X = 0.f;
      m_CaretTransform->Position().Y = 0.f;
      m_CaretModel->Visibility() = 0.f;
      l_pCaretWindow->Set_Primitive(m_Caret);
      l_pCaretWindow->Set_Transform(m_CaretTransform);
      g_Joshua.GUIManager()->Scene()->Get_Root_Model()->Add_Child(m_CaretModel);
      m_CaretModel->Add_Child(l_pCaretWindow);

      m_CaretTrack = g_Joshua.Renderer()->Create_Track();
      CGFX_Action_Itf* l_pAction = g_Joshua.Renderer()->Create_Action();
      CGFX_Animation_Constant_Itf* l_pBlink = g_Joshua.Renderer()->Create_Animation_Constant();
      l_pBlink->Connect(l_pCaretWindow, GFX::PARAM_VISIBILITY);
      const REAL32 l_fBlinkTime = static_cast<REAL32>(GetCaretBlinkTime()) / 1000.0;
      CGFX_Key_Constant l_Keys[2] = {{0.f, 1.f}, {l_fBlinkTime, 0.f}};
      l_pBlink->Setup_Keys(l_Keys, 2);
      l_pAction->Add_Animation(l_pBlink);
      l_pAction->Length(l_fBlinkTime + l_fBlinkTime);
      l_pBlink->Release();

      m_CaretTrack->Set_Action(l_pAction);
      m_CaretTrack->Playback_Count(0.f);
      m_CaretTrack->Set_Start_Time(g_Joshua.GUIManager()->Scene()->Get_Animation_System()->Get_Animation_Time());
      g_Joshua.GUIManager()->Scene()->Get_Animation_System()->Add_Track(m_CaretTrack);
      l_pAction->Release();
      l_pCaretWindow->Release();
   }

   GEditBox::~GEditBox()
   {
   }

   GBaseObject* GEditBox::New()
   {
      return new GEditBox;
   }

   void GEditBox::Clean()
   {
      SAFE_RELEASE(m_CaretTrack);
      SAFE_RELEASE(m_Caret);
      SAFE_RELEASE(m_CaretTransform);
      SAFE_RELEASE(m_CaretModel);
   }

   bool GEditBox::OnCreate()
   {
      GLabel::OnCreate();
      if(!m_pHDC)
         m_pHDC = CreateDCW(L"DISPLAY", NULL, NULL, NULL);

      Text(Property(EDIT_TEXT_STRING));
      const GString l_Case = Property(EDIT_CHARACTER_CASING);
      if(l_Case == L"Normal")
         m_CharCase = ECharacterCase::Normal;
      else if(l_Case == L"Upper")
         m_CharCase = ECharacterCase::Upper;
      else if(l_Case == L"Lower")
         m_CharCase = ECharacterCase::Lower;

      m_iMaxLength = Property(EDIT_MAX_LENGTH).ToINT32();
      if(!m_iMaxLength)
         m_iMaxLength = 256;
      const GString l_PasswordChar = Property(EDIT_PASSWORD_CHARACTER);
      m_cPasswordChar = *l_PasswordChar.c_str();
      static_cast<GFX::GWindow*>(m_pModel->Get_Primitive())->ClipChildren(true);
      Focusable(true);
      Font(m_sFontName, m_iFontSize);
      return true;
   }

   bool GEditBox::OnDestroy()
   {
      if(m_pFont)
      {
         DeleteObject(m_pFont);
         m_pFont = NULL;
      }
      if(m_pHDC)
      {
         DeleteDC(m_pHDC);
         m_pHDC = NULL;
      }
      return GLabel::OnDestroy();
   }

   void GEditBox::SetMaxLength(INT32 in_iMaxLength)
   {
      m_iMaxLength = in_iMaxLength;
   }

   void GEditBox::SetPasswordChar(const wchar_t& in_Character)
   {
      m_cPasswordChar = in_Character;
   }

   const GString& GEditBox::Text() const
   {
      return m_sRealText;
   }

   bool GEditBox::Text(const GString& in_Text)
   {
      m_sRealText = in_Text;
      SetLabelText(in_Text);
      CalculateCaretPosition();
      if(g_Joshua.GUIManager()->Focus() == this)
         RefreshCaretPostion();
      return true;
   }

   void GEditBox::SetLabelText(const GString&)
   {
      if(m_cPasswordChar)
      {
         const GString l_MaskedText(wstring(m_sRealText.length(), m_cPasswordChar));
         if(!m_sRealText.empty())
            GLabel::Text(l_MaskedText);
         else
         {
            const GString l_Empty(L"");
            GLabel::Text(l_Empty);
         }
      }
      else if(!m_sRealText.empty())
         GLabel::Text(m_sRealText);
      else
      {
         const GString l_Empty(L"");
         GLabel::Text(l_Empty);
      }
   }

   bool GEditBox::Font(const GString& in_Font, INT32 in_iSize)
   {
      if(GLabel::Font(in_Font, in_iSize))
      {
         if(m_pFont)
         {
            DeleteObject(m_pFont);
            m_pFont = NULL;
         }

         m_pFont = CreateFontW(-m_iFontSize, 0, 0, 0, FW_DONTCARE, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                               OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY,
                               DEFAULT_PITCH | FF_DONTCARE, in_Font.c_str());
         SelectObject(m_pHDC, m_pFont);

         TEXTMETRICW l_Metrics;
         if(!GetTextMetricsW(m_pHDC, &l_Metrics))
         {
            OUTLINETEXTMETRICW l_Outline;
            // BUG: A zero buffer size leaves the outline metrics below uninitialized.
            GetOutlineTextMetricsW(m_pHDC, 0, &l_Outline);
            m_iLineHeight = l_Outline.otmTextMetrics.tmHeight + l_Outline.otmTextMetrics.tmExternalLeading;
            m_iCaretHeight = l_Outline.otmTextMetrics.tmHeight;
            m_bTrueTypeFont = true;
         }
         else
         {
            m_iLineHeight = l_Metrics.tmHeight + l_Metrics.tmExternalLeading;
            m_iCaretHeight = l_Metrics.tmHeight;
            m_bTrueTypeFont = false;
         }
         m_CaretTransform->Size().Y = static_cast<REAL32>(m_iLineHeight);
         return true;
      }
      return false;
   }

   INT32 GEditBox::GetCharWidthAt(CharIndex in_iPosition) const
   {
      INT32 l_iWidth = 0;
      const wchar_t l_Character = m_sText[in_iPosition];
      GetCharWidth32W(m_pHDC, l_Character, l_Character, &l_iWidth);
      return l_iWidth;
   }

   void GEditBox::CalculateCaretPosition()
   {
      m_iCaretPositionX = m_TextOffset.x;
      if(m_iPosInString > m_sRealText.length())
         m_iPosInString = 0;

      if(!m_bMultiline)
      {
         if(m_bTrueTypeFont)
         {
            ABC l_Width;
            GetCharABCWidthsW(m_pHDC, L'A', L'A', &l_Width);
         }
         else
         {
            for(INT32 l_Index = 0; l_Index < static_cast<INT32>(m_iPosInString); ++l_Index)
               m_iCaretPositionX += GetCharWidthAt(l_Index);
         }

         if(m_iCaretPositionX > Width())
         {
            CGFX_Transform_2D_Itf* l_pTransform = static_cast<CGFX_Transform_2D_Itf*>(m_pTextModel->Get_Transform());
            const REAL32 l_fOffset = Width() - static_cast<REAL64>(m_iCaretPositionX) - 2.0;
            l_pTransform->Position().X = l_fOffset;
            const REAL32 l_fWidth = static_cast<REAL32>(m_pText2D->Width());
            l_pTransform->Size().X = l_fWidth;
         }
      }
      else
      {
         for(INT32 l_Index = 0; l_Index < static_cast<INT32>(m_iPosInString); ++l_Index)
         {
            if(!m_bTrueTypeFont)
               m_iCaretPositionX += GetCharWidthAt(l_Index);
            if(m_iCaretPositionX > Width())
               m_iCaretPositionX = m_TextOffset.x;
         }
      }
   }

   void GEditBox::RefreshCaretPostion()
   {
      CGFX_Transform_2D_Itf* l_pTransform = static_cast<CGFX_Transform_2D_Itf*>(m_pTextModel->Get_Transform());
      const INT32 l_iX = static_cast<INT32>(l_pTransform->Position().X.Value());
      INT32 l_iY = static_cast<INT32>(l_pTransform->Position().Y.Value());
      GVector2D<INT32> l_Position;
      if(m_pText2D->Height())
      {
         REAL32 l_fLastLine = static_cast<REAL32>(m_pText2D->Height()) / m_iLineHeight;
         l_fLastLine = floor(l_fLastLine);
         if(m_pText2D->Height() % m_iLineHeight == 0)
            l_fLastLine -= 1.0;
         l_Position.y = l_iY + static_cast<INT32>(l_fLastLine) * m_iLineHeight;
      }
      else
         l_Position.y = l_iY;
      if(m_iCaretPositionX <= 0)
         m_iCaretPositionX = m_TextOffset.x;

      l_Position.x = l_iX + m_iCaretPositionX - m_TextOffset.x;
      CGFX_Transform_2D_Itf* l_pChildTransform =
         static_cast<CGFX_Transform_2D_Itf*>(m_pModel->Get_Child(0)->Get_Transform());
      l_pChildTransform->Position().X = static_cast<REAL32>(l_iX);
      m_CaretTransform->Position() = RelativeToAbsolute(l_Position);
      m_CaretTrack->Set_Start_Time(g_Joshua.GUIManager()->Scene()->Get_Animation_System()->Get_Animation_Time());
   }

   void GEditBox::MoveCaret(ECaretMoves::ENUM in_Move)
   {
      switch(in_Move)
      {
      case ECaretMoves::Next:
         if(m_iPosInString >= m_sRealText.length())
            return;
         ++m_iPosInString;
         break;
      case ECaretMoves::Prev:
         if(!m_iPosInString)
            return;
         --m_iPosInString;
         break;
      case ECaretMoves::Begin:
         m_iPosInString = 0;
         break;
      case ECaretMoves::End:
         m_iPosInString = m_sRealText.length();
         break;
      default:
         return;
      }
      Text(m_sRealText);
   }

   EEventStatus::Enum GEditBox::OnChar(const GEventData& in_EventData, GBaseObject*)
   {
      const INT16 l_Character = in_EventData.Key();
      if(l_Character < 32)
      {
         switch(l_Character)
         {
         case VK_BACK:
            if(m_iPosInString)
            {
               if(m_sRealText.length() <= 1)
               {
                  m_sRealText.clear();
                  m_iPosInString = 0;
               }
               else
                  m_sRealText.erase(--m_iPosInString, 1);
            }
            break;
         case VK_RETURN:
         {
            GBaseObject* l_pOwner = m_pOwner;
            g_Joshua.GUIManager()->Focus(l_pOwner);
            return EEventStatus::Callback;
         }
         }
      }
      else
      {
         if(m_iMaxLength && m_iMaxLength <= m_sRealText.length())
            return EEventStatus::Handled;
         wchar_t l_Text[2];
         l_Text[0] = static_cast<wchar_t>(l_Character);
         l_Text[1] = L'\0';
         m_sRealText.insert(m_iPosInString++, l_Text);
      }
      Text(m_sRealText);
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GEditBox::OnKeyDown(const GEventData& in_EventData, GBaseObject*)
   {
      switch(in_EventData.Key())
      {
      case VK_ESCAPE:
         return EEventStatus::Callback;
      case VK_LEFT:
         MoveCaret(ECaretMoves::Prev);
         break;
      case VK_RIGHT:
         MoveCaret(ECaretMoves::Next);
         break;
      case VK_END:
         MoveCaret(ECaretMoves::End);
         break;
      case VK_DELETE:
         if(m_iPosInString < m_sRealText.length())
         {
            if(m_sRealText.length() <= 1)
               m_sRealText.clear();
            else
               m_sRealText.erase(m_iPosInString, 1);
         }
         Text(m_sRealText);
         break;
      }
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GEditBox::OnKeyUp(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GEditBox::OnHotkey(const GEventData& in_EventData, GBaseObject*)
   {
      if(in_EventData.Key() != VK_HOME)
         return EEventStatus::NotHandled;
      MoveCaret(ECaretMoves::Begin);
      return EEventStatus::Handled;
   }

   bool GEditBox::OnGotFocus(const GBaseObject*, GBaseObject*)
   {
      if(Enabled())
      {
         RegisterHotKey();
         GEventData l_Event;
         l_Event.Data = this;
         FireCustomEvent(c_iOnEditBoxEditBegin, l_Event, true, this);
         MoveCaret(ECaretMoves::End);
         m_CaretModel->Visibility() = 1.f;
      }
      return false;
   }

   bool GEditBox::OnLoseFocus(const GBaseObject*, GBaseObject*)
   {
      if(Enabled())
      {
         GEventData l_Event;
         l_Event.Data = this;
         FireCustomEvent(c_iOnEditBoxEditEnd, l_Event, true, this);
         m_CaretModel->Visibility() = 0.f;
      }
      UnregisterHotKey();
      return false;
   }

   void GEditBox::RegisterHotKey()
   {
      UnregisterHotKey();
      m_pRegHotKeyObject = g_Joshua.GUIManager()->Hotkeys.UnregisterKey(VK_HOME);
      g_Joshua.GUIManager()->Hotkeys.Register(GKeyboardInfo(VK_HOME, false, false, false), this);
   }

   void GEditBox::UnregisterHotKey()
   {
      g_Joshua.GUIManager()->Hotkeys.UnregisterHotkeysBoundTo(this);
      if(m_pRegHotKeyObject)
      {
         g_Joshua.GUIManager()->Hotkeys.Register(GKeyboardInfo(VK_HOME, false, false, false), m_pRegHotKeyObject);
         m_pRegHotKeyObject = NULL;
      }
   }
}
}
