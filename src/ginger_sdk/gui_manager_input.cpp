#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace GUI
{
   GBaseObject* GManager::Focus()
   {
      return m_pFocusedObject;
   }

   void GManager::Focus(GBaseObject* in_pObject)
   {
      for(GBaseObject* l_pOwner = in_pObject; l_pOwner; l_pOwner = l_pOwner->m_pOwner)
      {
         if(l_pOwner->RegisteredModalWindow.size())
         {
            for(INT32 i = 0; i < static_cast<INT32>(l_pOwner->RegisteredModalWindow.size()); ++i)
            {
               if(l_pOwner->RegisteredModalWindow[i]->Visible())
               {
                  g_Joshua.GUIManager()->BringToFront(l_pOwner);
                  GBaseObject* l_pModal = l_pOwner->RegisteredModalWindow[i];
                  g_Joshua.GUIManager()->BringToFront(l_pModal);
                  return;
               }
            }
         }
      }

      if(!in_pObject)
      {
         if(m_pFocusedObject != m_pRootParent)
         {
            GBaseObject* l_pOriginalFocus = m_pFocusedObject;
            GBaseObject* l_pCaller = NULL;
            while(m_pFocusedObject && !m_pFocusedObject->OnLoseFocus(m_pRootParent, l_pCaller))
            {
               l_pCaller = m_pFocusedObject;
               m_pFocusedObject = l_pCaller->m_pOwner;
            }
            m_pFocusedObject = m_pRootParent;
            m_pRootParent->OnGotFocus(l_pOriginalFocus);
         }
         return;
      }

      if(in_pObject == m_pFocusedObject)
         return;

      bool l_bVisible = in_pObject->Visible();
      GBaseObject* l_pParent = in_pObject;
      while(l_pParent && l_bVisible)
      {
         l_bVisible = l_pParent->Visible();
         l_pParent = l_pParent->m_pParent;
      }
      if(l_bVisible && in_pObject->m_bFocusable)
      {
         if(m_GUIHooker && !m_GUIHooker->CanGiveFocusTo(in_pObject))
            return;

         GBaseObject* l_pOriginalFocus = m_pFocusedObject;
         GBaseObject* l_pCaller = NULL;
         for(GBaseObject* l_pObject = m_pFocusedObject; l_pObject; l_pObject = l_pObject->m_pOwner)
         {
            if(l_pObject->OnLoseFocus(in_pObject, l_pCaller))
               break;
            l_pCaller = m_pFocusedObject;
         }

         m_pFocusedObject = in_pObject;
         l_pCaller = NULL;
         for(GBaseObject* l_pObject = in_pObject; l_pObject; l_pObject = l_pObject->m_pOwner)
         {
            if(l_pObject->OnGotFocus(l_pOriginalFocus, l_pCaller))
               break;
            l_pCaller = m_pFocusedObject;
         }
      }
      else
         Focus(in_pObject->m_pOwner);
   }

   void GManager::FireEvent(GEventData& in_Data, EKeyAndMouseEvents::Enum in_Event, GBaseObject* in_pObject,
                            const GVector2D<INT32> in_Point, bool in_bRecurse)
   {
      GBaseObject* l_pCaller = NULL;
      EEventStatus::Enum l_Status = EEventStatus::NotHandled;
      GBaseObject* l_pOwner = in_pObject;
      if(m_pMouseDownTarget && in_Event == EKeyAndMouseEvents::OnMouseDown)
      {
         while(l_pOwner)
         {
            if(l_pOwner->RegisteredModalWindow.size())
            {
               for(INT32 i = 0; i < static_cast<INT32>(l_pOwner->RegisteredModalWindow.size()); ++i)
               {
                  if(l_pOwner->RegisteredModalWindow[i]->Visible())
                  {
                     g_Joshua.GUIManager()->BringToFront(l_pOwner);
                     GBaseObject* l_pModal = l_pOwner->RegisteredModalWindow[i];
                     g_Joshua.GUIManager()->BringToFront(l_pModal);
                     return;
                  }
               }
            }
            l_pOwner = l_pOwner->m_pOwner;
         }
      }
      else
      {
         while(l_pOwner)
         {
            if(l_pOwner->RegisteredModalWindow.size())
            {
               for(INT32 i = 0; i < static_cast<INT32>(l_pOwner->RegisteredModalWindow.size()); ++i)
               {
                  if(l_pOwner->RegisteredModalWindow[i]->Visible())
                     return;
               }
            }
            l_pOwner = l_pOwner->m_pOwner;
         }
      }

      if(m_GUIHooker)
      {
         // BUG: A null target still gets this call. AbsoluteToRelative checks its receiver in the parent walk.
         in_Data.Mouse.Position = in_pObject->AbsoluteToRelative(in_Point);
         if(!m_GUIHooker->CanFireEvent(in_Event, in_pObject, in_Data))
            return;
      }

      while(in_pObject)
      {
         if(l_Status != EEventStatus::NotHandled && l_Status != EEventStatus::Callback)
            break;
         in_Data.Mouse.Position = in_pObject->AbsoluteToRelative(in_Point);
         l_Status = (in_pObject->*m_EventProcTable[in_Event])(in_Data, l_pCaller);
         if(!in_bRecurse && l_Status != EEventStatus::Callback)
            break;
         if(!l_pCaller && l_Status == EEventStatus::Callback)
            l_pCaller = in_pObject;
         in_pObject = in_pObject->m_pOwner;
      }
   }

   HCURSOR GManager::MousePointer()
   {
      return m_CurrentCursor;
   }

   void GManager::OnSetCursorEvent()
   {
      SetCursor(m_CurrentCursor);
   }

   bool GManager::SetMousePointer(EDefaultMousePointer::Enum in_Pointer)
   {
      static HCURSOR l_LastDefaultCursor = NULL;
      static INT32 l_LastDefaultPointer = -1;
      if(m_CurrentCursor == l_LastDefaultCursor && l_LastDefaultPointer == in_Pointer)
         return true;
      HCURSOR l_Cursor = LoadCursor(NULL, reinterpret_cast<LPCTSTR>(in_Pointer));
      if(!l_Cursor)
         return false;
      m_CurrentCursor = l_Cursor;
      l_LastDefaultCursor = l_Cursor;
      l_LastDefaultPointer = in_Pointer;
      SetCursor(l_Cursor);
      return true;
   }

   bool GManager::SetMousePointer(GFile& in_File)
   {
      static HCURSOR l_LastFileCursor = NULL;
      static GFile* l_pLastFile = NULL;
      if(m_CurrentCursor == l_LastFileCursor && &in_File == l_pLastFile)
         return true;

      GString l_Path;
      if(!in_File.Extract(l_Path))
         return false;
      HCURSOR l_Cursor = static_cast<HCURSOR>(LoadImageW(NULL, l_Path.c_str(), IMAGE_CURSOR, 0, 0,
                                                       LR_LOADFROMFILE | LR_SHARED));
      in_File.Unextract();
      if(!l_Cursor)
         return false;

      m_CurrentCursor = l_Cursor;
      l_pLastFile = &in_File;
      l_LastFileCursor = l_Cursor;
      SetCursor(l_Cursor);
      return true;
   }

   void GManager::SetMousePosition(const GVector2D<INT32>& in_Pos)
   {
      POINT l_Point = { in_Pos.x, in_Pos.y };
      ClientToScreen(g_Joshua.Renderer()->Get_Engine().m_HWnd, &l_Point);
      SetCursorPos(l_Point.x, l_Point.y);
      m_MousePosition = in_Pos;
   }

   void GManager::MouseDownTarget(GBaseObject* in_pObject)
   {
      m_pMouseDownTarget = in_pObject;
   }

   GBaseObject* GManager::MouseDownTarget() const
   {
      return m_pMouseDownTarget;
   }

   bool GManager::Drag(GBaseObject* in_pObject, UINT8 in_iButton)
   {
      const SHORT l_Left = GetKeyState(VK_LBUTTON);
      const SHORT l_Right = GetKeyState(VK_RBUTTON);
      const SHORT l_Middle = GetKeyState(VK_MBUTTON);
      if(!(m_iDragMode & (1 << in_iButton)))
      {
         GMouseBits l_Down;
         l_Down.Field = 0;
         l_Down.Bits.Middle = HIWORD(l_Middle);
         l_Down.Bits.Right = HIWORD(l_Right);
         l_Down.Bits.Left = HIWORD(l_Left);
         if(l_Down.Field)
         {
            if(m_pDraggedObject != in_pObject && m_iDragMode)
            {
               for(INT32 l_Button = 0; l_Button < 3; ++l_Button)
               {
                  if(m_iDragMode & (1 << l_Button))
                     m_pDraggedObject->OnDragEnd(static_cast<UINT8>(l_Button));
               }
               m_iDragMode = 0;
            }
            m_OrigMousePosition = m_MousePosition;
            m_pDraggedObject = in_pObject;
            m_iDragMode |= 1 << in_iButton;
            return true;
         }
      }
      return false;
   }

   void GManager::OnMouseMove(GEventData& in_Data, const GVector2D<INT32>& in_Point)
   {
      using namespace EKeyAndMouseEvents;
      GBaseObject* l_pTarget = FindTargetObject(in_Point);
      if(m_iDragMode)
      {
         in_Data.Data = l_pTarget;
         in_Data.Mouse.Position = m_MousePosition;
         if(m_pDraggedObject && m_MousePosition.x != -1 && m_MousePosition.y != -1)
         {
            const GVector2D<INT32>& l_Relative = in_Point - m_OrigMousePosition;
            const GVector2D<INT32>& l_Offset = in_Point - m_MousePosition;
            m_pDraggedObject->OnDrag(in_Data, l_Offset, l_Relative);
         }
         m_MousePosition = in_Point;
         return;
      }
      else if(in_Data.Mouse.Down.Field && m_pMouseDownTarget)
      {
         FireEvent(in_Data, EKeyAndMouseEvents::OnMouseMove, m_pMouseDownTarget, in_Point);
         if(m_pMouseDownTarget != l_pTarget)
         {
            if(m_pPreviousTarget)
            {
               FireEvent(in_Data, OnMouseOut, m_pMouseDownTarget, in_Point);
               FireEvent(in_Data, OnMouseLeave, m_pMouseDownTarget, in_Point, false);
               m_pPreviousTarget = NULL;
            }
         }
         else if(!m_pPreviousTarget)
         {
            FireEvent(in_Data, OnMouseOver, m_pMouseDownTarget, in_Point);
            FireEvent(in_Data, OnMouseEnter, m_pMouseDownTarget, in_Point, false);
            m_pPreviousTarget = m_pMouseDownTarget;
         }
         m_MousePosition = in_Point;
         return;
      }
      else
      {
         FireEvent(in_Data, EKeyAndMouseEvents::OnMouseMove, l_pTarget, in_Point);
         if(m_pPreviousTarget != l_pTarget)
         {
            if(m_pPreviousTarget)
               FireEvent(in_Data, OnMouseOut, m_pPreviousTarget, in_Point);
            if(l_pTarget)
               FireEvent(in_Data, OnMouseOver, l_pTarget, in_Point);
         }

         if(m_MousePosition.x != -1 && m_MousePosition.y != -1)
         {
            const hash_set<GBaseObject*> l_Inside = ObjectsFromPos(in_Point);
            for(hash_set<GBaseObject*>::const_iterator l_It = m_vWereInside.begin(); l_It != m_vWereInside.end(); ++l_It)
            {
               if(l_Inside.find(*l_It) == l_Inside.end())
                  FireEvent(in_Data, OnMouseLeave, *l_It, in_Point, false);
            }
            for(hash_set<GBaseObject*>::const_iterator l_It = l_Inside.begin(); l_It != l_Inside.end(); ++l_It)
            {
               if(m_vWereInside.find(*l_It) == m_vWereInside.end())
                  FireEvent(in_Data, OnMouseEnter, *l_It, in_Point, false);
            }
            m_vWereInside = l_Inside;
         }
         m_pPreviousTarget = l_pTarget;
      }
      m_MousePosition = in_Point;
   }

   LRESULT GManager::OnMouseEvent(UINT32 in_iMessage, WPARAM in_State, const GVector2D<INT32>& in_Point)
   {
      using namespace EKeyAndMouseEvents;
      GEventData l_Data;
      EKeyAndMouseEvents::Enum l_Event = None;
      l_Data.Data = NULL;
      l_Data.Mouse.WheelDelta = GET_WHEEL_DELTA_WPARAM(in_State) / WHEEL_DELTA;
      l_Data.Keyboard.Shift = (in_State & MK_SHIFT) == MK_SHIFT;
      l_Data.Keyboard.Ctrl = (in_State & MK_CONTROL) == MK_CONTROL;
      l_Data.Keyboard.Alt = HIWORD(GetKeyState(VK_MENU));
      l_Data.Mouse.Actor.Field = 0;
      l_Data.Mouse.Down.Field = 0;
      l_Data.Mouse.Down.Bits.Left = (in_State & MK_LBUTTON) == MK_LBUTTON;
      l_Data.Mouse.Down.Bits.Right = (in_State & MK_RBUTTON) == MK_RBUTTON;
      l_Data.Mouse.Down.Bits.Middle = (in_State & MK_MBUTTON) == MK_MBUTTON;

      GBaseObject* l_pTarget = m_pMouseDownTarget ? m_pMouseDownTarget : FindTargetObject(in_Point);
      l_Data.InitialRecipient = l_pTarget;
      if(in_iMessage == WM_MOUSEMOVE)
      {
         OnMouseMove(l_Data, in_Point);
         return 0;
      }

      switch(in_iMessage)
      {
      case WM_LBUTTONDOWN:
      case WM_RBUTTONDOWN:
      case WM_MBUTTONDOWN:
         {
            l_Event = OnMouseDown;
            const DWORD l_Now = GetTickCount();
            if(m_pPreviousTarget == l_pTarget && l_Now > m_uLastMouseDownTime &&
               l_Now <= m_uLastMouseDownTime + m_uDoubleClickTime)
            {
               const INT32 l_XDistance = abs(in_Point.x - m_MousePosition.x);
               const INT32 l_YDistance = abs(in_Point.y - m_MousePosition.y);
               m_bDoDoubleClick = l_XDistance < GetSystemMetrics(SM_CXDOUBLECLK) &&
                                  l_YDistance < GetSystemMetrics(SM_CYDOUBLECLK);
            }
            m_uLastMouseDownTime = l_Now;
            m_pMouseDownTarget = l_pTarget;
            if(!m_bDoDoubleClick)
               m_pLastClickedObject = l_pTarget;
            Focus(l_pTarget);
         }
         break;
      case WM_LBUTTONUP:
      case WM_RBUTTONUP:
      case WM_MBUTTONUP:
         if(m_iDragMode)
         {
            const UINT8 l_Button = static_cast<UINT8>((in_iMessage - WM_LBUTTONUP) / 3);
            if(m_pDraggedObject)
               m_pDraggedObject->OnDragEnd(l_Button);
            m_iDragMode &= ~(1 << l_Button);
         }
         l_Event = OnMouseUp;
         break;
      case WM_MOUSEWHEEL:
         l_Event = OnMouseWheel;
         m_bDoDoubleClick = false;
         break;
      }
      if(m_bDoDoubleClick && m_pLastClickedObject != m_pMouseDownTarget)
         m_bDoDoubleClick = false;
      l_Data.Mouse.IsDoubleClick = m_bDoDoubleClick;

      switch(in_iMessage)
      {
      case WM_LBUTTONDOWN:
      case WM_LBUTTONUP:
      case WM_LBUTTONDBLCLK:
         l_Data.Mouse.Actor.Bits.Left = 1;
         break;
      case WM_MBUTTONDOWN:
      case WM_MBUTTONUP:
      case WM_MBUTTONDBLCLK:
         l_Data.Mouse.Actor.Bits.Middle = 1;
         break;
      case WM_RBUTTONDOWN:
      case WM_RBUTTONUP:
      case WM_RBUTTONDBLCLK:
         l_Data.Mouse.Actor.Bits.Right = 1;
         break;
      }
      if(l_Event != None)
         FireEvent(l_Data, l_Event, l_pTarget, in_Point);

      switch(in_iMessage)
      {
      case WM_LBUTTONUP:
      case WM_MBUTTONUP:
      case WM_RBUTTONUP:
         m_bDoDoubleClick = false;
         if(l_pTarget && l_pTarget == FindTargetObject(in_Point))
            FireEvent(l_Data, OnMouseClick, l_pTarget, in_Point);
         m_pMouseDownTarget = NULL;
         break;
      }
      return 0;
   }

   LRESULT GManager::OnKeyEvent(UINT32 in_iMessage, WPARAM in_Key, GWin32KeyEvent*)
   {
      using namespace EKeyAndMouseEvents;
      if(!m_pFocusedObject)
         return 0;

      GEventData l_Data;
      l_Data.Data = NULL;
      l_Data.Mouse.WheelDelta = 0;
      l_Data.Keyboard.Actor = static_cast<INT16>(in_Key);
      l_Data.Keyboard.Shift = HIWORD(GetKeyState(VK_SHIFT));
      l_Data.Keyboard.Ctrl = HIWORD(GetKeyState(VK_CONTROL));
      l_Data.Keyboard.Alt = HIWORD(GetKeyState(VK_MENU));
      l_Data.Mouse.Actor.Field = 0;
      l_Data.Mouse.Down.Field = 0;
      l_Data.Mouse.Down.Bits.Left = HIWORD(GetKeyState(VK_LBUTTON));
      l_Data.Mouse.Down.Bits.Right = HIWORD(GetKeyState(VK_RBUTTON));
      l_Data.Mouse.Down.Bits.Middle = HIWORD(GetKeyState(VK_MBUTTON));

      GBaseObject* l_pTarget = m_pFocusedObject;
      UINT32 l_ReceiverHotkey = 0;
      UINT32 l_GlobalHotkey = 0;
      const GHotkeysCount::iterator l_Count = Hotkeys.m_HotkeysCount.find(l_Data.Keyboard);
      if(l_Count != Hotkeys.m_HotkeysCount.end() && l_Count->second)
      {
         for(GBaseObject* l_pObject = m_pFocusedObject; l_pObject; l_pObject = l_pObject->m_pOwner)
         {
            const GDirectHotkeys::iterator l_Key = Hotkeys.m_DirectHotkeys.find(UniqueHotkey(l_Data.Keyboard, l_pObject));
            if(l_Key != Hotkeys.m_DirectHotkeys.end())
            {
               l_ReceiverHotkey = l_Key->second;
               break;
            }
         }
         const GDirectHotkeys::iterator l_Key = Hotkeys.m_DirectHotkeys.find(UniqueHotkey(l_Data.Keyboard, NULL));
         if(l_Key != Hotkeys.m_DirectHotkeys.end())
            l_GlobalHotkey = l_Key->second;
      }

      const bool l_bRepeat = l_ReceiverHotkey && m_LastKeyWasHot &&
                             static_cast<size_t>(l_Data.Keyboard) == static_cast<size_t>(m_LastKeyDown);
      EKeyAndMouseEvents::Enum l_Event = None;
      switch(in_iMessage)
      {
      case WM_KEYDOWN:
      case WM_SYSKEYDOWN:
         m_LastKeyWasHot = l_ReceiverHotkey != 0;
         if(!l_ReceiverHotkey && !l_GlobalHotkey)
         {
            l_Event = OnKeyDown;
            if(m_pKeyDownTarget && m_pKeyDownTarget != m_pFocusedObject)
               FireEvent(l_Data, OnKeyUp, m_pKeyDownTarget, m_MousePosition);
            m_pKeyDownTarget = m_pFocusedObject;
            break;
         }
         if(!l_bRepeat)
         {
            m_LastKeyDown = l_Data.Keyboard;
            if(l_ReceiverHotkey)
            {
               l_Data.Data = &Hotkeys.m_Hotkeys[l_ReceiverHotkey];
               if(m_GUIHooker && !m_GUIHooker->CanFireHotkey(l_Data, Hotkeys.m_Hotkeys[l_ReceiverHotkey].ReceiverParent))
                  return 0;
               if(Hotkeys.m_Hotkeys[l_ReceiverHotkey].ReceiverParent->OnHotkey(l_Data) == EEventStatus::Handled)
                  return 0;
            }
            if(l_GlobalHotkey)
            {
               l_Data.Data = &Hotkeys.m_Hotkeys[l_GlobalHotkey];
               if(!m_GUIHooker || m_GUIHooker->CanFireHotkey(l_Data, NULL))
                  g_Joshua.Client()->OnGlobalHotkey(l_Data);
            }
         }
         return 0;
      case WM_KEYUP:
      case WM_SYSKEYUP:
         m_LastKeyWasHot = false;
         if(l_ReceiverHotkey)
            return 0;
         l_pTarget = m_pKeyDownTarget;
         m_pKeyDownTarget = NULL;
         l_Event = OnKeyUp;
         break;
      case WM_CHAR:
         if(l_ReceiverHotkey || m_LastKeyWasHot)
            return 0;
         l_pTarget = m_pKeyDownTarget;
         l_Event = OnChar;
         break;
      default:
         return 0;
      }
      if(!l_pTarget)
         l_pTarget = m_pFocusedObject;
      if(l_Event != None)
         FireEvent(l_Data, l_Event, l_pTarget, m_MousePosition);
      return 0;
   }

   GManager::GHotkeysController::GHotkeysController(const GHotkeysController&)
   {
   }

   GManager::GHotkeysController& GManager::GHotkeysController::operator=(const GHotkeysController&)
   {
      return *this;
   }

   UINT32 GManager::GHotkeysController::Register(GKeyboardInfo in_Key, GBaseObject* in_pReceiver)
   {
      const UniqueHotkey l_Key(in_Key, in_pReceiver);
      const GDirectHotkeys::iterator l_Existing = m_DirectHotkeys.find(l_Key);
      if(l_Existing != m_DirectHotkeys.end())
         return l_Existing->second;

      GHotkeyInfo l_Info;
      l_Info.Key = in_Key;
      l_Info.ID = ++m_MaxID;
      l_Info.ReceiverParent = in_pReceiver;
      m_Hotkeys.insert(make_pair(l_Info.ID, l_Info));
      m_DirectHotkeys.insert(GDirectHotkeys::value_type(UniqueHotkey(in_Key, in_pReceiver), l_Info.ID));
      m_HotkeyedObjects.insert(GBoundHotkeys::value_type(in_pReceiver, l_Info.ID));
      const GHotkeysCount::iterator l_Count = m_HotkeysCount.find(in_Key);
      if(l_Count == m_HotkeysCount.end())
         m_HotkeysCount[in_Key] = 1;
      else
         ++l_Count->second;
      return l_Info.ID;
   }

   bool GManager::GHotkeysController::Unregister(UINT32 in_iId)
   {
      const GHotkeys::iterator l_It = m_Hotkeys.find(in_iId);
      if(l_It == m_Hotkeys.end())
         return false;

      const GHotkeyInfo& l_Info = l_It->second;
      GBaseObject* l_pReceiver = l_Info.ReceiverParent;
      m_DirectHotkeys.erase(UniqueHotkey(l_Info.Key, l_pReceiver));
      for(GBoundHotkeys::iterator l_Bound = m_HotkeyedObjects.find(l_pReceiver);
          l_Bound != m_HotkeyedObjects.end() && l_Bound->first == l_pReceiver; ++l_Bound)
      {
         if(l_Bound->second == l_It->first)
         {
            m_HotkeyedObjects.erase(l_Bound);
            break;
         }
      }
      // BUG: Unregistering a key never decrements its entry in m_HotkeysCount.
      m_Hotkeys.erase(l_It);
      return true;
   }

   GBaseObject* GManager::GHotkeysController::UnregisterKey(INT16 in_iKey)
   {
      GBaseObject* l_pReceiver = NULL;
      for(GHotkeys::iterator l_It = m_Hotkeys.begin(); l_It != m_Hotkeys.end(); ++l_It)
      {
         if(l_It->second.Key.Actor == in_iKey)
         {
            l_pReceiver = l_It->second.ReceiverParent;
            Unregister(l_It->first);
            break;
         }
      }
      return l_pReceiver;
   }

   void GManager::GHotkeysController::UnregisterHotkeysBoundTo(GBaseObject* in_pReceiver)
   {
      for(;;)
      {
         const GBoundHotkeys::iterator l_It = m_HotkeyedObjects.find(in_pReceiver);
         if(l_It == m_HotkeyedObjects.end())
            break;
         Unregister(l_It->second);
      }
   }

   GString& GManager::GHotkeysController::Description(UINT32 in_iId)
   {
      return const_cast<GString&>(static_cast<const GHotkeysController&>(*this).Description(in_iId));
   }

   const GString& GManager::GHotkeysController::Description(UINT32 in_iId) const
   {
      const GHotkeys::const_iterator l_It = m_Hotkeys.find(in_iId);
      if(l_It != m_Hotkeys.end())
         return l_It->second.Description;
      m_Dummy.clear();
      return m_Dummy;
   }

   const GHotkeys& GManager::GHotkeysController::List() const
   {
      return m_Hotkeys;
   }
}
}
