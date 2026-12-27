#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_implement_node_importer.h"
#include "includes/GFX/golem_gfx_node_desc.h"
#include "includes/GFX/golem_gfx_renderer_itf.h"

namespace GFX
{
namespace Implement
{
using namespace GFXImport;

namespace
{
   const char* ReadText(const GNode& in_Node, UINT32 in_iParameter)
   {
      return static_cast<const char*>(in_Node.Parameter(in_iParameter).Pointer());
   }
}

GNodeImportDesc::GNodeImportDesc()
   : m_pImportFunction(NULL), m_eID(ENodeID::Unknown)
{
}

GNodeImportDesc::GNodeImportDesc(const GNodeImportDesc& in_Desc)
   : m_pImportFunction(in_Desc.m_pImportFunction), m_eID(in_Desc.m_eID)
{
}

GNodeImportDesc::GNodeImportDesc(ImportFunction in_pFunc, ENodeID::Enum in_eID)
   : m_pImportFunction(in_pFunc), m_eID(in_eID)
{
}

GNodeImporter::GNodeImporter(CGFX_Renderer_Itf* in_pRenderer)
{
   m_pRenderer = in_pRenderer;
   m_TreeReader.Attach(this, GNodeTreeReader::c_iHeaderRead);

   m_GFXLoadFunctionMap["GL_Info"] = GNodeImportDesc(NULL, ENodeID::GLInfo);
   m_GFXLoadFunctionMap["GL_Material_Library"] = GNodeImportDesc(NULL, ENodeID::GLMaterialLibrary);
   m_GFXLoadFunctionMap["GL_Material"] = GNodeImportDesc(ImportMaterial, ENodeID::GLMaterial);
   m_GFXLoadFunctionMap["GL_Texture_2D"] = GNodeImportDesc(ImportTexture2D, ENodeID::GLTexture2D);
   m_GFXLoadFunctionMap["GL_Scene"] = GNodeImportDesc(NULL, ENodeID::GLScene);
   m_GFXLoadFunctionMap["GL_Model"] = GNodeImportDesc(ImportModel, ENodeID::GLModel);
   m_GFXLoadFunctionMap["GL_Transform"] = GNodeImportDesc(ImportTransform, ENodeID::GLTransform);
   m_GFXLoadFunctionMap["GL_Primitive"] = GNodeImportDesc(ImportPrimitive, ENodeID::GLPrimitive);
   m_GFXLoadFunctionMap["GL_Mesh"] = GNodeImportDesc(ImportMesh, ENodeID::GLMesh);
   m_GFXLoadFunctionMap["GL_Shape"] = GNodeImportDesc(ImportShape, ENodeID::GLShape);
   m_GFXLoadFunctionMap["GL_Shape_Element"] = GNodeImportDesc(ImportShapeElement, ENodeID::GLShapeElement);
   m_GFXLoadFunctionMap["GL_Facet_Group"] = GNodeImportDesc(ImportFacetGroup, ENodeID::GLFacetGroup);
   m_GFXLoadFunctionMap["GL_Animation"] = GNodeImportDesc(ImportAnimation, ENodeID::GLAnimation);

   m_GFXParamMap[c_pParamNames[EParamID::TranslationX]] = PARAM_TRANSLATION_X;
   m_GFXParamMap[c_pParamNames[EParamID::TranslationY]] = PARAM_TRANSLATION_Y;
   m_GFXParamMap[c_pParamNames[EParamID::TranslationZ]] = PARAM_TRANSLATION_Z;
   m_GFXParamMap[c_pParamNames[EParamID::RotationX]] = PARAM_ROTATION_X;
   m_GFXParamMap[c_pParamNames[EParamID::RotationY]] = PARAM_ROTATION_Y;
   m_GFXParamMap[c_pParamNames[EParamID::RotationZ]] = PARAM_ROTATION_Z;
   m_GFXParamMap[c_pParamNames[EParamID::ScaleX]] = PARAM_SCALE_X;
   m_GFXParamMap[c_pParamNames[EParamID::ScaleY]] = PARAM_SCALE_Y;
   m_GFXParamMap[c_pParamNames[EParamID::ScaleZ]] = PARAM_SCALE_Z;
   m_GFXParamMap[c_pParamNames[EParamID::Visibility]] = PARAM_VISIBILITY;
   m_GFXParamMap[c_pParamNames[EParamID::SceneAmbientR]] = PARAM_GLOBAL_AMBIENT_R;
   m_GFXParamMap[c_pParamNames[EParamID::SceneAmbientG]] = PARAM_GLOBAL_AMBIENT_G;
   m_GFXParamMap[c_pParamNames[EParamID::SceneAmbientB]] = PARAM_GLOBAL_AMBIENT_B;
   m_GFXParamMap[c_pParamNames[EParamID::SceneAmbientA]] = PARAM_GLOBAL_AMBIENT_A;
   m_GFXParamMap[c_pParamNames[EParamID::ClearR]] = PARAM_COLOR_R;
   m_GFXParamMap[c_pParamNames[EParamID::ClearG]] = PARAM_COLOR_G;
   m_GFXParamMap[c_pParamNames[EParamID::ClearB]] = PARAM_COLOR_B;
   m_GFXParamMap[c_pParamNames[EParamID::ClearA]] = PARAM_COLOR_A;
   m_GFXParamMap[c_pParamNames[EParamID::Depth]] = PARAM_NONE;
   m_GFXParamMap[c_pParamNames[EParamID::AmbientR]] = PARAM_AMBIENT_R;
   m_GFXParamMap[c_pParamNames[EParamID::AmbientG]] = PARAM_AMBIENT_G;
   m_GFXParamMap[c_pParamNames[EParamID::AmbientB]] = PARAM_AMBIENT_B;
   m_GFXParamMap[c_pParamNames[EParamID::DiffuseR]] = PARAM_DIFFUSE_R;
   m_GFXParamMap[c_pParamNames[EParamID::DiffuseG]] = PARAM_DIFFUSE_G;
   m_GFXParamMap[c_pParamNames[EParamID::DiffuseB]] = PARAM_DIFFUSE_B;
   m_GFXParamMap[c_pParamNames[EParamID::EmissiveR]] = PARAM_EMISSIVE_R;
   m_GFXParamMap[c_pParamNames[EParamID::EmissiveG]] = PARAM_EMISSIVE_G;
   m_GFXParamMap[c_pParamNames[EParamID::EmissiveB]] = PARAM_EMISSIVE_B;
   m_GFXParamMap[c_pParamNames[EParamID::SpecularR]] = PARAM_SPECULAR_R;
   m_GFXParamMap[c_pParamNames[EParamID::SpecularG]] = PARAM_SPECULAR_G;
   m_GFXParamMap[c_pParamNames[EParamID::SpecularB]] = PARAM_SPECULAR_B;
   m_GFXParamMap[c_pParamNames[EParamID::SpecularPower]] = PARAM_SPECULAR_POWER;
   m_GFXParamMap[c_pParamNames[EParamID::OffsetX]] = PARAM_POSITION_X;
   m_GFXParamMap[c_pParamNames[EParamID::OffsetY]] = PARAM_POSITION_Y;
   m_GFXParamMap[c_pParamNames[EParamID::TilingX]] = PARAM_SIZE_X;
   m_GFXParamMap[c_pParamNames[EParamID::TilingY]] = PARAM_SIZE_Y;
}

void GNodeImporter::OnSubjectChange(DesignPattern::GSubject& in_Subject,
                                     const DesignPattern::GSubjectNotification& in_Notification,
                                     void*)
{
   if (&in_Subject != &m_TreeReader || in_Notification != GNodeTreeReader::c_iHeaderRead)
      return;
   if (!m_TreeReader.FileHeader().IsTypeEqual("GFXF"))
      return;

   m_bVersionIsValid = true;
   if (static_cast<char>(m_TreeReader.FileHeader().Version() >> 8) >= '1')
   {
      m_TreeReader.RegisterNodeType(c_GLInfoDesc);
      m_TreeReader.RegisterNodeType(c_GLSceneDesc);
      m_TreeReader.RegisterNodeType(c_GLMaterialLibraryDesc);
      m_TreeReader.RegisterNodeType(c_GLMaterialDesc);
      m_TreeReader.RegisterNodeType(c_GLTexture2DDesc);
      m_TreeReader.RegisterNodeType(c_GLModelDesc);
      m_TreeReader.RegisterNodeType(c_GLTransformDesc);
      m_TreeReader.RegisterNodeType(c_GLPrimitiveDesc);
      m_TreeReader.RegisterNodeType(c_GLMeshDesc);
      m_TreeReader.RegisterNodeType(c_GLShapeDesc);
      m_TreeReader.RegisterNodeType(c_GLShapeElementDesc);
      m_TreeReader.RegisterNodeType(c_GLFacetGroupDesc);
      m_TreeReader.RegisterNodeType(c_GLAnimationDesc);
   }
}

CGFX_Scene_Itf* GNodeImporter::LoadGFXScene(GFile& in_File, CGFX_Action_Itf** out_pAction)
{
   CGFX_Scene_Itf* l_pScene = m_pRenderer->Create_Scene();
   if (!LoadGFX(in_File, l_pScene, NULL, out_pAction))
   {
      SAFE_RELEASE(l_pScene);
      return NULL;
   }
   return l_pScene;
}

CGFX_Model_Itf* GNodeImporter::LoadGFXModel(GFile& in_File)
{
   CGFX_Model_Itf* l_pModel = m_pRenderer->Create_Model();
   if (!LoadGFX(in_File, NULL, l_pModel, NULL))
   {
      SAFE_RELEASE(l_pModel);
      return NULL;
   }
   return l_pModel;
}

bool GNodeImporter::LoadGFX(GFile& in_File, CGFX_Scene_Itf* in_pScene, CGFX_Model_Itf* in_pRoot,
                             CGFX_Action_Itf**)
{
   if (!in_pScene && !in_pRoot)
      return false;

   m_TreeReader.UnregisterAllNodeTypes();
   m_bVersionIsValid = false;
   GTree<GNode> l_Tree;
   if (!m_TreeReader.CreateNodeTree(in_File, l_Tree) || !m_bVersionIsValid)
      return false;

   GTreeNode<GNode>* l_pRoot = l_Tree.Root();
   GGlobalData l_Global;
   memset(&l_Global, 0, sizeof(l_Global));
   l_Global.m_pRenderer = m_pRenderer;
   l_Global.m_pScene = in_pScene;
   l_Global.m_pRootModel = in_pScene ? in_pScene->Get_Root_Model() : in_pRoot;
   l_Global.m_bCreateHierarchy = true;
   l_Global.m_bCreateStatic = false;
   l_Global.m_sImportDirectory = in_File.Name();
   l_Global.m_pGFXParamMap = &m_GFXParamMap;
   if (in_pScene)
      l_Global.m_pAction = in_pScene->Get_Default_Action();
   INT32 l_iSeparator = static_cast<INT32>(l_Global.m_sImportDirectory.length()) - 1;
   while (l_iSeparator >= 0)
   {
      const wchar_t l_cPath = l_Global.m_sImportDirectory[l_iSeparator];
      if (l_cPath == L'\\' || l_cPath == L'/')
      {
         l_Global.m_sImportDirectory = l_Global.m_sImportDirectory.substr(0, l_iSeparator + 1);
         break;
      }
      --l_iSeparator;
   }
   if (l_iSeparator < 0)
      l_Global.m_sImportDirectory = GString();

   GContext l_Context = {};
   l_Context.m_pGFXNode = l_pRoot;
   l_Context.m_eID = ENodeID::Root;
   l_Context.m_pGlobalData = &l_Global;
   if (!ImportInfo(&l_Context))
      return false;

   ImportMaterialLibrarySize(&l_Context);
   if (l_Global.m_bCreateHierarchy)
      ImportMaterialLibrary(&l_Context);
   if (!ImportScene(&l_Context))
      return false;
   if (!l_Global.m_bCreateHierarchy)
      ImportMaterialLibrary(&l_Context);

   if (l_Global.m_pAction)
   {
      for (UINT32 i = 0; i < l_Global.m_pAction->Get_Nb_Animations(); ++i)
         l_Global.m_pAction->Get_Animation(i)->Setup();
      l_Global.m_pAction->Length((l_Global.m_fLastFrame - l_Global.m_fFirstFrame) / l_Global.m_fFrameRate);
   }
   if (l_Global.m_bCreateHierarchy)
      for (UINT32 i = 0; i < l_Global.m_vMaterialLib.size(); ++i)
         SAFE_RELEASE(l_Global.m_vMaterialLib[i]);
   return true;
}

bool GNodeImporter::LoadFile(GContext* in_pContext, const GString& in_sFileName, GFile& out_File)
{
   const wchar_t l_cFirst = in_sFileName[0];
   if (l_cFirst == L'\\' || l_cFirst == L'/')
      return in_pContext->m_pGlobalData->m_pRenderer->Get_Engine().m_FileManager->File(in_sFileName, out_File);
   return in_pContext->m_pGlobalData->m_pRenderer->Get_Engine().m_FileManager->File(
      in_pContext->m_pGlobalData->m_sImportDirectory + in_sFileName, out_File);
}

GTreeNode<GNode>* GNodeImporter::FindGFXNode(GTreeNode<GNode>* in_pRoot, const GString& in_sNodeName,
                                             bool in_bRecurse)
{
   for (UINT32 i = 0; i < in_pRoot->NbChilds(); ++i)
   {
      GTreeNode<GNode>* l_pNode = in_pRoot->Child(i);
      if (in_pRoot->Child(i)->Data().Name() == in_sNodeName)
         return l_pNode;
      if (in_bRecurse)
      {
         GTreeNode<GNode>* l_pFound = FindGFXNode(l_pNode, in_sNodeName, true);
         if (l_pFound)
            return l_pFound;
      }
   }
   return NULL;
}

bool GNodeImporter::ImportGFXNodeRecursively(GContext* in_pContext)
{
   const INT32 l_iChildCount = static_cast<INT32>(in_pContext->m_pGFXNode->NbChilds());
   for (INT32 i = 0; i < l_iChildCount; ++i)
   {
      GTreeNode<GNode>* l_pChild = in_pContext->m_pGFXNode->Child(i);
      GContext l_Context = *in_pContext;
      l_Context.m_pGFXNode = l_pChild;
      l_Context.m_eParentID = l_Context.m_eID;
      const ImportMap::const_iterator l_Entry = m_GFXLoadFunctionMap.find(l_Context.m_pGFXNode->Data().Name());
      if (l_Entry != m_GFXLoadFunctionMap.end())
      {
         l_Context.m_eID = l_Entry->second.m_eID;
         if (l_Entry->second.m_pImportFunction && l_Entry->second.m_pImportFunction(&l_Context))
            ImportGFXNodeRecursively(&l_Context);
      }
   }
   return true;
}

bool GNodeImporter::ImportInfo(GContext* in_pContext)
{
   const GTreeNode<GNode>* l_pInfo;
   {
      const GString l_sInfo("GL_Info");
      l_pInfo = FindGFXNode(in_pContext->m_pGFXNode, l_sInfo, false);
   }
   if (!l_pInfo)
      return false;

   in_pContext->m_pGlobalData->m_fFirstFrame = l_pInfo->Data().Parameter(3).Real32Value();
   in_pContext->m_pGlobalData->m_fLastFrame = l_pInfo->Data().Parameter(4).Real32Value();
   in_pContext->m_pGlobalData->m_fFrameRate = l_pInfo->Data().Parameter(2).Real32Value();
   return true;
}

void GNodeImporter::ImportMaterialLibrarySize(GContext* in_pContext)
{
   const GTreeNode<GNode>* l_pLibrary;
   {
      const GString l_sLibrary("GL_Material_Library");
      l_pLibrary = FindGFXNode(in_pContext->m_pGFXNode, l_sLibrary, false);
   }
   UINT32 l_iCount = 0;
   if (l_pLibrary)
      for (UINT32 i = 0; i < l_pLibrary->NbChilds(); ++i)
         if (l_pLibrary->Child(i)->Data().Name() == "GL_Material")
            ++l_iCount;
   in_pContext->m_pGlobalData->m_vMaterialLib.resize(l_iCount, NULL);
}

void GNodeImporter::ImportMaterialLibrary(GContext* in_pContext)
{
   GContext l_Context;
   GTreeNode<GNode>* l_pLibrary;
   {
      const GString l_sLibrary("GL_Material_Library");
      l_pLibrary = FindGFXNode(in_pContext->m_pGFXNode, l_sLibrary, false);
   }
   if (l_pLibrary)
   {
      l_Context = *in_pContext;
      l_Context.m_eParentID = l_Context.m_eID;
      l_Context.m_pGFXNode = l_pLibrary;
      l_Context.m_eID = ENodeID::GLMaterialLibrary;
      ImportGFXNodeRecursively(&l_Context);
   }
}

bool GNodeImporter::ImportScene(GContext* in_pContext)
{
   GTreeNode<GNode>* l_pScene = FindGFXNode(in_pContext->m_pGFXNode, "GL_Scene", false);
   if (!l_pScene)
      return false;

   if (in_pContext->m_pGlobalData->m_pScene)
   {
      if (in_pContext->m_pGlobalData->m_bCreateHierarchy)
      {
         const UINT32 l_iMaterial = l_pScene->Data().Parameter(0).UInt32Value();
         if (l_iMaterial < in_pContext->m_pGlobalData->m_vMaterialLib.size())
            in_pContext->m_pGlobalData->m_pScene->DefaultMaterial(in_pContext->m_pGlobalData->m_vMaterialLib[l_iMaterial]);
         else
            in_pContext->m_pGlobalData->m_pScene->DefaultMaterial(NULL);
      }
      in_pContext->m_pGlobalData->m_pScene->GlobalAmbient().R = l_pScene->Data().Parameter(2).PReal32Value()[0];
      in_pContext->m_pGlobalData->m_pScene->GlobalAmbient().G = l_pScene->Data().Parameter(2).PReal32Value()[1];
      in_pContext->m_pGlobalData->m_pScene->GlobalAmbient().B = l_pScene->Data().Parameter(2).PReal32Value()[2];
      in_pContext->m_pGlobalData->m_pScene->GlobalAmbient().A = l_pScene->Data().Parameter(2).PReal32Value()[3];
      const bool l_bClearFrame = l_pScene->Data().Parameter(3).UInt32Value() != 0;
      in_pContext->m_pGlobalData->m_pScene->ClearFrameBuffer(l_bClearFrame);
      in_pContext->m_pGlobalData->m_pScene->ClearFrameColor().R = l_pScene->Data().Parameter(4).PReal32Value()[0];
      in_pContext->m_pGlobalData->m_pScene->ClearFrameColor().G = l_pScene->Data().Parameter(4).PReal32Value()[1];
      in_pContext->m_pGlobalData->m_pScene->ClearFrameColor().B = l_pScene->Data().Parameter(4).PReal32Value()[2];
      in_pContext->m_pGlobalData->m_pScene->ClearFrameColor().A = l_pScene->Data().Parameter(4).PReal32Value()[3];
      const bool l_bClearDepth = l_pScene->Data().Parameter(5).UInt32Value() != 0;
      in_pContext->m_pGlobalData->m_pScene->ClearDepthBuffer(l_bClearDepth);
      in_pContext->m_pGlobalData->m_pScene->ClearDepthValue() = l_pScene->Data().Parameter(6).Real32Value();
   }
   GContext l_Context = *in_pContext;
   l_Context.m_eParentID = l_Context.m_eID;
   l_Context.m_pGFXNode = l_pScene;
   l_Context.m_eID = ENodeID::GLScene;
   ImportGFXNodeRecursively(&l_Context);
   return true;
}

bool GNodeImporter::ImportMaterial(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::GLMaterialLibrary)
      return false;

   const GNode& l_Node = in_pContext->m_pGFXNode->Data();
   const UINT32 l_iID = l_Node.Parameter(1).UInt32Value();
   GGlobalData& l_Global = *in_pContext->m_pGlobalData;
   if (l_iID >= l_Global.m_vMaterialLib.size())
      return false;
   GMaterial* l_pMaterial;
   if (l_Global.m_bCreateHierarchy)
   {
      l_pMaterial = l_Global.m_pRenderer->Helper()->CreateCompleteMaterial(VSTYPE_DEF_LIGHT, PSTYPE_DEF_DIFFUSE);
      l_pMaterial->Name(ReadText(l_Node, 0));
      in_pContext->m_pGlobalData->m_vMaterialLib[l_iID] = l_pMaterial;
      GDefaultVertexShader* l_pVS = static_cast<GDefaultVertexShader*>(l_pMaterial->VertexShader(0));
      l_pVS->Ambient().R = l_Node.Parameter(2).PReal32Value()[0];
      l_pVS->Ambient().G = l_Node.Parameter(2).PReal32Value()[1];
      l_pVS->Ambient().B = l_Node.Parameter(2).PReal32Value()[2];
      l_pVS->Ambient().A = 0.0f;
      l_pVS->Diffuse().R = l_Node.Parameter(3).PReal32Value()[0];
      l_pVS->Diffuse().G = l_Node.Parameter(3).PReal32Value()[1];
      l_pVS->Diffuse().B = l_Node.Parameter(3).PReal32Value()[2];
      l_pVS->Diffuse().A = 1.0f;
      l_pVS->Emissive().R = l_Node.Parameter(4).PReal32Value()[0];
      l_pVS->Emissive().G = l_Node.Parameter(4).PReal32Value()[1];
      l_pVS->Emissive().B = l_Node.Parameter(4).PReal32Value()[2];
      l_pVS->Emissive().A = 0.0f;
      l_pVS->Specular().R = l_Node.Parameter(5).PReal32Value()[0];
      l_pVS->Specular().G = l_Node.Parameter(5).PReal32Value()[1];
      l_pVS->Specular().B = l_Node.Parameter(5).PReal32Value()[2];
      l_pVS->Specular().A = 0.0f;
      const REAL32 l_fPower = l_Node.Parameter(6).Real32Value();
      if (static_cast<GColorRGBReal>(l_pVS->Specular()) != GColorRGBReal(0.0f))
         EnableSpecular(l_pMaterial);
      l_pVS->Power() = l_fPower;
   }
   else
   {
      if (l_iID >= in_pContext->m_pGlobalData->m_vMaterialLib.size())
         return false;
      l_pMaterial = in_pContext->m_pGlobalData->m_vMaterialLib[l_iID];
   }
   if (!l_pMaterial)
      return false;
   in_pContext->m_pParamConnection = l_pMaterial;
   return true;
}

void GNodeImporter::EnableSpecular(CGFX_Animated_Obj_Itf* in_pObj)
{
   if (in_pObj && in_pObj->Type() == TYPE_MATERIAL)
   {
      GMaterial* l_pMaterial = static_cast<GMaterial*>(in_pObj);
      static_cast<GDefaultVertexShader*>(l_pMaterial->VertexShader(0))->SpecularEnable() = 1.0f;
   }
}

EAddressingMode GNodeImporter::StringToAddressMode(const GString& in_sText)
{
   EAddressingMode l_Mode = ADDRESS_CLAMP;
   if (in_sText == "WRAP") l_Mode = ADDRESS_WRAP;
   else if (in_sText == "MIRROR") l_Mode = ADDRESS_MIRROR;
   else if (in_sText == "BORDER") l_Mode = ADDRESS_BORDER;
   else if (in_sText == "MIRROR_ONCE") l_Mode = ADDRESS_MIRRORONCE;
   return l_Mode;
}

CGFX_Transform_2D_Itf* GNodeImporter::CreateTextureTransform(GContext* in_pContext)
{
   if (in_pContext->m_pParamConnection->Type() != TYPE_MATERIAL)
      return NULL;

   GMaterial* l_pMaterial = static_cast<GMaterial*>(in_pContext->m_pParamConnection);
   GCascadePixelShader* l_pPS = static_cast<GCascadePixelShader*>(l_pMaterial->PixelShader(0));
   CGFX_Transform_2D_Itf* l_pTransform = static_cast<CGFX_Transform_2D_Itf*>(l_pPS->Stage(0)->Transform());
   if (!l_pTransform)
   {
      l_pTransform = in_pContext->m_pGlobalData->m_pRenderer->Create_Transform_2D();
      l_pPS->Stage(0)->Transform(l_pTransform);
      l_pTransform->Size().X = 1.0f;
      l_pTransform->Size().Y = 1.0f;
      l_pTransform->Position().X = 0.0f;
      l_pTransform->Position().Y = 0.0f;
      l_pTransform->Release();
   }
   return l_pTransform;
}

bool GNodeImporter::ImportTexture2D(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::GLMaterial)
      return false;
   CGFX_Animated_Obj_Itf* l_pObject = in_pContext->m_pParamConnection;
   if (!l_pObject)
      return false;
   if (l_pObject->Type() != TYPE_MATERIAL)
      return false;
   if (in_pContext->m_iFlags & GContext::c_iTxtr2D)
      return false;

   const GNode& l_Node = in_pContext->m_pGFXNode->Data();
   GFile l_File;
   if (!LoadFile(in_pContext, ReadText(l_Node, 0), l_File))
      return false;
   CGFX_Texture_Itf* l_pTexture =
      in_pContext->m_pGlobalData->m_pRenderer->TextureManager()->Create_Texture(
         l_File, false, ReadText(l_Node, 0));
   if (!l_pTexture)
      return false;

   GMaterial* l_pMaterial = static_cast<GMaterial*>(l_pObject);
   GDefaultVertexShader* l_pVS = static_cast<GDefaultVertexShader*>(l_pMaterial->VertexShader(0));
   GCascadePixelShader* l_pPS = static_cast<GCascadePixelShader*>(l_pMaterial->PixelShader(0));
   GCascadeStage* l_pStage = l_pPS->Stage(0);
   l_pStage->ColorOperation(OPERATOR_MULTIPLY);
   l_pStage->ColorArgument1(ARG_TEXTURE);
   l_pStage->ColorArgument2(ARG_DIFFUSE);
   l_pStage->AlphaOperation(OPERATOR_SELECT_ARG_1);
   l_pStage->AlphaArgument1(ARG_TEXTURE);
   l_pStage->Destination(ARG_DEST_CURRENT);
   l_pStage->StageSampler(0);
   l_pStage->TextureCoordIndex(0);
   l_pVS->Ambient() = GColorRGBReal(1.0f, 1.0f, 1.0f, 1.0f);
   l_pVS->Diffuse() = GColorRGBReal(1.0f, 1.0f, 1.0f, 1.0f);
   l_pVS->Emissive() = GColorRGBReal(0.0f, 0.0f, 0.0f, 1.0f);
   l_pPS->NbTextureSamplers(1);
   GTextureSampler* l_pSampler = l_pPS->TextureSampler(0);
   l_pSampler->Texture(l_pTexture);
   l_pSampler->AddressingModeU(StringToAddressMode(ReadText(l_Node, 1)));
   l_pSampler->AddressingModeV(StringToAddressMode(ReadText(l_Node, 2)));
   l_pSampler->MagnificationFilter(FILTER_LINEAR);
   l_pSampler->MinificationFilter(FILTER_LINEAR);

   GVector2D<REAL32> l_Offset;
   l_Offset.x = l_Node.Parameter(3).PReal32Value()[0];
   l_Offset.y = l_Node.Parameter(3).PReal32Value()[1];
   GVector2D<REAL32> l_Tiling;
   l_Tiling.x = l_Node.Parameter(4).PReal32Value()[0];
   l_Tiling.y = l_Node.Parameter(4).PReal32Value()[1];
   if (l_Tiling.x != 1.0f || l_Tiling.y != 1.0f || l_Offset.x != 0.0f)
   {
      CGFX_Transform_2D_Itf* l_pTransform = CreateTextureTransform(in_pContext);
      l_pTransform->Position() = l_Offset;
      l_pTransform->Size() = l_Tiling;
   }
   in_pContext->m_iFlags |= GContext::c_iTxtr2D;
   l_pTexture->Release();
   return true;
}

bool GNodeImporter::ImportModel(GContext* in_pContext)
{
   if ((in_pContext->m_eParentID != ENodeID::GLModel && in_pContext->m_eParentID != ENodeID::GLScene) ||
       (!in_pContext->m_pModel && in_pContext->m_eParentID == ENodeID::GLModel))
      return false;

   in_pContext->m_iFlags = 0;
   CGFX_Model_Itf* l_pModel;
   const GNode& l_Node = in_pContext->m_pGFXNode->Data();
   const GString l_sName(ReadText(l_Node, 0));
   if (in_pContext->m_eParentID == ENodeID::GLScene)
   {
      if (in_pContext->m_pModel)
         return false;
      GGlobalData& l_Global = *in_pContext->m_pGlobalData;
      l_pModel = l_Global.m_pRootModel;
      if (l_Global.m_bCreateHierarchy)
         l_pModel->Name(l_sName);
   }
   else if (in_pContext->m_pGlobalData->m_bCreateHierarchy)
   {
      l_pModel = in_pContext->m_pGlobalData->m_pRenderer->Create_Model();
      if (!l_pModel)
         return false;
      l_pModel->Name(l_sName);
      in_pContext->m_pModel->Add_Child(l_pModel);
      l_pModel->Release();
   }
   else
   {
      const INT32 l_iChildren = static_cast<INT32>(in_pContext->m_pModel->Get_Nb_Children());
      INT32 l_iChild = -1;
      for (INT32 i = 0; i < l_iChildren && l_iChild < 0; ++i)
      {
         if (in_pContext->m_pModel->Get_Child(i)->Name() == l_sName &&
             in_pContext->m_pModel->Get_Child(i)->Type() == TYPE_MODEL)
            l_iChild = i;
      }
      if (l_iChild < 0)
         return false;
      l_pModel = in_pContext->m_pModel->Get_Child(l_iChild);
   }

   in_pContext->m_pModel = l_pModel;
   const REAL32 l_fVisibility = static_cast<REAL32>(l_Node.Parameter(1).UInt32Value());
   l_pModel->Visibility() = l_fVisibility;
   const UINT32 l_iMaterial = l_Node.Parameter(2).UInt32Value();
   if (in_pContext->m_pGlobalData->m_bCreateHierarchy)
   {
      if (l_iMaterial < in_pContext->m_pGlobalData->m_vMaterialLib.size())
      {
         GMaterial* l_pMaterial;
         l_pMaterial = in_pContext->m_pGlobalData->m_vMaterialLib[l_iMaterial];
         if (l_pMaterial)
            l_pModel->Set_Material(l_pMaterial);
      }
   }
   else if (l_iMaterial < in_pContext->m_pGlobalData->m_vMaterialLib.size())
   {
      GMaterial** l_pMaterial;
      l_pMaterial = &in_pContext->m_pGlobalData->m_vMaterialLib[l_iMaterial];
      if (!*l_pMaterial)
         *l_pMaterial = l_pModel->Get_Material();
   }
   in_pContext->m_pParamConnection = l_pModel;
   return true;
}

bool GNodeImporter::ImportTransform(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::GLModel)
      return false;
   if (!in_pContext->m_pModel)
      return false;

   GGlobalData& l_Global = *in_pContext->m_pGlobalData;
   if (!l_Global.m_bCreateHierarchy)
   {
      in_pContext->m_pParamConnection = in_pContext->m_pModel->Get_Transform();
      return true;
   }

   CGFX_Transform_SRT_Itf* l_pTransform = l_Global.m_pRenderer->Create_Transform_SRT();
   in_pContext->m_pModel->Set_Transform(l_pTransform);
   in_pContext->m_pParamConnection = l_pTransform;
   const GNode& l_Node = in_pContext->m_pGFXNode->Data();
   l_pTransform->Translation().X = l_Node.Parameter(0).PReal32Value()[0];
   l_pTransform->Translation().Y = l_Node.Parameter(0).PReal32Value()[1];
   l_pTransform->Translation().Z = l_Node.Parameter(0).PReal32Value()[2];
   l_pTransform->Rotation().X = l_Node.Parameter(1).PReal32Value()[0];
   l_pTransform->Rotation().Y = l_Node.Parameter(1).PReal32Value()[1];
   l_pTransform->Rotation().Z = l_Node.Parameter(1).PReal32Value()[2];
   l_pTransform->Scale().X = l_Node.Parameter(2).PReal32Value()[0];
   l_pTransform->Scale().Y = l_Node.Parameter(2).PReal32Value()[1];
   l_pTransform->Scale().Z = l_Node.Parameter(2).PReal32Value()[2];
   in_pContext->m_pParamConnection = l_pTransform;
   l_pTransform->Release();
   return true;
}

bool GNodeImporter::ImportPrimitive(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::GLModel)
      return false;
   if (!in_pContext->m_pModel)
      return false;
   const UINT32 l_iFlags = in_pContext->m_iFlags;
   if (l_iFlags & GContext::c_iPrimitive)
      return false;
   in_pContext->m_iFlags = l_iFlags | GContext::c_iPrimitive;
   return true;
}

bool GNodeImporter::ImportMesh(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::GLPrimitive)
      return false;
   if (!in_pContext->m_pModel)
      return false;

   const UINT32 l_iFlags = in_pContext->m_iFlags;
   if (l_iFlags & GContext::c_iPrimitiveType)
      return false;
   in_pContext->m_iFlags = l_iFlags | GContext::c_iPrimitiveType;
   GGlobalData& l_Global = *in_pContext->m_pGlobalData;
   if (!l_Global.m_bCreateHierarchy)
   {
      CGFX_Primitive_Itf* l_pPrimitive = in_pContext->m_pModel->Get_Primitive();
      if (!l_pPrimitive || l_pPrimitive->Type() != TYPE_MESH_COMPLEX)
         return false;
      in_pContext->m_pParamConnection = l_pPrimitive;
      return true;
   }
   GMeshComplex* l_pMesh = l_Global.m_pRenderer->CreateMeshComplex();
   in_pContext->m_pModel->Set_Primitive(l_pMesh);
   in_pContext->m_pParamConnection = l_pMesh;
   SAFE_RELEASE(l_pMesh);
   return true;
}

bool GNodeImporter::ImportShape(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::GLMesh)
      return false;
   if (!in_pContext->m_pParamConnection)
      return false;
   if (in_pContext->m_pParamConnection->Type() != TYPE_MESH_COMPLEX)
      return false;
   const UINT32 l_iFlags = in_pContext->m_iFlags;
   if (l_iFlags & GContext::c_iShape)
      return false;
   in_pContext->m_iFlags = l_iFlags | GContext::c_iShape;
   return true;
}

bool GNodeImporter::ImportShapeElement(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::GLShape)
      return false;
   if (!in_pContext->m_pParamConnection)
      return false;
   if (in_pContext->m_pParamConnection->Type() != TYPE_MESH_COMPLEX)
      return false;

   const GNode& l_Node = in_pContext->m_pGFXNode->Data();
   const char* l_sElement = ReadText(l_Node, 0);
   UINT32 l_iIndex = INVALID_INDEX;
   UINT32 l_iFlag;
   if (!_stricmp(l_sElement, "POSITION"))
   {
      if (in_pContext->m_iFlags & GContext::c_iPosition)
         return false;
      l_iFlag = GContext::c_iPosition;
   }
   else if (!_stricmp(l_sElement, "NORMAL"))
   {
      if (in_pContext->m_iFlags & GContext::c_iNormal)
         return false;
      l_iFlag = GContext::c_iNormal;
   }
   else
   {
      UINT32 l_iOtherFlag;
      if (!_stricmp(l_sElement, "COLOR"))
      {
         l_iOtherFlag = GContext::c_iColor;
         if (in_pContext->m_iFlags & l_iOtherFlag)
            return false;
      }
      else
      {
         if (strncmp(l_sElement, "TXTR_", 5) || strlen(l_sElement) != 6 || !isdigit(l_sElement[5]))
            return false;
         l_iIndex = l_sElement[5] - '0';
         switch (l_iIndex)
         {
         case 0: l_iOtherFlag = GContext::c_iTxtr0; break;
         case 1: l_iOtherFlag = GContext::c_iTxtr1; break;
         case 2: l_iOtherFlag = GContext::c_iTxtr2; break;
         case 3: l_iOtherFlag = GContext::c_iTxtr3; break;
         case 4: l_iOtherFlag = GContext::c_iTxtr4; break;
         case 5: l_iOtherFlag = GContext::c_iTxtr5; break;
         case 6: l_iOtherFlag = GContext::c_iTxtr6; break;
         case 7: l_iOtherFlag = GContext::c_iTxtr7; break;
         default: return false;
         }
         if (in_pContext->m_iFlags & l_iOtherFlag)
            return false;
      }
      l_iFlag = l_iOtherFlag;
   }
   if (!in_pContext->m_pGlobalData->m_bCreateHierarchy)
      return true;

   GShape& l_Shape = static_cast<GMeshComplex*>(in_pContext->m_pParamConnection)->Shape();
   const UINT32 l_iComponents = l_Node.Parameter(1).UInt32Value();
   const UINT32 l_iCount = l_Node.Parameter(2).UInt32Value();
   const REAL32* l_pValues = l_Node.Parameter(3).PReal32Value();
   switch (l_iFlag)
   {
   case GContext::c_iPosition:
      if (l_iComponents == 3)
      {
         l_Shape.SetupPositions(reinterpret_cast<const GVector3D<REAL32>*>(l_pValues), l_iCount);
         in_pContext->m_iFlags |= GContext::c_iPosition;
      }
      break;
   case GContext::c_iNormal:
      if (l_iComponents == 3)
      {
         l_Shape.SetupNormals(reinterpret_cast<const GVector3D<REAL32>*>(l_pValues), l_iCount);
         in_pContext->m_iFlags |= GContext::c_iNormal;
      }
      break;
   case GContext::c_iColor:
      if (l_iComponents == 1)
      {
         l_Shape.NbColors(l_iCount);
         for (UINT32 i = 0; i < l_iCount; ++i)
         {
            l_Shape.Color(i) = GColorRGBReal(l_pValues[i], l_pValues[i], l_pValues[i], 1.0f);
         }
         in_pContext->m_iFlags |= GContext::c_iColor;
      }
      else if (l_iComponents == 4)
      {
         l_Shape.NbColors(l_iCount);
         for (UINT32 i = 0; i < l_iCount; ++i)
         {
            // BUG: The increments are unsequenced. VC10 reads the first component four times.
            l_Shape.Color(i) = GColorRGBReal(*l_pValues++, *l_pValues++, *l_pValues++, *l_pValues++);
         }
         in_pContext->m_iFlags |= GContext::c_iColor;
      }
      break;
   default:
      if (l_iComponents == 2)
      {
         l_Shape.NbTxtrs(max(l_iIndex + 1, l_Shape.NbTxtrs()));
         l_Shape.SetupUVCoords(l_iIndex, reinterpret_cast<const GVector2D<REAL32>*>(l_pValues), l_iCount);
         in_pContext->m_iFlags |= l_iFlag;
      }
      break;
   }

   return true;
}

bool GNodeImporter::ImportFacetGroup(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::GLMesh)
      return false;
   if (!in_pContext->m_pParamConnection)
      return false;
   if (in_pContext->m_pParamConnection->Type() != TYPE_MESH_COMPLEX)
      return false;

   const GNode& l_Node = in_pContext->m_pGFXNode->Data();
   const char* l_sType = ReadText(l_Node, 1);
   EFacetListType l_Type;
   if (!_stricmp(l_sType, "LINE"))
      l_Type = FACETS_LINE;
   else if (!_stricmp(l_sType, "LINE_STRIP"))
      l_Type = FACETS_LINE_STRIP;
   else if (!_stricmp(l_sType, "TRIANGLE"))
      l_Type = FACETS_TRIANGLE;
   else if (!_stricmp(l_sType, "TRIANGLE_STRIP"))
      l_Type = FACETS_TRIANGLE_STRIP;
   else if (!_stricmp(l_sType, "TRIANGLE_FAN"))
      l_Type = FACETS_TRIANGLE_FAN;
   else
      return false;
   if (!in_pContext->m_pGlobalData->m_bCreateHierarchy)
      return true;

   GMeshComplex* l_pMesh = static_cast<GMeshComplex*>(in_pContext->m_pParamConnection);
   const UINT32 l_iGroup = l_pMesh->NbFacetGroups();
   l_pMesh->NbFacetGroups(l_iGroup + 1);
   GFacetGroupComplex& l_Group = l_pMesh->FacetGroupComplex(l_iGroup);
   l_Group.Visibility() = l_Node.Parameter(0).UInt32Value() ? 1.0f : 0.0f;
   const char* l_sAttributes = ReadText(l_Node, 2);
   const bool l_bIndexed = l_Node.Parameter(3).UInt32Value() != 0;
   const UINT32 l_iAttributes = l_Node.Parameter(4).UInt32Value();
   const UINT32 l_iCount = l_Node.Parameter(5).UInt32Value();
   if (!l_iAttributes)
      return false;
   if (!l_bIndexed)
      return false;
   if (!l_iCount)
      return false;

   if (!_stricmp(l_sAttributes, "ALL"))
   {
      l_Group.Positions().Type(l_Type, true);
      l_Group.Positions().SetupIndexes(l_Node.Parameter(6).PUInt32Value(), l_iCount);
      return true;
   }
   UINT32 l_iAttribute = 0;
   const UINT32* l_pIndexes = l_Node.Parameter(6).PUInt32Value();
   while (l_iAttribute < l_iAttributes)
   {
      const char* l_pSeparator = strstr(l_sAttributes, "|");
      const size_t l_iLength = l_pSeparator ? l_pSeparator - l_sAttributes : strlen(l_sAttributes);
      if (!strncmp(l_sAttributes, "POSITION", l_iLength))
      {
         l_Group.Positions().Type(l_Type, true);
         l_Group.Positions().SetupIndexes(l_pIndexes, l_iCount);
         l_pIndexes += l_iCount;
         ++l_iAttribute;
      }
      else if (!strncmp(l_sAttributes, "NORMAL", l_iLength))
      {
         l_Group.Normals().Type(l_Type, true);
         l_Group.Normals().SetupIndexes(l_pIndexes, l_iCount);
         l_pIndexes += l_iCount;
         ++l_iAttribute;
      }
      else if (!strncmp(l_sAttributes, "COLOR", l_iLength))
      {
         l_Group.Colors().Type(l_Type, true);
         l_Group.Colors().SetupIndexes(l_pIndexes, l_iCount);
         l_pIndexes += l_iCount;
         ++l_iAttribute;
      }
      else if (!strncmp(l_sAttributes, "TXTR_", l_iLength - 1) &&
               isdigit(l_sAttributes[l_iLength - 1]))
      {
         const UINT32 l_iTexture = l_sAttributes[l_iLength - 1] - '0';
         if (l_iTexture < 8)
         {
            l_Group.UVCoords(l_iTexture).Type(l_Type, true);
            l_Group.UVCoords(l_iTexture).SetupIndexes(l_pIndexes, l_iCount);
            l_pIndexes += l_iCount;
            ++l_iAttribute;
         }
      }
      if (!l_pSeparator)
         break;
      l_sAttributes = l_pSeparator + 1;
   }
   return true;
}

bool GNodeImporter::ImportAnimation(GContext* in_pContext)
{
   if (!in_pContext->m_pParamConnection)
      return false;
   if (!in_pContext->m_pGlobalData->m_pAction)
      return false;

   const GNode& l_Node = in_pContext->m_pGFXNode->Data();
   ParamMap::const_iterator l_Param;
   {
      const GString l_sParam(ReadText(l_Node, 0));
      l_Param = in_pContext->m_pGlobalData->m_pGFXParamMap->find(l_sParam);
   }
   if (l_Param == in_pContext->m_pGlobalData->m_pGFXParamMap->end())
      return false;

   const EParameter_Type l_Type = l_Param->second;
   if (l_Type == PARAM_NONE)
      return false;
   CGFX_Animated_Obj_Itf* l_pObject = in_pContext->m_pParamConnection;
   switch (l_Type)
   {
   case PARAM_POSITION_X:
   case PARAM_POSITION_Y:
   case PARAM_SIZE_X:
   case PARAM_SIZE_Y:
      if (in_pContext->m_eParentID == ENodeID::GLTexture2D)
         l_pObject = CreateTextureTransform(in_pContext);
      break;
   case PARAM_SPECULAR_POWER:
      EnableSpecular(l_pObject);
      break;
   }

   CGFX_Animation_Itf* l_pAnimation = NULL;
   if (!_stricmp(c_pAnimNames[EAnimTypes::Static], ReadText(l_Node, 1)))
      l_pAnimation = in_pContext->m_pGlobalData->m_pRenderer->Create_Animation_Static();
   else if (!_stricmp(c_pAnimNames[EAnimTypes::Constant], ReadText(l_Node, 1)))
      l_pAnimation = in_pContext->m_pGlobalData->m_pRenderer->Create_Animation_Constant();
   else if (!_stricmp(c_pAnimNames[EAnimTypes::Linear], ReadText(l_Node, 1)))
      l_pAnimation = in_pContext->m_pGlobalData->m_pRenderer->Create_Animation_Linear();
   else if (!_stricmp(c_pAnimNames[EAnimTypes::Cubic], ReadText(l_Node, 1)))
      l_pAnimation = in_pContext->m_pGlobalData->m_pRenderer->Create_Animation_Cubic();
   if (!l_pAnimation)
      return false;
   const GNodeParameter& l_KeySize = l_Node.Parameter(2);
   const GNodeParameter& l_KeyCount = l_Node.Parameter(3);
   const GNodeParameter& l_Keys = l_Node.Parameter(4);
   l_pAnimation->Setup_Data(static_cast<UINT8*>(l_Keys.Pointer()),
      sizeof(REAL32) * l_KeySize.UInt32Value() * l_KeyCount.UInt32Value());
   l_pAnimation->Connect(l_pObject, l_Type);
   in_pContext->m_pParamConnection = NULL;
   in_pContext->m_pGlobalData->m_pAction->Add_Animation(l_pAnimation);
   l_pAnimation->Release();
   return true;
}

}
}
