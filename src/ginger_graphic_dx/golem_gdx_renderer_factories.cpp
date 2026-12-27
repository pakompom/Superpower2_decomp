#include "golem_pch.hpp"

#include "golem_gdx_renderer.h"
#include "includes/GFX/golem_gfx_implement_animation_multiple.h"
#include "golem_gdx_animation.h"
#include "golem_gdx_display_factory.h"
#include "golem_gdx_particle_system.h"
#include "golem_gdx_resource_factory.h"
#include "golem_gdx_scene_factory.h"
#include "golem_gdx_track.h"

CGFX_Scene_Itf* CGDX_Renderer::Create_Scene()
{
   return GDX::CreateScene();
}

CGFX_Model_Itf* CGDX_Renderer::Create_Model()
{
   return GDX::CreateModel();
}

CGFX_Transform_Itf* CGDX_Renderer::Create_Transform()
{
   return GDX::CreateTransform();
}

CGFX_Transform_SRT_Itf* CGDX_Renderer::Create_Transform_SRT()
{
   return GDX::CreateTransformSRT();
}

CGFX_Transform_2D_Itf* CGDX_Renderer::Create_Transform_2D()
{
   return GDX::CreateTransform2D();
}

GFX::GMaterial* CGDX_Renderer::CreateMaterial()
{
   return GDX::CreateMaterial();
}

GFX::GDefaultVertexShader* CGDX_Renderer::CreateDefaultVertexShader()
{
   return GDX::CreateDefaultVertexShader();
}

GFX::GCascadePixelShader* CGDX_Renderer::CreateCascadePixelShader()
{
   return GDX::CreateCascadePixelShader();
}

GFX::GMesh* CGDX_Renderer::CreateMesh()
{
   return GDX::CreateMesh();
}

GFX::GMeshComplex* CGDX_Renderer::CreateMeshComplex()
{
   return GDX::CreateMeshComplex();
}

GFX::GWindow* CGDX_Renderer::CreateWindow()
{
   return GDX::CreateWindow();
}

CGFX_Text_2D_Itf* CGDX_Renderer::Create_Text_2D()
{
   return GDX::CreateText2D();
}

CGFX_Console_Itf* CGDX_Renderer::Create_Console()
{
   return GDX::CreateConsole();
}

CGFX_Particle_System_Itf* CGDX_Renderer::Create_Particle_System()
{
   return GDX::CreateParticleSystem();
}

CGFX_Camera_Itf* CGDX_Renderer::Create_Camera()
{
   return GDX::CreateCamera();
}

CGFX_Light_Itf* CGDX_Renderer::Create_Light()
{
   return GDX::CreateLight();
}

CGFX_Track_Itf* CGDX_Renderer::Create_Track()
{
   return new CGDX_Track;
}

CGFX_Action_Itf* CGDX_Renderer::Create_Action()
{
   return new CGDX_Action;
}

CGFX_Animation_Static_Itf* CGDX_Renderer::Create_Animation_Static()
{
   return new CGDX_Animation_Static;
}

CGFX_Animation_Constant_Itf* CGDX_Renderer::Create_Animation_Constant()
{
   return new CGDX_Animation_Constant;
}

CGFX_Animation_Linear_Itf* CGDX_Renderer::Create_Animation_Linear()
{
   return new CGDX_Animation_Linear;
}

CGFX_Animation_Cubic_Itf* CGDX_Renderer::Create_Animation_Cubic()
{
   return new CGDX_Animation_Cubic;
}

GFX::GAnimationMultiple* CGDX_Renderer::CreateAnimationMultiple()
{
   return new GFX::Implement::GAnimationMultiple;
}

CGFX_Mesh_Morpher_Itf* CGDX_Renderer::Create_Mesh_Morpher()
{
   return GDX::CreateMeshMorpher();
}

GFX::GOverrideRState* CGDX_Renderer::CreateOverrideRState()
{
   return GDX::CreateOverrideRState();
}

GFX::GOverridePSCascade* CGDX_Renderer::CreateOverridePSCascade()
{
   return GDX::CreateOverridePSCascade();
}
