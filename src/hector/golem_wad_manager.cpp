#include "golem_pch.hpp"
#include <iostream>

namespace Hector
{
   GString CleanPath(GString in_sPath)
   {
      while(in_sPath[0] == L'/' || in_sPath[0] == L'\\')
         in_sPath = in_sPath.substr(1);

      while(in_sPath[in_sPath.size() - 1] == L'/' || in_sPath[in_sPath.size() - 1] == L'\\')
         in_sPath = in_sPath.substr(0, in_sPath.size() - 1);

      return in_sPath;
   }

   GWadMaker::GWadMaker()
   {
      m_Root.m_sName = "./";
      m_iHeaderSize = 0;
      m_iActualOffset = 0;
   }

   GWadMaker::~GWadMaker()
   {
   }

   bool GWadMaker::AddFile(GString file_path, GString wad_location_and_name, bool m_bLocked)
   {
      INT32 pos = wad_location_and_name.find(L".glm");
      if(pos > 0)
         return false;

      string l_string = string(file_path);
      FILE* file = fopen(l_string.c_str(), "rb");
      if(!file)
         return false;

      fseek(file, 0, SEEK_END);
      INT32 fileSize = ftell(file);
      fclose(file);

      while(wad_location_and_name[0] == L'/' || wad_location_and_name[0] == L'\\')
         wad_location_and_name = wad_location_and_name.substr(1);

      GBasicCharScanner scanner;
      scanner.AddDelimiter('\\');
      scanner.AddDelimiter('/');
      scanner.SetText(GSString(wad_location_and_name));

      string res;
      string res2;
      if(scanner.GetFirstToken(res))
      {
         GDirectory* l_pDirectory = &m_Root;
         bool passedInWhile = false;
         while(scanner.GetNextToken(res2))
         {
            bool l_bFound = false;
            for(INT32 i = 0; i < static_cast<INT32>(l_pDirectory->m_Subdirs.size()); ++i)
            {
               const GString cleanPath = CleanPath(l_pDirectory->m_Subdirs[i].m_sName);
               l_bFound = _stricmp(res.c_str(), GSString(cleanPath).c_str()) == 0;
               if(l_bFound)
               {
                  l_pDirectory = &l_pDirectory->m_Subdirs[i];
                  break;
               }
            }
            if(!l_bFound)
            {
               GDirectory newDir;
               newDir.m_sName = res + "/";
               l_pDirectory->m_Subdirs.push_back(newDir);
               l_pDirectory = &l_pDirectory->m_Subdirs[l_pDirectory->m_Subdirs.size() - 1];
            }
            res = res2;
            passedInWhile = true;
         }

         GFileEntry file_entry;
         if(passedInWhile)
            file_entry.m_sWadName = res2;
         else
            file_entry.m_sWadName = res;

         file_entry.m_sDiskName = file_path;
         file_entry.m_bLocked = m_bLocked;
         file_entry.m_iSize = fileSize;
         file_entry.m_sWadName = file_entry.m_sWadName.ToLower();
         l_pDirectory->m_Files[file_entry.m_sWadName] = file_entry;
         return true;
      }
      return false;
   }

   bool GWadMaker::AddDirectory(GString dirPath, bool m_bLocked)
   {
      dirPath += "/";
      WIN32_FIND_DATA data;
      GString searchString = dirPath + L"/*";
      HANDLE han = FindFirstFile(searchString.c_str(), &data);
      if(han == INVALID_HANDLE_VALUE)
         return false;

      if(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      {
         if(wcscmp(data.cFileName, L".") && wcscmp(data.cFileName, L".."))
         {
            GString prevWadDir = m_sWadDirectory;
            m_sWadDirectory += data.cFileName;
            m_sWadDirectory += L"/";
            GString recurse_path = dirPath + data.cFileName;
            AddDirectory(recurse_path, m_bLocked);
            m_sWadDirectory = prevWadDir;
         }
      }
      else
      {
         AddFile(dirPath + data.cFileName, m_sWadDirectory + data.cFileName, m_bLocked);
      }

      while(FindNextFile(han, &data))
      {
         if(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
         {
            if(wcscmp(data.cFileName, L".") && wcscmp(data.cFileName, L".."))
            {
               GString prevWadDir = m_sWadDirectory;
               m_sWadDirectory += data.cFileName;
               m_sWadDirectory += L"/";
               GString recurse_path = dirPath + data.cFileName;
               AddDirectory(recurse_path, m_bLocked);
               m_sWadDirectory = prevWadDir;
            }
         }
         else
         {
            GString filename = dirPath + data.cFileName;
            AddFile(dirPath + data.cFileName, m_sWadDirectory + data.cFileName, m_bLocked);
         }
      }
      // BUG: The search handle is never closed.
      return true;
   }

   INT32 GWadMaker::CountDirectories(GDirectory* dir)
   {
      if(!dir)
         return 0;

      INT32 count = 1;
      for(INT32 i = 0; i < (INT32)dir->m_Subdirs.size(); i++)
         count += CountDirectories(&dir->m_Subdirs[i]);
      return count;
   }

   INT32 GWadMaker::GetDirectoryNamesSize(GDirectory* dir)
   {
      if(!dir)
         return 0;

      GString oldRememberDir = m_sRememberDir;
      m_sRememberDir += dir->m_sName;
      INT32 count = (INT32)m_sRememberDir.length() + 1;
      for(INT32 i = 0; i < (INT32)dir->m_Subdirs.size(); i++)
         count += GetDirectoryNamesSize(&dir->m_Subdirs[i]);
      m_sRememberDir = oldRememberDir;
      return count;
   }

   INT32 GWadMaker::CountFiles(GDirectory* dir)
   {
      if(!dir)
         return 0;

      INT32 count = (INT32)dir->m_Files.size();
      for(INT32 i = 0; i < (INT32)dir->m_Subdirs.size(); i++)
         count += CountFiles(&dir->m_Subdirs[i]);
      return count;
   }

   INT32 GWadMaker::GetFileNamesSize(GDirectory* dir)
   {
      if(!dir)
         return 0;

      INT32 count = 0;
      for(DirectoryFiles::iterator i = dir->m_Files.begin(); i != dir->m_Files.end(); i++)
         count += (INT32)i->second.m_sWadName.length() + 1;
      for(INT32 i = 0; i < (INT32)dir->m_Subdirs.size(); i++)
         count += GetFileNamesSize(&dir->m_Subdirs[i]);
      return count;
   }

   bool GWadMaker::GenerateWad(GString m_sWadName)
   {
      string l_string = string(m_sWadName);
      FILE* wad = fopen(l_string.c_str(), "wb");
      if(!wad)
      {
         Util::ReportError("Wad_Maker", "Couldnt open wad file", "source\\golem_wad_manager.cpp", 224);
         // BUG: Execution continues with a null file handle.
      }

      INT32 dirCount = CountDirectories(&m_Root);
      m_sRememberDir = "";
      INT32 dirSize = GetDirectoryNamesSize(&m_Root);
      INT32 fileCount = CountFiles(&m_Root);
      INT32 fileSize = GetFileNamesSize(&m_Root);

      m_iHeaderSize = (INT32)sizeof(INT32) + dirCount * (2 * (INT32)sizeof(INT32)) + dirSize +
         fileCount * (INT32)(sizeof(INT32) + 2 * sizeof(INT64) + sizeof(bool)) + fileSize;
      m_iActualOffset = m_iHeaderSize;
      fwrite(&dirCount, sizeof(INT32), 1, wad);
      WriteHeader(wad, &m_Root, "");
      WriteDirectory(wad, &m_Root);
      fclose(wad);
      // BUG: The original reports failure even after writing the archive.
      return false;
   }

   bool GWadMaker::WriteHeader(FILE* wad, GDirectory* dir, GString complete_path)
   {
      GString fullPath = complete_path + dir->m_sName;
      INT32 name_length = fullPath.length() + 1;
      fwrite(&name_length, sizeof(INT32), 1, wad);
      fwrite(GSString(fullPath).c_str(), name_length, 1, wad);
      INT32 nb_files = dir->m_Files.size();
      fwrite(&nb_files, sizeof(INT32), 1, wad);

      for(DirectoryFiles::iterator i = dir->m_Files.begin(); i != dir->m_Files.end(); i++)
      {
         name_length = i->second.m_sWadName.length() + 1;
         fwrite(&name_length, sizeof(INT32), 1, wad);
         fwrite(GSString(i->second.m_sWadName).c_str(), 1, name_length, wad);
         fwrite(&m_iActualOffset, sizeof(INT64), 1, wad);
         i->second.m_iCalculatedOffset = m_iActualOffset;
         fwrite(&i->second.m_iSize, sizeof(INT64), 1, wad);
         fwrite(&i->second.m_bLocked, sizeof(bool), 1, wad);
         m_iActualOffset += i->second.m_iSize;
      }
      for(INT32 i = 0; i < (INT32)dir->m_Subdirs.size(); i++)
         WriteHeader(wad, &dir->m_Subdirs[i], fullPath);

      return true;
   }

   bool GWadMaker::WriteDirectory(FILE* wad, GDirectory* dir)
   {
      if(!dir || !wad)
         return false;

      DirectoryFiles::iterator i = dir->m_Files.begin();
      while(i != dir->m_Files.end())
      {
         string l_string = string(i->second.m_sDiskName);
         FILE* original = fopen(l_string.c_str(), "rb");
         if(!original)
            return false;

         GString filename = i->second.m_sDiskName;
         if(i->second.m_iCalculatedOffset != ftell(wad))
            cout << "Calculated m_iOffset isnt the place where the file will be written" <<
               ftell(wad) - i->second.m_iCalculatedOffset << endl;

         WriteFile(original, wad);
         fclose(original);
         i++;
      }
      for(INT32 i = 0; i < (INT32)dir->m_Subdirs.size(); i++)
         WriteDirectory(wad, &dir->m_Subdirs[i]);
      return true;
   }

   bool GWadMaker::WriteFile(FILE* original, FILE* destination)
   {
      char buffer[8192];
      bool done = false;
      while(!done)
      {
         INT32 size = fread(buffer, 1, sizeof(buffer), original);
         if(size <= 0)
         {
            done = true;
         }
         else
         {
            fwrite(buffer, 1, size, destination);
         }
      }
      return true;
   }

   GWadManager::GWadManager()
   {
      const GString l_sRoot("./");
      m_Root.m_sName = l_sRoot;
   }

   GWadManager::~GWadManager()
   {
   }

   bool GWadManager::LoadWad(GString in_sWadFile)
   {
      const string l_sWadFile = string(in_sWadFile);
      FILE* l_pWad = fopen(l_sWadFile.c_str(), "rb");
      if(!l_pWad)
         return false;

      m_sWadName = in_sWadFile;
      INT32 l_iDirectories;
      char l_sDirectory[1024];
      char l_sName[1024];
      fread(&l_iDirectories, sizeof(l_iDirectories), 1, l_pWad);
      for(INT32 i = 0; i < l_iDirectories; ++i)
      {
         INT32 l_iDirectoryLength;
         INT32 l_iFiles;
         fread(&l_iDirectoryLength, sizeof(l_iDirectoryLength), 1, l_pWad);
         fread(l_sDirectory, l_iDirectoryLength, 1, l_pWad);
         fread(&l_iFiles, sizeof(l_iFiles), 1, l_pWad);
         for(INT32 j = 0; j < l_iFiles; ++j)
         {
            INT32 l_iNameLength;
            INT64 l_iOffset;
            INT64 l_iSize;
            bool l_bLocked;
            fread(&l_iNameLength, sizeof(l_iNameLength), 1, l_pWad);
            fread(l_sName, 1, l_iNameLength, l_pWad);
            fread(&l_iOffset, sizeof(l_iOffset), 1, l_pWad);
            fread(&l_iSize, sizeof(l_iSize), 1, l_pWad);
            fread(&l_bLocked, sizeof(l_bLocked), 1, l_pWad);
            GString l_sPath(l_sDirectory);
            l_sPath += l_sName;
            AddFile(l_sPath, l_iSize, l_iOffset, l_bLocked);
         }
      }
      fclose(l_pWad);
      return true;
   }

   bool GWadManager::CloseWad()
   {
      {
         const GString l_sEmpty("");
         m_sWadName = l_sEmpty;
      }
      m_Root.Clear();
      return true;
   }

   bool GWadManager::AddFile(GString in_sPath, INT64 in_iSize, INT64 in_iOffset, bool in_bLocked)
   {
      if(in_sPath[0] == L'.')
         in_sPath = in_sPath.substr(1);
      while(in_sPath[0] == L'/' || in_sPath[0] == L'\\')
         in_sPath = in_sPath.substr(1);

      GBasicCharScanner l_Scanner;
      l_Scanner.AddDelimiter('\\');
      l_Scanner.AddDelimiter('/');
      l_Scanner.SetText(GSString(in_sPath));

      string l_sName;
      string l_sNext;
      if(l_Scanner.GetFirstToken(l_sName))
      {
         GDirectory* l_pDirectory = &m_Root;
         bool l_bNested = false;
         while(l_Scanner.GetNextToken(l_sNext))
         {
            bool l_bFound = false;
            for(INT32 i = 0; i < static_cast<INT32>(l_pDirectory->m_Subdirs.size()); ++i)
            {
               const GString l_sDirectory = CleanPath(l_pDirectory->m_Subdirs[i].m_sName);
               l_bFound = _stricmp(l_sName.c_str(), GSString(l_sDirectory).c_str()) == 0;
               if(l_bFound)
               {
                  l_pDirectory = &l_pDirectory->m_Subdirs[i];
                  break;
               }
            }
            if(!l_bFound)
            {
               GDirectory l_Child;
               l_Child.m_sName = l_sName + "/";
               l_pDirectory->m_Subdirs.push_back(l_Child);
               l_pDirectory = &l_pDirectory->m_Subdirs[l_pDirectory->m_Subdirs.size() - 1];
            }
            l_sName = l_sNext;
            l_bNested = true;
         }

         GFileEntry l_Entry;
         if(l_bNested)
            l_Entry.m_sName = l_sNext;
         else
            l_Entry.m_sName = l_sName;
         l_Entry.m_iSize = in_iSize;
         l_Entry.m_bLocked = in_bLocked;
         l_Entry.m_iOffset = in_iOffset;
         l_Entry.m_sName = l_Entry.m_sName.ToLower();
         l_pDirectory->m_Files.insert(pair<GString, GFileEntry>(l_Entry.m_sName, l_Entry));
         return true;
      }
      return false;
   }

   bool GWadManager::File(GString in_sFileName, GFile& out_File)
   {
      while(in_sFileName[0] == L'/' || in_sFileName[0] == L'\\')
         in_sFileName = in_sFileName.substr(1);

      GBasicCharScanner l_Scanner;
      l_Scanner.AddDelimiter('\\');
      l_Scanner.AddDelimiter('/');
      l_Scanner.SetText(GSString(in_sFileName));

      string l_sName;
      string l_sNext;
      if(l_Scanner.GetFirstToken(l_sName))
      {
         GDirectory* l_pDirectory = &m_Root;
         // BUG: Unlike IsLocked, File never sets this flag when entering a subdirectory.
         bool l_bNested = false;
         while(l_Scanner.GetNextToken(l_sNext))
         {
            bool l_bFound = false;
            for(INT32 i = 0; i < static_cast<INT32>(l_pDirectory->m_Subdirs.size()); ++i)
            {
               const GString l_sDirectory = CleanPath(l_pDirectory->m_Subdirs[i].m_sName);
               l_bFound = _stricmp(l_sName.c_str(), GSString(l_sDirectory).c_str()) == 0;
               if(l_bFound)
               {
                  l_pDirectory = &l_pDirectory->m_Subdirs[i];
                  break;
               }
            }
            if(!l_bFound)
               return false;
            l_sName = l_sNext;
         }

         GString l_sFileName;
         if(l_bNested)
            l_sFileName = l_sNext;
         else
            l_sFileName = l_sName;
         const DirectoryFiles::iterator l_It = l_pDirectory->m_Files.find(l_sFileName.ToLower());
         if(l_It == l_pDirectory->m_Files.end())
            return false;
         const GFileEntry& l_Entry = l_It->second;
         const GFile l_File(l_Entry.m_iSize, in_sFileName, m_sWadName, l_Entry.m_iOffset);
         out_File = l_File;
         return true;
      }
      return false;
   }

   bool GWadManager::IsLocked(GString in_sFileName)
   {
      while(in_sFileName[0] == L'/' || in_sFileName[0] == L'\\')
         in_sFileName = in_sFileName.substr(1);

      GBasicCharScanner l_Scanner;
      l_Scanner.AddDelimiter('\\');
      l_Scanner.AddDelimiter('/');
      l_Scanner.SetText(GSString(in_sFileName));

      string l_sName;
      string l_sNext;
      if(l_Scanner.GetFirstToken(l_sName))
      {
         GDirectory* l_pDirectory = &m_Root;
         bool l_bNested = false;
         while(l_Scanner.GetNextToken(l_sNext))
         {
            bool l_bFound = false;
            for(INT32 i = 0; i < static_cast<INT32>(l_pDirectory->m_Subdirs.size()); ++i)
            {
               const GString l_sDirectory = CleanPath(l_pDirectory->m_Subdirs[i].m_sName);
               if(_stricmp(l_sName.c_str(), GSString(l_sDirectory).c_str()) == 0)
               {
                  l_pDirectory = &l_pDirectory->m_Subdirs[i];
                  l_bFound = true;
                  break;
               }
            }
            if(!l_bFound)
               return false;
            l_sName = l_sNext;
            l_bNested = true;
         }

         GString l_sFileName;
         if(l_bNested)
            l_sFileName = l_sNext;
         else
            l_sFileName = l_sName;
         for(DirectoryFiles::iterator i = l_pDirectory->m_Files.begin();
             i != l_pDirectory->m_Files.end(); i++)
         {
            if(_wcsicmp(i->second.m_sName.c_str(), l_sFileName.c_str()) == 0)
               return i->second.m_bLocked;
         }
         return false;
      }
      return false;
   }

   GDirectory& GWadManager::Root()
   {
      return m_Root;
   }
}
