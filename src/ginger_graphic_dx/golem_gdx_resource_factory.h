#ifndef GOLEM_GDX_RESOURCE_FACTORY_H
#define GOLEM_GDX_RESOURCE_FACTORY_H

class CGFX_Mesh_Morpher_Itf;

namespace GFX
{
   class GCascadePixelShader;
   class GDefaultVertexShader;
   class GMaterial;
   class GMesh;
   class GMeshComplex;
   class GOverridePSCascade;
   class GOverrideRState;
   class GOverrideTSampler;
   class GOverrideTxtrSeqControl;
}

namespace GDX
{
   GFX::GMaterial* CreateMaterial();
   GFX::GDefaultVertexShader* CreateDefaultVertexShader();
   GFX::GCascadePixelShader* CreateCascadePixelShader();
   GFX::GMesh* CreateMesh();
   GFX::GMeshComplex* CreateMeshComplex();
   CGFX_Mesh_Morpher_Itf* CreateMeshMorpher();
   GFX::GOverrideRState* CreateOverrideRState();
   GFX::GOverridePSCascade* CreateOverridePSCascade();
}

#endif
