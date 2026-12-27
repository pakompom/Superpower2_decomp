#include "golem_pch.hpp"

#include "includes/Hector/golem_version.h"
#include "golem_gdx_renderer.h"

char g_InterfaceName[] = "Ginger Graphics DirectX";
char g_InterfaceDescription[] = "Ginger graphical engine with DirectX";

BOOL APIENTRY DllMain(HINSTANCE, DWORD, LPVOID)
{
   return TRUE;
}

extern "C" const char* GetInterfaceDescription()
{
   return g_InterfaceDescription;
}

extern "C" const char* GetInterfaceName()
{
   return g_InterfaceName;
}

extern "C" bool GetInterfaceVersion(Hector::GGolemVersion& out_Version)
{
   out_Version.m_Major = 0;
   out_Version.m_Minor = 2;
   out_Version.m_Sub = 0;
   out_Version.m_Revision = 0;
   return true;
}

extern "C" CGFX_Renderer_Itf* GetRendererObject()
{
   return new CGDX_Renderer;
}
