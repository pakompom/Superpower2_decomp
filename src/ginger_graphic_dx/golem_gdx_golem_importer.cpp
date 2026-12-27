#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_implement_importer.h"
#include "includes/GFX/golem_gfx_renderer_itf.h"

namespace GFX
{
namespace Implement
{
using namespace GolemImport;

GNodeDesc::GNodeDesc()
   : m_pImportFunction(NULL), m_eID(ENodeID::Unknown)
{
}

GNodeDesc::GNodeDesc(const GNodeDesc& in_Desc)
   : m_pImportFunction(in_Desc.m_pImportFunction), m_eID(in_Desc.m_eID)
{
}

GNodeDesc::GNodeDesc(ImportFunction in_pFunc, ENodeID::Enum in_eID)
   : m_pImportFunction(in_pFunc), m_eID(in_eID)
{
}

GImporter::GImporter(CGFX_Renderer_Itf* in_pRenderer)
{
   m_pRenderer = in_pRenderer;
   m_GolemLoadFunctionMap[GString("Golem3dsExport")] = GNodeDesc(NULL, ENodeID::Golem3DSExport);
   m_GolemLoadFunctionMap[GString("GlobalInfo")] = GNodeDesc(NULL, ENodeID::GlobalInfo);
   m_GolemLoadFunctionMap[GString("FirstFrame")] = GNodeDesc(ImportFirstFrame, ENodeID::FirstFrame);
   m_GolemLoadFunctionMap[GString("LastFrame")] = GNodeDesc(ImportLastFrame, ENodeID::LastFrame);
   m_GolemLoadFunctionMap[GString("FrameRate")] = GNodeDesc(ImportFrameRate, ENodeID::FrameRate);
   m_GolemLoadFunctionMap[GString("TicksPerFrame")] = GNodeDesc(ImportTicksPerFrame, ENodeID::TicksPerFrame);
   m_GolemLoadFunctionMap[GString("File3ds")] = GNodeDesc(ImportFile3ds, ENodeID::File3DS);
   m_GolemLoadFunctionMap[GString("MaterialLibrary")] = GNodeDesc(NULL, ENodeID::MaterialLibrary);
   m_GolemLoadFunctionMap[GString("Material")] = GNodeDesc(ImportMaterial, ENodeID::Material);
   m_GolemLoadFunctionMap[GString("Ambient")] = GNodeDesc(ImportMaterialItem, ENodeID::Ambient);
   m_GolemLoadFunctionMap[GString("Diffuse")] = GNodeDesc(ImportMaterialItem, ENodeID::Diffuse);
   m_GolemLoadFunctionMap[GString("Specular")] = GNodeDesc(ImportMaterialItem, ENodeID::Specular);
   m_GolemLoadFunctionMap[GString("Emissive")] = GNodeDesc(ImportMaterialItem, ENodeID::Emissive);
   m_GolemLoadFunctionMap[GString("Power")] = GNodeDesc(ImportMaterialParam, ENodeID::Power);
   m_GolemLoadFunctionMap[GString("R")] = GNodeDesc(ImportParam, ENodeID::RParam);
   m_GolemLoadFunctionMap[GString("G")] = GNodeDesc(ImportParam, ENodeID::GParam);
   m_GolemLoadFunctionMap[GString("B")] = GNodeDesc(ImportParam, ENodeID::BParam);
   m_GolemLoadFunctionMap[GString("Texture2D")] = GNodeDesc(ImportTexture2D, ENodeID::Texture2D);
   m_GolemLoadFunctionMap[GString("Offset")] = GNodeDesc(ImportTextureItem, ENodeID::Offset);
   m_GolemLoadFunctionMap[GString("U")] = GNodeDesc(ImportParam, ENodeID::UParam);
   m_GolemLoadFunctionMap[GString("V")] = GNodeDesc(ImportParam, ENodeID::VParam);
   m_GolemLoadFunctionMap[GString("Model")] = GNodeDesc(ImportModel, ENodeID::Model);
   m_GolemLoadFunctionMap[GString("MaterialID")] = GNodeDesc(ImportMaterialID, ENodeID::MaterialID);
   m_GolemLoadFunctionMap[GString("Primitive")] = GNodeDesc(ImportPrimitive, ENodeID::Primitive);
   m_GolemLoadFunctionMap[GString("Null")] = GNodeDesc(NULL, ENodeID::NullPrimitive);
   m_GolemLoadFunctionMap[GString("Mesh3ds")] = GNodeDesc(ImportMesh3ds, ENodeID::Mesh3DS);
   m_GolemLoadFunctionMap[GString("Morpher")] = GNodeDesc(ImportMorpher, ENodeID::Morpher);
   m_GolemLoadFunctionMap[GString("Deformer")] = GNodeDesc(ImportDeformer, ENodeID::Deformer);
   m_GolemLoadFunctionMap[GString("Transform")] = GNodeDesc(ImportTransform, ENodeID::Transform);
   m_GolemLoadFunctionMap[GString("Translation")] = GNodeDesc(ImportTransformItem, ENodeID::Translation);
   m_GolemLoadFunctionMap[GString("Rotation")] = GNodeDesc(ImportTransformItem, ENodeID::Rotation);
   m_GolemLoadFunctionMap[GString("Scale")] = GNodeDesc(ImportTransformItem, ENodeID::Scale);
   m_GolemLoadFunctionMap[GString("X")] = GNodeDesc(ImportParam, ENodeID::XParam);
   m_GolemLoadFunctionMap[GString("Y")] = GNodeDesc(ImportParam, ENodeID::YParam);
   m_GolemLoadFunctionMap[GString("Z")] = GNodeDesc(ImportParam, ENodeID::ZParam);
   m_GolemLoadFunctionMap[GString("Anim")] = GNodeDesc(ImportAnim, ENodeID::Anim);
   m_GolemLoadFunctionMap[GString("BezierKey")] = GNodeDesc(ImportBezierKey, ENodeID::BezierKey);
}

bool GImporter::LoadGolemFile(GFile& in_File, CGFX_Model_Itf* in_pRoot,
                              CGFX_Action_Itf* in_pAction, bool in_bCreateHierarchy,
                              bool in_bCreateStaticKeys)
{
   if (!in_pRoot)
      return false;

   GString l_sExtracted;
   if (!in_File.Extract(l_sExtracted))
      return false;

   GXMLParser l_Parser;
   GTree<GXMLNode>* l_pTree = l_Parser.Parse(l_sExtracted);
   in_File.Unextract();
   if (!l_pTree)
      return false;

   GTreeNode<GXMLNode>* l_pRoot = l_pTree->Root();
   if (l_pRoot->Data().m_sName != "Golem3dsExport")
      return false;
   bool l_bVersionValid = false;
   for (INT32 i = 0; i < l_pRoot->Data().nbAttributes() && !l_bVersionValid; ++i)
   {
      const GXMLAttribute& l_Attribute = l_pRoot->Data().m_attributeList[i];
      if (l_Attribute.m_sName == "Version")
      {
         const REAL32 l_fVersion = static_cast<REAL32>(_wtof(l_Attribute.m_value.c_str()));
         if (l_fVersion >= 0.02f)
            l_bVersionValid = true;
      }
   }
   if (!l_bVersionValid)
      return false;

   GGlobalData l_Global;
   // BUG: This also clears the constructed string and material vector.
   Memory::Clear(&l_Global);
   l_Global.m_pRenderer = m_pRenderer;
   l_Global.m_pRootModel = in_pRoot;
   l_Global.m_pAction = in_pAction;
   l_Global.m_bCreateHierarchy = in_bCreateHierarchy;
   l_Global.m_bCreateStatic = in_bCreateStaticKeys;
   l_Global.m_sImportDirectory = in_File.Name();
   INT32 l_iSeparator;
   for (l_iSeparator = static_cast<INT32>(l_Global.m_sImportDirectory.length()) - 1;
        l_iSeparator >= 0; --l_iSeparator)
   {
      const wchar_t l_cPath = l_Global.m_sImportDirectory[l_iSeparator];
      if (l_cPath == L'\\' || l_cPath == L'/')
      {
         l_Global.m_sImportDirectory = l_Global.m_sImportDirectory.substr(0, l_iSeparator + 1);
         break;
      }
   }
   if (l_iSeparator < 0)
      l_Global.m_sImportDirectory = GString();

   GContext l_Context = {};
   l_Context.m_pXMLNode = l_pRoot;
   l_Context.m_eID = ENodeID::Golem3DSExport;
   l_Context.m_pModel = in_pRoot;
   l_Context.m_fNegate = 1.0f;
   l_Context.m_pGlobalData = &l_Global;

   if (!ImportGlobalInfo(&l_Context))
      return false;
   if (in_bCreateHierarchy)
   {
      if (!ImportMaterialLibrary(&l_Context))
         return false;
   }
   if (!ImportGolemNodeRecursively(&l_Context))
      return false;
   if (!in_bCreateHierarchy)
   {
      if (!ImportMaterialLibrary(&l_Context))
         return false;
   }

   if (l_Global.m_pAction)
   {
      for (UINT32 i = 0; i < l_Global.m_pAction->Get_Nb_Animations(); ++i)
         if (!l_Global.m_pAction->Get_Animation(i)->Setup())
            return false;
      l_Global.m_pAction->Length(l_Global.m_fLastFrame / l_Global.m_fFrameRate);
   }
   SAFE_DELETE(l_Global.m_p3dsLoader);
   return true;
}

bool GImporter::LoadFile(GContext* in_pContext, const GString& in_sFileName, GFile& out_File)
{
   // BUG: Texture paths come from an attribute, but the absolute-path test reads the node text.
   const wchar_t l_cFirst = in_pContext->m_pXMLNode->Data().m_value.c_str()[0];
   if (l_cFirst == L'\\' || l_cFirst == L'/')
      return in_pContext->m_pGlobalData->m_pRenderer->Get_Engine().m_FileManager->File(in_sFileName, out_File);
   return in_pContext->m_pGlobalData->m_pRenderer->Get_Engine().m_FileManager->File(
      in_pContext->m_pGlobalData->m_sImportDirectory + in_sFileName, out_File);
}

bool GImporter::ImportGolemNodeRecursively(GContext* in_pContext)
{
   const INT32 l_iChildCount = static_cast<INT32>(in_pContext->m_pXMLNode->NbChilds());
   for (INT32 i = 0; i < l_iChildCount; ++i)
   {
      GTreeNode<GXMLNode>* l_pChild = in_pContext->m_pXMLNode->Child(i);
      GContext l_Context = *in_pContext;
      l_Context.m_pXMLNode = l_pChild;
      l_Context.m_eParentID = l_Context.m_eID;
      const ImportMap::const_iterator l_Import = m_GolemLoadFunctionMap.find(l_Context.m_pXMLNode->Data().m_sName);
      if (l_Import != m_GolemLoadFunctionMap.end())
      {
         l_Context.m_eID = l_Import->second.m_eID;
         if (l_Import->second.m_pImportFunction && l_Import->second.m_pImportFunction(&l_Context))
            ImportGolemNodeRecursively(&l_Context);
      }
   }
   return true;
}

bool GImporter::ImportGlobalInfo(GContext* in_pContext)
{
   const INT32 l_iChildCount = static_cast<INT32>(in_pContext->m_pXMLNode->NbChilds());
   INT32 l_iGlobalInfo = -1;
   for (INT32 i = 0; i < l_iChildCount && l_iGlobalInfo < 0; ++i)
      if (in_pContext->m_pXMLNode->Child(i)->Data().m_sName == "GlobalInfo")
         l_iGlobalInfo = i;
   if (l_iGlobalInfo < 0)
      return false;

   GContext l_Context = *in_pContext;
   l_Context.m_pXMLNode = in_pContext->m_pXMLNode->Child(l_iGlobalInfo);
   l_Context.m_eParentID = l_Context.m_eID;
   l_Context.m_eID = ENodeID::GlobalInfo;
   if (!ImportGolemNodeRecursively(&l_Context))
      return false;
   GGlobalData& l_Global = *in_pContext->m_pGlobalData;
   l_Global.m_fTanRatio = 1.0f / (l_Global.m_fTicksPerFrame * l_Global.m_fFrameRate);
   return true;
}

bool GImporter::ImportFirstFrame(GContext* in_pContext)
{
   if (in_pContext->m_eParentID == ENodeID::GlobalInfo)
   {
      const REAL32 l_fFrame = static_cast<REAL32>(_wtof(in_pContext->m_pXMLNode->Data().m_value.c_str()));
      in_pContext->m_pGlobalData->m_fFirstFrame = l_fFrame;
      return true;
   }
   return false;
}

bool GImporter::ImportLastFrame(GContext* in_pContext)
{
   if (in_pContext->m_eParentID == ENodeID::GlobalInfo)
   {
      const REAL32 l_fFrame = static_cast<REAL32>(_wtof(in_pContext->m_pXMLNode->Data().m_value.c_str()));
      in_pContext->m_pGlobalData->m_fLastFrame = l_fFrame;
      return true;
   }
   return false;
}

bool GImporter::ImportFrameRate(GContext* in_pContext)
{
   if (in_pContext->m_eParentID == ENodeID::GlobalInfo)
   {
      const REAL32 l_fFrameRate = static_cast<REAL32>(_wtof(in_pContext->m_pXMLNode->Data().m_value.c_str()));
      in_pContext->m_pGlobalData->m_fFrameRate = l_fFrameRate;
      return true;
   }
   return false;
}

bool GImporter::ImportTicksPerFrame(GContext* in_pContext)
{
   if (in_pContext->m_eParentID == ENodeID::GlobalInfo)
   {
      const REAL32 l_fTicksPerFrame = static_cast<REAL32>(_wtof(in_pContext->m_pXMLNode->Data().m_value.c_str()));
      in_pContext->m_pGlobalData->m_fTicksPerFrame = l_fTicksPerFrame;
      return true;
   }
   return false;
}

bool GImporter::ImportFile3ds(GContext* in_pContext)
{
   if (in_pContext->m_eParentID == ENodeID::GlobalInfo &&
       in_pContext->m_pGlobalData->m_bCreateHierarchy &&
       !in_pContext->m_pGlobalData->m_p3dsLoader)
   {
      GFile l_File;
      if (LoadFile(in_pContext, in_pContext->m_pXMLNode->Data().m_value, l_File))
      {
         in_pContext->m_pGlobalData->m_p3dsLoader = new CGFX_Model_3DS_Loader;
         if (in_pContext->m_pGlobalData->m_p3dsLoader->Load_File(l_File))
            return true;
      }
   }
   SAFE_DELETE(in_pContext->m_pGlobalData->m_p3dsLoader);
   return false;
}

bool GImporter::ImportMaterialLibrary(GContext* in_pContext)
{
   const INT32 l_iChildCount = static_cast<INT32>(in_pContext->m_pXMLNode->NbChilds());
   INT32 l_iLibrary = -1;
   for (INT32 i = 0; i < l_iChildCount && l_iLibrary < 0; ++i)
      if (in_pContext->m_pXMLNode->Child(i)->Data().m_sName == "MaterialLibrary")
         l_iLibrary = i;
   if (l_iLibrary >= 0)
   {
      GContext l_Context = *in_pContext;
      l_Context.m_pXMLNode = in_pContext->m_pXMLNode->Child(l_iLibrary);
      l_Context.m_eParentID = l_Context.m_eID;
      l_Context.m_eID = ENodeID::MaterialLibrary;
      in_pContext->m_pGlobalData->m_vMaterialLib.reserve(l_Context.m_pXMLNode->NbChilds());
      ImportGolemNodeRecursively(&l_Context);
   }
   return true;
}

bool GImporter::ImportMaterial(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::MaterialLibrary)
      return false;

   const GXMLNode& l_Node = in_pContext->m_pXMLNode->Data();
   GString l_sName;
   UINT32 l_iID = INVALID_INDEX;
   for (INT32 i = 0; i < l_Node.nbAttributes(); ++i)
   {
      const GXMLAttribute& l_Attribute = l_Node.m_attributeList[i];
      if (l_Attribute.m_sName == "Name")
         l_sName = l_Attribute.m_value;
      else if (l_Attribute.m_sName == "ID")
         l_iID = l_Attribute.m_value.ToINT32();
   }
   if (l_iID == INVALID_INDEX)
      return false;

   GMaterial* l_pMaterial = NULL;
   if (in_pContext->m_pGlobalData->m_bCreateHierarchy)
   {
      l_pMaterial = in_pContext->m_pGlobalData->m_pRenderer->Helper()->CreateCompleteMaterial(VSTYPE_DEF_LIGHT, PSTYPE_DEF_DIFFUSE);
      l_pMaterial->Name(l_sName);
      if (in_pContext->m_pGlobalData->m_vMaterialLib.size() <= l_iID)
      {
         const UINT32 l_iPreviousCount = in_pContext->m_pGlobalData->m_vMaterialLib.size();
         in_pContext->m_pGlobalData->m_vMaterialLib.resize(l_iID + 1);
         for (UINT32 i = l_iPreviousCount; i < l_iID; ++i)
            in_pContext->m_pGlobalData->m_vMaterialLib[i] = NULL;
      }
      in_pContext->m_pGlobalData->m_vMaterialLib[l_iID] = l_pMaterial;
   }
   else if (l_iID < in_pContext->m_pGlobalData->m_vMaterialLib.size())
      l_pMaterial = in_pContext->m_pGlobalData->m_vMaterialLib[l_iID];

   if (!l_pMaterial)
      return false;
   in_pContext->m_pParamConnection = l_pMaterial;
   return true;
}

bool GImporter::ImportMaterialItem(GContext* in_pContext)
{
   if (in_pContext->m_eParentID == ENodeID::Material)
      return true;
   return false;
}

bool GImporter::ImportMaterialParam(GContext* in_pContext)
{
   CGFX_Animated_Obj_Itf* l_pMaterial = in_pContext->m_pParamConnection;
   if (!l_pMaterial || l_pMaterial->Handle().m_Type != TYPE_MATERIAL)
      return false;

   switch (in_pContext->m_eParentID)
   {
   case ENodeID::Diffuse: in_pContext->m_iParamType = PARAM_DIFFUSE_R; break;
   case ENodeID::Ambient: in_pContext->m_iParamType = PARAM_AMBIENT_R; break;
   case ENodeID::Specular: in_pContext->m_iParamType = PARAM_SPECULAR_R; break;
   case ENodeID::Emissive: in_pContext->m_iParamType = PARAM_EMISSIVE_R; break;
   case ENodeID::Material: break;
   default: return false;
   }
   const REAL32 l_fValue = in_pContext->m_pXMLNode->Data().m_value.ToREAL32();
   switch (in_pContext->m_eID)
   {
   case ENodeID::GParam: ++in_pContext->m_iParamType; break;
   case ENodeID::BParam: in_pContext->m_iParamType += 2; break;
   case ENodeID::Power: in_pContext->m_iParamType = PARAM_SPECULAR_POWER; break;
   case ENodeID::RParam: break;
   default: return false;
   }
   l_pMaterial->Parameter(static_cast<EParameter_Type>(in_pContext->m_iParamType)) = l_fValue;
   return true;
}

UINT32 GImporter::StringToAddressMode(const GString& in_sText)
{
   UINT32 l_Mode = ADDRESS_CLAMP;
   if (in_sText == "wrap") l_Mode = ADDRESS_WRAP;
   else if (in_sText == "mirror") l_Mode = ADDRESS_MIRROR;
   else if (in_sText == "border") l_Mode = ADDRESS_BORDER;
   else if (in_sText == "mirroronce") l_Mode = ADDRESS_MIRRORONCE;
   return l_Mode;
}

bool GImporter::ImportTexture2D(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::Material)
      return false;
   if (!in_pContext->m_pParamConnection)
      return false;
   if (in_pContext->m_pParamConnection->Handle().m_Type != TYPE_MATERIAL)
      return false;
   CGFX_Animated_Obj_Itf* l_pObject = in_pContext->m_pParamConnection;
   const GXMLNode& l_Node = in_pContext->m_pXMLNode->Data();
   GString l_sPath, l_sU, l_sV;
   for (INT32 i = 0; i < l_Node.nbAttributes(); ++i)
   {
      const GXMLAttribute& l_Attribute = l_Node.m_attributeList[i];
      if (l_Attribute.m_sName == "Path")
         l_sPath = l_Attribute.m_value;
      else if (l_Attribute.m_sName == "AddressModeU")
         l_sU = l_Attribute.m_value;
      else if (l_Attribute.m_sName == "AddressModeV")
         l_sV = l_Attribute.m_value;
   }
   if (l_sPath.empty())
      return false;
   GFile l_File;
   if (!LoadFile(in_pContext, l_sPath, l_File))
      return false;
   CGFX_Texture_Itf* l_pTexture =
      in_pContext->m_pGlobalData->m_pRenderer->TextureManager()->Create_Texture(l_File, false, l_sPath);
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
   l_pSampler->AddressingModeU(static_cast<EAddressingMode>(StringToAddressMode(l_sU)));
   l_pSampler->AddressingModeV(static_cast<EAddressingMode>(StringToAddressMode(l_sV)));
   l_pSampler->MagnificationFilter(FILTER_LINEAR);
   l_pSampler->MinificationFilter(FILTER_LINEAR);
   return true;
}

bool GImporter::ImportTextureItem(GContext*)
{
   return false;
}

bool GImporter::ImportModel(GContext* in_pContext)
{
   const GXMLNode& l_Node = in_pContext->m_pXMLNode->Data();
   bool l_bHasName = false;
   GString l_sName;
   for (INT32 i = 0; i < l_Node.nbAttributes() && !l_bHasName; ++i)
   {
      const GXMLAttribute& l_Attribute = l_Node.m_attributeList[i];
      if (l_Attribute.m_sName == "Name")
      {
         l_sName = l_Attribute.m_value;
         l_bHasName = true;
      }
   }
   if (!l_bHasName)
      return false;
   if (in_pContext->m_pGlobalData->m_bCreateHierarchy)
   {
      CGFX_Model_Itf* l_pModel = in_pContext->m_pGlobalData->m_pRenderer->Create_Model();
      if (!l_pModel)
         return false;
      l_pModel->Name(l_sName);
      in_pContext->m_pModel->Add_Child(l_pModel);
      in_pContext->m_pModel = l_pModel;
      l_pModel->Release();
   }
   else
   {
      const INT32 l_iChildren = static_cast<INT32>(in_pContext->m_pModel->Get_Nb_Children());
      INT32 l_iModel = -1;
      for (INT32 i = 0; i < l_iChildren && l_iModel < 0; ++i)
      {
         if (in_pContext->m_pModel->Get_Child(i)->Name() == l_sName &&
             in_pContext->m_pModel->Get_Child(i)->Type() == TYPE_MODEL)
            l_iModel = i;
      }
      if (l_iModel < 0)
         return false;
      in_pContext->m_pModel = in_pContext->m_pModel->Get_Child(l_iModel);
   }
   return true;
}

bool GImporter::ImportMaterialID(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::Model)
      return false;
   if (!in_pContext->m_pModel)
      return false;
   const UINT32 l_iID = in_pContext->m_pXMLNode->Data().m_value.ToINT32();
   GGlobalData& l_Global = *in_pContext->m_pGlobalData;
   if (l_Global.m_bCreateHierarchy)
   {
      if (l_iID < l_Global.m_vMaterialLib.size())
      {
         GMaterial* l_pMaterial = in_pContext->m_pGlobalData->m_vMaterialLib[l_iID];
         if (l_pMaterial)
         {
            CGFX_Model_Itf* const l_pModel = in_pContext->m_pModel;
            l_pModel->Set_Material(l_pMaterial);
            return true;
         }
      }
      return false;
   }
   if (l_iID == INVALID_INDEX)
      return false;
   if (l_Global.m_vMaterialLib.size() <= l_iID)
   {
      vector<GMaterial*>& l_Materials = in_pContext->m_pGlobalData->m_vMaterialLib;
      UINT32 i = l_Materials.size();
      l_Materials.resize(l_iID + 1);
      for (; i < l_iID; ++i)
         in_pContext->m_pGlobalData->m_vMaterialLib[i] = NULL;
   }
   GMaterial*& l_pMaterial = in_pContext->m_pGlobalData->m_vMaterialLib[l_iID];
   l_pMaterial = in_pContext->m_pModel->Get_Material();
   return true;
}

bool GImporter::ImportPrimitive(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::Model)
      return false;
   if (!in_pContext->m_pModel)
      return false;
   return true;
}

GMesh* GImporter::CreateMeshFrom3ds(CMesh_3DS* in_p3dsMesh, CGFX_Renderer_Itf* in_pRenderer,
                                    bool in_bCreateNormals, bool in_bPerVertexNormal)
{
   if (in_p3dsMesh->m_VertCount <= 0)
      return NULL;
   GMesh* l_pMesh = in_pRenderer->CreateMesh();
   l_pMesh->NbFacetGroups(1);
   GFacetGroup& l_Group = l_pMesh->FacetGroup(0);
   GShape& l_Shape = l_pMesh->Shape();
   l_Shape.SetupPositions(in_p3dsMesh->m_Verts, in_p3dsMesh->m_VertCount);
   if (in_p3dsMesh->m_TexCoordCount > 0)
   {
      l_Shape.NbTxtrs(1);
      l_Shape.SetupUVCoords(0, in_p3dsMesh->m_TexCoords, in_p3dsMesh->m_TexCoordCount);
   }
   GFacetList& l_Facets = l_Group.Facets();
   l_Facets.NbIndexes(in_p3dsMesh->m_TriCount * 3);
   for (UINT32 i = 0; i < in_p3dsMesh->m_TriCount; ++i)
   {
      l_Facets.Index(i * 3) = in_p3dsMesh->m_Tris[i].x;
      l_Facets.Index(i * 3 + 1) = in_p3dsMesh->m_Tris[i].z;
      l_Facets.Index(i * 3 + 2) = in_p3dsMesh->m_Tris[i].y;
   }
   if (in_bCreateNormals && in_bPerVertexNormal)
   {
      l_Shape.NbNormals(in_p3dsMesh->m_VertCount);
      for (UINT32 i = 0; i < in_p3dsMesh->m_VertCount; ++i)
      {
         GVector3D<REAL32> l_Normal(0.0f, 0.0f, 0.0f);
         for (UINT32 j = 0; j < in_p3dsMesh->m_TriCount; ++j)
         {
            if (UINT32(in_p3dsMesh->m_Tris[j].x) == i ||
                UINT32(in_p3dsMesh->m_Tris[j].y) == i ||
                UINT32(in_p3dsMesh->m_Tris[j].z) == i)
            {
               const GVector3D<REAL32> l_First =
                  in_p3dsMesh->m_Verts[in_p3dsMesh->m_Tris[j].x] - in_p3dsMesh->m_Verts[in_p3dsMesh->m_Tris[j].y];
               const GVector3D<REAL32> l_Second =
                  in_p3dsMesh->m_Verts[in_p3dsMesh->m_Tris[j].z] - in_p3dsMesh->m_Verts[in_p3dsMesh->m_Tris[j].y];
               l_Normal += l_First.CrossProduct(l_Second);
            }
         }
         l_Normal.Normalize();
         l_Shape.Normal(i) = l_Normal;
      }
   }
   return l_pMesh;
}

bool GImporter::ImportMesh3ds(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::Primitive)
      return false;
   if (!in_pContext->m_pModel)
      return false;
   if (!in_pContext->m_pGlobalData->m_bCreateHierarchy)
      return true;
   CGFX_Model_3DS_Loader* l_pLoader = in_pContext->m_pGlobalData->m_p3dsLoader;
   if (!l_pLoader)
      return false;
   INT32 l_iMesh = -1;
   for (INT32 i = 0; i < static_cast<INT32>(l_pLoader->Get_Nb_Mesh()) && l_iMesh < 0; ++i)
      if (in_pContext->m_pModel->Name() == l_pLoader->Get_Mesh(i)->m_Name)
         l_iMesh = i;
   if (l_iMesh < 0)
      return false;

   GMesh* l_pMesh = CreateMeshFrom3ds(l_pLoader->Get_Mesh(l_iMesh), in_pContext->m_pGlobalData->m_pRenderer, true, true);
   if (!l_pMesh)
      return false;
   in_pContext->m_pModel->Set_Primitive(l_pMesh);
   return true;
}

bool GImporter::ImportMorpher(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::Mesh3DS)
      return false;
   GGlobalData& l_Global = *in_pContext->m_pGlobalData;
   l_Global.m_iDeformIndex = 0;
   if (!l_Global.m_bCreateHierarchy)
      return true;
   CGFX_Primitive_Itf* l_pPrimitive = in_pContext->m_pModel->Get_Primitive();
   if (!l_pPrimitive || l_pPrimitive->Type() != TYPE_MESH)
      return false;
   CGFX_Mesh_Morpher_Itf* l_pMorpher = l_Global.m_pRenderer->Create_Mesh_Morpher();
   l_pMorpher->Set_Initial_Mesh(static_cast<GMesh*>(l_pPrimitive));
   in_pContext->m_pModel->Set_Primitive(l_pMorpher);
   l_pMorpher->Release();
   return true;
}

bool GImporter::ImportDeformer(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::Morpher)
      return false;
   CGFX_Primitive_Itf* l_pPrimitive = in_pContext->m_pModel->Get_Primitive();
   if (!l_pPrimitive)
      return false;
   if (l_pPrimitive->Type() != TYPE_MESH_MORPHER)
      return false;
   CGFX_Mesh_Morpher_Itf* l_pMorpher = static_cast<CGFX_Mesh_Morpher_Itf*>(l_pPrimitive);
   if (in_pContext->m_pGlobalData->m_bCreateHierarchy)
   {
      const GXMLNode& l_Node = in_pContext->m_pXMLNode->Data();
      bool l_bHasTarget = false;
      GString l_sTarget;
      for (INT32 i = 0; i < l_Node.nbAttributes() && !l_bHasTarget; ++i)
      {
         const GXMLAttribute& l_Attribute = l_Node.m_attributeList[i];
         if (l_Attribute.m_sName == "Target")
         {
            l_sTarget = l_Attribute.m_value;
            l_bHasTarget = true;
         }
      }
      if (!l_bHasTarget)
         return false;
      CGFX_Model_3DS_Loader* l_pLoader = in_pContext->m_pGlobalData->m_p3dsLoader;
      // BUG: The exporter target is read above, but lookup uses the model's own name.
      INT32 l_iMesh = -1;
      for (INT32 i = 0; i < static_cast<INT32>(l_pLoader->Get_Nb_Mesh()) && l_iMesh < 0; ++i)
         if (in_pContext->m_pModel->Name() == l_pLoader->Get_Mesh(i)->m_Name)
            l_iMesh = i;
      if (l_iMesh < 0)
         return false;

      GMesh* l_pMesh = CreateMeshFrom3ds(l_pLoader->Get_Mesh(l_iMesh), in_pContext->m_pGlobalData->m_pRenderer, true, false);
      if (!l_pMesh)
         return false;
      const UINT32 l_iCount = l_pMorpher->Nb_Deform_Shapes();
      if (l_iCount >= MORPHER_MAX_DEFORM_COUNT)
         return false;
      l_pMorpher->Nb_Deform_Shapes(l_iCount + 1);
      const GShape& l_Shape = l_pMesh->Shape();
      l_pMorpher->Deform_Shape(l_iCount) = l_Shape;
      CGFX_Parameter& l_Factor = l_pMorpher->Get_Deforming_Factor(l_iCount);
      l_Factor = static_cast<REAL32>(_wtof(in_pContext->m_pXMLNode->Data().m_value.c_str()));
   }
   in_pContext->m_pParamConnection = l_pMorpher;
   GGlobalData* l_pGlobal = in_pContext->m_pGlobalData;
   in_pContext->m_iParamType = PARAM_DEFORMATION_FACTOR_0 + l_pGlobal->m_iDeformIndex;
   ++l_pGlobal->m_iDeformIndex;
   return true;
}

bool GImporter::ImportTransform(GContext* in_pContext)
{
   if (in_pContext->m_eParentID != ENodeID::Model || !in_pContext->m_pModel)
      return false;
   if (!in_pContext->m_pGlobalData->m_bCreateHierarchy)
      return true;

   CGFX_Transform_SRT_Itf* l_pTransform = in_pContext->m_pGlobalData->m_pRenderer->Create_Transform_SRT();
   if (!l_pTransform)
      return false;
   in_pContext->m_pModel->Set_Transform(l_pTransform);
   l_pTransform->Release();
   return true;
}

bool GImporter::ImportTransformItem(GContext* in_pContext)
{
   return in_pContext->m_eParentID == ENodeID::Transform;
}

bool GImporter::ImportTransformParam(GContext* in_pContext)
{
   if (!in_pContext->m_pModel)
      return false;
   CGFX_Transform_Itf* l_pTransform = in_pContext->m_pModel->Get_Transform();
   if (!l_pTransform)
      return false;
   if (l_pTransform->Type() != TYPE_TRANSFORM_SRT)
      return false;
   switch (in_pContext->m_eParentID)
   {
   case ENodeID::Translation: in_pContext->m_iParamType = PARAM_TRANSLATION_X; break;
   case ENodeID::Rotation:
      in_pContext->m_fNegate = -1.0f;
      in_pContext->m_iParamType = PARAM_ROTATION_X;
      break;
   case ENodeID::Scale: in_pContext->m_iParamType = PARAM_SCALE_X; break;
   default: return false;
   }
   in_pContext->m_pParamConnection = l_pTransform;
   switch (in_pContext->m_eID)
   {
   case ENodeID::XParam: break;
   case ENodeID::YParam: ++in_pContext->m_iParamType; break;
   case ENodeID::ZParam:
      if (in_pContext->m_eParentID == ENodeID::Translation)
         in_pContext->m_fNegate = -1.0f;
      else
         in_pContext->m_fNegate = 1.0f;
      in_pContext->m_iParamType += 2;
      break;
   default: return false;
   }
   const REAL32 l_fValue = in_pContext->m_fNegate *
      static_cast<REAL32>(_wtof(in_pContext->m_pXMLNode->Data().m_value.c_str()));
   l_pTransform->Parameter(static_cast<EParameter_Type>(in_pContext->m_iParamType)) = l_fValue;
   return true;
}

bool GImporter::ImportParam(GContext* in_pContext)
{
   switch (in_pContext->m_eParentID)
   {
   case ENodeID::Translation:
   case ENodeID::Rotation:
   case ENodeID::Scale:
      return ImportTransformParam(in_pContext);
   case ENodeID::Ambient:
   case ENodeID::Diffuse:
   case ENodeID::Specular:
   case ENodeID::Emissive:
      return ImportMaterialParam(in_pContext);
   default:
      return false;
   }
}

bool GImporter::ImportAnim(GContext* in_pContext)
{
   if (!in_pContext->m_pGlobalData->m_pAction)
      return false;
   if (!in_pContext->m_pParamConnection)
      return false;
   const GXMLNode& l_Node = in_pContext->m_pXMLNode->Data();
   bool l_bHasType = false;
   GString l_sType;
   for (INT32 i = 0; i < l_Node.nbAttributes() && !l_bHasType; ++i)
   {
      const GXMLAttribute& l_Attribute = l_Node.m_attributeList[i];
      if (l_Attribute.m_sName == "Type")
      {
         l_sType = l_Attribute.m_value;
         l_bHasType = true;
      }
   }
   if (!l_bHasType)
      return false;
   if (l_sType != "Bezier")
      return false;
   in_pContext->m_pAnimation = in_pContext->m_pGlobalData->m_pRenderer->Create_Animation_Cubic();
   if (!in_pContext->m_pAnimation)
      return false;
   in_pContext->m_pGlobalData->m_pAction->Add_Animation(in_pContext->m_pAnimation);
   in_pContext->m_pAnimation->Connect(in_pContext->m_pParamConnection, static_cast<EParameter_Type>(in_pContext->m_iParamType));
   in_pContext->m_pAnimation->Release();
   return true;
}

bool GImporter::ImportBezierKey(GContext* in_pContext)
{
   CGFX_Animation_Itf* l_pAnimation = in_pContext->m_pAnimation;
   if (!l_pAnimation)
      return false;
   if (l_pAnimation->Type() != TYPE_ANIMATION_CUBIC)
      return false;

   CGFX_Key_Cubic l_Key = {};
   const GXMLNode& l_Node = in_pContext->m_pXMLNode->Data();
   for (INT32 i = 0; i < l_Node.nbAttributes(); ++i)
   {
      const GXMLAttribute& l_Attribute = l_Node.m_attributeList[i];
      if (l_Attribute.m_sName == "Time")
      {
         l_Key.m_Time = static_cast<REAL32>(_wtof(l_Attribute.m_value.c_str()));
         l_Key.m_Time /= in_pContext->m_pGlobalData->m_fFrameRate;
      }
      else if (l_Attribute.m_sName == "Value")
      {
         l_Key.m_Value = static_cast<REAL32>(_wtof(l_Attribute.m_value.c_str())) * in_pContext->m_fNegate;
      }
      else if (l_Attribute.m_sName == "Intan")
      {
         l_Key.m_InTan = static_cast<REAL32>(_wtof(l_Attribute.m_value.c_str()));
         l_Key.m_InTan *= in_pContext->m_pGlobalData->m_fTanRatio;
      }
      else if (l_Attribute.m_sName == "Outtan")
      {
         l_Key.m_OutTan = static_cast<REAL32>(_wtof(l_Attribute.m_value.c_str()));
         l_Key.m_OutTan *= in_pContext->m_pGlobalData->m_fTanRatio;
      }
      else if (l_Attribute.m_sName == "Inlength")
         l_Key.m_InLength = static_cast<REAL32>(_wtof(l_Attribute.m_value.c_str()));
      else if (l_Attribute.m_sName == "Outlength")
         l_Key.m_OutLength = static_cast<REAL32>(_wtof(l_Attribute.m_value.c_str()));
   }
   static_cast<CGFX_Animation_Cubic_Itf*>(l_pAnimation)->Add_Key(l_Key);
   return true;
}

}
}
