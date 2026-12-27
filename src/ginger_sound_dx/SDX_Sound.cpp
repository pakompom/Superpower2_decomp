#include "golem_pch.hpp"

#include "includes/SFX/GingerSoundDX/SDX_Sound.h"

CSDX_Sound::CSDX_Sound()
{
    m_Handle.Set(k_SFX_Type_Sound, g_SDX_Info.m_TypeIDMan.New_ID(k_SFX_Type_Sound));
    g_SDX_Info.m_TypeIDMan.Insert(this);
    m_NbSamples = 0;
    m_SoundBuffer = NULL;
    m_RefCount = 1;
    m_NbChannels = 1;
    m_BitRate = 16;
    m_SampleRate = 22050;
}

CSDX_Sound::~CSDX_Sound()
{
}

bool CSDX_Sound::Release()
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

bool CSDX_Sound::Load_From_File(GFile& in_File)
{
    if (!g_SDX_Info.m_DXSound)
        return true;

    GString l_sPath;
    in_File.Extract(l_sPath);
    string l_sFileName = string(l_sPath);
    HMMIO l_File = mmioOpenA(const_cast<char*>(l_sFileName.c_str()), NULL, MMIO_READ | MMIO_ALLOCBUF);

    MMCKINFO l_RiffChunk;
    if (!l_File)
        return false;
    if (mmioDescend(l_File, &l_RiffChunk, NULL, 0))
        return false;
    if (l_RiffChunk.ckid != FOURCC_RIFF || l_RiffChunk.fccType != mmioFOURCC('W', 'A', 'V', 'E'))
        return false;

    MMCKINFO l_Chunk;
    l_Chunk.ckid = mmioFOURCC('f', 'm', 't', ' ');
    if (mmioDescend(l_File, &l_Chunk, &l_RiffChunk, MMIO_FINDCHUNK))
        return false;
    if (l_Chunk.cksize < sizeof(PCMWAVEFORMAT))
        return false;

    PCMWAVEFORMAT l_Format;
    if (mmioRead(l_File, reinterpret_cast<char*>(&l_Format), sizeof(l_Format)) != sizeof(l_Format))
        return false;

    m_NbChannels = l_Format.wf.nChannels;
    m_BitRate = l_Format.wBitsPerSample;
    m_SampleRate = l_Format.wf.nSamplesPerSec;

    if (mmioAscend(l_File, &l_Chunk, 0))
        return false;
    if (mmioSeek(l_File, l_RiffChunk.dwDataOffset + sizeof(FOURCC), SEEK_SET) == -1)
        return false;

    l_Chunk.ckid = mmioFOURCC('d', 'a', 't', 'a');
    if (mmioDescend(l_File, &l_Chunk, &l_RiffChunk, MMIO_FINDCHUNK))
        return false;

    if (m_SoundBuffer)
    {
        delete m_SoundBuffer;
        m_SoundBuffer = NULL;
    }
    m_SoundBuffer = new UINT8[l_Chunk.cksize];
    if (!m_SoundBuffer)
        return false;

    m_NbSamples = l_Chunk.cksize / (m_NbChannels * (m_BitRate >> 3));

    MMIOINFO l_Info;
    if (mmioGetInfo(l_File, &l_Info, 0))
        return false;

    for (DWORD l_iByte = 0; l_iByte < l_Chunk.cksize; ++l_iByte)
    {
        if (l_Info.pchNext == l_Info.pchEndRead)
        {
            if (mmioAdvance(l_File, &l_Info, MMIO_READ))
                return false;
            if (l_Info.pchNext == l_Info.pchEndRead)
                return false;
        }
        m_SoundBuffer[l_iByte] = *l_Info.pchNext++;
    }

    if (mmioSetInfo(l_File, &l_Info, 0))
        return false;
    mmioClose(l_File, 0);
    in_File.Unextract();
    return true;
}

UINT32 CSDX_Sound::Get_Nb_Channels()
{
    return m_NbChannels;
}

UINT32 CSDX_Sound::Get_Bit_Rate()
{
    return m_BitRate;
}

UINT32 CSDX_Sound::Get_Sample_Rate()
{
    return m_SampleRate;
}

UINT32 CSDX_Sound::Get_Nb_Samples()
{
    return m_NbSamples;
}

bool CSDX_Sound::Get_Sound_Buffer(UINT8** out_pBuffer)
{
    *out_pBuffer = m_SoundBuffer;
    return true;
}

bool CSDX_Sound::Get_Sound_Buffer(INT16** out_pBuffer)
{
    *out_pBuffer = reinterpret_cast<INT16*>(m_SoundBuffer);
    return true;
}
