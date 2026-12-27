#include "golem_pch.hpp"

#include "includes/SFX/GingerSoundDX/SDX_WaveFile.h"

CSDX_WaveFile::CSDX_WaveFile()
{
    m_hmmio = NULL;
    m_RefCount = 1;
}

CSDX_WaveFile::~CSDX_WaveFile()
{
    Close();
}

bool CSDX_WaveFile::Open(const GString& in_sFileName)
{
    string l_sFileName = string(in_sFileName);
    m_hmmio = mmioOpenA(const_cast<char*>(l_sFileName.c_str()), NULL, MMIO_READ | MMIO_ALLOCBUF);
    if (!ReadMMIO())
    {
        mmioClose(m_hmmio, 0);
        return false;
    }

    if (!ResetFile())
        return false;
    return true;
}

void CSDX_WaveFile::Close()
{
    mmioClose(m_hmmio, 0);
    m_hmmio = NULL;
}

bool CSDX_WaveFile::Read(INT8* out_pBuffer, const UINT32 in_iSizeToRead, UINT32& out_iSizeRead)
{
    if (m_hmmio == NULL)
        return false;
    if (out_pBuffer == NULL)
        return false;

    UINT32 l_iSizeToRead = in_iSizeToRead;
    if (l_iSizeToRead)
        out_iSizeRead = 0;

    MMIOINFO l_Info;
    if (mmioGetInfo(m_hmmio, &l_Info, 0))
        return false;

    if (l_iSizeToRead > m_ck.cksize)
        l_iSizeToRead = m_ck.cksize;
    m_ck.cksize -= l_iSizeToRead;

    for (UINT32 l_iByte = 0; l_iByte < l_iSizeToRead; ++l_iByte)
    {
        if (l_Info.pchNext == l_Info.pchEndRead)
        {
            if (mmioAdvance(m_hmmio, &l_Info, MMIO_READ))
                return false;
            if (l_Info.pchNext == l_Info.pchEndRead)
                return false;
        }
        out_pBuffer[l_iByte] = *l_Info.pchNext++;
    }

    if (mmioSetInfo(m_hmmio, &l_Info, 0))
        return false;
    out_iSizeRead = l_iSizeToRead;
    return true;
}

bool CSDX_WaveFile::Release()
{
    if (--m_RefCount == 0)
        delete this;
    return true;
}

bool CSDX_WaveFile::ResetFile()
{
    if (!m_hmmio || mmioSeek(m_hmmio, m_ckRiff.dwDataOffset + sizeof(FOURCC), SEEK_SET) == -1)
        return false;

    m_ck.ckid = mmioFOURCC('d', 'a', 't', 'a');
    if (mmioDescend(m_hmmio, &m_ck, &m_ckRiff, MMIO_FINDCHUNK))
        return false;
    return true;
}

bool CSDX_WaveFile::ReadMMIO()
{
    if (mmioDescend(m_hmmio, &m_ckRiff, NULL, 0))
        return false;
    if (m_ckRiff.ckid != FOURCC_RIFF || m_ckRiff.fccType != mmioFOURCC('W', 'A', 'V', 'E'))
        return false;

    MMCKINFO l_FormatChunk;
    l_FormatChunk.ckid = mmioFOURCC('f', 'm', 't', ' ');
    if (mmioDescend(m_hmmio, &l_FormatChunk, &m_ckRiff, MMIO_FINDCHUNK))
        return false;
    if (l_FormatChunk.cksize < sizeof(PCMWAVEFORMAT))
        return false;

    PCMWAVEFORMAT l_Format;
    if (mmioRead(m_hmmio, reinterpret_cast<char*>(&l_Format), sizeof(l_Format)) != sizeof(l_Format))
        return false;

    if (mmioAscend(m_hmmio, &l_FormatChunk, 0))
        return false;
    return true;
}
