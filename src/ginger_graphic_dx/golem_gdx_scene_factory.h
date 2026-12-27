#ifndef GOLEM_GDX_SCENE_FACTORY_H
#define GOLEM_GDX_SCENE_FACTORY_H

class CGFX_Camera_Itf;
class CGFX_Light_Itf;
class CGFX_Model_Itf;
class CGFX_Scene_Itf;
class CGFX_Transform_Itf;
class CGFX_Transform_2D_Itf;
class CGFX_Transform_SRT_Itf;

namespace GDX
{
   CGFX_Camera_Itf* CreateCamera();
   CGFX_Light_Itf* CreateLight();
   CGFX_Model_Itf* CreateModel();
   CGFX_Scene_Itf* CreateScene();
   CGFX_Transform_Itf* CreateTransform();
   CGFX_Transform_2D_Itf* CreateTransform2D();
   CGFX_Transform_SRT_Itf* CreateTransformSRT();
}

#endif
