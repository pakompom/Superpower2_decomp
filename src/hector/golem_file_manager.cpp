#include "golem_pch.hpp"
#include <io.h>

namespace Hector
{
   GFile::GFile()
   {
      m_disk_name = L"";
      m_currentOffset = -1;
      m_file_beginning = 0;
      m_size = -1;
      m_sName = L"";
      m_filePtr = NULL;
      m_tempFilename = L"";
   }

   GFile::GFile(INT64 in_iSize, GString in_sName, GString in_sDiskName, INT64 in_iBeginning)
   {
      m_disk_name = in_sDiskName;
      m_file_beginning = in_iBeginning;
      m_currentOffset = 0;
      m_size = in_iSize;
      m_sName = in_sName;
      m_filePtr = NULL;
   }

   GFile::~GFile()
   {
      Close();
      Unextract();
   }

   INT32 GFile::Read(void* out_pBuffer, INT32 in_iCount)
   {
      if(m_size > 0 && m_filePtr)
      {
         INT32 l_iRead;
         if(in_iCount - m_file_beginning + m_currentOffset > m_size)
            l_iRead = static_cast<INT32>(fread(out_pBuffer, 1, static_cast<size_t>(m_file_beginning - m_currentOffset + m_size), m_filePtr));
         else
            l_iRead = static_cast<INT32>(fread(out_pBuffer, 1, in_iCount, m_filePtr));
         m_currentOffset += l_iRead;
         return l_iRead;
      }
      return 0;
   }

   INT32 GFile::Seek(SEEK_TYPE in_eType, INT32 in_iOffset)
   {
      INT32 l_iPosition = static_cast<INT32>(m_currentOffset);
      switch(in_eType)
      {
      case e_SEEK_SET:
         if(m_file_beginning + in_iOffset > m_file_beginning + m_size)
            return -1;
         l_iPosition = static_cast<INT32>(m_file_beginning) + in_iOffset;
         fseek(m_filePtr, l_iPosition, SEEK_SET);
         break;
      case e_SEEK_CUR:
         if(m_currentOffset + in_iOffset > m_file_beginning + m_size)
            return -1;
         l_iPosition += in_iOffset;
         fseek(m_filePtr, l_iPosition, SEEK_SET);
         break;
      case e_SEEK_END:
         if(m_file_beginning + m_size + in_iOffset > m_file_beginning + m_size)
            return -1;
         l_iPosition = static_cast<INT32>(m_file_beginning) + in_iOffset + static_cast<INT32>(m_size);
         fseek(m_filePtr, l_iPosition, SEEK_SET);
         break;
      }
      m_currentOffset = l_iPosition;
      return in_iOffset;
   }

   GString GFile::Name()
   {
      return m_sName;
   }

   bool GFile::Open()
   {
      if(m_filePtr)
         return true;

      const string l_sPath = string(m_disk_name);
      m_filePtr = fopen(l_sPath.c_str(), "rb");
      if(!m_filePtr)
         return false;
      if(fseek(m_filePtr, static_cast<long>(m_file_beginning), SEEK_SET) != 0)
      {
         Close();
         return false;
      }
      m_currentOffset = m_file_beginning;
      return true;
   }

   bool GFile::Close()
   {
      if(m_filePtr)
      {
         const int l_iResult = fclose(m_filePtr);
         m_filePtr = NULL;
         if(l_iResult != 0)
            return false;
      }
      return true;
   }

   INT64 GFile::Size()
   {
      return m_size;
   }

   INT64 GFile::Offset()
   {
      return m_currentOffset - m_file_beginning;
   }

   bool GFile::EndOfFile()
   {
      return Offset() >= m_size;
   }

   bool GFile::Extract(GString& out_sPath)
   {
      if(m_file_beginning == 0)
      {
         out_sPath = m_disk_name;
         return true;
      }
      if(m_tempFilename != L"")
      {
         out_sPath = m_tempFilename;
         return true;
      }

      wchar_t l_sTempDirectory[512];
      wchar_t l_sTempFile[512];
      GetTempPathW(512, l_sTempDirectory);
      GetTempFileNameW(l_sTempDirectory, L"JOS", 0, l_sTempFile);

      if(Extract_As(l_sTempFile))
      {
         const GString l_sPath(l_sTempFile);
         out_sPath = l_sPath;
         return true;
      }
      return false;
   }

   bool GFile::Extract_As(GString in_sDestination)
   {
      if(_wcsicmp(in_sDestination.c_str(), m_disk_name.c_str()) == 0)
         return false;

      INT64 l_iStart = m_file_beginning;
      INT64 l_iSize = m_size;
      string l_sSource = string(m_disk_name);
      FILE* l_pSource = fopen(l_sSource.c_str(), "rb");
      if(!l_pSource)
         return false;
      fseek(l_pSource, static_cast<long>(l_iStart), SEEK_SET);

      string l_sDestination = string(in_sDestination);
      FILE* l_pDestination = fopen(l_sDestination.c_str(), "wb");
      char l_Buffer[2056];
      INT64 l_iRemaining = l_iSize;
      INT32 l_iRead;
      do
      {
         if(l_iRemaining >= static_cast<INT64>(sizeof(l_Buffer)))
            l_iRead = static_cast<INT32>(fread(l_Buffer, 1, sizeof(l_Buffer), l_pSource));
         else
            l_iRead = static_cast<INT32>(fread(l_Buffer, 1, static_cast<size_t>(l_iRemaining), l_pSource));
         l_iRemaining -= l_iRead;
         if(l_iRead)
            fwrite(l_Buffer, 1, l_iRead, l_pDestination);
      }
      while(l_iRemaining > 0 && l_iRead > 0);
      fclose(l_pSource);
      fclose(l_pDestination);

      m_tempFilename = in_sDestination;
      return true;
   }

   bool GFile::Unextract()
   {
      if(!(m_tempFilename == ""))
      {
         if(_wremove(m_tempFilename.c_str()) == -1)
            return false;
         const GString l_sEmpty("");
         m_tempFilename = l_sEmpty;
      }
      return true;
   }

   GFileManager::GFileManager()
   {
   }

   GFileManager::~GFileManager()
   {
      list<GModContext>::iterator l_It = m_ListOfModContext.begin();
      while(l_It != m_ListOfModContext.end())
      {
         SAFE_DELETE(l_It->m_wman);
         l_It++;
      }
      m_ListOfModContext.clear();
   }

   bool GFileManager::Initialize(list<GString>& in_SearchPaths)
   {
      list<GString>::iterator l_It = in_SearchPaths.begin();
      while(l_It != in_SearchPaths.end())
      {
         GModContext l_Context;
         l_Context.m_rootDirectory = *l_It;
         const GString l_sFileSpec = l_Context.m_rootDirectory + "*.glm";
         WIN32_FIND_DATAW l_FindData;
         const HANDLE l_hFind = FindFirstFileW(l_sFileSpec.c_str(), &l_FindData);
         if(l_hFind != INVALID_HANDLE_VALUE)
         {
            FindClose(l_hFind);
            l_Context.m_wman = new GWadManager;
            l_Context.m_wman->LoadWad(l_Context.m_rootDirectory + l_FindData.cFileName);
         }
         else
            l_Context.m_wman = NULL;
         m_ListOfModContext.push_back(l_Context);
         l_It++;
      }
      BuildRessourcesFileVector();
      return true;
   }

   bool GFileManager::FileOnDisk(GString in_sPath, GFile& out_File)
   {
      const string l_sDiskPath = string(in_sPath);
      FILE* l_pFile = fopen(l_sDiskPath.c_str(), "rb");
      if(l_pFile)
      {
         const INT64 l_iSize = _filelength(_fileno(l_pFile));
         fclose(l_pFile);
         GFile l_File(l_iSize, in_sPath, in_sPath, 0);
         out_File = l_File;
         return true;
      }
      return false;
   }

   UINT32 GFileManager::ExtractRessourceIdFromFileName(GString& in_sFile)
   {
      const wchar_t* l_pName = in_sFile.c_str();
      UINT32 l_iId = 0;
      size_t l_iDigit = in_sFile.find(GString("rc#"));
      if(l_iDigit < in_sFile.length())
      {
         for(l_iDigit += 3; l_pName[l_iDigit] != L'.'; ++l_iDigit)
            l_iId = l_iId * 10 + (l_pName[l_iDigit] - L'0');
      }
      return l_iId;
   }

   void GFileManager::BuildRessourcesFileVector()
   {
      list<GModContext>::iterator l_It = m_ListOfModContext.begin();
      while(l_It != m_ListOfModContext.end())
      {
         if(l_It->m_wman)
            RecursiveFindFile(L"RC#", m_vsResourcesFiles, l_It->m_wman->Root(), L"", *l_It);

         wchar_t l_sPath[1024] = {0};
         vector<const GString>::iterator l_FileIt = m_vsResourcesFiles.begin();
         while(l_FileIt != m_vsResourcesFiles.end())
         {
            wcscpy(l_sPath, l_FileIt->c_str());
            wchar_t* l_pPath = wcsupr(l_sPath);
            UINT32 l_iId = ExtractRessourceIdFromFileName(const_cast<GString&>(*l_FileIt));
            GFile l_File;
            if(File(l_pPath, l_File))
            {
               m_vRessourcesFilesById.insert(pair<UINT32, GFile>(l_iId, l_File));
            }
            l_FileIt++;
         }
         l_It++;
      }
   }

   bool GFileManager::File(GString file_path_name, GFile& file)
   {
      list<GModContext>::iterator l_It = m_ListOfModContext.begin();
      while(l_It != m_ListOfModContext.end())
      {
         const bool l_bLocked = l_It->m_wman && l_It->m_wman->IsLocked(file_path_name);
         if(l_bLocked)
         {
            return l_It->m_wman->File(file_path_name, file);
         }
         else
         {
            GString clean_filename = CleanPath(file_path_name);
            GString full_path = l_It->m_rootDirectory + clean_filename;
            string l_string = string(full_path);
            FILE* l_pFile = fopen(l_string.c_str(), "rb");
            if(l_pFile)
            {
               INT64 fileSize = _filelength(_fileno(l_pFile));
               fclose(l_pFile);

               GString full_path = l_It->m_rootDirectory + clean_filename;
               GFile dir_file(fileSize, file_path_name, full_path, 0);
               file = dir_file;
               return true;
            }

            if(l_It->m_wman && l_It->m_wman->File(file_path_name, file))
               return true;

            l_It++;
         }
      }
      return false;
   }

   bool GFileManager::FileByRessourceId(UINT32 in_iId, GFile& out_File)
   {
      stdext::hash_map<UINT32, GFile>::iterator l_It = m_vRessourcesFilesById.find(in_iId);
      if(l_It != m_vRessourcesFilesById.end())
      {
         out_File = l_It->second;
         return true;
      }
      return false;
   }

   bool GFileManager::Close()
   {
      for(list<GModContext>::iterator l_It = m_ListOfModContext.begin(); l_It != m_ListOfModContext.end(); l_It++)
      {
         if(l_It->m_wman)
            l_It->m_wman->CloseWad();
      }
      return true;
   }

   vector<const GString> GFileManager::FindFile(GString in_sFile, GModContext& in_Context)
   {
      vector<const GString> l_vFiles;
      // BUG: Both searches assume the context has an archive, even for disk-only mods.
      if(wcsstr(in_sFile.c_str(), L"RC#"))
      {
         if(m_vsResourcesFiles.size() == 0)
            RecursiveFindFile(L"RC#", m_vsResourcesFiles, in_Context.m_wman->Root(), L"", in_Context);

         vector<const GString>::iterator l_It = m_vsResourcesFiles.begin();
         while(l_It != m_vsResourcesFiles.end())
         {
            wchar_t l_sTempFilename[1024] = {0};
            wcscpy(l_sTempFilename, l_It->c_str());
            wchar_t* l_pName = wcsupr(l_sTempFilename);
            if(wcsstr(l_pName, in_sFile.c_str()))
            {
               l_vFiles.push_back(GString(l_It->c_str()));
               break;
            }
            l_It++;
         }
      }
      else
         RecursiveFindFile(in_sFile, l_vFiles, in_Context.m_wman->Root(), L"", in_Context);

      return l_vFiles;
   }

   void GFileManager::RecursiveFindFile(const GString& in_sFile, vector<const GString>& io_vFiles,
                                        GDirectory& in_Directory, const GString& in_sCurrentDir,
                                        GModContext& in_Context)
   {
      if(!in_Context.m_wman)
         return;

      GString l_sDirectory = in_sCurrentDir;
      if(in_Directory.m_sName != L"./")
         l_sDirectory += in_Directory.m_sName;
      for(DirectoryFiles::iterator l_It = in_Directory.m_Files.begin(); in_Directory.m_Files.end() != l_It; l_It++)
      {
         wchar_t l_sName[1024] = {0};
         wcscpy(l_sName, l_It->first.c_str());
         wchar_t* l_sUpperName = wcsupr(l_sName);
         if(wcsstr(l_sUpperName, in_sFile.c_str()))
            io_vFiles.push_back(l_sDirectory + l_It->first);
      }

      WIN32_FIND_DATAW l_FindData;
      const HANDLE l_hFind = FindFirstFileW((in_Context.m_rootDirectory + l_sDirectory + L"*").c_str(), &l_FindData);
      if(l_hFind != INVALID_HANDLE_VALUE)
      {
         do
         {
            if(l_FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
            {
               if(wcscmp(l_FindData.cFileName, L".") && wcscmp(l_FindData.cFileName, L".."))
               {
                  GString l_sSubdir(l_FindData.cFileName);
                  l_sSubdir = l_sSubdir + L"/";
                  bool l_bInWad = false;
                  for(vector<GDirectory>::iterator i = in_Directory.m_Subdirs.begin();
                      i != in_Directory.m_Subdirs.end() && !l_bInWad; ++i)
                     if(i->m_sName == l_sSubdir)
                        l_bInWad = true;

                  if(!l_bInWad)
                     RecursiveFindFileInDirectory(in_sFile, l_sDirectory + l_sSubdir, io_vFiles, in_Context);
               }
            }
            else if(wcsstr(wcsupr(l_FindData.cFileName), in_sFile.c_str()))
            {
               DirectoryFiles::iterator l_File = in_Directory.m_Files.find(GString(l_FindData.cFileName));
               if(l_File == in_Directory.m_Files.end())
                  io_vFiles.push_back(l_sDirectory + GString(l_FindData.cFileName));
            }
         }
         while(FindNextFileW(l_hFind, &l_FindData));
         FindClose(l_hFind);
      }

      for(INT32 i = 0; i < static_cast<INT32>(in_Directory.m_Subdirs.size()); ++i)
         RecursiveFindFile(in_sFile, io_vFiles, in_Directory.m_Subdirs[i], l_sDirectory, in_Context);
   }

   void GFileManager::RecursiveFindFileInDirectory(const GString& in_sFile, const GString& in_sCurrentDir,
                                                   vector<const GString>& io_vFiles, GModContext& in_Context)
   {
      WIN32_FIND_DATAW l_FindData;
      const HANDLE l_hFind = FindFirstFileW((in_Context.m_rootDirectory + in_sCurrentDir + L"*").c_str(), &l_FindData);
      if(l_hFind == INVALID_HANDLE_VALUE)
         return;

      do
      {
         if(l_FindData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
         {
            if(wcscmp(l_FindData.cFileName, L".") && wcscmp(l_FindData.cFileName, L".."))
               RecursiveFindFileInDirectory(in_sFile, in_sCurrentDir + L"/" + l_FindData.cFileName, io_vFiles, in_Context);
         }
         else if(wcsstr(wcsupr(l_FindData.cFileName), in_sFile.c_str()))
         {
            io_vFiles.push_back(in_sCurrentDir + GString(l_FindData.cFileName));
         }
      }
      while(FindNextFileW(l_hFind, &l_FindData));
      FindClose(l_hFind);
   }
}
