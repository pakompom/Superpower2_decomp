#ifndef GOLEM_GDX_SCENE_H
#define GOLEM_GDX_SCENE_H

#include "includes/GFX/golem_gfx_scene_itf.h"

namespace GDX
{
   struct SShaderParameter;
}

class CGDX_Scene : public CGFX_Scene_Itf
{
public:
   CGDX_Scene();
   ~CGDX_Scene();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(UINT32 in_Index);
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);

   bool Set_Active_Camera(CGFX_Camera_Itf* in_Camera);
   CGFX_Camera_Itf* Get_Active_Camera();
   CGFX_Model_Itf* Get_Root_Model();
   GFX::GMaterial* DefaultMaterial();
   bool DefaultMaterial(GFX::GMaterial* in_Material);
   CGFX_Animation_System_Itf* Get_Animation_System();
   CGFX_Action_Itf* Get_Default_Action();
   CGFX_Color_Parameter& GlobalAmbient();
   CGFX_Color_Parameter& ClearFrameColor();
   void ClearFrameBuffer(bool in_Clear);
   bool ClearFrameBuffer();
   CGFX_Parameter& ClearDepthValue();
   void ClearDepthBuffer(bool in_Clear);
   bool ClearDepthBuffer();

protected:
   void Render(REAL32 in_Time);

private:
   static GDX::SShaderParameter s_Parameters[9];

   CGFX_Camera_Itf* m_Camera;
   CGFX_Model_Itf* m_RootModel;
   GFX::GMaterial* m_DefaultMaterial;
   CGFX_Action_Itf* m_DefaultAction;
   CGFX_Animation_System_Itf* m_AnimationSystem;

   CGFX_Color_Parameter m_GlobalAmbient;
   CGFX_Color_Parameter m_ClearColor;
   CGFX_Parameter m_ClearDepth;
   UINT32 m_ClearFlags;
};

#endif
