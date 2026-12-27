#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_texture_itf.h"
#include "../includes/GFX/golem_gfx_window_itf.h"

namespace SDK
{
namespace GUI
{
   namespace
   {
      CGFX_Texture_Itf* ButtonImage(GButton* in_pButton)
      {
         GFX::GWindow* l_pWindow = static_cast<GFX::GWindow*>(in_pButton->Model()->Get_Primitive());
         return l_pWindow->GetImage();
      }

      UINT32 ScrollEvent(EScrollType::Enum in_Type)
      {
         return in_Type == EScrollType::Vertical ? ECustomEvents::OnScrollVertical : ECustomEvents::OnScrollHorizontal;
      }
   }

   const GString GVScrollBar::TypeName(L"g_def_vscrl");
   const GString GHScrollBar::TypeName(L"g_def_hscrl");
   GScroll_Bar::GScrollTimerParams GScroll_Bar::ScrollTimerParams;

   GScroll_Bar::GScroll_Bar(EScrollType::Enum in_Type)
      : m_ScrollType(in_Type), m_pButtonLT(NULL), m_pButtonRB(NULL), m_pButtonCR(NULL), m_pButtonTZ(NULL),
        m_iLargeChange(10), m_iSmallChange(1), m_iMaximum(100), m_iMinimum(0), m_iValue(0),
        m_bEmbedded(false), m_bInitialized(false)
   {
   }

   GScroll_Bar::~GScroll_Bar()
   {
   }

   GVScrollBar::GVScrollBar()
      : GScroll_Bar(EScrollType::Vertical)
   {
   }

   GBaseObject* GVScrollBar::New()
   {
      return new GVScrollBar;
   }

   GHScrollBar::GHScrollBar()
      : GScroll_Bar(EScrollType::Horizontal)
   {
   }

   GBaseObject* GHScrollBar::New()
   {
      return new GHScrollBar;
   }

   bool GScroll_Bar::OnCreate()
   {
      GFrame::OnCreate();
      INT32 l_Minimum = 0;
      INT32 l_Maximum = 0;
      INT32 l_SmallChange = 0;
      INT32 l_LargeChange = 0;
      INT32 l_Value = 0;
      GString l_Property;
      if((l_Property = Property(SCROLL_MINIMUM_NAME)) != "")
         l_Minimum = l_Property.ToINT32();
      if((l_Property = Property(SCROLL_MAXIMUM_NAME)) != "")
         l_Maximum = l_Property.ToINT32();
      if((l_Property = Property(SCROLL_LARGE_CHANGE_NAME)) != "")
         l_LargeChange = l_Property.ToINT32();
      if((l_Property = Property(SCROLL_SMALL_CHANGE_NAME)) != "")
         l_SmallChange = l_Property.ToINT32();
      if((l_Property = Property(SCROLL_VALUE_NAME)) != "")
         l_Value = l_Property.ToINT32();

      m_sButtonLTName = Property(SCROLL_BUTTON_ONE_NAME);
      if(m_sButtonLTName == "")
         m_sButtonLTName = GButton::TypeName;
      m_sButtonRBName = Property(SCROLL_BUTTON_TWO_NAME);
      if(m_sButtonRBName == "")
         m_sButtonRBName = GButton::TypeName;
      m_sButtonCursorName = Property(SCROLL_CURSOR_NAME);
      if(m_sButtonCursorName == "")
         m_sButtonCursorName = GButton::TypeName;
      m_sButtonTrackerName = Property(SCROLL_TRACKER_NAME);
      if(m_sButtonTrackerName == "")
         m_sButtonTrackerName = GButton::TypeName;

      Initialize(m_pParent, l_Minimum, l_Maximum, l_SmallChange, l_LargeChange, l_Value);
      return true;
   }

   bool GScroll_Bar::Initialize(GBaseObject* in_pOwner, INT32 in_iMinimum, INT32 in_iMaximum,
                                INT32 in_iSmallChange, INT32 in_iLargeChange, INT32 in_iValue)
   {
      m_pOwner = in_pOwner;
      m_iMinimum = in_iMinimum;
      m_iMaximum = in_iMaximum;
      m_iSmallChange = in_iSmallChange;
      m_iLargeChange = in_iLargeChange;
      m_bInitialized = true;

      if(Width() <= 0)
         Width(SCROLLBAR_DEFAULT_THICKNESS);
      if(Height() <= 0)
         Height(SCROLLBAR_DEFAULT_THICKNESS);

      if(m_bEmbedded)
      {
         switch(m_ScrollType)
         {
         case EScrollType::Vertical:
            Height(m_pParent->Height());
            GBaseObject::Position(m_pParent->Width() - Width(), 0);
            break;
         case EScrollType::Horizontal:
            Width(m_pParent->Width());
            GBaseObject::Position(0, m_pParent->Height() - Height());
            break;
         }
      }
      else
      {
         GBaseObject::Position(Left(), Top());
      }

      if(!m_pButtonLT)
         m_pButtonLT = static_cast<GButton*>(CREATE_GUI_OBJECT(m_sButtonLTName, SCROLLBAR_LT_BUTTON_NAME, this, true, true));
      m_pButtonLT->BringToFront();
      if(!m_pButtonRB)
         m_pButtonRB = static_cast<GButton*>(CREATE_GUI_OBJECT(m_sButtonRBName, SCROLLBAR_RB_BUTTON_NAME, this, true, true));
      m_pButtonRB->BringToFront();
      if(!m_pButtonCR)
         m_pButtonCR = static_cast<GButton*>(CREATE_GUI_OBJECT(m_sButtonCursorName, SCROLLBAR_CR_BUTTON_NAME, this, true, false));
      m_pButtonCR->BringToFront();
      if(!m_pButtonTZ)
         m_pButtonTZ = static_cast<GButton*>(CREATE_GUI_OBJECT(m_sButtonTrackerName, SCROLLBAR_TZ_BUTTON_NAME, this, true, false));

      Value(in_iValue);
      return true;
   }

   void GScroll_Bar::OnShow()
   {
      GBaseObject::OnShow();
      Update();
   }

   bool GScroll_Bar::Update()
   {
      if(!m_bInitialized)
         return false;

      const INT32 l_Range = m_iMaximum - m_iMinimum;
      INT32 l_Page = m_iLargeChange;
      if(l_Page > l_Range - 1)
         l_Page = l_Range - 1;
      if(l_Page <= 0)
         l_Page = 1;
      INT32 l_MinCursorLength = 0;
      INT32 l_TrackLength = 0;
      m_pButtonLT->Position(0, 0);
      switch(m_ScrollType)
      {
      case EScrollType::Vertical:
      {
         CGFX_Texture_Itf* l_pTexture = ButtonImage(m_pButtonCR);
         if(l_pTexture)
            l_MinCursorLength = static_cast<INT16>(l_pTexture->PartialHeight());
         INT32 l_ArrowLength;
         l_pTexture = ButtonImage(m_pButtonLT);
         if(l_pTexture)
         {
            l_ArrowLength = static_cast<INT16>(l_pTexture->PartialHeight());
            if(Height() < 2 * l_ArrowLength)
               l_ArrowLength = Height() / 2;
         }
         else
            l_ArrowLength = 0;

         INT32 l_Width = Width();
         m_pButtonLT->Size(l_Width, l_ArrowLength);
         l_Width = Width();
         m_pButtonRB->Size(l_Width, l_ArrowLength);
         const INT32 l_Bottom = Height() - l_ArrowLength;
         m_pButtonRB->Position(0, l_Bottom);
         l_TrackLength = Height() - 2 * l_ArrowLength;
         m_pButtonTZ->Position(0, l_ArrowLength);
         l_Width = Width();
         m_pButtonTZ->Size(l_Width, l_TrackLength);
         break;
      }
      case EScrollType::Horizontal:
      {
         CGFX_Texture_Itf* l_pTexture = ButtonImage(m_pButtonCR);
         if(l_pTexture)
            l_MinCursorLength = static_cast<INT16>(l_pTexture->PartialWidth());
         INT32 l_ArrowLength;
         l_pTexture = ButtonImage(m_pButtonLT);
         if(l_pTexture)
         {
            l_ArrowLength = static_cast<INT16>(l_pTexture->PartialWidth());
            if(Width() < 2 * l_ArrowLength)
               l_ArrowLength = Width() / 2;
         }
         else
            l_ArrowLength = 0;

         INT32 l_Height = Height();
         m_pButtonLT->Size(l_ArrowLength, l_Height);
         l_Height = Height();
         m_pButtonRB->Size(l_ArrowLength, l_Height);
         const INT32 l_Right = Width() - l_ArrowLength;
         m_pButtonRB->Position(l_Right, 0);
         l_TrackLength = Width() - 2 * l_ArrowLength;
         m_pButtonTZ->Position(l_ArrowLength, 0);
         l_Height = Height();
         m_pButtonTZ->Size(l_TrackLength, l_Height);
         break;
      }
      }

      bool l_bShowCursor = false;
      INT32 l_ThumbLeft;
      INT32 l_ThumbTop;
      INT32 l_ThumbWidth;
      INT32 l_ThumbHeight;
      if(l_Range)
      {
         INT32 l_ThumbLength = l_Page * l_TrackLength / l_Range;
         if(l_ThumbLength < l_MinCursorLength)
            l_ThumbLength = l_MinCursorLength;
         const INT32 l_Offset = static_cast<INT16>((m_iValue - m_iMinimum) * (l_TrackLength - l_ThumbLength) / l_Range);
         switch(m_ScrollType)
         {
         case EScrollType::Vertical:
         {
            l_bShowCursor = Height() > l_MinCursorLength + 2 * m_pButtonLT->Height();
            if(l_bShowCursor)
            {
               l_ThumbLeft = 0;
               l_ThumbWidth = Width();
               l_ThumbHeight = l_ThumbLength;
               l_ThumbTop = m_pButtonLT->Height() + l_Offset;
            }
            break;
         }
         case EScrollType::Horizontal:
         {
            l_bShowCursor = Width() > l_MinCursorLength + 2 * m_pButtonLT->Width();
            if(l_bShowCursor)
            {
               l_ThumbTop = 0;
               l_ThumbWidth = l_ThumbLength;
               l_ThumbHeight = Height();
               l_ThumbLeft = m_pButtonLT->Width() + l_Offset;
            }
            break;
         }
         }
      }
      if(l_bShowCursor)
      {
         m_pButtonCR->Position(l_ThumbLeft, l_ThumbTop);
         m_pButtonCR->Size(l_ThumbWidth, l_ThumbHeight);
         if(!m_pButtonCR->Visible() && Visible())
            m_pButtonCR->Show();
      }
      else if(m_pButtonCR->Visible())
         m_pButtonCR->Hide();

      m_pButtonCR->Focusable(false);
      m_pButtonLT->Focusable(false);
      m_pButtonRB->Focusable(false);
      m_pButtonTZ->Focusable(false);
      return true;
   }

   void GScroll_Bar::LargeChange(INT32 in_iChange)
   {
      m_iLargeChange = in_iChange;
      Update();
   }

   void GScroll_Bar::SmallChange(INT32 in_iChange)
   {
      m_iSmallChange = in_iChange;
      Update();
   }

   void GScroll_Bar::Maximum(INT32 in_iMaximum)
   {
      m_iMaximum = in_iMaximum;
      Update();
   }

   void GScroll_Bar::Minimum(INT32 in_iMinimum)
   {
      m_iMinimum = in_iMinimum;
      Update();
   }

   void GScroll_Bar::Value(INT32 in_iValue)
   {
      if(in_iValue < m_iMinimum)
         in_iValue = m_iMinimum;
      if(in_iValue > m_iMaximum)
         in_iValue = m_iMaximum;
      m_iValue = in_iValue;
      Update();
   }

   INT32 GScroll_Bar::LargeChange()
   {
      return m_iLargeChange;
   }

   INT32 GScroll_Bar::SmallChange()
   {
      return m_iSmallChange;
   }

   INT32 GScroll_Bar::Maximum()
   {
      return m_iMaximum;
   }

   INT32 GScroll_Bar::Minimum()
   {
      return m_iMinimum;
   }

   INT32 GScroll_Bar::Value()
   {
      return m_iValue;
   }

   void GScroll_Bar::OnDrag(const GEventData&, const GVector2D<INT32>&, const GVector2D<INT32>& in_Relative)
   {
      INT32 l_Travel = 0;
      INT32 l_Delta = 0;
      INT32 l_Perpendicular = 0;
      INT32 l_Thickness = 0;
      switch(m_ScrollType)
      {
      case EScrollType::Vertical:
      {
         l_Perpendicular = in_Relative.x;
         l_Thickness = Width();
         const INT32 l_ArrowLength = m_pButtonLT->Height();
         const INT32 l_TrackLength = Height() - 2 * l_ArrowLength;
         l_Travel = l_TrackLength - m_pButtonCR->Height();
         l_Delta = in_Relative.y;
         break;
      }
      case EScrollType::Horizontal:
      {
         l_Perpendicular = in_Relative.y;
         l_Thickness = Height();
         const INT32 l_ArrowLength = m_pButtonLT->Width();
         const INT32 l_TrackLength = Width() - 2 * l_ArrowLength;
         l_Travel = l_TrackLength - m_pButtonCR->Width();
         l_Delta = in_Relative.x;
         break;
      }
      }

      INT32 l_Value;
      if(l_Perpendicular >= -SCROLLBAR_DEFAULT_CURSOR_EVENT_ZONE &&
         l_Perpendicular <= l_Thickness + SCROLLBAR_DEFAULT_CURSOR_EVENT_ZONE)
      {
         if(l_Travel <= 0)
            return;
         l_Value = m_iMinimum + m_iOrigValue + l_Delta * (m_iMaximum - m_iMinimum) / l_Travel;
         if(l_Value < m_iMinimum)
            l_Value = m_iMinimum;
         if(l_Value > m_iMaximum)
            l_Value = m_iMaximum;
      }
      else
      {
         l_Value = m_iOrigValue;
      }
      if(l_Value != m_iValue)
      {
         Value(l_Value);
         GEventData l_Data;
         l_Data.Data = reinterpret_cast<void*>(m_iValue);
         m_pOwner->FireCustomEvent(ScrollEvent(m_ScrollType), l_Data, false, this);
      }
   }

   EEventStatus::Enum GScroll_Bar::OnMouseDown(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      if(!m_bInitialized)
         return EEventStatus::Error;
      if(!in_pCaller)
         return EEventStatus::Handled;
      if(!in_Data.Mouse.Actor.Bits.Left && !in_Data.Mouse.WheelDelta)
         return EEventStatus::Callback;

      in_pCaller->OnMouseDown(in_Data);
      if(in_pCaller == m_pButtonCR)
      {
         m_iOrigValue = m_iValue;
         Drag();
         return EEventStatus::Handled;
      }
      if(in_pCaller != ScrollTimerParams.m_pButton && !in_Data.Mouse.WheelDelta)
      {
         ScrollTimerParams.m_pButton = in_pCaller;
         ScrollTimerParams.m_EventData = in_Data;
         ScrollTimerParams.m_pScrollbar = this;
         ScrollTimerParams.m_iTimerCounter = 0;
         ScrollTimerParams.m_TimerID = SetTimer(NULL, 10000, 100, TimerProc);
      }

      if(in_pCaller == m_pButtonLT)
      {
         if(m_iValue > m_iMinimum)
         {
            if(m_iValue - m_iSmallChange <= m_iMinimum)
               Value(m_iMinimum);
            else
               Value(m_iValue - m_iSmallChange);
         }
         else
            return EEventStatus::Handled;
      }
      else if(in_pCaller == m_pButtonRB)
      {
         if(m_iValue < m_iMaximum)
         {
            if(m_iValue + m_iSmallChange >= m_iMaximum)
               Value(m_iMaximum);
            else
               Value(m_iValue + m_iSmallChange);
         }
         else
            return EEventStatus::Handled;
      }
      else if(in_pCaller == m_pButtonTZ)
      {
         bool l_bPageBack = false;
         switch(m_ScrollType)
         {
         case EScrollType::Vertical:
         {
            const INT32 l_Top = m_pButtonCR->Top();
            l_bPageBack = in_Data.Y() < l_Top - m_pButtonLT->Height();
            if(!l_bPageBack)
            {
               const INT32 l_CursorTop = m_pButtonCR->Top();
               const INT32 l_Start = l_CursorTop - m_pButtonLT->Height();
               if(in_Data.Y() < l_Start + m_pButtonCR->Height())
                  return EEventStatus::Handled;
            }
            break;
         }
         case EScrollType::Horizontal:
         {
            const INT32 l_Left = m_pButtonCR->Left();
            l_bPageBack = in_Data.X() < l_Left - m_pButtonLT->Width();
            if(!l_bPageBack)
            {
               const INT32 l_CursorLeft = m_pButtonCR->Left();
               const INT32 l_Start = l_CursorLeft - m_pButtonLT->Width();
               if(in_Data.X() < l_Start + m_pButtonCR->Width())
                  return EEventStatus::Handled;
            }
            break;
         }
         }
         if(l_bPageBack)
            Value(m_iValue - m_iLargeChange >= m_iMinimum ? m_iValue - m_iLargeChange : m_iMinimum);
         else
            Value(m_iValue + m_iLargeChange <= m_iMaximum ? m_iValue + m_iLargeChange : m_iMaximum);
      }

      GEventData l_Data;
      l_Data.Data = reinterpret_cast<void*>(m_iValue);
      m_pOwner->FireCustomEvent(ScrollEvent(m_ScrollType), l_Data, false, this);
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GScroll_Bar::OnMouseUp(const GEventData&, GBaseObject*)
   {
      if(ScrollTimerParams.m_pButton)
      {
         ScrollTimerParams.m_pButton = NULL;
         ScrollTimerParams.m_pScrollbar = NULL;
         KillTimer(NULL, ScrollTimerParams.m_TimerID);
      }
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GScroll_Bar::OnMouseClick(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GScroll_Bar::OnMouseWheel(const GEventData& in_Data, GBaseObject*)
   {
      if(in_Data.Mouse.WheelDelta)
      {
         for(INT32 l_Repeat = 0; l_Repeat < 3; ++l_Repeat)
            OnMouseDown(in_Data, in_Data.Mouse.WheelDelta > 0 ? m_pButtonLT : m_pButtonRB);
      }
      return EEventStatus::Handled;
   }

   VOID CALLBACK GScroll_Bar::TimerProc(HWND, UINT, UINT_PTR, DWORD)
   {
      if(ScrollTimerParams.m_iTimerCounter < 4)
      {
         ++ScrollTimerParams.m_iTimerCounter;
         return;
      }
         if(ScrollTimerParams.m_pButton->ContainsPoint(g_Joshua.GUIManager()->MousePosition()))
         {
            ScrollTimerParams.m_EventData.Mouse.Position = ScrollTimerParams.m_pButton->AbsoluteToRelative(g_Joshua.GUIManager()->MousePosition());
            ScrollTimerParams.m_pScrollbar->OnMouseDown(ScrollTimerParams.m_EventData, ScrollTimerParams.m_pButton);
         }
   }
}
}
