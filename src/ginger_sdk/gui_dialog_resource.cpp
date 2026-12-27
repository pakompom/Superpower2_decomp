#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace GUI
{
   namespace
   {
      typedef hash_map<GString, GDOProperties*> GChildProperties;
   }

   GDODefClass::GDODefClass()
   {
   }

   GDODefClass::~GDODefClass()
   {
      clear();
   }

   void GDODefClass::clear()
   {
      Properties.clear();
      GDODefinitionsItr l_It = Childs.begin();
      while(l_It != Childs.end())
      {
         l_It->second.IncRef();
         ++l_It;
      }
      Childs.clear();
   }

   bool GDODefClass::Update(GDODefClass* in_pSource)
   {
      if(!in_pSource)
         return false;
      if(Name != in_pSource->Name)
         return false;
      if(Childs.size() != in_pSource->Childs.size())
         return false;
      ZOrder = in_pSource->ZOrder;
      for(GDODefinitionsItr l_It = Childs.begin(); l_It != Childs.end(); ++l_It)
      {
         GDODefinitionsItr l_Source = in_pSource->Childs.find(l_It->first);
         if(l_Source != in_pSource->Childs.end())
            l_It->second->Update(l_Source->second.get());
      }
      return true;
   }

   GDOResourceReader::GDOResourceReader()
   {
   }

   GDOResourceReader::~GDOResourceReader()
   {
      reset();
   }

   bool GDOResourceReader::reset()
   {
      m_definitions.clear();
      return true;
   }

   bool GDOResourceReader::IsTypeGeneric(const GString& in_Type)
   {
      return in_Type == GFrame::TypeName      || in_Type == GLabel::TypeName    ||
             in_Type == GButton::TypeName     || in_Type == GEditBox::TypeName  ||
             in_Type == GListBox::TypeName    || in_Type == GComboBox::TypeName ||
             in_Type == GSequenceBox::TypeName || in_Type == GPictureBox::TypeName ||
             in_Type == GUIContainer::TypeName || in_Type == GHScrollBar::TypeName ||
             in_Type == GVScrollBar::TypeName || in_Type == GConsole::TypeName  ||
             in_Type == GTabbed::TypeName     || in_Type == GTabPage::TypeName  ||
             in_Type == GToggle::TypeName     || in_Type == GGraphZone::TypeName ||
             in_Type == GTreeView::TypeName   || in_Type == GListItem::TypeName;
   }

   GDOProperties GDOResourceReader::getObjectProperties(Hector::GTreeNode<GXMLNode>* in_pObjectNode)
   {
      CXML_Util l_XML;
      const Hector::GTreeNode<GXMLNode>* l_pProperties = l_XML.Search_Const_Node(in_pObjectNode, DIALOG_PROPERTIES_NODE, GString(), NULL, 1);
      GDOProperties l_Properties;
      for(UINT32 l_Index = 0; l_Index < l_pProperties->NbChilds(); ++l_Index)
      {
         if(l_pProperties->Child(l_Index)->Data().m_sName == DIALOG_CUSTOM_PROPERTIES_NODE)
         {
            const Hector::GTreeNode<GXMLNode>* l_pProperty = l_pProperties->Child(l_Index);
            for(UINT32 l_Custom = 0; l_Custom < l_pProperty->NbChilds(); ++l_Custom)
            {
               const GXMLNode l_CustomData = l_pProperty->Child(l_Custom)->Data();
               l_Properties[l_CustomData.m_sName] = l_CustomData.m_value;
            }
         }
         else
         {
            const GString l_Name = l_pProperties->Child(l_Index)->Data().m_sName;
            const GString l_Value = l_pProperties->Child(l_Index)->Data().m_value;
            l_Properties[l_Name] = l_Value;
         }
      }
      return l_Properties;
   }

   GDODefinitions GDOResourceReader::GetObjectChilds(Hector::GTreeNode<GXMLNode>* in_pChildren,
                                                    GChildProperties in_Properties,
                                                    GDODefClass_SPtr in_Ancestor)
   {
      GDODefinitions l_Children;
      CXML_Util l_XML;
      GString l_Name;
      if(!in_pChildren)
         return l_Children;

      for(UINT32 l_Index = 0; l_Index < in_pChildren->NbChilds(); ++l_Index)
      {
         const Hector::GTreeNode<GXMLNode>* l_pName =
            l_XML.Search_Const_Node(in_pChildren->Child(l_Index), DIALOG_NAME_NODE, GString(), NULL, 2);
         l_Name = l_pName->Data().m_value;
         const GChildProperties::iterator l_Inherited = in_Properties.find(l_Name);
         GDOProperties* l_pInherited = l_Inherited != in_Properties.end() ? l_Inherited->second : NULL;
         GDODefClass* l_pDefinition = CreateObject(in_pChildren->Child(l_Index), l_pInherited, in_Ancestor, true);
         if(l_pDefinition)
            l_Children[l_Name] = GDODefClass_SPtr(l_pDefinition);
      }
      return l_Children;
   }

   GDODefClass* GDOResourceReader::CreateObject(Hector::GTreeNode<GXMLNode>* in_pNode, GDOProperties* in_pInheritedProperties,
                                               GDODefClass_SPtr in_Ancestor, bool in_bChild)
   {
      CXML_Util l_XML;
      GString l_Name;
      GString l_Base;
      GString l_Id;
      GString l_ZOrder;
      GDOProperties l_Properties;
      GDODefinitions l_BaseChildren;

      const Hector::GTreeNode<GXMLNode>* l_pName = l_XML.Search_Const_Node(in_pNode, DIALOG_NAME_NODE, GString(), NULL, 1);
      if(!l_pName)
         return NULL;
      l_Name = l_pName->Data().m_value;

      const Hector::GTreeNode<GXMLNode>* l_pId = l_XML.Search_Const_Node(in_pNode, DIALOG_ID_NODE, GString(), NULL, 1);
      if(!l_pId)
         l_Id = L"-1";
      else
         l_Id = l_pId->Data().m_value;

      const Hector::GTreeNode<GXMLNode>* l_pZOrder = l_XML.Search_Const_Node(in_pNode, DIALOG_ZORDER_NODE, GString(), NULL, 1);
      if(!l_pZOrder)
         l_ZOrder = L"0";
      else
         l_ZOrder = l_pZOrder->Data().m_value;

      if(!in_bChild)
      {
         const Hector::GTreeNode<GXMLNode>* l_pBase = l_XML.Search_Const_Node(in_pNode, DIALOG_BASE_TYPE_NODE, GString(), NULL, 1);
         if(!l_pBase)
            return NULL;
         l_Base = l_pBase->Data().m_value;
      }
      else
      {
         const Hector::GTreeNode<GXMLNode>* l_pType = l_XML.Search_Const_Node(in_pNode, DIALOG_TYPE_NODE, GString(), NULL, 1);
         if(!l_pType)
            return NULL;
         l_Base = l_pType->Data().m_value;
      }

      bool l_bKnownBase = false;
      if(!IsTypeGeneric(l_Base))
      {
         {
            const GDODefClass_SPtr l_Definition = m_definitions[l_Base];
            if(l_Definition.get())
               l_bKnownBase = true;
         }
         if(!l_bKnownBase)
         {
            GString l_Error(UNKNOWN_OBJECT_TYPE);
            l_Error += l_Base;
            g_Joshua.Log(l_Error, "source\\golem_dialog_resource.cpp", MSGTYPE_WARNING);
            return NULL;
         }
         const GDODefClass_SPtr l_Definition = m_definitions[l_Base];
         l_Properties = l_Definition->Properties;
         l_BaseChildren = l_Definition->Childs;
      }

      if(in_pInheritedProperties)
      {
         GDOPropertiesItr l_Inherited = in_pInheritedProperties->begin();
         while(l_Inherited != in_pInheritedProperties->end())
         {
            l_Properties[l_Inherited->first] = l_Inherited->second;
            ++l_Inherited;
         }
      }
      GDOProperties l_ObjectProperties = getObjectProperties(in_pNode);
      GDOPropertiesItr l_Property = l_ObjectProperties.begin();
      while(l_Property != l_ObjectProperties.end())
      {
         l_Properties[l_Property->first] = l_Property->second;
         ++l_Property;
      }

      GDODefClass_SPtr l_Ancestor;
      if(in_Ancestor.get())
         l_Ancestor = in_Ancestor->Child(l_Name);
      if(!l_Ancestor.get() && !IsTypeGeneric(l_Base))
      {
         const GDODefinitionsItr l_Found = m_definitions.find(l_Base);
         if(l_Found != m_definitions.end())
            l_Ancestor = l_Found->second;
      }

      if(l_Ancestor)
      {
         GDODefinitionsItr l_Child = l_Ancestor->Childs.begin();
         while(l_Child != l_Ancestor->Childs.end())
         {
            if(l_BaseChildren.find(l_Child->first) == l_BaseChildren.end())
               l_BaseChildren[l_Child->first] = l_Child->second;
            ++l_Child;
         }
      }

      GChildProperties l_ChildProperties;
      if(!l_BaseChildren.empty())
      {
         GDODefinitionsItr l_BaseChild = l_BaseChildren.begin();
         while(l_BaseChild != l_BaseChildren.end())
         {
            l_ChildProperties[l_BaseChild->first] = &l_BaseChild->second->Properties;
            ++l_BaseChild;
         }
      }
      Hector::GTreeNode<GXMLNode>* l_pChildren = l_XML.Search_Node(in_pNode, DIALOG_CHILDREN_NODE, GString(), NULL, 1);
      GDODefinitions l_Children = GetObjectChilds(l_pChildren, l_ChildProperties, l_Ancestor);
      GDODefinitionsItr l_Child = l_Children.begin();
      while(l_Child != l_Children.end())
      {
         if(l_BaseChildren.find(l_Child->first) != l_BaseChildren.end())
            l_Child->second->Update(l_BaseChildren[l_Child->first].get());
         ++l_Child;
      }

      GDODefClass* l_pDefinition = new GDODefClass;
      l_pDefinition->Name = l_Name;
      l_pDefinition->ZOrder = l_ZOrder;
      l_pDefinition->Type = in_bChild ? l_Base : l_Name;
      l_pDefinition->Base = l_Base;
      l_pDefinition->Properties = l_Properties;
      l_pDefinition->Id = l_Id;
      l_pDefinition->Childs = l_Children;
      l_pDefinition->Ancestor = l_Ancestor;
      return l_pDefinition;
   }

   bool GDOResourceReader::ParseResources(const GString& in_Filename)
   {
      GXMLParser l_Parser;
      GString l_Name;
      GString l_Value;
      GTree<GXMLNode>* l_pTree = l_Parser.Parse(in_Filename);
      for(UINT32 l_Index = 0; l_Index < l_pTree->Root()->NbChilds(); ++l_Index)
      {
         Hector::GTreeNode<GXMLNode>* l_pNode = l_pTree->Root()->Child(l_Index);
         l_Name = l_pNode->Data().m_sName;
         l_Value = l_pNode->Data().m_value;
         if(!(l_Name == L"MASTERCOLOR" || l_Name != DIALOG_OBJECT_NODE))
         {
            GDODefClass* l_pDefinition = CreateObject(l_pNode, NULL, GDODefClass_SPtr(), false);
            if(l_pDefinition)
            {
               const GDODefClass_SPtr l_Definition(l_pDefinition);
               m_definitions[l_pDefinition->Name] = l_Definition;
            }
         }
      }
      SAFE_DELETE(l_pTree);
      return true;
   }
}
}
