#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_scene_itf.h"
#include "../includes/GFX/golem_gfx_transform_2d_itf.h"

namespace SDK
{
namespace GUI
{
   namespace
   {
      GManager& Manager()
      {
         return *g_Joshua.GUIManager();
      }

      EEventStatus::Enum CallbackOrUnhandled(const GBaseObject* in_pCaller)
      {
         return in_pCaller ? EEventStatus::Callback : EEventStatus::NotHandled;
      }

   }

   GBaseObject::GBaseObject()
      : m_bFocused(false), m_spDefinition(NULL), m_bCreationDone(false),
        m_bEnabled(true), m_pParent(NULL), m_iId(-1), m_pOwner(NULL), m_bFocusable(false)
   {
      m_pModel = g_Joshua.Renderer()->Create_Model();
      m_pTransform = g_Joshua.Renderer()->Create_Transform_2D();
      m_pTransform->Size().X = 0.f;
      m_pTransform->Size().Y = 0.f;
      m_pTransform->Position().X = 0.f;
      m_pTransform->Position().Y = 0.f;
      m_pModel->Set_Transform(m_pTransform);
      m_pTransform->Release();
      m_VisibleListNode = GBaseObjectList::GIterator();
      m_pModel->Visibility() = 0.f;
   }

   GBaseObject::~GBaseObject()
   {
      g_Joshua.GUIManager()->Hotkeys.UnregisterHotkeysBoundTo(this);
      for(GGUIObjects::iterator l_It = m_Children.begin(); l_It != m_Children.end(); ++l_It)
         SAFE_DELETE(l_It->second);
      m_Children.clear();
   }

   bool GBaseObject::OnCreate()
   {
      m_pOwner = m_pParent;
      for(GGUIObjects::iterator l_It = m_Children.begin(); l_It != m_Children.end(); ++l_It)
         l_It->second->OnCreate();

      m_bEnabled = Property(DIALOG_ENABLED_NODE) != DIALOG_BOOL_FALSE;
      const GString l_Anchor = Property(DIALOG_ANCHOR_NODE);
      m_Anchors = GAnchorPoints(l_Anchor);
      const GString l_Tooltip = Property(DIALOG_TOOLTIP_TEXT_NODE);
      if(l_Tooltip != L"" && l_Tooltip != L"0" && l_Tooltip != INEXISTANT_VALUE)
      {
         if(g_Joshua.StringTable())
            g_Joshua.StringTable()->Get_String(l_Tooltip.ToINT32(), m_sTooltipTextId);
      }
      else
      {
         const GString l_Empty(L"");
         m_sTooltipTextId = l_Empty;
      }

      if(!m_pParent || m_pParent->m_bCreationDone)
         OnUpdateLayout();
      m_bCreationDone = true;
      g_Joshua.GUIManager()->SetDirty();
      return true;
   }

   bool GBaseObject::OnDestroy()
   {
      if(Visible())
         Hide();
      GGUIObjects::iterator l_It = m_Children.begin();
      while(l_It != m_Children.end())
      {
         l_It->second->OnDestroy();
         SAFE_DELETE(l_It->second);
         ++l_It;
      }
      m_Children.clear();

      if(g_Joshua.GUIManager()->MouseDownTarget() == this)
         g_Joshua.GUIManager()->MouseDownTarget(NULL);

      m_pModel->Release();
      if(m_pParent)
         m_pParent->Model()->Remove_Child(m_pModel);
      else
         g_Joshua.GUIManager()->Scene()->Get_Root_Model()->Remove_Child(m_pModel);
      return true;
   }

   bool GBaseObject::OnUpdateLayout()
   {
      // Keep the current definition alive while child layout callbacks run.
      const GDODefClass_SPtr l_Definition = Definition();
      GDODefClass_SPtr l_Base = Definition()->Ancestor;
      if(!l_Base.get())
         g_Joshua.GUIManager()->Definition(Definition()->Base, l_Base);
      for(GGUIObjects::iterator l_It = m_Children.begin(); l_It != m_Children.end(); ++l_It)
      {
         GBaseObject* l_pChild = l_It->second;
         const GDODefClass_SPtr l_ChildDefinition = l_pChild->Definition();
         GDODefClass_SPtr l_ChildBase = l_pChild->Definition()->Ancestor;
         if(!l_ChildBase.get())
            g_Joshua.GUIManager()->Definition(l_pChild->Definition()->Base, l_ChildBase);

         if(!l_Base.get() || !l_ChildBase.get() || l_ChildBase == l_ChildDefinition)
         {
            l_pChild->OnUpdateLayout();
            continue;
         }

         const GAnchorPoints& l_Anchors = l_pChild->m_Anchors;
         if(l_Anchors.m_bAnchorLeft && l_Anchors.m_bAnchorTop &&
            !l_Anchors.m_bAnchorRight && !l_Anchors.m_bAnchorBottom)
         {
            l_pChild->OnUpdateLayout();
            continue;
         }

         GDOProperties& l_Properties = l_ChildBase->Properties;
         const INT32 l_DefWidth = l_Properties[DIALOG_WIDTH_NODE].ToINT32();
         const INT32 l_DefHeight = l_Properties[DIALOG_HEIGHT_NODE].ToINT32();
         const INT32 l_DefLeft = l_Properties[DIALOG_LEFT_POSITION_NODE].ToINT32();
         const INT32 l_DefTop = l_Properties[DIALOG_TOP_POSITION_NODE].ToINT32();
         INT32 l_Left = l_pChild->Left();
         INT32 l_Top = l_pChild->Top();
         INT32 l_Right = Width() - l_pChild->Left() - l_pChild->Width();
         INT32 l_Bottom = Height() - l_pChild->Top() - l_pChild->Height();
         const INT32 l_Width = Width();
         const INT32 l_Height = Height();
         if(l_Anchors.m_bAnchorRight)
         {
            l_Right = l_Base->Properties[DIALOG_WIDTH_NODE].ToINT32() - l_DefLeft - l_DefWidth;
            if(!l_Anchors.m_bAnchorLeft)
               l_Left = l_Width - l_pChild->Width() - l_Right;
         }
         if(l_Anchors.m_bAnchorBottom)
         {
            l_Bottom = l_Base->Properties[DIALOG_HEIGHT_NODE].ToINT32() - l_DefTop - l_DefHeight;
            if(!l_Anchors.m_bAnchorTop)
               l_Top = l_Height - l_pChild->Height() - l_Bottom;
         }
         l_pChild->Position(static_cast<INT16>(l_Left), static_cast<INT16>(l_Top));
         l_pChild->Size(static_cast<INT16>(l_Width - l_Right - l_Left),
                        static_cast<INT16>(l_Height - l_Bottom - l_Top));
         l_pChild->OnUpdateLayout();
      }
      return true;
   }

   GBaseObject* GBaseObject::Child(const GString& in_Name) const
   {
      GGUIObjects::const_iterator l_It = m_Children.find(in_Name);
      if(l_It == m_Children.end())
         return NULL;
      return l_It->second;
   }

   GString GBaseObject::ChildName(INT32 in_iId)
   {
      for(GGUIObjects::iterator l_It = m_Children.begin(); l_It != m_Children.end(); ++l_It)
      {
         if(l_It->second->m_iId == in_iId)
            return l_It->second->m_sName;
         GString l_Name = l_It->second->ChildName(in_iId);
         if(l_Name != "")
            return l_Name;
      }
      return GString("");
   }

   GString GBaseObject::Property(const GString& in_Name)
   {
      return m_Properties[in_Name];
   }

   bool GBaseObject::Property(const GString& in_Name, const GString& in_Value)
   {
      GString l_OldValue = m_Properties[in_Name];
      m_Properties[in_Name] = in_Value;
      OnPropertyChange(in_Name, l_OldValue, in_Value);
      return true;
   }

   void GBaseObject::Anchors(const GAnchorPoints& in_Anchors)
   {
      m_Anchors = in_Anchors;
   }

   void GBaseObject::Parent(GBaseObject* in_pParent)
   {
      if(!m_pParent)
         g_Joshua.GUIManager()->Scene()->Get_Root_Model()->Remove_Child(m_pModel);
      else
         m_pParent->m_pModel->Remove_Child(m_pModel);
      m_pParent = in_pParent;
      if(!m_pParent)
         g_Joshua.GUIManager()->Scene()->Get_Root_Model()->Add_Child(m_pModel);
      else
         m_pParent->m_pModel->Add_Child(m_pModel);
      g_Joshua.GUIManager()->SetDirty();
   }

   UINT32 GBaseObject::NbVisibleObjects()
   {
      return m_VisibleChildren.Size();
   }

   GBaseObject* GBaseObject::VisibleObject(UINT32 in_iIndex)
   {
      GBaseObjectList::GIterator l_It = m_VisibleChildren.Begin();
      for(; in_iIndex; --in_iIndex)
         ++l_It;
      return l_It();
   }

   bool GBaseObject::IsTopMost()
   {
      return Visible() && m_VisibleListNode.Container()->Begin() == m_VisibleListNode;
   }

   void GBaseObject::BringToFront()
   {
      g_Joshua.GUIManager()->BringToFront(this);
   }

   void GBaseObject::SendToBack()
   {
      if(Visible())
      {
         m_VisibleListNode.Container()->MoveBefore(m_VisibleListNode, m_VisibleListNode.Container()->End());
         m_pParent->m_pModel->Send_To_Back(m_pModel);
      }
   }

   void GBaseObject::VisibleInternal(bool in_bVisible)
   {
      if(Visible() == in_bVisible)
         return;

      if(m_pModel)
         m_pModel->Visibility() = in_bVisible ? 1.f : 0.f;

      if(in_bVisible)
      {
         if(m_pParent)
            m_VisibleListNode = m_pParent->m_VisibleChildren.PushBack(this);
         else
            m_VisibleListNode = g_Joshua.GUIManager()->VisibleObjects().PushBack(this);
      }
      else
      {
         m_VisibleListNode.Container()->Remove(m_VisibleListNode);
         m_VisibleListNode = GBaseObjectList::GIterator();
      }
   }

   void GBaseObject::Show()
   {
      if(!Visible())
      {
         VisibleInternal(true);
         BringToFront();
         OnShow();
      }
   }

   void GBaseObject::Hide()
   {
      if(!Visible())
         return;

      for(GBaseObject* l_pFocus = g_Joshua.GUIManager()->Focus(); l_pFocus; l_pFocus = l_pFocus->m_pOwner)
      {
         if(l_pFocus == this)
         {
            g_Joshua.GUIManager()->Focus(NULL);
            break;
         }
      }
      VisibleInternal(false);
      OnHide();
   }

   void GBaseObject::OnShow()
   {
      for(GGUIObjects::iterator l_It = m_Children.begin(); l_It != m_Children.end(); ++l_It)
      {
         if(l_It->second->Visible())
            l_It->second->OnShow();
      }
   }

   void GBaseObject::OnHide()
   {
      for(GGUIObjects::iterator l_It = m_Children.begin(); l_It != m_Children.end(); ++l_It)
      {
         if(!l_It->second->Visible())
            l_It->second->OnHide();
      }
   }

   bool GBaseObject::HasFocus() const
   {
      return g_Joshua.GUIManager()->Focus() == this;
   }

   void GBaseObject::Focus()
   {
      g_Joshua.GUIManager()->Focus(this);
   }

   bool GBaseObject::OnGotFocus(const GBaseObject*, GBaseObject*)
   {
      return false;
   }

   bool GBaseObject::OnLoseFocus(const GBaseObject*, GBaseObject*)
   {
      return false;
   }

   bool GBaseObject::Enabled() const
   {
      return m_bEnabled;
   }

   void GBaseObject::Enabled(bool in_bEnabled)
   {
      m_bEnabled = in_bEnabled;
   }

   INT32 GBaseObject::Left() const
   {
      return static_cast<INT32>(m_pTransform->Position().X.Value());
   }

   INT32 GBaseObject::Top() const
   {
      return static_cast<INT32>(m_pTransform->Position().Y.Value());
   }

   INT32 GBaseObject::Width() const
   {
      return static_cast<INT32>(m_pTransform->Size().X.Value());
   }

   INT32 GBaseObject::Height() const
   {
      return static_cast<INT32>(m_pTransform->Size().Y.Value());
   }

   void GBaseObject::Left(INT32 in_iLeft)
   {
      Position(in_iLeft, Position().y);
   }

   void GBaseObject::Top(INT32 in_iTop)
   {
      Position(Position().x, in_iTop);
   }

   void GBaseObject::Width(INT32 in_iWidth)
   {
      Size(in_iWidth, Size().y);
   }

   void GBaseObject::Height(INT32 in_iHeight)
   {
      Size(Size().x, in_iHeight);
   }

   GVector2D<INT32> GBaseObject::Position() const
   {
      return GVector2D<INT32>(Left(), Top());
   }

   GVector2D<INT32> GBaseObject::Size() const
   {
      return GVector2D<INT32>(Width(), Height());
   }

   void GBaseObject::Position(const GVector2D<INT32>& in_Position)
   {
      Position(in_Position.x, in_Position.y);
   }

   void GBaseObject::Size(const GVector2D<INT32> in_Size)
   {
      Size(in_Size.x, in_Size.y);
   }

   void GBaseObject::Position(INT32 in_iLeft, INT32 in_iTop)
   {
      const REAL32 l_Left = static_cast<REAL32>(in_iLeft);
      const REAL32 l_Top = static_cast<REAL32>(in_iTop);
      const bool l_bMoved = m_pTransform->Position().X.Value() != l_Left ||
                            m_pTransform->Position().Y.Value() != l_Top;
      m_pTransform->Position().X = l_Left;
      m_pTransform->Position().Y = l_Top;
      if(l_bMoved && m_bCreationDone)
         OnMove();
   }

   void GBaseObject::Size(INT32 in_iWidth, INT32 in_iHeight)
   {
      const REAL32 l_Width = static_cast<REAL32>(in_iWidth);
      const REAL32 l_Height = static_cast<REAL32>(in_iHeight);
      const bool l_bResized = m_pTransform->Size().X.Value() != l_Width ||
                              m_pTransform->Size().Y.Value() != l_Height;
      m_pTransform->Size().X = l_Width;
      m_pTransform->Size().Y = l_Height;
      if(l_bResized && m_bCreationDone)
         OnResize();
   }

   GVector2D<INT32> GBaseObject::RelativeToAbsolute(const GVector2D<INT32>& in_Point) const
   {
      GVector2D<INT32> l_Point = in_Point;
      for(const GBaseObject* l_pObject = this; l_pObject; l_pObject = l_pObject->m_pParent)
      {
         l_Point.x += l_pObject->Left();
         l_Point.y += l_pObject->Top();
      }
      return l_Point;
   }

   GVector2D<INT32> GBaseObject::AbsoluteToRelative(const GVector2D<INT32>& in_Point) const
   {
      GVector2D<INT32> l_Point = in_Point;
      for(const GBaseObject* l_pObject = this; l_pObject; l_pObject = l_pObject->m_pParent)
      {
         l_Point.x -= l_pObject->Left();
         l_Point.y -= l_pObject->Top();
      }
      return l_Point;
   }

   bool GBaseObject::ContainsPoint(const GVector2D<INT32>& in_Point) const
   {
      const GVector2D<INT32> l_Point = AbsoluteToRelative(in_Point);
      return l_Point.x > 0 && l_Point.x <= Width() && l_Point.y > 0 && l_Point.y <= Height();
   }

   hash_set<GBaseObject*> GBaseObject::ObjectsFromPos(const GVector2D<INT32>& in_Point)
   {
      hash_set<GBaseObject*> l_Objects;
      hash_set<GBaseObject*> l_Descendants;
      GBaseObjectList::GIterator l_It = m_VisibleChildren.Begin();
      const GBaseObjectList::GIterator l_End = m_VisibleChildren.End();
      while(l_It != l_End)
      {
         if(l_It()->ContainsPoint(in_Point))
         {
            l_Objects.insert(l_It());
            l_Descendants = l_It()->ObjectsFromPos(in_Point);
            l_Objects.insert(l_Descendants.begin(), l_Descendants.end());
         }
         ++l_It;
      }
      return l_Objects;
   }

   bool GBaseObject::Drag(UINT8 in_iButtonCondition)
   {
      return g_Joshua.GUIManager()->Drag(this, in_iButtonCondition);
   }

   void GBaseObject::OnDrag(const GEventData&, const GVector2D<INT32>& in_Offset, const GVector2D<INT32>&)
   {
      const INT16 l_Left = static_cast<INT16>(Left() + in_Offset.x);
      const INT16 l_Top = static_cast<INT16>(Top() + in_Offset.y);
      Position(l_Left > 0 ? l_Left : 0, l_Top > 0 ? l_Top : 0);
   }

   void GBaseObject::OnDragEnd(UINT8)
   {
   }

   bool GBaseObject::FireCustomEvent(UINT32 in_iEvent, const GEventData& in_Data,
                                    bool in_bRecurseOwner, GBaseObject* in_pCaller)
   {
      GBaseObject* l_pObject = this;
      GEventData l_Data = in_Data;
      EEventStatus::Enum l_Status = EEventStatus::NotHandled;
      GVector2D<INT32> l_Position;
      bool l_bTranslate = false;
      if(l_Data.Mouse.Position.x != -1 && l_Data.Mouse.Position.y != -1)
      {
         l_bTranslate = true;
         l_Position = l_Data.Mouse.Position;
      }
      while(l_pObject && (l_Status == EEventStatus::NotHandled || l_Status == EEventStatus::Callback))
      {
         if(l_bTranslate)
            l_Data.Mouse.Position = l_pObject->AbsoluteToRelative(l_Position);
         l_Status = l_pObject->OnCustomEvent(in_iEvent, l_Data, in_pCaller);
         if(!in_bRecurseOwner)
            break;
         if(!in_pCaller && l_Status == EEventStatus::Callback)
            in_pCaller = l_pObject;
         l_pObject = l_pObject->Owner();
      }
      return l_Status == EEventStatus::Handled;
   }

   EEventStatus::Enum GBaseObject::OnCustomEvent(UINT32, const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnChar(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnHotkey(const GEventData&, GBaseObject*)
   {
      return EEventStatus::NotHandled;
   }

   EEventStatus::Enum GBaseObject::OnKeyDown(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      if(in_Data.Key() == VK_F1)
      {
         if(g_Joshua.GUIManager()->TooltipExistant())
         {
            GBaseObject* l_pTarget = g_Joshua.GUIManager()->FindTargetObject(g_Joshua.GUIManager()->MousePosition());
            while(l_pTarget && l_pTarget->TooltipText() == L"")
               l_pTarget = l_pTarget->m_pOwner;

            if(l_pTarget)
            {
               GString l_Text = l_pTarget->TooltipText();
               UINT32 l_iPos = l_Text.find(L"\\n");
               while(l_iPos != GString::npos)
               {
                  l_Text.replace(l_iPos, 2, L"\n");
                  l_iPos = l_Text.find(L"\\n", l_iPos);
               }
               g_Joshua.GUIManager()->TooltipText(l_Text);
               g_Joshua.GUIManager()->TooltipHide();
               g_Joshua.GUIManager()->TooltipShow();
            }
            else
               g_Joshua.GUIManager()->TooltipHide();
         }
      }
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnKeyUp(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      if(in_Data.Key() == VK_F1)
         g_Joshua.GUIManager()->TooltipHide();
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseMove(const GEventData& in_Data, GBaseObject* in_pCaller)
   {
      if(g_Joshua.GUIManager()->TooltipExistant() && g_Joshua.GUIManager()->TooltipObj()->Visible())
      {
         GVector2D<INT32> l_Point = RelativeToAbsolute(in_Data.Mouse.Position);
         l_Point.x -= g_Joshua.GUIManager()->TooltipObj()->Width() + 3;
         l_Point.y -= g_Joshua.GUIManager()->TooltipObj()->Height() + 3;
         g_Joshua.GUIManager()->TooltipObj()->Position(l_Point.x, l_Point.y);
      }
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseClick(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseDown(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseUp(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseEnter(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseLeave(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseOut(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseOver(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }

   EEventStatus::Enum GBaseObject::OnMouseWheel(const GEventData&, GBaseObject* in_pCaller)
   {
      return CallbackOrUnhandled(in_pCaller);
   }
}
}
