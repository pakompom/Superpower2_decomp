#include "golem_pch.hpp"

#include "includes/SFX/GingerSoundDX/GingerSDX_Info.h"

CSDX_Info g_SDX_Info;

CSDX_Info::CSDX_Info()
{
    memset(&m_DXSoundCaps, 0, sizeof(m_DXSoundCaps));
    m_DXSound = NULL;
    m_Init = false;
}

CSDX_Info::~CSDX_Info()
{
    Shutdown();
}

bool CSDX_Info::Is_Init()
{
    return m_Init;
}

bool CSDX_Info::Init(GEngineInfo* in_pEngineInfo)
{
    if (!in_pEngineInfo)
        return false;

    g_JoshuaInfo = in_pEngineInfo;
    if (DirectSoundCreate8(NULL, &m_DXSound, NULL))
        return false;
    if (m_DXSound->SetCooperativeLevel(in_pEngineInfo->m_HWnd, DSSCL_PRIORITY))
        return false;

    LARGE_INTEGER l_Frequency;
    QueryPerformanceFrequency(&l_Frequency);
    m_TimerResolution = 1.0 / static_cast<REAL64>(l_Frequency.QuadPart);
    QueryPerformanceCounter(reinterpret_cast<LARGE_INTEGER*>(&m_TimerStart));
    m_Init = true;
    return true;
}

bool CSDX_Info::ResetCapsFromDevice()
{
    return m_DXSound->GetCaps(&m_DXSoundCaps) == DS_OK;
}

bool CSDX_Info::Shutdown()
{
    SAFE_RELEASE(m_DXSound);
    g_JoshuaInfo = NULL;
    m_Init = false;
    return false;
}

void CSDX_Info::Debug_Log_Engine(GString)
{
    // The release DLL constructs the diagnostic message without writing it.
}
