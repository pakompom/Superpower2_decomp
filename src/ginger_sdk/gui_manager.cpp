#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_camera_itf.h"
#include "../includes/GFX/golem_gfx_render_tree_itf.h"
#include "../includes/GFX/golem_gfx_scene_itf.h"

namespace SDK
{
namespace GUI
{
   namespace
   {
      bool IsOwnedBy(GBaseObject* in_pObject, const GBaseObject* in_pOwner)
      {
         for(; in_pObject; in_pObject = in_pObject->Owner())
         {
            if(in_pObject == in_pOwner)
               return true;
         }
         return false;
      }
   }

   GManager::GManager()
      // BUG: The original leaves m_pDraggedObject unset until the first drag.
      : m_pScene(NULL), m_bDirty(false), m_iDragMode(0),
        m_bDoDoubleClick(false), m_pFocusedObject(NULL), m_pMouseDownTarget(NULL),
        m_pKeyDownTarget(NULL), m_pPreviousTarget(NULL), m_uLastMouseDownTime(0),
        m_uDoubleClickTime(GetDoubleClickTime()), m_MousePosition(-1, -1), m_pRootParent(NULL),
        m_LastKeyWasHot(false), m_CurrentCursor(LoadCursor(NULL, IDC_ARROW)), m_pTooltipObj(NULL),
        m_pTooltipTextObj(NULL), m_GUIHooker(NULL)
   {
      m_EventProcTable[EKeyAndMouseEvents::None] = NULL;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseClick] = &GBaseObject::OnMouseClick;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseDown] = &GBaseObject::OnMouseDown;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseEnter] = &GBaseObject::OnMouseEnter;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseLeave] = &GBaseObject::OnMouseLeave;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseMove] = &GBaseObject::OnMouseMove;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseOut] = &GBaseObject::OnMouseOut;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseOver] = &GBaseObject::OnMouseOver;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseUp] = &GBaseObject::OnMouseUp;
      m_EventProcTable[EKeyAndMouseEvents::OnMouseWheel] = &GBaseObject::OnMouseWheel;
      m_EventProcTable[EKeyAndMouseEvents::OnKeyDown] = &GBaseObject::OnKeyDown;
      m_EventProcTable[EKeyAndMouseEvents::OnKeyUp] = &GBaseObject::OnKeyUp;
      m_EventProcTable[EKeyAndMouseEvents::OnChar] = &GBaseObject::OnChar;
   }

   GManager::~GManager()
   {
   }

   bool GManager::Initialize()
   {
      g_Joshua.Renderer()->ClearFrameBuffer(GColorRGBReal(0.f, 0.f, 0.f, 1.f));

      m_pScene = g_Joshua.Renderer()->Create_Scene();
      m_pScene->ClearFrameBuffer(false);
      g_Joshua.Renderer()->RenderTree()->AddScene(m_pScene);
      CGFX_Camera_Itf* l_pCamera = g_Joshua.Renderer()->Create_Camera();
      m_pScene->Set_Active_Camera(l_pCamera);
      m_pScene->Get_Root_Model()->Set_Primitive(l_pCamera);
      l_pCamera->View_Type(GFX::VIEW_ORTHOGONAL);
      l_pCamera->Near_Plane() = -1.f;
      l_pCamera->Far_Plane() = 1.f;
      l_pCamera->Release();
      SetDirty();

      REGISTER_GUI_OBJECT(GFrame);
      REGISTER_GUI_OBJECT(GButton);
      REGISTER_GUI_OBJECT(GLabel);
      REGISTER_GUI_OBJECT(GEditBox);
      REGISTER_GUI_OBJECT(GUIContainer);
      REGISTER_GUI_OBJECT(GVScrollBar);
      REGISTER_GUI_OBJECT(GHScrollBar);
      REGISTER_GUI_OBJECT(GListBox);
      REGISTER_GUI_OBJECT(GPictureBox);
      REGISTER_GUI_OBJECT(GComboBox);
      REGISTER_GUI_OBJECT(GConsole);
      REGISTER_GUI_OBJECT(GTabbed);
      REGISTER_GUI_OBJECT(GTabPage);
      REGISTER_GUI_OBJECT(GToggle);
      REGISTER_GUI_OBJECT(GGraphZone);
      REGISTER_GUI_OBJECT(GTreeView);
      REGISTER_GUI_OBJECT(GListItem);

      m_pRootParent = CREATE_GUI_OBJECT_VISIBLE(GUIContainer, NULL);
      m_pRootParent->Position(0, 0);
      m_pFocusedObject = m_pRootParent;
      CGFX_Renderer_Init_Mode l_Mode;
      g_Joshua.Renderer()->Get_Current_Mode(&l_Mode);
      m_pRootParent->Size(l_Mode.m_Resolution.x, l_Mode.m_Resolution.y);
      return true;
   }

   bool GManager::Shutdown()
   {
      ReleaseAsyncObjects();
      m_pRootParent->OnDestroy();
      SAFE_DELETE(m_pRootParent);
      GEditBox::Clean();
      m_Definitions.clear();
      g_Joshua.Renderer()->RenderTree()->RemoveScene(m_pScene);
      SAFE_RELEASE(m_pScene);
      return true;
   }

   bool GManager::Update()
   {
      if(m_bDirty)
         m_bDirty = false;
      return true;
   }

   void GManager::SetDirty()
   {
      m_bDirty = true;
   }

   bool GManager::RegisterConstructorInternal(const GString& in_Name, GUIOBJ_CONSTR_FUNC_PTR in_pFunction)
   {
      if(!in_pFunction || !in_Name.c_str())
         return false;
      m_Constructors[in_Name] = in_pFunction;
      return true;
   }

   bool GManager::Definition(const GString& in_Type, GDODefClass_SPtr& out_Definition)
   {
      const GDODefinitions::iterator l_It = m_Definitions.find(in_Type);
      if(l_It == m_Definitions.end())
         return false;
      out_Definition = l_It->second;
      return true;
   }

   bool GManager::ReadDialogResource(GFile& in_File)
   {
      GString l_Path;
      if(in_File.Extract(l_Path))
      {
         GDOResourceReader l_Reader;
         if(l_Reader.ParseResources(l_Path))
         {
            m_Definitions = l_Reader.GetDefinitions();
            in_File.Unextract();
            return true;
         }
         in_File.Unextract();
      }
      return false;
   }

   INT32 GManager::PropertyToPixels(const GString& in_Value, INT32 in_iFullValue, bool in_bRelative)
   {
      INT32 l_Value = _wtoi(in_Value.c_str());
      if(!in_bRelative)
         return l_Value;
      if(l_Value > 100)
         l_Value = 100;
      else if(l_Value < 0)
         l_Value = 0;
      return in_iFullValue * l_Value / 100;
   }

   GBaseObject* GManager::CreateObjectRecurse(GDODefClass_SPtr in_Definition, GBaseObject* in_pParent)
   {
      GDODefClass_SPtr l_Type = in_Definition;
      GUIOBJ_CONSTR_FUNC_PTR l_pConstructor = m_Constructors[l_Type->Type];
      if(!l_pConstructor)
      {
         while(l_Type.get())
         {
            l_pConstructor = m_Constructors[l_Type->Base];
            if(l_pConstructor)
               break;
            l_Type = m_Definitions[l_Type->Base];
            if(!l_Type.get())
            {
               g_Joshua.Log("GManager::create_object : \n\t\tNo constructor registered for the type " + in_Definition->Name, MSGTYPE_WARNING);
               return NULL;
            }
         }
         if(!l_pConstructor)
         {
            g_Joshua.Log("GManager::create_object : \n\t\tNo constructor registered for the type " + in_Definition->Name, MSGTYPE_WARNING);
            return NULL;
         }
      }
      GBaseObject* l_pObject = l_pConstructor();
      if(!l_pObject)
      {
         g_Joshua.Log("GManager::create_object : \n\t\tConstructor didnt construct anything !!! ->" + in_Definition->Name, MSGTYPE_ERROR);
         return NULL;
      }

      l_pObject->Parent(in_pParent);
      l_pObject->m_Properties = in_Definition->Properties;
      l_pObject->m_iId = _wtoi(in_Definition->Id.c_str());
      l_pObject->Name(in_Definition->Name);
      l_pObject->m_sType = in_Definition->Type;
      l_pObject->m_spDefinition = in_Definition;
      l_pObject->Model()->Name(in_Definition->Name);

      const GString l_Relativity = l_pObject->Property(DIALOG_POSITIONS_RELATIVE_NODE);
      const bool l_bLeftRelative = l_Relativity.find(DIALOG_RELATIVE_LEFT) != GString::npos;
      const bool l_bTopRelative = l_Relativity.find(DIALOG_RELATIVE_TOP) != GString::npos;
      const bool l_bWidthRelative = l_Relativity.find(DIALOG_RELATIVE_WIDTH) != GString::npos;
      const bool l_bHeightRelative = l_Relativity.find(DIALOG_RELATIVE_HEIGHT) != GString::npos;
      GString l_Value;
      CGFX_Renderer_Init_Mode l_Mode;
      g_Joshua.Renderer()->Get_Current_Mode(&l_Mode);

      l_Value = l_pObject->Property(DIALOG_WIDTH_NODE);
      if(l_Value != "")
         l_pObject->Width(PropertyToPixels(l_Value, in_pParent ? in_pParent->Width() : l_Mode.m_Resolution.x, l_bWidthRelative));
      else
         l_pObject->Width(DEFAULT_WIDTH);

      l_Value = l_pObject->Property(DIALOG_HEIGHT_NODE);
      INT32 l_Height = DEFAULT_HEIGHT;
      if(l_Value != "")
      {
         const INT32 l_ParentHeight = in_pParent ? in_pParent->Height() : l_Mode.m_Resolution.y;
         l_Height = PropertyToPixels(l_Value, l_ParentHeight, l_bHeightRelative);
      }
      l_pObject->Height(l_Height);

      l_Value = l_pObject->Property(DIALOG_LEFT_POSITION_NODE);
      if(l_Value != "")
         l_pObject->Left(PropertyToPixels(l_Value, in_pParent ? in_pParent->Width() : l_Mode.m_Resolution.x, l_bLeftRelative));
      else
      {
         const INT32 l_ParentWidth = in_pParent ? in_pParent->Width() : l_Mode.m_Resolution.x;
         l_pObject->Left(static_cast<INT32>((l_ParentWidth - l_pObject->Width()) * 0.5));
      }

      l_Value = l_pObject->Property(DIALOG_TOP_POSITION_NODE);
      INT32 l_Top;
      if(l_Value != "")
      {
         const INT32 l_ParentHeight = in_pParent ? in_pParent->Height() : l_Mode.m_Resolution.y;
         l_Top = PropertyToPixels(l_Value, l_ParentHeight, l_bTopRelative);
      }
      else
      {
         const INT32 l_ParentHeight = in_pParent ? in_pParent->Height() : l_Mode.m_Resolution.y;
         l_Top = static_cast<INT32>((l_ParentHeight - l_pObject->Height()) * 0.4);
      }
      l_pObject->Top(l_Top);

      GDODefinitions::iterator l_Child = in_Definition->Childs.begin();
      while(l_Child != in_Definition->Childs.end())
      {
         GBaseObject* l_pChild = CreateObjectRecurse(l_Child->second, l_pObject);
         if(!l_pChild)
         {
            g_Joshua.Log("Couldnt create Child (?) for l_Obj:" + in_Definition->Name, MSGTYPE_WARNING);
            break;
         }
         l_pObject->m_Children[l_pChild->m_sName] = l_pChild;
         l_pChild->Show();
         ++l_Child;
      }
      return l_pObject;
   }

   GBaseObject* GManager::GetNewGUIObjectInternal(const GString& in_Type, const GString& in_Name,
                                                 GBaseObject* in_pParent, bool in_bVisible, bool in_bFocusable)
   {
      GDODefClass_SPtr l_Definition;
      if(GDOResourceReader::IsTypeGeneric(in_Type))
      {
         l_Definition = GDODefClass_SPtr(new GDODefClass);
         l_Definition.get()->Name = in_Name;
         l_Definition.get()->Type = in_Type;
      }
      else
         l_Definition = m_Definitions[in_Type];

      if(!l_Definition.get())
      {
         g_Joshua.Log(UNKNOWN_OBJECT_TYPE + in_Type,
                      "source\\golem_gui_manager.cpp", MSGTYPE_ERROR);
         return NULL;
      }

      GBaseObject* l_pObject = CreateObjectRecurse(l_Definition, in_pParent);
      if(!l_pObject)
      {
         g_Joshua.Log(ERROR_CANT_CREATE_GUI_OBJECT + in_Type,
                      "source\\golem_gui_manager.cpp", MSGTYPE_ERROR);
         return NULL;
      }
      l_pObject->m_sName = in_Name;
      if(!in_pParent)
         in_pParent = m_pRootParent;
      l_pObject->Parent(in_pParent);
      if(in_pParent)
         in_pParent->m_Children[in_Name] = l_pObject;

      l_pObject->OnCreate();
      l_pObject->m_bFocusable = in_bFocusable;
      if(in_bVisible)
         l_pObject->Show();
      return l_pObject;
   }

   void GManager::ReleaseObjectAsync(GBaseObject* in_pObject)
   {
      if(find(m_ObjectsToClean.begin(), m_ObjectsToClean.end(), in_pObject) == m_ObjectsToClean.end())
         m_ObjectsToClean.push_back(in_pObject);
   }

   bool GManager::ReleaseAsyncObjects()
   {
      if(!m_ObjectsToClean.empty())
      {
         for(list<GBaseObject*>::iterator l_It = m_ObjectsToClean.begin(); l_It != m_ObjectsToClean.end(); ++l_It)
            ReleaseObject(*l_It);
         m_ObjectsToClean.clear();
      }
      return true;
   }

   bool GManager::ReleaseObject(GBaseObject* in_pObject)
   {
      if(!in_pObject)
         return false;

      SetDirty();
      if(IsOwnedBy(m_pPreviousTarget, in_pObject))
         m_pPreviousTarget = NULL;
      if(IsOwnedBy(m_pFocusedObject, in_pObject))
         Focus(NULL);
      if(IsOwnedBy(m_pMouseDownTarget, in_pObject))
         m_pMouseDownTarget = NULL;
      if(IsOwnedBy(m_pKeyDownTarget, in_pObject))
         m_pKeyDownTarget = NULL;
      if(m_pDraggedObject == in_pObject)
         m_pDraggedObject = NULL;

      GBaseObject* l_pParent = in_pObject->m_pParent;
      if(!l_pParent)
      {
         for(GGUIObjects::iterator l_It = m_GUIObjects.begin(); l_It != m_GUIObjects.end(); ++l_It)
         {
            if(l_It->second == in_pObject)
            {
               m_Mutex.Lock();
               m_GUIObjects.erase(l_It);
               in_pObject->OnDestroy();
               delete in_pObject;
               m_Mutex.Unlock();
               return true;
            }
         }
         return false;
      }

      const GGUIObjects::iterator l_End = l_pParent->m_Children.end();
      for(GGUIObjects::iterator l_It = l_pParent->m_Children.begin(); l_It != l_End; ++l_It)
      {
         if(l_It->second == in_pObject)
         {
            l_pParent->m_Children.erase(l_It);
            break;
         }
      }
      in_pObject->OnDestroy();
      delete in_pObject;
      m_vWereInside = ObjectsFromPos(m_MousePosition);
      return true;
   }

   GList<GBaseObject*>& GManager::VisibleObjects()
   {
      return m_VisibleObjects;
   }

   GBaseObject* GManager::FindTargetObject(const GVector2D<INT32>& in_Point, const GBaseObject* in_pParent) const
   {
      GBaseObject* l_pTarget = NULL;
      const GBaseObjectList& l_Visible = in_pParent ? in_pParent->m_VisibleChildren : m_VisibleObjects;
      GBaseObjectList::GIteratorConst l_It = l_Visible.Begin();
      const GBaseObjectList::GIteratorConst l_End = l_Visible.End();
      while(!l_pTarget && l_It != l_End)
      {
         if(l_It()->ContainsPoint(in_Point))
            l_pTarget = l_It();
         ++l_It;
      }
      if(!l_pTarget)
         return NULL;
      if(GBaseObject* l_pChild = FindTargetObject(in_Point, l_pTarget))
         return l_pChild;
      return l_pTarget;
   }

   hash_set<GBaseObject*> GManager::ObjectsFromPos(const GVector2D<INT32>& in_Point) const
   {
      hash_set<GBaseObject*> l_Objects;
      hash_set<GBaseObject*> l_Children;
      GBaseObjectList::GIteratorConst l_It = m_VisibleObjects.Begin();
      const GBaseObjectList::GIteratorConst l_End = m_VisibleObjects.End();
      for(; l_It != l_End; ++l_It)
      {
         if(l_It()->ContainsPoint(in_Point))
         {
            l_Objects.insert(l_It());
            l_Children = l_It()->ObjectsFromPos(in_Point);
            l_Objects.insert(l_Children.begin(), l_Children.end());
         }
      }
      return l_Objects;
   }

   void GManager::BringToFront(GBaseObject* in_pObject)
   {
      if(!in_pObject->Visible() || (m_GUIHooker && !m_GUIHooker->CanBringToFront(in_pObject)))
         return;

      GBaseObjectList* l_pList = in_pObject->m_VisibleListNode.Container();
      l_pList->MoveBefore(in_pObject->m_VisibleListNode, l_pList->Begin());
      if(in_pObject->m_pParent)
      {
         CGFX_Model_Itf* l_pParentModel = in_pObject->m_pParent->m_pModel;
         if(l_pParentModel)
         {
            l_pParentModel->Bring_To_Front(in_pObject->m_pModel);
            return;
         }
      }
      m_pScene->Get_Root_Model()->Bring_To_Front(in_pObject->m_pModel);
   }

   void GManager::TooltipInitialize(GBaseObject* in_pWindow, GLabel* in_pLabel)
   {
      m_pTooltipObj = in_pWindow;
      m_pTooltipTextObj = in_pLabel;
   }

   GBaseObject* GManager::TooltipObj()
   {
      return m_pTooltipObj;
   }

   bool GManager::TooltipExistant()
   {
      if(m_pTooltipObj)
         return true;
      return false;
   }

   void GManager::TooltipText(GString in_Text)
   {
      if(m_pTooltipObj && m_pTooltipTextObj)
         m_pTooltipTextObj->Text(in_Text);
   }

   void GManager::TooltipShow()
   {
      if(m_pTooltipObj)
         m_pTooltipObj->Show();
   }

   void GManager::TooltipHide()
   {
      if(m_pTooltipObj)
         m_pTooltipObj->Hide();
   }
}
}
