#include "golem_pch.hpp"

#include "golem_gfx_objects.h"

namespace GFX
{
   CGFX_Obj_Manager g_Objects;
}

CGFX_Obj_Itf::CGFX_Obj_Itf(UINT32 in_Type)
{
   m_iRefCount = 1;
   m_Handle.m_Type = in_Type;
   m_Handle.m_ID = GFX::g_Objects.New_ID(in_Type);
   GFX::g_Objects.Insert(this);
}

CGFX_Obj_Itf::~CGFX_Obj_Itf()
{
}

bool CGFX_Obj_Itf::Name(const GString& in_sName)
{
   m_sName = in_sName;
   return true;
}

bool CGFX_Obj_Itf::Release()
{
   if (--m_iRefCount == 0)
   {
      GFX::g_Objects.Remove(this);
      delete this;
   }
   return false;
}

bool CGFX_Obj_Manager::Insert(CGFX_Obj_Itf* in_Obj)
{
   typedef CGFX_Obj_Type_Container::CObj_Map CObj_Map;

   if (!in_Obj)
      return false;

   CType_Map::iterator l_Type;
   l_Type = m_MapType.find(in_Obj->Type());
   if (l_Type == m_MapType.end())
   {
      UINT32 l_iType = in_Obj->Type();
      m_MapType.insert(make_pair(l_iType, CGFX_Obj_Type_Container()));
      l_Type = m_MapType.find(in_Obj->Type());
   }

   CObj_Map::iterator l_Obj;
   l_Obj = l_Type->second.m_MapObj.find(in_Obj->Id());
   if (l_Obj != l_Type->second.m_MapObj.end())
      return false;

   l_Type->second.m_MapObj.insert(make_pair(in_Obj->Id(), in_Obj));
   return true;
}

bool CGFX_Obj_Manager::Remove(CGFX_Obj_Itf* in_Obj)
{
   typedef CGFX_Obj_Type_Container::CObj_Map CObj_Map;

   if (!in_Obj)
      return false;

   CType_Map::iterator l_Type;
   l_Type = m_MapType.find(in_Obj->Type());
   if (l_Type == m_MapType.end())
      return false;

   CObj_Map::iterator l_Obj;
   l_Obj = l_Type->second.m_MapObj.find(in_Obj->Id());
   if (l_Obj == l_Type->second.m_MapObj.end())
      return false;
   if (in_Obj != l_Obj->second)
      return false;

   l_Type->second.m_MapObj.erase(l_Obj);
   return true;
}

CGFX_Obj_Itf* CGFX_Obj_Manager::GFX_Obj(CGFX_Obj_Handle in_Handle)
{
   typedef CGFX_Obj_Type_Container::CObj_Map CObj_Map;

   CType_Map::iterator l_Type;
   l_Type = m_MapType.find(in_Handle.m_Type);
   if (l_Type == m_MapType.end())
      return NULL;

   CObj_Map::iterator l_Obj;
   l_Obj = l_Type->second.m_MapObj.find(in_Handle.m_ID);
   return l_Obj == l_Type->second.m_MapObj.end() ? NULL : l_Obj->second;
}

UINT32 CGFX_Obj_Manager::Last_ID(UINT32 in_Type) const
{
   CType_Map::const_iterator l_Type;
   l_Type = m_MapType.find(in_Type);
   if (l_Type != m_MapType.end())
      return l_Type->second.m_NewID - 1;
   return 0;
}

UINT32 CGFX_Obj_Manager::New_ID(UINT32 in_Type)
{
   CType_Map::iterator l_Type;
   l_Type = m_MapType.find(in_Type);
   if (l_Type == m_MapType.end())
   {
      m_MapType.insert(make_pair(in_Type, CGFX_Obj_Type_Container()));
      l_Type = m_MapType.find(in_Type);
   }
   return l_Type->second.m_NewID++;
}

bool CGFX_Obj_Manager::ClearAll()
{
   m_MapType.clear();
   return true;
}

bool CGFX_Obj_Manager::DumpList(const GString& in_FileName) const
{
   typedef CGFX_Obj_Type_Container::CObj_Map CObj_Map;

   const string l_FileName = string(in_FileName);
   FILE* l_File = fopen(l_FileName.c_str(), "wb+");

   char l_Buffer[1024];
   CType_Map::const_iterator l_Type;
   for (l_Type = m_MapType.begin(); l_Type != m_MapType.end(); ++l_Type)
   {
      const CObj_Map& l_Objects = l_Type->second.m_MapObj;
      CObj_Map::const_iterator l_It;
      for (l_It = l_Objects.begin(); l_It != l_Objects.end(); ++l_It)
      {
         GString l_TypeName;
         Get_GFX_Type_Name(l_It->second->Type(), l_TypeName);
         sprintf(l_Buffer, "%s \tType : %i \tID: %i \tRefs: %i \tat 0x%p\r\n",
                 static_cast<const char*>(GSString(l_TypeName)), l_It->second->Type(), l_It->second->Id(),
                 l_It->second->Ref_Count(), l_It->second);
         fputs(l_Buffer, l_File);
      }
   }
   fclose(l_File);
   return true;
}

bool CGFX_Obj_Manager::Get_GFX_Type_Name(UINT32 in_Type, GString& out_Str) const
{
   switch (in_Type)
   {
   case GFX::TYPE_UNKNOWN:
      out_Str = "Unknown gfx object";
      return true;
   case GFX::TYPE_RENDER_TREE:
      out_Str = "Render Tree gfx object";
      return true;
   case GFX::TYPE_RENDER_LIST:
      out_Str = "Render List gfx object";
      return true;
   case GFX::TYPE_TEXTURE_MANAGER:
      out_Str = "Texture Manager gfx object";
      return true;
   case GFX::TYPE_MATERIAL:
      out_Str = "Material gfx object";
      return true;
   case GFX::TYPE_RENDER_STATE_COLLECTION:
      out_Str = "Render state collection gfx object";
      return true;
   case GFX::TYPE_SHADER:
      out_Str = "Shader gfx object";
      return true;
   case GFX::TYPE_TEXTURE_SAMPLER:
      out_Str = "Texture sampler gfx object";
      return true;
   case GFX::TYPE_DEFAULT_VERTEX_SHADER:
      out_Str = "Default vertex shader gfx object";
      return true;
   case GFX::TYPE_CASCADE_PIXEL_SHADER:
      out_Str = "Cascads pixel shader gfx object";
      return true;
   case GFX::TYPE_TEXTURE:
      out_Str = "Texture gfx object";
      return true;
   case GFX::TYPE_TEXTURE_SEQUENCE:
      out_Str = "Texture sequence gfx object";
      return true;
   case GFX::TYPE_TEXTURE_SEQUENCE_CONTROLLER:
      out_Str = "Texture sequence controller gfx object";
      return true;
   case GFX::TYPE_TEXTURE_RENDERER:
      out_Str = "Texture Renderer gfx object";
      return true;
   case GFX::TYPE_SCENE:
      out_Str = "Scene gfx object";
      return true;
   case GFX::TYPE_MODEL:
      out_Str = "Model gfx object";
      return true;
   case GFX::TYPE_CAMERA:
      out_Str = "Camera gfx object";
      return true;
   case GFX::TYPE_LIGHT:
      out_Str = "Light gfx object";
      return true;
   case GFX::TYPE_MESH:
      out_Str = "Mesh gfx object";
      return true;
   case GFX::TYPE_MESH_COMPLEX:
      out_Str = "Mesh complex gfx object";
      return true;
   case GFX::TYPE_MESH_MORPHER:
      out_Str = "Mesh morpher gfx object";
      return true;
   case GFX::TYPE_2D_MULTIPLE_LINE_LIST:
      out_Str = "2D Multiple Line List gfx object";
      return true;
   case GFX::TYPE_WINDOW:
      out_Str = "Window gfx object";
      return true;
   case GFX::TYPE_TEXT_2D:
      out_Str = "Text 2D gfx object";
      return true;
   case GFX::TYPE_VIEWPORT:
      out_Str = "Viewport gfx object";
      return true;
   case GFX::TYPE_CONSOLE:
      out_Str = "Console gfx object";
      return true;
   case GFX::TYPE_PARTICLE_SYSTEM:
      out_Str = "Particle System gfx object";
      return true;
   case GFX::TYPE_TRANSFORM:
      out_Str = "Transform gfx object";
      return true;
   case GFX::TYPE_TRANSFORM_SRT:
      out_Str = "Transform SRT gfx object";
      return true;
   case GFX::TYPE_TRANSFORM_2D:
      out_Str = "Transform 2D gfx object";
      return true;
   case GFX::TYPE_ANIMATION_SYSTEM:
      out_Str = "Animation System gfx object";
      return true;
   case GFX::TYPE_TRACK:
      out_Str = "Track gfx object";
      return true;
   case GFX::TYPE_ACTION:
      out_Str = "Action gfx object";
      return true;
   case GFX::TYPE_ANIMATION_CONSTANT:
      out_Str = "Animation Constant gfx object";
      return true;
   case GFX::TYPE_ANIMATION_LINEAR:
      out_Str = "Animation Linear gfx object";
      return true;
   case GFX::TYPE_ANIMATION_CUBIC:
      out_Str = "Animation cubic gfx object";
      return true;
   case GFX::TYPE_ANIMATION_STATIC:
      out_Str = "Animation static gfx object";
      return true;
   case GFX::TYPE_ANIMATION_MULTIPLE:
      out_Str = "Animation multiple gfx object";
      return true;
   case GFX::TYPE_OVERRIDE:
      out_Str = "Override gfx object";
      return true;
   case GFX::TYPE_OVERRIDE_RSTATE:
      out_Str = "Override render state gfx object";
      return true;
   case GFX::TYPE_OVERRIDE_PS_CASCADE:
      out_Str = "Override cascade pixel shader gfx object";
      return true;
   case GFX::TYPE_OVERRIDE_TSAMPLER:
      out_Str = "Override txtr sampler gfx object";
      return true;
   default:
      if (in_Type > GFX::TYPE_COUNT)
      {
         if (in_Type < GFX::TYPE_USER)
            out_Str = "Internal gfx object type";
         else
            out_Str = "User gfx object type";
      }
      else
         out_Str = "Undefined gfx object type";
      return false;
   }
}
