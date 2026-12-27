#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace GUI
{
   const GString GUIContainer::TypeName(L"g_def_uicnt");
   const GString GPictureBox::TypeName(L"g_def_picbx");
   const GString GListItem::TypeName("g_def_litem");
   const GString GTabPage::TypeName(L"g_def_tabpg");

   GUIContainer::GUIContainer()
   {
   }

   GUIContainer::~GUIContainer()
   {
   }

   GBaseObject* GUIContainer::New()
   {
      return new GUIContainer;
   }

   bool GUIContainer::OnCreate()
   {
      return GBaseObject::OnCreate();
   }

   GPictureBox::GPictureBox()
   {
   }

   GPictureBox::~GPictureBox()
   {
   }

   GBaseObject* GPictureBox::New()
   {
      return new GPictureBox;
   }

   GListItem::GListItem()
   {
   }

   GListItem::~GListItem()
   {
   }

   GBaseObject* GListItem::New()
   {
      return new GListItem;
   }

   bool GListItem::OnCreate()
   {
      if(GFrame::OnCreate())
      {
         Focusable(true);
         return true;
      }
      return false;
   }

   bool GListItem::OnDestroy()
   {
      return GFrame::OnDestroy();
   }

   EEventStatus::Enum GListItem::OnMouseClick(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GFrame::OnMouseClick(in_Data, in_pCaller);
   }

   EEventStatus::Enum GListItem::OnMouseEnter(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseEnter(in_Data, in_pCaller);
   }

   EEventStatus::Enum GListItem::OnMouseLeave(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseLeave(in_Data, in_pCaller);
   }

   GTabPage::GTabPage()
   {
   }

   GTabPage::~GTabPage()
   {
   }

   GBaseObject* GTabPage::New()
   {
      return new GTabPage;
   }

   bool GTabPage::OnCreate()
   {
      GFrame::OnCreate();
      return true;
   }

   EEventStatus::Enum GTabPage::OnMouseClick(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseClick(in_Data, in_pCaller);
   }

   EEventStatus::Enum GTabPage::OnMouseDown(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseDown(in_Data, in_pCaller);
   }

   EEventStatus::Enum GTabPage::OnMouseUp(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseUp(in_Data, in_pCaller);
   }

   EEventStatus::Enum GTabPage::OnMouseWheel(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      return GBaseObject::OnMouseWheel(in_Data, in_pCaller);
   }

   EEventStatus::Enum GTabPage::OnMouseOver(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GTabPage::OnMouseOut(const GEventData&, GBaseObject*)
   {
      return EEventStatus::Handled;
   }
}
}
