#include "golem_pch.hpp"

namespace Hector
{
   GDllLoader::GDllLoader()
   {
      m_HModule = NULL;
      m_InterfaceVersionProc = NULL;
      m_InterfaceNameProc = NULL;
      m_InterfaceDescProc = NULL;
   }

   GDllLoader::~GDllLoader()
   {
      if(m_HModule)
         Unload();
   }

   bool GDllLoader::Load(const GString& in_sPath)
   {
      if(m_HModule)
         return false;

      m_HModule = LoadLibraryW(in_sPath.c_str());
      if(!m_HModule)
         return false;

      m_InterfaceVersionProc = reinterpret_cast<GetInterfaceVersionProc>(GetProcAddress(m_HModule, "GetInterfaceVersion"));
      m_InterfaceNameProc = reinterpret_cast<GetInterfaceNameProc>(GetProcAddress(m_HModule, "GetInterfaceName"));
      m_InterfaceDescProc = reinterpret_cast<GetInterfaceDescriptionProc>(GetProcAddress(m_HModule, "GetInterfaceDescription"));
      m_sPath = in_sPath;
      return true;
   }

   bool GDllLoader::Unload()
   {
      if(!m_HModule)
         return false;

      FreeLibrary(m_HModule);
      m_HModule = NULL;
      m_InterfaceVersionProc = NULL;
      m_InterfaceNameProc = NULL;
      m_InterfaceDescProc = NULL;
      m_sPath = L"";
      return true;
   }

   bool GDllLoader::InterfaceVersion(GGolemVersion& out_Version)
   {
      if(!m_InterfaceVersionProc)
         return false;
      return m_InterfaceVersionProc(out_Version);
   }

   bool GDllLoader::InterfaceName(GString& out_sName)
   {
      if(m_InterfaceNameProc)
      {
         const char* l_pName = m_InterfaceNameProc();
         if(l_pName)
         {
            out_sName = l_pName;
            return true;
         }
      }
      return false;
   }

   bool GDllLoader::InterfaceDescription(GString& out_sDesc)
   {
      if(m_InterfaceDescProc)
      {
         const char* l_pDesc = m_InterfaceDescProc();
         if(l_pDesc)
         {
            out_sDesc = l_pDesc;
            return true;
         }
      }
      return false;
   }

   void* GDllLoader::Object(const GString& in_ObjectFuncName)
   {
      if(!m_HModule)
         return NULL;
      GetInterfaceObjectProc l_ObjectProc = reinterpret_cast<GetInterfaceObjectProc>(
         GetProcAddress(m_HModule, GSString(in_ObjectFuncName).c_str()));
      if(!l_ObjectProc)
         return NULL;
      return l_ObjectProc();
   }
}
