#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace GUI
{
   const GString GComboBox::TypeName(L"g_def_combo");

   GComboBox::GComboBox()
   {
      m_pListBox = NULL;
      m_pEditBox = NULL;
      m_pButton = NULL;
      m_pOwner = NULL;
   }

   GComboBox::~GComboBox()
   {
   }

   GBaseObject* GComboBox::New()
   {
      return new GComboBox;
   }

   bool GComboBox::OnCreate()
   {
      GUIContainer::OnCreate();
      return CreateCboObjects(true);
   }

   bool GComboBox::OnDestroy()
   {
      GUIContainer::OnDestroy();
      g_Joshua.GUIManager()->ReleaseObject(m_pListBox);
      return true;
   }

   bool GComboBox::CreateCboObjects(bool in_bWithListBox)
   {
      GString l_Value;
      l_Value = Property(COMBO_EDIT_TYPE);
      if(l_Value == INEXISTANT_VALUE || l_Value == L"")
         l_Value = GEditBox::TypeName;
      m_pEditBox = static_cast<GEditBox*>(CREATE_GUI_OBJECT(l_Value, L"Edit", this, true, false));
      if(!m_pEditBox)
         return false;

      l_Value = Property(COMBO_BUTTON_TYPE);
      if(l_Value == INEXISTANT_VALUE || l_Value == L"")
         l_Value = GButton::TypeName;
      m_pButton = static_cast<GButton*>(CREATE_GUI_OBJECT(l_Value, L"Button", this, true, false));
      if(!m_pButton)
         return false;

      l_Value = Property(COMBO_BTN_WIDTH);
      if(l_Value == INEXISTANT_VALUE || l_Value == L"")
         l_Value = GString(17);
      const INT16 l_iButtonWidth = static_cast<INT16>(l_Value.ToINT32());
      l_Value = Property(COMBO_DROP_SIZE);
      if(l_Value == INEXISTANT_VALUE || l_Value == L"")
         l_Value = GString(COMBO_DEFAULT_DROP_SIZE);
      m_iDropSize = static_cast<INT16>(l_Value.ToINT32());

      if(in_bWithListBox)
      {
         l_Value = Property(COMBO_LIST_TYPE);
         if(l_Value == INEXISTANT_VALUE || l_Value == L"")
            l_Value = GListBox::TypeName;
         m_pListBox = static_cast<GListBox*>(CREATE_GUI_OBJECT(l_Value, Name() + L"List", NULL, false, false));
         if(!m_pListBox)
            return false;
         m_pListBox->Owner(this);
         m_pListBox->Size(Width(), m_iDropSize);
      }

      m_pEditBox->Position(0, 0);
      const INT32 l_iHeight = Height();
      m_pEditBox->Size(Width() - l_iButtonWidth, l_iHeight);
      m_pButton->Position(Width() - l_iButtonWidth, 0);
      m_pButton->Size(l_iButtonWidth, Height());
      m_pButton->BringToFront();
      Focusable(true);
      return true;
   }

   void GComboBox::OnResize()
   {
      if(m_pButton)
      {
         const INT32 l_iButtonWidth = m_pButton->Width();
         m_pButton->Position(Width() - static_cast<INT16>(l_iButtonWidth), 0);
         m_pButton->Size(static_cast<INT16>(l_iButtonWidth), Height());
         m_pButton->BringToFront();
         if(m_pEditBox)
         {
            m_pEditBox->Position(0, 0);
            m_pEditBox->Size(Width() - static_cast<INT16>(l_iButtonWidth), Height());
         }
      }
      if(m_pListBox)
         m_pListBox->Size(Width(), m_pListBox->Height());
   }

   void GComboBox::DropSize(INT32 in_iSize)
   {
      m_iDropSize = in_iSize;
      if(in_iSize > 0)
         m_pListBox->Size(Width(), m_iDropSize);
   }

   INT32 GComboBox::DropSize()
   {
      return m_iDropSize;
   }

   void GComboBox::Enabled(bool in_bEnabled)
   {
      if(m_pButton && m_bEnabled != in_bEnabled)
      {
         m_bEnabled = in_bEnabled;
         m_pButton->Enabled(in_bEnabled);
         m_pEditBox->Enabled(m_bEnabled);
      }
   }

   bool GComboBox::Update()
   {
      return m_pListBox->Update();
   }

   void GComboBox::Clear()
   {
      {
         const GString l_Text("");
         m_pEditBox->Text(l_Text);
      }
      m_pListBox->Clear();
   }

   GListBox::GRow* GComboBox::Add_Item(const GString& in_Item, UINT32 in_iAdditionalID)
   {
      GListBox::GRow* l_pRow = m_pListBox->Insert_New_Row(in_iAdditionalID);
      if(!l_pRow)
         return NULL;
      m_pListBox->GetRowLabel(l_pRow)->Text(in_Item);
      if(m_iDropSize < 0)
      {
         const INT32 l_RowCount = m_pListBox->Get_Nb_Rows();
         const UINT32 l_RowHeight = static_cast<UINT32>(l_pRow->Object()->Height());
         m_pListBox->Height(l_RowCount * l_RowHeight);
      }
      return l_pRow;
   }

   GString GComboBox::Selected_Content() const
   {
      return m_sContent;
   }

   GListBox::GRow* GComboBox::SelectedRow() const
   {
      const vector<INT32>& l_Items = m_pListBox->Get_Selected_Item();
      if(l_Items.size() > 0)
         return m_pListBox->Get_Row_At(l_Items[0]);
      return NULL;
   }

   void GComboBox::Selected_Content(const GString& in_Content, bool in_bCallEvent)
   {
      m_pEditBox->Text(in_Content);
      m_pEditBox->Update();
      m_sContent = in_Content;
      if(in_bCallEvent && m_pOwner)
      {
         GEventData l_Event;
         l_Event.Data = this;
         m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxSelectionEvent, l_Event, true, this);
      }
   }

   void GComboBox::Selected_Content(INT32 in_iRow, bool in_bCallEvent)
   {
      GListBox::GRow* l_pRow = m_pListBox->Get_Row_At(in_iRow);
      if(l_pRow)
      {
         m_pListBox->m_iSelectedRow.clear();
         m_pListBox->m_iSelectedRow.push_back(in_iRow);
         {
            vector<INT32> l_Items;
            l_Items.push_back(in_iRow);
            m_pListBox->Select_Items(l_Items, in_bCallEvent);
         }
         if(m_pListBox->LabelText().empty())
            Selected_Content(static_cast<GLabel*>(l_pRow->Object())->Text(), false);
         else
            Selected_Content(static_cast<GLabel*>(l_pRow->Object()->Child(m_pListBox->LabelText()))->Text(), false);
      }
   }

   EEventStatus::Enum GComboBox::OnMouseDown(const GEventData& in_EventData, GBaseObject*)
   {
      if(Enabled())
      {
         CGFX_Renderer_Init_Mode l_Mode;
         g_Joshua.Renderer()->Get_Current_Mode(&l_Mode);
         const GVector2D<INT32> l_Position = RelativeToAbsolute(GVector2D<INT32>(0, 0));
         if(l_Position.y + Height() + m_pListBox->Height() < l_Mode.m_Resolution.y)
            m_pListBox->Position(static_cast<INT16>(l_Position.x), static_cast<INT16>(l_Position.y) + Height());
         else
            m_pListBox->Position(static_cast<INT16>(l_Position.x), static_cast<INT16>(l_Position.y) - m_pListBox->Height());

         GEventData l_Event;
         l_Event.Data = this;
         if(!m_pListBox->Visible())
         {
            m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxBeforeOpen, l_Event);
            m_pListBox->Show();
            m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxAfterOpen, l_Event);
            m_pListBox->Update();
         }
         else if(in_EventData.InitialRecipient != m_pListBox && in_EventData.InitialRecipient->Owner() != m_pListBox)
         {
            m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxBeforeClose, l_Event);
            m_pListBox->Hide();
            m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxAfterClose, l_Event);
         }
         m_pListBox->BringToFront();
      }
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GComboBox::OnMouseClick(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GComboBox::OnMouseOver(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GComboBox::OnMouseOut(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GComboBox::OnKeyDown(const GEventData& in_EventData, GBaseObject* in_pCaller)
   {
      if(m_pListBox && m_pListBox->Visible())
         return m_pListBox->OnKeyDown(in_EventData, in_pCaller);
      return EEventStatus::Callback;
   }

   bool GComboBox::OnLoseFocus(const GBaseObject* in_pFocusTo, GBaseObject* in_pCaller)
   {
      GEventData l_Event;
      l_Event.Data = this;
      if(m_pListBox && m_pListBox->Visible() && in_pFocusTo->Owner() != this && in_pFocusTo->Owner() != m_pListBox)
      {
         m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxBeforeClose, l_Event);
         m_pListBox->Hide();
         m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxAfterClose, l_Event);
      }
      if(in_pCaller)
         return true;
      return false;
   }

   EEventStatus::Enum GComboBox::OnCustomEvent(UINT32 in_iEvent, const GEventData& in_EventData, GBaseObject* in_pCaller)
   {
      if(in_iEvent == ECustomEvents::OnListItemSelected)
      {
         GListBox* l_pSource = static_cast<GListBox*>(in_EventData.Data);
         const vector<INT32>& l_Items = l_pSource->Get_Selected_Item();
         if(!l_Items.empty())
         {
            GListBox::GRow* l_pRow = l_pSource->Get_Row_At(l_Items.front());
            if(!l_pRow || !l_pRow->Object()->Enabled())
               return EEventStatus::NotHandled;

            if(m_pListBox->LabelText().empty())
               m_sContent = static_cast<GLabel*>(l_pRow->Object())->Text();
            else
               m_sContent = static_cast<GLabel*>(l_pRow->Object()->Child(m_pListBox->LabelText()))->Text();
            m_pEditBox->Text(m_sContent);
            m_pEditBox->Update();

            GEventData l_Event;
            l_Event.Data = this;
            m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxBeforeClose, l_Event);
            m_pListBox->Hide();
            m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxAfterClose, l_Event);
            if(m_pOwner)
            {
               return m_pOwner->FireCustomEvent(ECustomEvents::OnComboBoxSelectionEvent, l_Event, true, this) ?
                  EEventStatus::Handled : EEventStatus::NotHandled;
            }
            return EEventStatus::Error;
         }
         return EEventStatus::Handled;
      }
      return in_pCaller ? EEventStatus::Callback : EEventStatus::NotHandled;
   }
}
}
