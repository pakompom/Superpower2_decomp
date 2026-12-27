#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   GGameDataManager::GGameDataManager()
   {
   }

   GGameDataManager::~GGameDataManager()
   {
   }

   void GGameDataManager::RegisterNode(GGameDataNode* in_pNewNode)
   {
      m_RegisteredNodes.push_back(in_pNewNode);
   }

   bool GGameDataManager::UnregisterNode(GGameDataNode* in_pNode)
   {
      bool l_bRemoved = false;
      vector<GGameDataNode*>::iterator l_Node =
         find(m_RegisteredNodes.begin(), m_RegisteredNodes.end(), in_pNode);
      if(l_Node != m_RegisteredNodes.end())
      {
         m_RegisteredNodes.erase(l_Node);
         l_bRemoved = true;
      }
      return l_bRemoved;
   }

   EGameDataError::Enum GGameDataManager::SaveGame(const GString& in_sSaveGameFileName,
                                                  UINT32 in_iGameType, UINT32 in_iDataVersion)
   {
      FILE* l_pFile = fopen(string(in_sSaveGameFileName).c_str(), "wb");
      if(l_pFile)
      {
         GIBuffer l_Buffer;
         EGameDataError::Enum l_Result = EGameDataError::NoError;
         for(vector<GGameDataNode*>::iterator i = m_RegisteredNodes.begin();
             i != m_RegisteredNodes.end() && l_Result == EGameDataError::NoError; ++i)
         {
            l_Result = (*i)->OnSave(l_Buffer) ? EGameDataError::NoError : EGameDataError::SaveGameError;
         }

         if(l_Result == EGameDataError::NoError)
         {
            l_Result = EGameDataError::SaveGameError;
            if(fwrite(&in_iGameType, sizeof(in_iGameType), 1, l_pFile) == 1 &&
               fwrite(&in_iDataVersion, sizeof(in_iDataVersion), 1, l_pFile) == 1)
            {
               const bool l_bSaved = fwrite(static_cast<INT8*>(l_Buffer.Data()), 1, l_Buffer.Size(), l_pFile) == l_Buffer.Size();
               if(l_bSaved)
                  l_Result = EGameDataError::NoError;
            }
         }
         fclose(l_pFile);
         return l_Result;
      }
      return EGameDataError::CantCreateFile;
   }

   EGameDataError::Enum GGameDataManager::LoadGame(const GString& in_sLoadGameFileName,
                                                  UINT32 in_iGameType, UINT32 in_iDataVersion)
   {
      FILE* l_pFile = fopen(string(in_sLoadGameFileName).c_str(), "rb");
      if(l_pFile)
      {
         EGameDataError::Enum l_Result = EGameDataError::LoadGameError;
         UINT32 l_iValue;
         if(fread(&l_iValue, sizeof(l_iValue), 1, l_pFile) == 1)
         {
            if(l_iValue == in_iGameType)
            {
               if(fread(&l_iValue, sizeof(l_iValue), 1, l_pFile) == 1)
               {
                  if(l_iValue == in_iDataVersion)
                  {
                     if(fseek(l_pFile, 0, SEEK_END) == 0)
                     {
                        const long l_iFileSize = ftell(l_pFile);
                        if(l_iFileSize != -1)
                        {
                           const UINT32 l_iDataSize = l_iFileSize - sizeof(in_iGameType) - sizeof(in_iDataVersion);
                           if(fseek(l_pFile, -static_cast<long>(l_iDataSize), SEEK_END) == 0)
                           {
                              GSPtrINT8 l_Data(new INT8[l_iDataSize]);
                              const size_t l_iRead = fread(static_cast<INT8*>(l_Data), 1, l_iDataSize, l_pFile);
                              ftell(l_pFile);
                              if(l_iRead == l_iDataSize)
                              {
                                 GOBuffer l_Buffer(l_Data, l_iDataSize);
                                 l_Result = EGameDataError::NoError;
                                 for(vector<GGameDataNode*>::iterator i = m_RegisteredNodes.begin();
                                     i != m_RegisteredNodes.end() && l_Result == EGameDataError::NoError; ++i)
                                 {
                                    l_Result = (*i)->OnLoad(l_Buffer) ? EGameDataError::NoError : EGameDataError::LoadGameError;
                                 }
                              }
                           }
                        }
                     }
                  }
                  else
                     l_Result = EGameDataError::InvalidDataVersion;
               }
            }
            else
               l_Result = EGameDataError::InvalidGameType;
         }
         fclose(l_pFile);
         return l_Result;
      }
      return EGameDataError::CantOpenFile;
   }

   EGameDataError::Enum GGameDataManager::NewGame(GDatabase* in_pDatabase)
   {
      EGameDataError::Enum l_Result = EGameDataError::NoError;
      for(vector<GGameDataNode*>::iterator i = m_RegisteredNodes.begin();
          i != m_RegisteredNodes.end() && l_Result == EGameDataError::NoError; ++i)
      {
         l_Result = (*i)->OnNew(in_pDatabase) ? EGameDataError::NoError : EGameDataError::NewGameError;
      }
      return l_Result;
   }

   EGameDataError::Enum GGameDataManager::CleanGame()
   {
      for(vector<GGameDataNode*>::reverse_iterator i = m_RegisteredNodes.rbegin(); i != m_RegisteredNodes.rend();)
         (*i++)->OnClean();
      return EGameDataError::NoError;
   }

   bool GGameDataNode::OnSave(GIBuffer&)
   {
      return true;
   }

   bool GGameDataNode::OnLoad(GOBuffer&)
   {
      return true;
   }

   bool GGameDataNode::OnNew(GDatabase*)
   {
      return true;
   }

   void GGameDataNode::OnClean()
   {
   }
}
