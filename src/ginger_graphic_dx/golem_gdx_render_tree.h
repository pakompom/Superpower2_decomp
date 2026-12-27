#ifndef GOLEM_GDX_RENDER_TREE_H
#define GOLEM_GDX_RENDER_TREE_H

#include "includes/GFX/golem_gfx_render_tree_itf.h"

class CGDX_Render_Tree : public CGFX_Render_Tree_Itf
{
public:
   CGDX_Render_Tree();
   ~CGDX_Render_Tree();

   UINT32 AddScene(CGFX_Scene_Itf* in_pScene);
   UINT32 InsertScene(CGFX_Scene_Itf* in_pScene, UINT32 in_Index);
   bool RemoveScene(CGFX_Scene_Itf* in_pScene);
   bool RemoveSceneAt(UINT32 in_Index);
   UINT32 SceneIndex(CGFX_Scene_Itf* in_pScene);
   UINT32 NbScenes();
   CGFX_Scene_Itf* Scene(UINT32 in_Index);
   void ClearScenes();

   bool Render();
   bool Render(REAL32 in_Time);

private:
   vector<CGFX_Scene_Itf*> m_Scenes;
};

#endif
