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
      void SetItemPicture(CGFX_Texture_Itf*& io_pPicture, bool& io_bUse, CGFX_Texture_Itf* in_pPicture)
      {
         CGFX_Texture_Itf* l_pPrevious = io_pPicture;
         if(in_pPicture)
         {
            in_pPicture->Inc_Ref();
            io_bUse = true;
         }
         else
            io_bUse = false;
         io_pPicture = in_pPicture;
         if(l_pPrevious)
            l_pPrevious->Release();
      }
   }

   const GString GListBox::TypeName(L"g_def_lstbx");

   GListBox::GListBox()
   {
      m_iRowHeight = LISTBOX_DEFAULT_ROW_HEIGHT;
      m_iRowWidth = 0;
      m_iVisibleWidth = 0;
      m_iVisibleHeight = 0;
      m_iNbVisibleRows = 1;
      m_iFirstRowShown = 0;
      m_pLastHighlited = NULL;
      m_pVerticalScrollBar = NULL;
      m_pHorizontalScrollBar = NULL;
      m_bCreated = false;
      {
         const GString l_Label("");
         m_sLabel = l_Label;
      }
      Focusable(true);

      m_ItemPictureHighlight = NULL;
      m_ItemPictureNormal = NULL;
      m_ItemPictureSelected = NULL;
      m_ItemPictureDisabled = NULL;
      m_bUseItemColorHighlight = false;
      m_bUseItemColorNormal = false;
      m_bUseItemColorSelected = false;
      m_bUseItemColorDisabled = false;
      m_bUseItemPictureHighlight = false;
      m_bUseItemPictureNormal = false;
      m_bUseItemPictureSelected = false;
      m_bUseItemPictureDisabled = false;
      m_bUseItemFontColorHighlight = false;
      m_bUseItemFontColorNormal = false;
      m_bUseItemFontColorSelected = false;
      m_bUseItemFontColorDisabled = false;
   }

   GListBox::~GListBox()
   {
   }

   GBaseObject* GListBox::New()
   {
      return new GListBox;
   }

   bool GListBox::OnCreate()
   {
      GFrame::OnCreate();
      m_sRowType = Property(LIST_ITEM_TYPE);
      if(m_sRowType.empty() || m_sRowType == INEXISTANT_VALUE)
         m_sRowType = GLabel::TypeName;
      RowHeight(static_cast<INT16>(Property(LIST_ITEM_HEIGHT).ToINT32()));
      m_iVisibleWidth = Width();
      m_iVisibleHeight = Height();
      m_sShowHScroll = Property(DIALOG_SHOW_HSCROLL_NODE);
      m_sShowVScroll = Property(DIALOG_SHOW_VSCROLL_NODE);

      ItemPictureHighlight(g_Joshua.Client()->location() + Property(LIST_ITEM_HIGHLIGHT_PICTURE), false);
      ItemPictureNormal(g_Joshua.Client()->location() + Property(LIST_ITEM_NORMAL_PICTURE), false);
      ItemPictureSelected(g_Joshua.Client()->location() + Property(LIST_ITEM_SELECTED_PICTURE), false);
      ItemPictureDisabled(g_Joshua.Client()->location() + Property(LIST_ITEM_DISABLED_PICTURE), false);

      GColor l_Color = GetColorFromString(Property(LIST_ITEM_HIGHLIGHT_COLOR), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ItemColorHighlight(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(LIST_ITEM_NORMAL_COLOR), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ItemColorNormal(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(LIST_ITEM_SELECTED_COLOR), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ItemColorSelected(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(LIST_ITEM_DISABLED_COLOR), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ItemColorDisabled(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(LIST_ITEM_TEXT_HIGHLIGHT_COLOR), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ItemFontColorHighlight(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(LIST_ITEM_TEXT_NORMAL_COLOR), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ItemFontColorNormal(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(LIST_ITEM_TEXT_SELECTED_COLOR), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ItemFontColorSelected(l_Color.ConvertToInt(), false);
      l_Color = GetColorFromString(Property(LIST_ITEM_TEXT_DISABLED_COLOR), GString(m_iAlpha));
      if(l_Color.Type() != EColorType::COLOR_UNKNOWN)
         ItemFontColorDisabled(l_Color.ConvertToInt(), false);

      if(m_sShowHScroll != L"Hide")
      {
         GString l_Type = Property(LIST_HORIZONTAL_SCROLL_TYPE);
         if(l_Type == L"")
            l_Type = GHScrollBar::TypeName;
         SelectionMode(Property(LIST_SELECTION_MODE));
         m_pHorizontalScrollBar = static_cast<GScroll_Bar*>(CREATE_GUI_OBJECT(l_Type, L"HScroll", this, true, true));
         m_pHorizontalScrollBar->Focusable(false);
         m_pHorizontalScrollBar->Position(Width() - m_pHorizontalScrollBar->Width(), 0);
         m_pHorizontalScrollBar->Width(Width());
         m_pHorizontalScrollBar->Initialize(this, 0, 0, 1, 5, 0);
         if(m_sShowHScroll == L"Show")
            m_iVisibleHeight -= m_pHorizontalScrollBar->Height();
         else
            m_pHorizontalScrollBar->Hide();
      }

      if(m_sShowVScroll != L"Hide")
      {
         GString l_Type = Property(LIST_VERTICAL_SCROLL_TYPE);
         if(l_Type == L"")
            l_Type = GVScrollBar::TypeName;
         SelectionMode(Property(LIST_SELECTION_MODE));
         m_pVerticalScrollBar = static_cast<GScroll_Bar*>(CREATE_GUI_OBJECT(l_Type, L"VScroll", this, true, true));
         m_pVerticalScrollBar->Focusable(false);
         m_pVerticalScrollBar->Position(Width() - m_pVerticalScrollBar->Width(), 0);
         m_pVerticalScrollBar->Height(Height());
         const INT32 l_iMaximum = max(static_cast<INT32>(m_vRows.size()) - m_iNbVisibleRows, 0);
         m_pVerticalScrollBar->Initialize(this, 0, l_iMaximum, 1, m_iNbVisibleRows - 1, 0);
         if(m_sShowVScroll == L"Show")
            m_iVisibleWidth -= m_pVerticalScrollBar->Width();
         else
            m_pVerticalScrollBar->Hide();
      }

      if(Property(LIST_ITEM_TYPE) == GLabel::TypeName)
      {
         GString l_Items = Property(LIST_ITEMS);
         if(l_Items != L"")
         {
            GString l_Item(L"");
            // BUG: This tests the terminator, so a trailing newline causes an extra blank row.
            if(l_Items[l_Items.length()] != L'\n')
               l_Items = l_Items + L'\n';
            for(size_t i = 0; i < l_Items.size(); ++i)
            {
               if(l_Items[i] == L'\n')
               {
                  GRow* l_pRow = Insert_New_Row();
                  if(!l_pRow)
                     return false;
                  GLabel* l_pLabel = GetRowLabel(l_pRow);
                  l_pLabel->Text(l_Item);
                  l_pLabel->Focusable(false);
                  l_pLabel->ColorNormal(m_ItemColorNormal);
                  l_Item = L"";
               }
               else
                  l_Item = l_Item + l_Items[i];
            }
         }
      }
      m_bCreated = true;
      Update();
      return true;
   }

   bool GListBox::OnDestroy()
   {
      Clear();
      return GFrame::OnDestroy();
   }

   void GListBox::OnShow()
   {
      GBaseObject::OnShow();
      Update();
   }

   void GListBox::OnResize()
   {
      for(INT32 i = 0; i < Get_Nb_Rows(); ++i)
      {
         GRow* l_pRow = Get_Row_At(i);
         if(m_pVerticalScrollBar && l_pRow)
            l_pRow->Object()->Width(Width() - m_pVerticalScrollBar->Width());
      }
      if(m_pVerticalScrollBar)
      {
         m_pVerticalScrollBar->Left(Width() - m_pVerticalScrollBar->Width());
         if(m_pHorizontalScrollBar)
            m_pVerticalScrollBar->Height(Height() - m_pHorizontalScrollBar->Height());
         else
            m_pVerticalScrollBar->Height(Height());
      }

      if(m_pHorizontalScrollBar)
      {
         m_pHorizontalScrollBar->Top(Height() - m_pHorizontalScrollBar->Height());
         if(m_pVerticalScrollBar)
            m_pHorizontalScrollBar->Width(Width() - m_pVerticalScrollBar->Width());
         else
            m_pHorizontalScrollBar->Width(Width());
      }
      if(m_bCreated)
         Update();
   }

   void GListBox::Size(INT32 in_iWidth, INT32 in_iHeight)
   {
      GBaseObject::Size(in_iWidth, in_iHeight);
      Update();
      if(m_pVerticalScrollBar)
      {
         m_pVerticalScrollBar->Size(m_pVerticalScrollBar->Width(), Height());
         m_pVerticalScrollBar->Position(Width() - m_pVerticalScrollBar->Width(), 0);
         m_pVerticalScrollBar->Update();
      }
   }

   void GListBox::Clear()
   {
      m_pLastHighlited = NULL;
      for(INT32 i = 0; i < static_cast<INT32>(m_vRows.size()); ++i)
      {
         m_vRows[i]->Object()->Hide();
         g_Joshua.GUIManager()->ReleaseObject(m_vRows[i]->Object());
         SAFE_DELETE(m_vRows[i]);
      }
      m_vRows.clear();
      m_DisplayableObjects.clear();
      m_ShownObjects.clear();
      Update();
   }

   void GListBox::UpdateHiddenRow()
   {
      m_DisplayableObjects.clear();
      for(UINT32 i = 0; i < m_vRows.size(); ++i)
      {
         if(!m_vRows[i]->m_bHidden)
            m_DisplayableObjects.push_back(m_vRows[i]);
      }
   }

   bool GListBox::Update()
   {
      m_iNbVisibleRows = Height() / m_iRowHeight;
      UpdateHiddenRow();
      INT32 l_iMaximum = Get_Nb_Rows() - m_iNbVisibleRows;
      if(l_iMaximum < 0)
         l_iMaximum = 0;
      if(m_pVerticalScrollBar)
      {
         m_pVerticalScrollBar->Maximum(l_iMaximum);
         if(m_iNbVisibleRows > 0)
            m_pVerticalScrollBar->LargeChange(m_iNbVisibleRows - 1);
         else
            m_pVerticalScrollBar->LargeChange(1);
         m_pVerticalScrollBar->Update();
         m_pVerticalScrollBar->Hide();
         if(Get_Nb_Rows() > m_iNbVisibleRows && m_sShowVScroll == L"Auto")
            m_pVerticalScrollBar->Show();
         if(m_sShowVScroll == L"Show")
            m_pVerticalScrollBar->Show();
      }
      if(m_pHorizontalScrollBar)
      {
         m_pHorizontalScrollBar->Maximum(l_iMaximum);
         if(m_iNbVisibleRows > 0)
            m_pHorizontalScrollBar->LargeChange(m_iNbVisibleRows - 1);
         else
            m_pHorizontalScrollBar->LargeChange(1);
         m_pHorizontalScrollBar->Update();
         m_pHorizontalScrollBar->Hide();
         if(m_iVisibleWidth < m_iRowWidth && m_sShowHScroll == L"Auto")
            m_pHorizontalScrollBar->Show();
         if(m_sShowHScroll == L"Show")
            m_pHorizontalScrollBar->Show();
      }

      if(m_iFirstRowShown > Get_Nb_Rows())
         m_iFirstRowShown = max(Get_Nb_Rows() - m_iNbVisibleRows, 0);
      if(Visible())
      {
         INT32 l_iFirst = m_iFirstRowShown;
         if(l_iFirst + m_iNbVisibleRows > Get_Nb_Rows())
            l_iFirst = Get_Nb_Rows() - m_iNbVisibleRows - 1;
         if(l_iFirst < 0)
            l_iFirst = 0;

         bool l_bHadFocus = false;
         for(UINT32 l_Index = 0; l_Index < m_ShownObjects.size(); ++l_Index)
         {
            if(m_ShownObjects[l_Index]->Object()->HasFocus())
               l_bHadFocus = true;
            m_ShownObjects[l_Index]->Object()->Hide();
         }
         if(l_bHadFocus)
            Focus();
         m_ShownObjects.clear();

         INT32 l_iShown = 0;
         INT32 l_iRow = l_iFirst;
         for(INT32 i = 0; i < m_iNbVisibleRows; ++l_iRow, ++i)
         {
            if(i >= Get_Nb_Rows())
               break;
            if(!m_DisplayableObjects[l_iRow]->m_bHidden)
            {
               m_DisplayableObjects[l_iRow]->Object()->Position(0, l_iShown * m_iRowHeight);
               m_DisplayableObjects[l_iRow]->Object()->Show();
               m_ShownObjects.push_back(m_DisplayableObjects[l_iRow]);
               ++l_iShown;
            }
         }

         if(m_pVerticalScrollBar)
            m_pVerticalScrollBar->Value(min(m_iFirstRowShown, m_pVerticalScrollBar->Maximum()));
      }
      return true;
   }

   void GListBox::ScrollTo(INT32 in_iPosition)
   {
      if(in_iPosition < 0)
         in_iPosition += m_pVerticalScrollBar->Maximum() + 1;
      if(in_iPosition < m_pVerticalScrollBar->Minimum())
         in_iPosition = m_pVerticalScrollBar->Minimum();
      if(in_iPosition > m_pVerticalScrollBar->Maximum())
         in_iPosition = m_pVerticalScrollBar->Maximum();
      m_iFirstRowShown = in_iPosition;
      Update();
   }

   INT32 GListBox::Get_Nb_Rows()
   {
      return static_cast<INT32>(m_DisplayableObjects.size());
   }

   INT32 GListBox::FirstRowShown()
   {
      return m_iFirstRowShown;
   }

   GListBox::GRow* GListBox::Get_Row_At(INT32 in_iPosition)
   {
      if(in_iPosition >= Get_Nb_Rows() || in_iPosition < 0)
         return NULL;
      return m_DisplayableObjects[in_iPosition];
   }

   GListBox::GRow* GListBox::Get_Any_Row_At(INT32 in_iPosition)
   {
      if(in_iPosition >= static_cast<INT32>(m_vRows.size()) || in_iPosition < 0)
         return NULL;
      return m_vRows[in_iPosition];
   }

   GListBox::GRow* GListBox::Insert_New_Row(UINT32 in_iAdditionalID)
   {
      GRow* l_pRow = new GRow();
      l_pRow->m_iAdditionalId = in_iAdditionalID;
      l_pRow->m_iId = static_cast<INT32>(m_vRows.size());
      l_pRow->m_bHidden = false;
      m_vRows.push_back(l_pRow);
      m_DisplayableObjects.push_back(l_pRow);

      GBaseObject* l_pObject = CREATE_GUI_OBJECT(
         m_sRowType, GString(l_pRow->m_iId), this, false, false);
      if(!l_pObject)
      {
         delete l_pRow;
         return NULL;
      }

      l_pObject->Focusable(true);
      m_iRowWidth = Width();
      if(m_pVerticalScrollBar)
         m_iRowWidth -= m_pVerticalScrollBar->Width();
      l_pObject->Size(m_iRowWidth, m_iRowHeight);
      if(m_bUseItemColorNormal)
         static_cast<GFrame*>(l_pObject)->ColorNormal(m_ItemColorNormal);
      l_pRow->m_pObject = l_pObject;
      return l_pRow;
   }

   void GListBox::RemoveRow(UINT32 in_iPosition)
   {
      // BUG: An index equal to the row count passes this check.
      if(in_iPosition > m_vRows.size())
         return;

      vector<GRow*>::iterator l_Row = find(m_vRows.begin(), m_vRows.end(), m_vRows[in_iPosition]);
      m_vRows[in_iPosition]->Object()->Hide();
      if(m_pLastHighlited == m_vRows[in_iPosition]->Object())
         m_pLastHighlited = NULL;

      vector<INT32>::iterator l_Selected = find(m_iSelectedRow.begin(), m_iSelectedRow.end(), in_iPosition);
      if(l_Selected != m_iSelectedRow.end())
         m_iSelectedRow.erase(l_Selected);
      for(UINT32 l_Index = 0; l_Index < m_iSelectedRow.size(); ++l_Index)
      {
         if(m_iSelectedRow[l_Index] > static_cast<INT32>(in_iPosition))
            --m_iSelectedRow[l_Index];
      }
      if(m_iFirstRowShown + m_iNbVisibleRows >= Get_Nb_Rows() && m_iFirstRowShown)
         --m_iFirstRowShown;

      vector<GRow*>::iterator l_Display = find(m_DisplayableObjects.begin(), m_DisplayableObjects.end(), m_vRows[in_iPosition]);
      if(l_Display != m_DisplayableObjects.end())
         m_DisplayableObjects.erase(l_Display);
      vector<GRow*>::iterator l_Shown = find(m_ShownObjects.begin(), m_ShownObjects.end(), m_vRows[in_iPosition]);
      if(l_Shown != m_ShownObjects.end())
         m_ShownObjects.erase(l_Shown);

      g_Joshua.GUIManager()->ReleaseObjectAsync(m_vRows[in_iPosition]->Object());
      SAFE_DELETE(m_vRows[in_iPosition]);
      m_vRows.erase(l_Row);
   }

   void GListBox::RemoveRow(GRow* in_pRow)
   {
      RemoveRow(static_cast<UINT32>(find(m_vRows.begin(), m_vRows.end(), in_pRow) - m_vRows.begin()));
   }

   void GListBox::SwapRows(UINT32 in_iFrom, UINT32 in_iTo)
   {
      const UINT32 l_RowCount = m_vRows.size();
      // BUG: An index equal to the row count passes this check.
      if(in_iFrom > l_RowCount || in_iTo > l_RowCount)
         return;

      GRow* l_pFrom = m_vRows[in_iFrom];
      GRow* l_pTo = m_vRows[in_iTo];
      INT32 l_iDisplayFrom = -1;
      INT32 l_iDisplayTo = -1;
      const UINT32 l_DisplayCount = m_DisplayableObjects.size();
      for(UINT32 i = 0; i < l_DisplayCount; ++i)
      {
         if(l_iDisplayFrom < 0 && l_pFrom->m_iId == m_DisplayableObjects[i]->m_iId)
            l_iDisplayFrom = i;
         if(l_iDisplayTo < 0 && l_pTo->m_iId == m_DisplayableObjects[i]->m_iId)
            l_iDisplayTo = i;
         if(l_iDisplayFrom >= 0 && l_iDisplayTo >= 0)
            break;
      }

      swap(l_pFrom->m_iId, l_pTo->m_iId);
      const INT32 l_iTopFrom = l_pFrom->Object()->Top();
      const INT32 l_iTopTo = l_pTo->Object()->Top();
      l_pFrom->Object()->Top(l_iTopTo);
      l_pTo->Object()->Top(l_iTopFrom);
      m_vRows[in_iFrom] = l_pTo;
      m_vRows[in_iTo] = l_pFrom;
      if(l_iDisplayFrom >= 0 && l_iDisplayTo >= 0)
      {
         m_DisplayableObjects[l_iDisplayFrom] = l_pTo;
         m_DisplayableObjects[l_iDisplayTo] = l_pFrom;
      }

      vector<INT32>::iterator l_Selected = find(m_iSelectedRow.begin(), m_iSelectedRow.end(), in_iFrom);
      if(l_Selected != m_iSelectedRow.end())
         *l_Selected = in_iTo;
      else
      {
         l_Selected = find(m_iSelectedRow.begin(), m_iSelectedRow.end(), in_iTo);
         if(l_Selected != m_iSelectedRow.end())
            *l_Selected = in_iFrom;
      }
   }

   GString GListBox::RowType()
   {
      return m_sRowType;
   }

   void GListBox::RowType(GString in_sType)
   {
      m_sRowType = in_sType;
   }

   void GListBox::RowHeight(INT32 in_iRowHeight)
   {
      m_iRowHeight = in_iRowHeight;
      if(m_iRowHeight <= 0)
         m_iRowHeight = LISTBOX_DEFAULT_ROW_HEIGHT;
   }

   GLabel* GListBox::GetRowLabel(GRow* in_pRow, bool in_bDynaCheck) const
   {
      GLabel* l_pLabel;
      if(!in_bDynaCheck)
      {
         if(LabelText().empty())
            l_pLabel = static_cast<GLabel*>(in_pRow->Object());
         else
            l_pLabel = static_cast<GLabel*>(in_pRow->Object()->Child(LabelText()));
      }
      else
      {
         if(LabelText().empty())
            l_pLabel = dynamic_cast<GLabel*>(in_pRow->Object());
         else
            l_pLabel = dynamic_cast<GLabel*>(in_pRow->Object()->Child(LabelText()));
      }
      return l_pLabel;
   }

   bool GListBox::SelectionMode(GString in_sMode)
   {
      if(in_sMode == LIST_SELECT_MODE_MULTI_EXTENDED)
         m_eSelectionMode = EListBoxSelectionMode::MultiExtended;
      else if(in_sMode == LIST_SELECT_MODE_MULTI_SIMPLE)
         m_eSelectionMode = EListBoxSelectionMode::MultiSimple;
      else if(in_sMode == LIST_SELECT_MODE_ONE)
         m_eSelectionMode = EListBoxSelectionMode::One;
      else if(in_sMode == LIST_SELECT_MODE_NONE)
         m_eSelectionMode = EListBoxSelectionMode::None;
      else
         return false;
      return true;
   }

   void GListBox::SelectionMode(EListBoxSelectionMode::Enum in_eMode)
   {
      m_eSelectionMode = in_eMode;
   }

   EListBoxSelectionMode::Enum GListBox::SelectionMode()
   {
      return m_eSelectionMode;
   }

   const vector<INT32>& GListBox::Get_Selected_Item()
   {
      return m_iSelectedRow;
   }

   bool GListBox::IsRowSelected(UINT32 in_iPosition)
   {
      bool l_bSelected = false;
      if(in_iPosition <= m_vRows.size())
      {
         if(find(m_iSelectedRow.begin(), m_iSelectedRow.end(), in_iPosition) != m_iSelectedRow.end())
            l_bSelected = true;
      }
      return l_bSelected;
   }

   void GListBox::ClearSelection()
   {
      vector<INT32> l_Items;
      Select_Items(l_Items, true);
   }

   void GListBox::Select_Items(vector<INT32> in_vItems, bool in_bCallEvent)
   {
      for(INT32 i = 0; i < Get_Nb_Rows(); ++i)
      {
         GRow* l_pRow = Get_Row_At(i);
         if(m_bUseItemPictureNormal)
            static_cast<GFrame*>(l_pRow->Object())->PictureBackground(m_ItemPictureNormal);
         if(m_bUseItemColorNormal)
            static_cast<GFrame*>(l_pRow->Object())->ColorBackground(m_ItemColorNormal);
         if(m_sRowType == GLabel::TypeName)
            static_cast<GLabel*>(l_pRow->Object())->FontColor(m_ItemFontColorNormal);
      }

      m_iSelectedRow.erase(m_iSelectedRow.begin(), m_iSelectedRow.end());
      if(in_vItems.size())
      {
         for(UINT32 i = 0; i < in_vItems.size(); ++i)
         {
            GRow* l_pRow = Get_Row_At(in_vItems[i]);
            if(l_pRow && l_pRow->Object())
            {
               if(m_bUseItemPictureSelected)
                  static_cast<GFrame*>(l_pRow->Object())->PictureBackground(m_ItemPictureSelected);
               else if(m_bUseItemPictureNormal)
                  static_cast<GFrame*>(l_pRow->Object())->PictureBackground(m_ItemPictureNormal);
               if(m_bUseItemColorSelected)
                  static_cast<GFrame*>(l_pRow->Object())->ColorBackground(m_ItemColorSelected);
               else if(m_bUseItemColorNormal)
                  static_cast<GFrame*>(l_pRow->Object())->ColorBackground(m_ItemColorNormal);
               if(m_sRowType == GLabel::TypeName)
               {
                  if(m_bUseItemFontColorSelected)
                     static_cast<GLabel*>(l_pRow->Object())->FontColor(m_ItemFontColorSelected);
                  else if(m_bUseItemFontColorNormal)
                     static_cast<GLabel*>(l_pRow->Object())->FontColor(m_ItemFontColorNormal);
               }
            }
            m_iSelectedRow.push_back(in_vItems[i]);
         }

         GRow* l_pRow = Get_Row_At(in_vItems[in_vItems.size() - 1]);
         if(l_pRow && l_pRow->Object())
         {
            if(m_bUseItemPictureHighlight)
               static_cast<GFrame*>(l_pRow->Object())->PictureBackground(m_ItemPictureHighlight);
            else if(m_bUseItemPictureSelected)
               static_cast<GFrame*>(l_pRow->Object())->PictureBackground(m_ItemPictureSelected);
            else if(m_bUseItemPictureNormal)
               static_cast<GFrame*>(l_pRow->Object())->PictureBackground(m_ItemPictureNormal);
            if(m_bUseItemColorHighlight)
               static_cast<GFrame*>(l_pRow->Object())->ColorBackground(m_ItemColorHighlight);
            else if(m_bUseItemColorSelected)
               static_cast<GFrame*>(l_pRow->Object())->ColorBackground(m_ItemColorSelected);
            else if(m_bUseItemColorNormal)
               static_cast<GFrame*>(l_pRow->Object())->ColorBackground(m_ItemColorNormal);
            if(m_sRowType == GLabel::TypeName)
            {
               if(m_bUseItemFontColorHighlight)
                  static_cast<GLabel*>(l_pRow->Object())->FontColor(m_ItemFontColorHighlight);
               else if(m_bUseItemFontColorSelected)
                  static_cast<GLabel*>(l_pRow->Object())->FontColor(m_ItemFontColorSelected);
               else if(m_bUseItemFontColorNormal)
                  static_cast<GLabel*>(l_pRow->Object())->FontColor(m_ItemFontColorNormal);
            }
         }
      }

      if(in_bCallEvent)
      {
         GEventData l_Data;
         l_Data.Data = this;
         l_Data.Mouse.Position = g_Joshua.GUIManager()->MousePosition();
         if(m_pOwner)
            m_pOwner->FireCustomEvent(ECustomEvents::OnListItemSelected, l_Data, true, this);
      }
   }

   INT32 GListBox::MouseOverWhichRow()
   {
      GVector2D<INT32> l_Mouse = g_Joshua.GUIManager()->MousePosition();
      l_Mouse = AbsoluteToRelative(l_Mouse);
      const INT32 l_iRow = m_iFirstRowShown + l_Mouse.y / m_iRowHeight;
      if(l_iRow < m_iFirstRowShown || l_iRow >= m_iFirstRowShown + m_iNbVisibleRows
         || l_iRow >= static_cast<INT32>(m_DisplayableObjects.size()))
         return -1;
      return l_iRow;
   }

   EEventStatus::Enum GListBox::OnCustomEvent(UINT32 in_iEvent, const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      if(in_iEvent != ECustomEvents::OnScrollVertical)
         return GBaseObject::OnCustomEvent(in_iEvent, in_Data, in_pCaller);
      m_iFirstRowShown = static_cast<INT32>(reinterpret_cast<INT_PTR>(in_Data.Data));
      Update();
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GListBox::OnKeyDown(const GEventData& in_Data, GBaseObject*)
   {
      if(m_eSelectionMode == EListBoxSelectionMode::None)
         return EEventStatus::Callback;

      switch(in_Data.Key())
      {
      case VK_SHIFT:
      case VK_CONTROL:
         return EEventStatus::Handled;
      case VK_ESCAPE:
         return EEventStatus::Callback;
      case VK_DOWN:
         // BUG: With no selection, Down starts at row 1 and can advance again.
         if(!m_iSelectedRow.size())
            m_iSelectedRow.push_back(1);
         if(m_iSelectedRow[0] >= Get_Nb_Rows() - 1)
            return EEventStatus::Handled;
         ++m_iSelectedRow[0];
         break;
      case VK_UP:
         if(!m_iSelectedRow.size())
            m_iSelectedRow.push_back(0);
         if(m_iSelectedRow[0] <= 0)
            return EEventStatus::Handled;
         --m_iSelectedRow[0];
         break;
      default:
         if(!Get_Nb_Rows() || !GetRowLabel(m_DisplayableObjects[0], true))
            return EEventStatus::Handled;
         for(UINT32 i = m_iFirstRowShown + 1; i < m_DisplayableObjects.size(); ++i)
         {
            if(*GetRowLabel(m_DisplayableObjects[i])->Text().c_str() == in_Data.Key())
            {
               if(i > m_DisplayableObjects.size() - m_iNbVisibleRows)
                  i = m_DisplayableObjects.size() - m_iNbVisibleRows;
               GEventData l_Scroll;
               l_Scroll.Data = reinterpret_cast<void*>(static_cast<INT_PTR>(i));
               OnCustomEvent(ECustomEvents::OnScrollVertical, l_Scroll, m_pVerticalScrollBar);
               m_pVerticalScrollBar->Value(m_iFirstRowShown);
               return EEventStatus::Handled;
            }
         }
         for(INT32 i = 0; i < m_iFirstRowShown; ++i)
         {
            if(*GetRowLabel(m_DisplayableObjects[i])->Text().c_str() == in_Data.Key())
            {
               if(i > Get_Nb_Rows() - m_iNbVisibleRows)
                  i = Get_Nb_Rows() - m_iNbVisibleRows;
               GEventData l_Scroll;
               l_Scroll.Data = reinterpret_cast<void*>(static_cast<INT_PTR>(i));
               OnCustomEvent(ECustomEvents::OnScrollVertical, l_Scroll, m_pVerticalScrollBar);
               m_pVerticalScrollBar->Value(m_iFirstRowShown);
               Update();
               return EEventStatus::Handled;
            }
         }
         return EEventStatus::Handled;
      }

      if(!m_iSelectedRow.size())
         m_iSelectedRow.push_back(0);
      const INT32 l_iSelection = m_iSelectedRow[0];
      if(l_iSelection < m_iFirstRowShown)
         --m_iFirstRowShown;
      else if(l_iSelection >= m_iFirstRowShown + m_iNbVisibleRows)
         ++m_iFirstRowShown;
      {
         GEventData l_Scroll;
         l_Scroll.Data = reinterpret_cast<void*>(static_cast<INT_PTR>(m_iFirstRowShown));
         OnCustomEvent(ECustomEvents::OnScrollVertical, l_Scroll, m_pVerticalScrollBar);
         m_pVerticalScrollBar->Value(m_iFirstRowShown);
      }
      Select_Items(m_iSelectedRow);
      Update();
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GListBox::OnMouseClick(const GEventData& in_Data, GBaseObject*)
   {
      const EListBoxSelectionMode::Enum l_Mode = m_eSelectionMode;
      bool l_bSelected = false;
      if(l_Mode == EListBoxSelectionMode::None)
         return EEventStatus::Handled;
      const INT32 l_iRow = m_iFirstRowShown + in_Data.Y() / m_iRowHeight;
      const INT32 l_iRowCount = Get_Nb_Rows();
      if(!l_iRowCount)
      {
         m_iSelectedRow.erase(m_iSelectedRow.begin(), m_iSelectedRow.end());
         return EEventStatus::Handled;
      }
      if(l_iRow >= l_iRowCount)
         return EEventStatus::Handled;

      if(l_Mode == EListBoxSelectionMode::One)
      {
         if(m_iSelectedRow.size())
            m_iSelectedRow[0] = l_iRow;
         else
            m_iSelectedRow.push_back(l_iRow);
         l_bSelected = true;
      }
      if(m_eSelectionMode == EListBoxSelectionMode::MultiSimple && !l_bSelected)
      {
         if(in_Data.Keyboard.Shift)
         {
            // BUG: Shift-clicking in MultiSimple assumes a row is already selected.
            INT32 l_iRange = m_iSelectedRow[m_iSelectedRow.size() - 1];
            const INT32 l_iDistance = l_iRow - m_iSelectedRow[m_iSelectedRow.size() - 1];
            if(l_iRange == l_iRow)
               m_iSelectedRow.pop_back();
            else
            {
               do
               {
                  bool l_bFound = false;
                  for(INT32 i = 0; i < static_cast<INT32>(m_iSelectedRow.size()); ++i)
                  {
                     if(m_iSelectedRow[i] == l_iRange)
                     {
                        l_bFound = true;
                        break;
                     }
                  }
                  if(!l_bFound)
                     m_iSelectedRow.push_back(l_iRange);
                  if(l_iDistance < 0)
                     --l_iRange;
                  else
                     ++l_iRange;
               } while(l_iRange != l_iRow);
            }
            if(find(m_iSelectedRow.begin(), m_iSelectedRow.end(), l_iRow) != m_iSelectedRow.end())
            {
               UINT32 l_iIndex = 0;
               while(l_iIndex < m_iSelectedRow.size() && m_iSelectedRow[l_iIndex] != l_iRow)
                  ++l_iIndex;
               const INT32 l_iPreviousLast = m_iSelectedRow[m_iSelectedRow.size() - 1];
               m_iSelectedRow[m_iSelectedRow.size() - 1] = m_iSelectedRow[l_iIndex];
               m_iSelectedRow[l_iIndex] = l_iPreviousLast;
            }
            else
               m_iSelectedRow.push_back(l_iRow);
         }
         else
         {
            m_iSelectedRow.erase(m_iSelectedRow.begin(), m_iSelectedRow.end());
            m_iSelectedRow.push_back(l_iRow);
         }
         l_bSelected = true;
      }
      if(m_eSelectionMode == EListBoxSelectionMode::MultiExtended && !l_bSelected)
      {
         if(in_Data.Keyboard.Ctrl)
         {
            if(m_iSelectedRow.size())
            {
               vector<INT32>::iterator l_Selected = find(m_iSelectedRow.begin(), m_iSelectedRow.end(), l_iRow);
               if(l_Selected != m_iSelectedRow.end())
                  m_iSelectedRow.erase(l_Selected);
               else
                  m_iSelectedRow.push_back(l_iRow);
            }
            else
               m_iSelectedRow.push_back(l_iRow);
            l_bSelected = true;
         }
         if(in_Data.Keyboard.Shift)
         {
            if(!m_iSelectedRow.size())
               m_iSelectedRow.push_back(0);
            INT32 l_iRange = m_iSelectedRow[m_iSelectedRow.size() - 1];
            const INT32 l_iDistance = l_iRow - m_iSelectedRow[m_iSelectedRow.size() - 1];
            if(l_iRange == l_iRow)
               m_iSelectedRow.pop_back();
            if(l_iDistance < 0)
               --l_iRange;
            else if(l_iDistance > 0)
               ++l_iRange;
            while(l_iRange != l_iRow)
            {
               bool l_bFound = false;
               for(INT32 i = 0; i < static_cast<INT32>(m_iSelectedRow.size()); ++i)
               {
                  if(m_iSelectedRow[i] == l_iRange)
                  {
                     l_bFound = true;
                     break;
                  }
               }
               if(!l_bFound)
                  m_iSelectedRow.push_back(l_iRange);
               if(l_iDistance < 0)
                  --l_iRange;
               else
                  ++l_iRange;
            }
            if(find(m_iSelectedRow.begin(), m_iSelectedRow.end(), l_iRow) == m_iSelectedRow.end())
               m_iSelectedRow.push_back(l_iRow);
            else
            {
               UINT32 l_iIndex = 0;
               while(l_iIndex < m_iSelectedRow.size() && m_iSelectedRow[l_iIndex] != l_iRow)
                  ++l_iIndex;
               const INT32 l_iPreviousLast = m_iSelectedRow[m_iSelectedRow.size() - 1];
               m_iSelectedRow[m_iSelectedRow.size() - 1] = m_iSelectedRow[l_iIndex];
               m_iSelectedRow[l_iIndex] = l_iPreviousLast;
            }
         }
         else if(!l_bSelected)
         {
            m_iSelectedRow.erase(m_iSelectedRow.begin(), m_iSelectedRow.end());
            m_iSelectedRow.push_back(l_iRow);
         }
         l_bSelected = true;
      }

      if(!l_bSelected)
         return EEventStatus::Error;
      Select_Items(m_iSelectedRow, true);
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GListBox::OnMouseDown(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      if(in_Data.Mouse.IsDoubleClick && m_iSelectedRow.size())
         m_pOwner->FireCustomEvent(ECustomEvents::OnListItemDoubleClicked, in_Data, true, this);
      return GFrame::OnMouseDown(in_Data, in_pCaller);
   }

   EEventStatus::Enum GListBox::OnMouseWheel(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return m_pVerticalScrollBar->OnMouseWheel(in_Data, in_pCaller);
   }

   EEventStatus::Enum GListBox::OnMouseOver(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GListBox::OnMouseOut(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Callback;
   }

   EEventStatus::Enum GListBox::OnMouseMove(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Callback;
   }

   bool GListBox::OnLoseFocus(const GBaseObject*, GBaseObject*)
   {
      return false;
   }

   GColorRGBInt GListBox::ItemColorDisabled()
   {
      return m_ItemColorDisabled;
   }

   void GListBox::ItemColorDisabled(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ItemColorDisabled = in_Color;
      m_bUseItemColorDisabled = true;
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemColorDisabled(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ItemColorDisabled(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseItemColorDisabled = false;
      return false;
   }

   void GListBox::ItemColorDisabled(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ItemColorDisabled(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GListBox::ItemColorNormal()
   {
      return m_ItemColorNormal;
   }

   void GListBox::ItemColorNormal(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ItemColorNormal = in_Color;
      m_bUseItemColorNormal = true;
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemColorNormal(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ItemColorNormal(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseItemColorNormal = false;
      return false;
   }

   void GListBox::ItemColorNormal(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ItemColorNormal(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GListBox::ItemColorHighlight()
   {
      return m_ItemColorHighlight;
   }

   void GListBox::ItemColorHighlight(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ItemColorHighlight = in_Color;
      m_bUseItemColorHighlight = true;
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemColorHighlight(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ItemColorHighlight(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseItemColorHighlight = false;
      return false;
   }

   void GListBox::ItemColorHighlight(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ItemColorHighlight(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GListBox::ItemColorSelected()
   {
      return m_ItemColorSelected;
   }

   void GListBox::ItemColorSelected(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ItemColorSelected = in_Color;
      m_bUseItemColorSelected = true;
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemColorSelected(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ItemColorSelected(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseItemColorSelected = false;
      return false;
   }

   void GListBox::ItemColorSelected(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ItemColorSelected(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GListBox::ItemFontColorDisabled()
   {
      return m_ItemFontColorDisabled;
   }

   void GListBox::ItemFontColorDisabled(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ItemFontColorDisabled = in_Color;
      m_bUseItemFontColorDisabled = true;
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemFontColorDisabled(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ItemFontColorDisabled(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseItemFontColorDisabled = false;
      return false;
   }

   void GListBox::ItemFontColorDisabled(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ItemFontColorDisabled(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GListBox::ItemFontColorNormal()
   {
      return m_ItemFontColorNormal;
   }

   void GListBox::ItemFontColorNormal(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ItemFontColorNormal = in_Color;
      m_bUseItemFontColorNormal = true;
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemFontColorNormal(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ItemFontColorNormal(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseItemFontColorNormal = false;
      return false;
   }

   void GListBox::ItemFontColorNormal(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ItemFontColorNormal(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GListBox::ItemFontColorHighlight()
   {
      return m_ItemFontColorHighlight;
   }

   void GListBox::ItemFontColorHighlight(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ItemFontColorHighlight = in_Color;
      m_bUseItemFontColorHighlight = true;
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemFontColorHighlight(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ItemFontColorHighlight(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseItemFontColorHighlight = false;
      return false;
   }

   void GListBox::ItemFontColorHighlight(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ItemFontColorHighlight(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   GColorRGBInt GListBox::ItemFontColorSelected()
   {
      return m_ItemFontColorSelected;
   }

   void GListBox::ItemFontColorSelected(const GColorRGBInt& in_Color, bool in_bUpdate)
   {
      m_ItemFontColorSelected = in_Color;
      m_bUseItemFontColorSelected = true;
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemFontColorSelected(const GString& in_Color, const GString& in_Alpha, bool in_bUpdate)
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
         ItemFontColorSelected(GetColorFromString(l_Color).ConvertToInt(), in_bUpdate);
         return true;
      }
      m_bUseItemFontColorSelected = false;
      return false;
   }

   void GListBox::ItemFontColorSelected(const GString& in_Color, const UINT8& in_iAlpha, bool in_bUpdate)
   {
      ItemFontColorSelected(in_Color, GString(in_iAlpha), in_bUpdate);
   }

   void GListBox::ItemPictureDisabled(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      SetItemPicture(m_ItemPictureDisabled, m_bUseItemPictureDisabled, in_pTexture);
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemPictureDisabled(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      ItemPictureDisabled(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }

   void GListBox::ItemPictureNormal(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      SetItemPicture(m_ItemPictureNormal, m_bUseItemPictureNormal, in_pTexture);
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemPictureNormal(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      ItemPictureNormal(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }

   void GListBox::ItemPictureHighlight(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      SetItemPicture(m_ItemPictureHighlight, m_bUseItemPictureHighlight, in_pTexture);
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemPictureHighlight(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      ItemPictureHighlight(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }

   void GListBox::ItemPictureSelected(CGFX_Texture_Itf* in_pTexture, bool in_bUpdate)
   {
      SetItemPicture(m_ItemPictureSelected, m_bUseItemPictureSelected, in_pTexture);
      if(in_bUpdate)
         Update();
   }

   bool GListBox::ItemPictureSelected(const GString& in_Filename, bool in_bUpdate)
   {
      CGFX_Texture_Itf* l_pTexture = GetTextureFromFilename(in_Filename);
      ItemPictureSelected(l_pTexture, in_bUpdate);
      if(l_pTexture)
      {
         l_pTexture->Release();
         return true;
      }
      return false;
   }
}
}
