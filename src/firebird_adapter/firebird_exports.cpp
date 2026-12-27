#include "golem_pch.hpp"

BOOL APIENTRY DllMain(HINSTANCE, DWORD, LPVOID)
{
   return TRUE;
}

static char g_Name[] = "Firebird Database";
static char g_Description[] = "Firebird database implemantation";

extern "C" __declspec(dllexport) const char* GetInterfaceDescription()
{
   return g_Description;
}

extern "C" __declspec(dllexport) const char* GetInterfaceName()
{
   return g_Name;
}

extern "C" __declspec(dllexport) bool GetInterfaceVersion(GGolemVersion& out_Version)
{
   out_Version.m_Major = 0;
   out_Version.m_Minor = 1;
   out_Version.m_Sub = 0;
   out_Version.m_Revision = 0;
   return true;
}
