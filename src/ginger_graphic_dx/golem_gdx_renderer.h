#ifndef GOLEM_GDX_RENDERER_H
#define GOLEM_GDX_RENDERER_H

#include <d3d9.h>
#include "includes/GFX/golem_gfx_renderer_itf.h"

struct ID3DXFont;

class CGDX_Renderer_Device : public CGFX_Renderer_Device
{
public:
   CGDX_Renderer_Device();

   bool Release();
   bool Get_Name(GString& out_Name);
   bool Get_GDI_Name(GString& out_GDIName);
   UINT32 Get_Device_Index();

   const D3DCAPS9& Caps() const { return m_Caps; }

private:
   friend class CGDX_Renderer;

   UINT32 m_DeviceIndex;
   D3DADAPTER_IDENTIFIER9 m_Identifier;
   D3DCAPS9 m_Caps;
};

class CGDX_Renderer : public CGFX_Renderer_Itf
{
public:
   bool Startup(GEngineInfo* in_EngineInfo, bool in_SafeMode);
   GEngineInfo& Get_Engine();
   bool Get_Last_Error(GString& out_ErrorString);
   bool Init(CGFX_Renderer_Init_Mode* in_InitMode);
   bool Close();
   bool Release();
   UINT32 Get_Nb_Devices();
   CGFX_Renderer_Device* Get_Device(UINT32 in_DeviceNumber);
   UINT32 Get_Nb_Init_Modes(CGFX_Renderer_Device* in_Device, UINT32 in_ColorBitDepth);
   bool Get_Init_Mode(CGFX_Renderer_Device* in_Device, UINT32 in_ModeNumber,
                      CGFX_Renderer_Init_Mode* out_InitMode, UINT32 in_ColorBitDepth);
   bool Get_Current_Mode(CGFX_Renderer_Init_Mode* out_Mode);
   CGFX_Renderer_Device* Get_Current_Device();
   bool Mode_Supported(CGFX_Renderer_Device* in_Device, CGFX_Renderer_Init_Mode* in_Mode);
   bool In_Full_Screen();
   CGFX_Render_Tree_Itf* RenderTree();
   CGFX_Texture_Manager_Itf* TextureManager();
   CGFX_Obj_Manager* ObjectManager();
   CGFX_Helper_Itf* Helper();
   bool Render();
   REAL32 Get_Nb_Frames();
   REAL32 Get_FPS();
   bool Display_FPS(bool in_Show);
   bool Display_FPS();
   bool CreateScreenShot(const GString& in_sFileName);
   CGFX_Scene_Itf* Create_Scene();
   CGFX_Model_Itf* Create_Model();
   CGFX_Transform_Itf* Create_Transform();
   CGFX_Transform_SRT_Itf* Create_Transform_SRT();
   CGFX_Transform_2D_Itf* Create_Transform_2D();
   GFX::GMaterial* CreateMaterial();
   GFX::GDefaultVertexShader* CreateDefaultVertexShader();
   GFX::GCascadePixelShader* CreateCascadePixelShader();
   GFX::GMesh* CreateMesh();
   GFX::GMeshComplex* CreateMeshComplex();
   CGFX_2D_Multiple_Line_List_Itf* Create_2D_Multiple_Line_List();
   GFX::GWindow* CreateWindow();
   CGFX_Text_2D_Itf* Create_Text_2D();
   CGFX_Viewport_Itf* Create_Viewport();
   CGFX_Console_Itf* Create_Console();
   CGFX_Particle_System_Itf* Create_Particle_System();
   CGFX_Camera_Itf* Create_Camera();
   CGFX_Light_Itf* Create_Light();
   CGFX_Track_Itf* Create_Track();
   CGFX_Action_Itf* Create_Action();
   CGFX_Animation_Static_Itf* Create_Animation_Static();
   CGFX_Animation_Constant_Itf* Create_Animation_Constant();
   CGFX_Animation_Linear_Itf* Create_Animation_Linear();
   CGFX_Animation_Cubic_Itf* Create_Animation_Cubic();
   GFX::GAnimationMultiple* CreateAnimationMultiple();
   CGFX_Mesh_Morpher_Itf* Create_Mesh_Morpher();
   GFX::GOverrideRState* CreateOverrideRState();
   GFX::GOverridePSCascade* CreateOverridePSCascade();
   GFX::GOverrideTSampler* CreateOverrideTSampler();
   GFX::GOverrideTxtrSeqControl* CreateOverrideTxtrSeqControl();
   void ClearFrameBuffer(const GColorRGBReal& in_Color);

private:
   ~CGDX_Renderer();

   bool m_ShowFPS;
   REAL32 m_NbFrames;
   REAL32 m_FPS;
   REAL32 m_AverageFPS;
   REAL32 m_PreviousFrameTime;
   ID3DXFont* m_FPSFont;
};

#endif
