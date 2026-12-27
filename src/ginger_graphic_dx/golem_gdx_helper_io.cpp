#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_helper.h"
#include "includes/GFX/golem_gfx_model_3ds.h"
#include "includes/GFX/golem_gfx_renderer_itf.h"

CGFX_Model_Itf* CGFX_Helper::LoadModel3ds(GFile& in_File, const GString& in_sTexturePath,
                                        bool in_CreateNormals, bool in_PerVertexNormal)
{
   GString l_sTexturePath(in_sTexturePath);
   if (l_sTexturePath.back() != L'/' && l_sTexturePath.back() != L'\\')
      l_sTexturePath += "/";

   CGFX_Model_3DS_Loader l_Loader;
   l_Loader.Load_File(in_File);
   CGFX_Model_Itf* l_pRoot = m_pRenderer->Create_Model();
   if (!l_pRoot)
      return NULL;

   vector<GFX::GMaterial*> l_Materials;
   for (UINT32 i = 0; i < l_Loader.Get_Nb_Material(); ++i)
   {
      GFX::GDefaultVertexShader* l_pVS;
      GFX::GCascadePixelShader* l_pPS;
      GFX::GMaterial* l_pMaterial = CreateCompleteMaterial(
         in_CreateNormals ? GFX::VSTYPE_DEF_LIGHT : GFX::VSTYPE_DEF_NO_LIGHT,
         GFX::PSTYPE_DEF_DIFFUSE, &l_pVS, &l_pPS);
      CMaterial_3DS* l_pSourceMaterial = l_Loader.Get_Material(i);
      const GColorRGBReal& l_Ambient = l_pSourceMaterial->m_Ambient;
      l_pVS->Ambient() = l_Ambient;
      const CMaterial_3DS& l_Material = *l_pSourceMaterial;
      l_pVS->Diffuse() = l_Material.m_Diffuse;
      l_pVS->Specular() = l_Material.m_Specular;
      l_pVS->Power() = l_Material.m_Power;
      l_pVS->Emissive().R = l_Material.m_Emissive;
      l_pVS->Emissive().G = l_Material.m_Emissive;
      l_pVS->Emissive().B = l_Material.m_Emissive;
      l_pVS->Emissive().A = 1.0f;

      if (l_Material.m_DiffuseTexture[0])
      {
         GString l_sPath = l_sTexturePath + l_Material.m_DiffuseTexture;
         GFile l_TextureFile;
         if (m_pRenderer->Get_Engine().m_FileManager->File(l_sPath, l_TextureFile))
         {
            CGFX_Texture_Itf* l_pTexture;
            {
               const GString l_sTextureName(l_Material.m_DiffuseTexture);
               l_pTexture = m_pRenderer->TextureManager()->Get_Texture(l_sTextureName);
            }
            l_pPS->Stage(0)->ColorOperation(GFX::OPERATOR_MULTIPLY);
            l_pPS->Stage(0)->ColorArgument1(GFX::ARG_TEXTURE);
            l_pPS->Stage(0)->ColorArgument2(GFX::ARG_DIFFUSE);
            l_pPS->Stage(0)->AlphaOperation(GFX::OPERATOR_MULTIPLY);
            l_pPS->Stage(0)->AlphaArgument1(GFX::ARG_TEXTURE);
            l_pPS->Stage(0)->AlphaArgument2(GFX::ARG_DIFFUSE);
            l_pPS->Stage(0)->Destination(GFX::ARG_DEST_CURRENT);
            l_pPS->Stage(0)->StageSampler(0);
            l_pPS->NbTextureSamplers(1);
            if (!l_pTexture)
            {
               {
                  const GString l_sTextureName(l_Material.m_DiffuseTexture);
                  l_pTexture = m_pRenderer->TextureManager()->Create_Texture(l_TextureFile, false, l_sTextureName);
               }
               l_pPS->TextureSampler(0)->Texture(l_pTexture);
               SAFE_RELEASE(l_pTexture);
            }
            else
               l_pPS->TextureSampler(0)->Texture(l_pTexture);
         }
      }

      l_Materials.push_back(l_pMaterial);
      SAFE_RELEASE(l_pVS);
      SAFE_RELEASE(l_pPS);
   }

   for (UINT32 i = 0; i < l_Loader.Get_Nb_Mesh(); ++i)
   {
      CGFX_Model_Itf* l_pModel = m_pRenderer->Create_Model();
      l_pRoot->Add_Child(l_pModel);
      const CMesh_3DS& l_Mesh = *l_Loader.Get_Mesh(i);
      l_pModel->Name(GString(l_Mesh.m_Name));

      if (l_Mesh.m_VertCount > 0)
      {
         GFX::GMesh* l_pMesh = m_pRenderer->CreateMesh();
         l_pModel->Set_Primitive(l_pMesh);
         l_pMesh->NbFacetGroups(1);
         GFX::GFacetGroup& l_Group = l_pMesh->FacetGroup(0);

         l_pMesh->Shape().NbPositions(l_Mesh.m_VertCount);
         for (UINT32 j = 0; j < l_Mesh.m_VertCount; ++j)
            l_pMesh->Shape().Position(j) = l_Mesh.m_Verts[j];

         if (l_Mesh.m_TexCoordCount > 0)
         {
            l_pMesh->Shape().NbTxtrs(1);
            l_pMesh->Shape().NbUVCoords(0, l_Mesh.m_TexCoordCount);
            for (UINT32 j = 0; j < l_Mesh.m_TexCoordCount; ++j)
               l_pMesh->Shape().UVCoord(0, j) = l_Mesh.m_TexCoords[j];
         }

         Geometry::GFacetList& l_Facets = l_Group.Facets();
         l_Facets.NbIndexes(3 * l_Mesh.m_TriCount);
         for (UINT32 j = 0; j < l_Mesh.m_TriCount; ++j)
         {
            l_Facets.Index(j * 3) = l_Mesh.m_Tris[j].x;
            l_Facets.Index(j * 3 + 1) = l_Mesh.m_Tris[j].z;
            l_Facets.Index(j * 3 + 2) = l_Mesh.m_Tris[j].y;
         }

         if (in_CreateNormals && in_PerVertexNormal)
         {
            l_pMesh->Shape().NbNormals(l_Mesh.m_VertCount);
            for (UINT32 j = 0; j < l_Mesh.m_VertCount; ++j)
            {
               GVector3D<REAL32> l_Normal(0.0f, 0.0f, 0.0f);
               for (UINT32 k = 0; k < l_Mesh.m_TriCount; ++k)
               {
                  if (UINT32(l_Mesh.m_Tris[k].x) == j || UINT32(l_Mesh.m_Tris[k].y) == j ||
                      UINT32(l_Mesh.m_Tris[k].z) == j)
                  {
                     const GVector3D<REAL32> l_First =
                        l_Mesh.m_Verts[l_Mesh.m_Tris[k].x] - l_Mesh.m_Verts[l_Mesh.m_Tris[k].y];
                     const GVector3D<REAL32> l_Second =
                        l_Mesh.m_Verts[l_Mesh.m_Tris[k].z] - l_Mesh.m_Verts[l_Mesh.m_Tris[k].y];
                     GVector3D<REAL32> l_FaceNormal = l_First.CrossProduct(l_Second);
                     l_FaceNormal.Normalize();
                     l_Normal += l_FaceNormal;
                  }
               }
               l_Normal.Normalize();
               l_pMesh->Shape().Normal(j) = l_Normal;
            }
         }

         if (l_Mesh.m_MaterialIndex != INVALID_INDEX)
            l_pModel->Set_Material(l_Materials[l_Mesh.m_MaterialIndex]);

         CGFX_Transform_Itf* l_pTransform = m_pRenderer->Create_Transform();
         GMatrix4x4<REAL32> l_Matrix;
         memset(&l_Matrix, 0, sizeof(l_Matrix));
         l_Matrix(0, 0) = l_Mesh.m_Axis[0].x;
         l_Matrix(0, 1) = l_Mesh.m_Axis[0].y;
         l_Matrix(0, 2) = -l_Mesh.m_Axis[0].z;
         l_Matrix(1, 0) = l_Mesh.m_Axis[1].x;
         l_Matrix(1, 1) = l_Mesh.m_Axis[1].y;
         l_Matrix(1, 2) = -l_Mesh.m_Axis[1].z;
         l_Matrix(2, 0) = l_Mesh.m_Axis[2].x;
         l_Matrix(2, 1) = l_Mesh.m_Axis[2].y;
         l_Matrix(2, 2) = -l_Mesh.m_Axis[2].z;
         l_Matrix(3, 0) = l_Mesh.m_Position.x;
         l_Matrix(3, 1) = l_Mesh.m_Position.y;
         l_Matrix(3, 2) = -l_Mesh.m_Position.z;
         l_Matrix(3, 3) = 1.0f;
         l_pTransform->Set_Matrix(l_Matrix);
         l_pModel->Set_Transform(l_pTransform);
         l_pTransform->Release();
         l_pMesh->Release();
      }
      l_pModel->Release();
   }

   for (vector<GFX::GMaterial*>::iterator it = l_Materials.begin(); it != l_Materials.end(); ++it)
      (*it)->Release();
   return l_pRoot;
}

CGFX_Model_Itf* CGFX_Helper::LoadGolem(GFile& in_File, bool in_CreateStaticKeys,
                                      CGFX_Action_Itf** out_Action)
{
   CGFX_Model_Itf* l_pModel = m_pRenderer->Create_Model();
   if (!l_pModel)
      return NULL;

   CGFX_Action_Itf* l_pAction = m_pRenderer->Create_Action();
   if (!l_pAction)
      return NULL;

   if (!m_GolemImporter.LoadGolemFile(in_File, l_pModel, l_pAction, true, in_CreateStaticKeys))
   {
      l_pAction->Release();
      l_pModel->Release();
      return NULL;
   }

   *out_Action = l_pAction;
   return l_pModel;
}

CGFX_Model_Itf* CGFX_Helper::LoadModelGolem(GFile& in_File)
{
   CGFX_Model_Itf* l_pModel = m_pRenderer->Create_Model();
   if (!l_pModel)
      return NULL;

   if (!m_GolemImporter.LoadGolemFile(in_File, l_pModel, NULL, true, false))
   {
      l_pModel->Release();
      return NULL;
   }
   return l_pModel;
}

CGFX_Action_Itf* CGFX_Helper::LoadActionGolem(GFile& in_File, CGFX_Model_Itf* in_Root,
                                              bool in_CreateStaticKeys)
{
   CGFX_Action_Itf* l_pAction = m_pRenderer->Create_Action();
   if (!l_pAction)
      return NULL;

   if (!m_GolemImporter.LoadGolemFile(in_File, in_Root, l_pAction, false, in_CreateStaticKeys))
   {
      l_pAction->Release();
      return NULL;
   }
   return l_pAction;
}

CGFX_Scene_Itf* CGFX_Helper::LoadGFXScene(GFile& in_File)
{
   return m_GFXImporter.LoadGFXScene(in_File);
}

CGFX_Model_Itf* CGFX_Helper::LoadGFXModel(GFile& in_File)
{
   return m_GFXImporter.LoadGFXModel(in_File);
}

CGFX_Texture_Itf* CGFX_Helper::LoadTexture(const GString& in_sTxtrFileName, bool in_bPartial)
{
   GFile l_File;
   if (m_pRenderer->Get_Engine().m_FileManager->File(in_sTxtrFileName, l_File))
   {
      CGFX_Texture_Itf* l_pTexture = m_pRenderer->TextureManager()->Create_Texture(l_File, in_bPartial, in_sTxtrFileName);
      if (l_pTexture)
         return l_pTexture;
      m_pRenderer->Get_Engine().m_Logger->Log(MSGTYPE_MSG, L"Unable to load texture : " + in_sTxtrFileName);
   }

   CGFX_Texture_Itf* l_pTexture = m_pRenderer->TextureManager()->CreateTexture(PIXELFMT_A8R8G8B8, 1, 1, false, L"BgndEarth::Empty");
   if (!l_pTexture)
      m_pRenderer->Get_Engine().m_Logger->Log(MSGTYPE_MSG, L"Unable to create/load empty texture");
   else if (l_pTexture->Ref_Count() == 2)
   {
      const UINT8 l_Pixel[] = {255, 0, 255, 255};
      GImage2D* l_pImage = GImage2D::AllocObject();
      l_pImage->AttachPixelBuffer(GVector2D<UINT32>(1, 1), PIXELFMT_A8R8G8B8, 1, l_Pixel);
      l_pTexture->SetImage(*l_pImage);
      GImage2D::FreeObject(l_pImage);
   }
   return l_pTexture;
}

GFX::GTextureSequence* CGFX_Helper::LoadTextureSequence(const GString& in_sTxtrFileName, bool in_bPartial)
{
   GFile l_File;
   if (m_pRenderer->Get_Engine().m_FileManager->File(in_sTxtrFileName, l_File))
   {
      GFX::GTextureSequence* l_pSequence = m_pRenderer->TextureManager()->CreateTextureSequence(l_File, in_bPartial);
      if (l_pSequence)
         return l_pSequence;
      m_pRenderer->Get_Engine().m_Logger->Log(MSGTYPE_MSG, L"Unable to load texture : " + in_sTxtrFileName);
   }
   return NULL;
}
