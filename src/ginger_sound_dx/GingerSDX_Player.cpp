#include "golem_pch.hpp"

#include "includes/SFX/GingerSoundDX/GingerSDX_Player.h"
#include "includes/SFX/GingerSoundDX/SDX_Context.h"
#include "includes/SFX/GingerSoundDX/SDX_Sound.h"
#include "includes/SFX/GingerSoundDX/SDX_WaveFile.h"

CSDX_Player::CSDX_Player()
{
    m_pGraphBuilder = NULL;
    m_pMediaControl = NULL;
    m_pMediaEvent = NULL;
    m_pMediaSeeking = NULL;
    m_hMusicThread = NULL;
}

bool CSDX_Player::Startup(GEngineInfo* in_pEngineInfo)
{
    if (!g_SDX_Info.Is_Init())
        g_SDX_Info.Init(in_pEngineInfo);
    return true;
}

bool CSDX_Player::GetLastError(GString&)
{
    return false;
}

bool CSDX_Player::Init(CSFX_Player_Init_Mode& in_InitMode)
{
    if (!g_SDX_Info.Is_Init())
        return false;
    if (!g_SDX_Info.m_DXSound)
        return false;

    g_SDX_Info.m_CurrentInitMode = in_InitMode;
    g_SDX_Info.ResetCapsFromDevice();

    DSBUFFERDESC l_Desc = {};
    l_Desc.dwSize = sizeof(l_Desc);
    l_Desc.dwFlags = DSBCAPS_PRIMARYBUFFER;
    IDirectSoundBuffer* l_pBuffer;
    if (g_SDX_Info.m_DXSound->CreateSoundBuffer(&l_Desc, &l_pBuffer, NULL))
        return false;

    WAVEFORMATEX l_Format = {};
    l_Format.wFormatTag = WAVE_FORMAT_PCM;
    l_Format.nChannels = static_cast<WORD>(in_InitMode.m_NbChannels);
    l_Format.nSamplesPerSec = in_InitMode.m_SamplingFreq;
    l_Format.wBitsPerSample = static_cast<WORD>(in_InitMode.m_BitRate);
    l_Format.nBlockAlign = l_Format.nChannels * (l_Format.wBitsPerSample >> 3);
    l_Format.nAvgBytesPerSec = l_Format.nSamplesPerSec * l_Format.nBlockAlign;

    if (l_pBuffer->SetFormat(&l_Format))
        return false;

    if (l_pBuffer)
        l_pBuffer->Release();
    return true;
}

bool CSDX_Player::Close()
{
    return true;
}

bool CSDX_Player::Release()
{
    return g_SDX_Info.Shutdown();
}

bool CSDX_Player::PlayMusicFile(GFile& in_File)
{
    HRESULT l_hResult = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (FAILED(l_hResult))
        return false;
    if (FAILED(CoCreateInstance(CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER | CLSCTX_INPROC_HANDLER,
                                IID_IGraphBuilder, reinterpret_cast<void**>(&m_pGraphBuilder))))
    {
        return false;
    }

    l_hResult = m_pGraphBuilder->QueryInterface(IID_IMediaControl, reinterpret_cast<void**>(&m_pMediaControl));
    if (FAILED(l_hResult))
        return false;
    l_hResult = m_pGraphBuilder->QueryInterface(IID_IMediaSeeking, reinterpret_cast<void**>(&m_pMediaSeeking));
    if (FAILED(l_hResult))
        return false;
    l_hResult = m_pGraphBuilder->QueryInterface(IID_IMediaEvent, reinterpret_cast<void**>(&m_pMediaEvent));
    if (FAILED(l_hResult))
        return false;

    GString l_sFileName;
    in_File.Extract(l_sFileName);
    m_pGraphBuilder->RenderFile(l_sFileName.c_str(), NULL);
    OAFilterState l_State;
    if (m_pMediaControl->Run() == S_FALSE && m_pMediaControl->GetState(500, &l_State) != S_OK)
        return false;

    m_bTerminateMusicThread = false;
    m_bMusicThreadTerminated = false;
    DWORD l_iThreadID;
    m_hMusicThread = CreateThread(NULL, 0, MusicLoopFunc, this, 0, &l_iThreadID);
    if (!m_hMusicThread)
        return false;
    return true;
}

DWORD WINAPI CSDX_Player::MusicLoopFunc(void* in_pArg)
{
    CSDX_Player* l_pPlayer = static_cast<CSDX_Player*>(in_pArg);
    while (!l_pPlayer->m_bTerminateMusicThread)
    {
        long l_iCode;
        if (l_pPlayer->m_pMediaEvent->WaitForCompletion(100, &l_iCode) == S_OK && l_iCode == EC_COMPLETE)
        {
            LONGLONG l_iStart = 0;
            if (FAILED(l_pPlayer->m_pMediaSeeking->SetPositions(&l_iStart, AM_SEEKING_AbsolutePositioning,
                                                               NULL, AM_SEEKING_NoPositioning)))
            {
                l_pPlayer->m_pMediaControl->Stop();
                l_pPlayer->m_pMediaControl->Run();
            }
        }
    }
    l_pPlayer->m_bMusicThreadTerminated = true;
    return 0;
}

bool CSDX_Player::StopMusic()
{
    if (m_hMusicThread)
    {
        m_bTerminateMusicThread = true;
        do
        {
            Sleep(10);
        }
        while (!m_bMusicThreadTerminated);
    }

    if (m_pMediaControl)
        m_pMediaControl->Stop();
    CloseHandle(m_hMusicThread);
    SAFE_RELEASE(m_pGraphBuilder);
    SAFE_RELEASE(m_pMediaControl);
    SAFE_RELEASE(m_pMediaSeeking);
    SAFE_RELEASE(m_pMediaEvent);
    return true;
}

CSFX_Context_Itf* CSDX_Player::Get_New_Context()
{
    CSDX_Context* l_pContext = new CSDX_Context;
    if (!l_pContext)
        g_SDX_Info.Debug_Log_Engine("CSDX_Player::Get_New_Context() : Unable to create new CSXF_Context_Itf*   !\n");
    return l_pContext;
}

CSFX_Context_Itf* CSDX_Player::Get_Context(UINT32 in_iID)
{
    CSFX_Obj_Handle l_Handle(k_SFX_Type_Context, in_iID);
    return static_cast<CSFX_Context_Itf*>(g_SDX_Info.m_TypeIDMan.SFX_Obj(l_Handle));
}

CSFX_Sound_Itf* CSDX_Player::Get_New_Sound()
{
    CSDX_Sound* l_pSound = new CSDX_Sound;
    if (!l_pSound)
        g_SDX_Info.Debug_Log_Engine("CSDX_Player::Get_New_Sound() : Unable to create new CSXF_Sound_Itf*   !\n");
    return l_pSound;
}

CSFX_WaveFile_Itf* CSDX_Player::Get_New_WaveFile()
{
    CSDX_WaveFile* l_pFile = new CSDX_WaveFile;
    if (!l_pFile)
        g_SDX_Info.Debug_Log_Engine("CSDX_Player::Get_New_WaveFile() : Unable to create new CSDX_WaveFile*   !\n");
    return l_pFile;
}

CSFX_Sound_Itf* CSDX_Player::Get_Sound(UINT32 in_iID)
{
    CSFX_Obj_Handle l_Handle(k_SFX_Type_Sound, in_iID);
    return static_cast<CSFX_Sound_Itf*>(g_SDX_Info.m_TypeIDMan.SFX_Obj(l_Handle));
}

CSDX_Info& CSDX_Player::Get_SDX_Info()
{
    return g_SDX_Info;
}

REAL32 CSDX_Player::Get_Sound_Volume(UINT32 in_iContextID)
{
    CSDX_Context* l_pContext = static_cast<CSDX_Context*>(Get_Context(in_iContextID));
    if (l_pContext)
    {
        INT32 l_iVolume = l_pContext->Get_Sound_Volume();
        if (l_iVolume == DSBVOLUME_MIN)
            return 0.0f;
        if (l_iVolume == DSBVOLUME_MAX)
            return 1.0f;
        REAL32 l_fVolume = log10(-static_cast<REAL64>(l_iVolume));
        return 1.0f - l_fVolume * 0.25f;
    }
    return -1.0f;
}

void CSDX_Player::Set_Sound_Volume(UINT32 in_iContextID, REAL32 in_fVolume)
{
    CSDX_Context* l_pContext = static_cast<CSDX_Context*>(Get_Context(in_iContextID));
    if (l_pContext)
        l_pContext->Set_Sound_Volume(in_fVolume);
}

void CSDX_Player::Iterate()
{
    multimap<REAL32, DelayedSound>::iterator l_Sound = m_DelayedSound.begin();
    while (l_Sound != m_DelayedSound.end() && l_Sound->first < m_TimeCounter.GetTime())
    {
        l_Sound->second.m_pSoundContext->Play_Sound(l_Sound->second.m_pSoundToPlay);
        ++l_Sound;
    }

    if (l_Sound != m_DelayedSound.begin())
        m_DelayedSound.erase(m_DelayedSound.begin(), l_Sound);
}

void CSDX_Player::PlayDelayedSound(CSFX_Context_Itf* in_pSoundContext, CSFX_Sound_Itf* in_pSoundFile,
                                  REAL32 in_fDelayInSecond)
{
    if (!in_pSoundContext || !in_pSoundFile)
        return;

    REAL32 l_fPlayAt = m_TimeCounter.GetTime() + in_fDelayInSecond;
    DelayedSound l_Sound = {in_pSoundContext, in_pSoundFile};
    m_DelayedSound.insert(make_pair(l_fPlayAt, l_Sound));
}

REAL32 CSDX_Player::GetTimeForDelayedSound(CSFX_Context_Itf* in_pSoundContext, CSFX_Sound_Itf* in_pSoundFile)
{
    multimap<REAL32, DelayedSound>::iterator l_Sound = m_DelayedSound.end();
    --l_Sound;
    for (; l_Sound != m_DelayedSound.begin(); --l_Sound)
    {
        if (l_Sound->second.m_pSoundContext == in_pSoundContext
            && l_Sound->second.m_pSoundToPlay == in_pSoundFile)
        {
            return l_Sound->first;
        }
    }
    return -1.0f;
}

void CSDX_Player::ClearDeleayedSound()
{
    m_DelayedSound.clear();
}
