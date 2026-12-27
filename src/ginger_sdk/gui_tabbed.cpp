#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace GUI
{
   const GString GTabbed::TypeName(L"g_def_tabbd");

   GTabbed::GTabbed()
   {
   }

   GTabbed::~GTabbed()
   {
   }

   GBaseObject* GTabbed::New()
   {
      return new GTabbed;
   }

   bool GTabbed::OnCreate()
   {
      GFrame::OnCreate();
      INT32 l_NameEnd = 0;
      INT32 l_NameStart = 0;
      m_iNbTabs = static_cast<INT16>(m_Children.size());
      m_iActiveTab = static_cast<INT16>(Property(TABBED_ACTIVE_TAB).ToINT32());
      m_iButtonHorPosition = static_cast<INT16>(Property(TABBED_BUTTON_OFFSET_LEFT).ToINT32());
      m_iFrameOffsetTop = static_cast<INT16>(Property(TABBED_FRAME_OFFSET_TOP).ToINT32());
      m_iButtonWidth = static_cast<INT16>(Property(TABBED_BUTTON_WIDTH).ToINT32());
      m_iButtonHeight = static_cast<INT16>(Property(TABBED_BUTTON_HEIGHT).ToINT32());
      m_iButtonDistance = static_cast<INT16>(Property(TABBED_BUTTON_DISTANCE).ToINT32());
      Width(static_cast<INT16>(Property(DIALOG_WIDTH_NODE).ToINT32()));
      Height(static_cast<INT16>(Property(DIALOG_HEIGHT_NODE).ToINT32()));

      INT16 l_ButtonLeft = m_iButtonHorPosition;
      m_pTabFrame = CREATE_GUI_OBJECT_NAMED_VISIBLE(GFrame, L"TabFrame", this);
      m_pTabFrame->ColorNormal(GColorRGBInt(0, 0, 0, 0));

      for(INT32 l_Index = 0; l_Index < m_iNbTabs; ++l_Index)
      {
         m_vTabPage.push_back(static_cast<GTabPage*>(Child(L"Tab" + GString(l_Index + 1))));
         m_vTabPage[l_Index]->Position(0, m_iButtonHeight + m_iFrameOffsetTop);
         m_vTabPage[l_Index]->Size(Width(), Height() - m_iFrameOffsetTop - m_iButtonHeight);
         m_vTabPage[l_Index]->Hide();
      }

      m_pTabFrame->Position(0, 0);
      m_pTabFrame->Size(Width(), m_iButtonHeight);
      m_pTabFrame->Show();

      const GString l_Names = Property(TABBED_TABS_NAME);
      const GString l_ButtonType = Property(TABBED_BUTTON_TYPE);
      for(INT32 l_Index = 0; l_Index < m_iNbTabs; ++l_Index)
      {
         while(l_NameEnd < static_cast<INT32>(l_Names.length()) && l_Names[l_NameEnd] != L',' && l_Names[l_NameEnd] != L'\n')
            ++l_NameEnd;
         const GString l_Name = l_Names.substr(l_NameStart, l_NameEnd - l_NameStart);

         m_vTabButtons.push_back(static_cast<GToggle*>(CREATE_GUI_OBJECT(
            l_ButtonType, GToggle::TypeName + GString(l_Index), m_pTabFrame, true, true)));
         m_vTabButtons[l_Index]->Owner(m_pTabFrame);
         m_vTabButtons[l_Index]->Position(l_ButtonLeft, 0);
         m_vTabButtons[l_Index]->Size(m_iButtonWidth, m_iButtonHeight);
         if(l_Name.ToINT32() > 0)
         {
            GString l_TranslatedName;
            g_Joshua.StringTable()->Get_String(l_Name.ToINT32(), l_TranslatedName);
            m_vTabButtons[l_Index]->Text(l_TranslatedName);
         }
         else
            m_vTabButtons[l_Index]->Text(l_Name);
         l_ButtonLeft += m_iButtonWidth + m_iButtonDistance;
         l_NameStart = ++l_NameEnd;
      }

      for(size_t l_Index = 0; l_Index < m_vTabButtons.size(); ++l_Index)
      {
         if(l_Index == static_cast<size_t>(m_iActiveTab - 1))
            m_vTabButtons[l_Index]->ToggleState(true);
         else
            m_vTabButtons[l_Index]->ToggleState(false);
      }

      m_vTabPage[m_iActiveTab - 1]->Show();
      m_vTabPage[m_iActiveTab - 1]->BringToFront();
      m_pTabFrame->BringToFront();
      return true;
   }

   bool GTabbed::OnDestroy()
   {
      return GFrame::OnDestroy();
   }

   void GTabbed::OnShow()
   {
      GBaseObject::OnShow();
   }

   INT16 GTabbed::ActiveTab()
   {
      return m_iActiveTab;
   }

   void GTabbed::ActiveTab(INT16 in_iTab)
   {
      m_iActiveTab = in_iTab;
      GEventData l_Data;
      l_Data.Mouse.Actor.Bits.Left = 1;
      l_Data.Mouse.Position = g_Joshua.GUIManager()->MousePosition();
      m_vTabButtons[in_iTab - 1]->OnMouseDown(l_Data, m_vTabButtons[m_iActiveTab - 1]);
   }

   EEventStatus::Enum GTabbed::OnMouseDown(const GEventData&, GBaseObject* in_pCaller)
   {
      if(in_pCaller)
      {
         if(in_pCaller != m_vTabButtons[m_iActiveTab - 1])
         {
            for(INT16 l_Index = 0; l_Index < static_cast<INT16>(m_vTabButtons.size()); ++l_Index)
            {
               if(m_vTabButtons[l_Index] == in_pCaller)
               {
                  m_vTabPage[m_iActiveTab - 1]->Hide();
                  ActiveTab(l_Index + 1);
                  m_vTabPage[l_Index]->Show();
                  m_pTabFrame->BringToFront();
                  return EEventStatus::Callback;
               }
            }
         }
         return EEventStatus::Callback;
      }
      return EEventStatus::NotHandled;
   }

   EEventStatus::Enum GTabbed::OnMouseClick(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseClick(in_Data, in_pCaller);
   }

   EEventStatus::Enum GTabbed::OnMouseUp(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseUp(in_Data, in_pCaller);
   }

   EEventStatus::Enum GTabbed::OnMouseWheel(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseWheel(in_Data, in_pCaller);
   }

   EEventStatus::Enum GTabbed::OnMouseOver(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GTabbed::OnMouseOut(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Handled;
   }
}
}
