#include "golem_pch.hpp"

#include "golem_gdx_render_tree.h"
#include "golem_gdx_renderer_context.h"

CGDX_Render_Tree::CGDX_Render_Tree()
   : CGFX_Render_Tree_Itf(GFX::TYPE_RENDER_TREE)
{
}

CGDX_Render_Tree::~CGDX_Render_Tree()
{
   ClearScenes();
}

UINT32 CGDX_Render_Tree::AddScene(CGFX_Scene_Itf* in_pScene)
{
   if(!in_pScene)
      return INVALID_INDEX;

   in_pScene->Inc_Ref();
   m_Scenes.push_back(in_pScene);
   return (UINT32)m_Scenes.size() - 1;
}

UINT32 CGDX_Render_Tree::InsertScene(CGFX_Scene_Itf* in_pScene, UINT32 in_Index)
{
   if(!in_pScene)
      return INVALID_INDEX;
   if(in_Index > m_Scenes.size())
      return AddScene(in_pScene);

   in_pScene->Inc_Ref();
   m_Scenes.emplace(m_Scenes.begin() + in_Index, in_pScene);
   return 1;
}

bool CGDX_Render_Tree::RemoveScene(CGFX_Scene_Itf* in_pScene)
{
   if(!in_pScene)
      return false;

   vector<CGFX_Scene_Itf*>::iterator l_Scene = m_Scenes.begin();
   while(l_Scene != m_Scenes.end() && in_pScene != *l_Scene)
      ++l_Scene;
   if(l_Scene == m_Scenes.end())
      return false;

   (*l_Scene)->Release();
   m_Scenes.erase(l_Scene);
   return true;
}

bool CGDX_Render_Tree::RemoveSceneAt(UINT32 in_Index)
{
   if(in_Index >= m_Scenes.size())
      return false;

   vector<CGFX_Scene_Itf*>::iterator l_Scene = m_Scenes.begin() + in_Index;
   (*l_Scene)->Release();
   m_Scenes.erase(l_Scene);
   return true;
}

UINT32 CGDX_Render_Tree::SceneIndex(CGFX_Scene_Itf* in_pScene)
{
   if(!in_pScene)
      return INVALID_INDEX;

   const UINT32 l_iCount = static_cast<UINT32>(m_Scenes.size());
   for(UINT32 i = 0; i < l_iCount; ++i)
   {
      if(m_Scenes[i] == in_pScene)
         return i;
   }
   return INVALID_INDEX;
}

UINT32 CGDX_Render_Tree::NbScenes()
{
   return (UINT32)m_Scenes.size();
}

CGFX_Scene_Itf* CGDX_Render_Tree::Scene(UINT32 in_Index)
{
   if(in_Index >= m_Scenes.size())
      return NULL;
   return m_Scenes[in_Index];
}

void CGDX_Render_Tree::ClearScenes()
{
   for(vector<CGFX_Scene_Itf*>::iterator l_Scene = m_Scenes.begin(); l_Scene != m_Scenes.end(); ++l_Scene)
      (*l_Scene)->Release();
   m_Scenes.clear();
}

bool CGDX_Render_Tree::Render()
{
   return Render(GDX::RenderTime());
}

bool CGDX_Render_Tree::Render(REAL32 in_Time)
{
   for(vector<CGFX_Scene_Itf*>::iterator l_Scene = m_Scenes.begin(); l_Scene != m_Scenes.end(); ++l_Scene)
      RenderScene(*l_Scene, in_Time);
   return true;
}
