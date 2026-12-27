#include "golem_pch.hpp"

#include <initguid.h>
#include "includes/SFX/GingerSoundDX/SDX_Context.h"
#include "includes/SFX/golem_sfx_sound_itf.h"

CSDX_Context::CSDX_Context()
{
    m_Handle.Set(k_SFX_Type_Context, g_SDX_Info.m_TypeIDMan.New_ID(k_SFX_Type_Context));
    g_SDX_Info.m_TypeIDMan.Insert(this);
    m_RefCount = 1;
}

CSDX_Context::~CSDX_Context()
{
    for (map<UINT32, IDirectSoundBuffer8*>::iterator l_Sound = m_SoundBuffers.begin();
         l_Sound != m_SoundBuffers.end(); ++l_Sound)
    {
        SAFE_RELEASE(l_Sound->second);
        CSFX_Obj_Handle l_Handle(k_SFX_Type_Sound, l_Sound->first);
        g_SDX_Info.m_TypeIDMan.SFX_Obj(l_Handle)->Release();
    }
}

bool CSDX_Context::Release()
{
    if (--m_RefCount == 0)
    {
        if (!g_SDX_Info.m_TypeIDMan.Remove(this))
        {
            delete this;
            return false;
        }
        delete this;
    }
    return true;
}

bool CSDX_Context::Activate()
{
    return false;
}

bool CSDX_Context::Deactivate()
{
    return false;
}

bool CSDX_Context::Add_Sound(CSFX_Sound_Itf* in_pSound)
{
    if (!g_SDX_Info.m_DXSound)
        return true;

    DSBUFFERDESC l_Desc = {};
    l_Desc.guid3DAlgorithm = GUID_NULL;
    WAVEFORMATEX l_Format = {};
    l_Desc.dwSize = sizeof(l_Desc);
    l_Desc.dwFlags = DSBCAPS_CTRLPAN | DSBCAPS_CTRLVOLUME;
    l_Format.wFormatTag = WAVE_FORMAT_PCM;
    l_Format.nChannels = static_cast<WORD>(in_pSound->Get_Nb_Channels());
    l_Format.wBitsPerSample = static_cast<WORD>(in_pSound->Get_Bit_Rate());
    l_Format.nSamplesPerSec = in_pSound->Get_Sample_Rate();
    l_Format.nBlockAlign = l_Format.nChannels * l_Format.wBitsPerSample / 8;
    l_Format.nAvgBytesPerSec = l_Format.nSamplesPerSec * l_Format.nBlockAlign;
    l_Desc.lpwfxFormat = &l_Format;
    l_Desc.dwBufferBytes = l_Format.nBlockAlign * in_pSound->Get_Nb_Samples();

    IDirectSoundBuffer* l_pBuffer;
    if (g_SDX_Info.m_DXSound->CreateSoundBuffer(&l_Desc, &l_pBuffer, NULL))
        return true;

    IDirectSoundBuffer8* l_pSoundBuffer;
    l_pBuffer->QueryInterface(IID_IDirectSoundBuffer, reinterpret_cast<void**>(&l_pSoundBuffer));

    void* l_pData = NULL;
    DWORD l_iSize = 0;
    if (l_pSoundBuffer->Lock(0, l_Desc.dwBufferBytes, &l_pData, &l_iSize, NULL, NULL, 0)
        || l_Desc.dwBufferBytes != l_iSize)
    {
        return false;
    }

    {
        UINT8* l_pSource;
        in_pSound->Get_Sound_Buffer(&l_pSource);
        memcpy(l_pData, l_pSource, l_iSize);
    }
    l_pSoundBuffer->Unlock(l_pData, l_iSize, NULL, 0);

    in_pSound->Inc_Ref();
    CSFX_Obj_Handle l_Handle = in_pSound->Handle();
    m_SoundBuffers.insert(make_pair(l_Handle.m_ID, l_pSoundBuffer));
    return true;
}

bool CSDX_Context::Play_Sound(CSFX_Sound_Itf* in_pSound, UINT8 in_iVolume)
{
    if (!g_SDX_Info.m_DXSound)
        return true;

    UINT32 l_iSoundID = in_pSound->Handle().m_ID;
    map<UINT32, IDirectSoundBuffer8*>::const_iterator l_Sound = m_SoundBuffers.find(l_iSoundID);
    if (l_Sound == m_SoundBuffers.end())
        return false;
    IDirectSoundBuffer8* l_pBuffer = l_Sound->second;

    if (l_pBuffer->SetCurrentPosition(0))
        g_SDX_Info.Debug_Log_Engine("CSDX_Context::Play_Sound() : Unable to set sound at begining\n");
    l_pBuffer->SetVolume(in_iVolume);
    if (l_pBuffer->Play(0, 0, 0))
        g_SDX_Info.Debug_Log_Engine("CSDX_Context::Play_Sound() : Unable to play sound\n");
    return true;
}

bool CSDX_Context::Stop_Sound(CSFX_Sound_Itf*)
{
    return false;
}

void CSDX_Context::Set_Sound_Volume(REAL32 in_fVolume)
{
    if (m_SoundBuffers.empty())
        return;

    REAL64 l_fVolume;
    if (in_fVolume <= 0.0f)
        l_fVolume = DSBVOLUME_MIN;
    else if (in_fVolume >= 1.0f)
        l_fVolume = DSBVOLUME_MAX;
    else
    {
        REAL32 l_fExponent = (1.0f - in_fVolume) * 4.0f;
        REAL32 l_fAttenuation = pow(10.0f, l_fExponent);
        l_fVolume = -l_fAttenuation;
    }
    const INT32 l_iVolume = static_cast<INT32>(floor(l_fVolume));

    for (map<UINT32, IDirectSoundBuffer8*>::iterator l_Sound = m_SoundBuffers.begin();
         l_Sound != m_SoundBuffers.end(); ++l_Sound)
    {
        if (l_Sound->second)
            l_Sound->second->SetVolume(l_iVolume);
    }
}

INT32 CSDX_Context::Get_Sound_Volume()
{
    if (m_SoundBuffers.empty())
        return -1;
    IDirectSoundBuffer8* l_pBuffer = m_SoundBuffers.begin()->second;
    if (!l_pBuffer)
        return -1;

    LONG l_iVolume;
    l_pBuffer->GetVolume(&l_iVolume);
    return l_iVolume;
}

void CSDX_Context::Set_Panning(REAL32 in_fPanning)
{
    if (m_SoundBuffers.empty())
        return;

    const LONG l_iPan = static_cast<LONG>(in_fPanning * 20000.0f - 10000.0f);
    for (map<UINT32, IDirectSoundBuffer8*>::iterator l_Sound = m_SoundBuffers.begin();
         l_Sound != m_SoundBuffers.end(); ++l_Sound)
    {
        if (l_Sound->second)
            l_Sound->second->SetPan(l_iPan);
    }
}

bool CSDX_Context::IsSoundPlaying(CSFX_Sound_Itf* in_pSound)
{
    CSFX_Obj_Handle l_Handle = in_pSound->Handle();
    map<UINT32, IDirectSoundBuffer8*>::iterator l_Sound = m_SoundBuffers.find(l_Handle.m_ID);
    if (l_Sound == m_SoundBuffers.end())
        return false;

    IDirectSoundBuffer8* l_pBuffer = l_Sound->second;
    DWORD l_iStatus = 0;
    l_pBuffer->GetStatus(&l_iStatus);
    return (l_iStatus & DSBSTATUS_PLAYING) != 0;
}
