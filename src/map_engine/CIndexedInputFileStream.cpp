#include "golem_pch.hpp"
#include "../includes/MapEngine/CIndexedInputFileStream.h"

namespace Map
{

GIndexedInputFileStream::GIndexedInputFileStream()
{
    m_pFileManager = NULL;
}

GIndexedInputFileStream::~GIndexedInputFileStream()
{
    close();
}

void GIndexedInputFileStream::InitFileManager(GFileManager* in_pFileManager)
{
    gassert(in_pFileManager, "I do need a file manager here");
    m_pFileManager = in_pFileManager;
}

bool GIndexedInputFileStream::OpenWithIndex(const GString& in_sDataFileName,
                                           const GString& in_sIndexFileName)
{
    m_pFileManager->File(in_sDataFileName, *this);
    if (GFile::Open())
        return LoadIndex(in_sIndexFileName);
    return false;
}

void GIndexedInputFileStream::close()
{
    m_OffsetIndex.Clear();
    GFile::Close();
}

bool GIndexedInputFileStream::GoToItem(UINT32 in_iItemNumber)
{
    if (m_OffsetIndex.NbItems < in_iItemNumber + 1)
        return false;

    Seek(e_SEEK_SET, m_OffsetIndex[in_iItemNumber]);
    return true;
}

UINT32 GIndexedInputFileStream::NbItems() const
{
    return m_OffsetIndex.NbItems;
}

bool GIndexedInputFileStream::LoadIndex(const GString& in_sIndexFileName)
{
    GFile l_IndexFile;
    gassert(m_pFileManager, "File manager hasn't been initialized");
    m_pFileManager->File(in_sIndexFileName, l_IndexFile);
    if (!l_IndexFile.Open())
        return false;

    const UINT32 l_iItems = (UINT32)(l_IndexFile.Size() / (INT64)sizeof(UINT32));
    if (l_iItems > 0)
    {
        m_OffsetIndex.Init(l_iItems);
        l_IndexFile.Read(m_OffsetIndex.Items, m_OffsetIndex.NbItems * sizeof(UINT32));
    }
    l_IndexFile.Close();
    return true;
}

}
