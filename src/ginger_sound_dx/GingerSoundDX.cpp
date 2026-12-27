#include "golem_pch.hpp"
#include "includes/SFX/GingerSoundDX/GingerSoundDX.h"
#include "includes/SFX/GingerSoundDX/GingerSDX_Player.h"

const char* GetInterfaceDescription()
{
    static char l_pDescription[] = "Ginger\tSoundFX\tDirectX";
    return l_pDescription;
}

const char* GetInterfaceName()
{
    static char l_pName[] = "Ginger\tSoundFX\tDirectX";
    return l_pName;
}

bool GetInterfaceVersion(GGolemVersion& out_Version)
{
    out_Version.m_Major = 0;
    out_Version.m_Minor = 1;
    out_Version.m_Sub = 0;
    out_Version.m_Revision = 0;
    return true;
}

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID)
{
    return TRUE;
}

CSFX_Player_Itf* Get_Player_Object()
{
    return new CSDX_Player;
}
