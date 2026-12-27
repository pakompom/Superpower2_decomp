#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_action_itf.h"
#include "includes/GFX/golem_gfx_animation_constant_itf.h"
#include "includes/GFX/golem_gfx_animation_linear_itf.h"
#include "includes/GFX/golem_gfx_animation_static_itf.h"
#include "includes/GFX/golem_gfx_console_itf.h"
#include "includes/GFX/golem_gfx_default_shader_itf.h"
#include "includes/GFX/golem_gfx_helper.h"
#include "includes/GFX/golem_gfx_material_itf.h"
#include "includes/GFX/golem_gfx_mesh_itf.h"
#include "includes/GFX/golem_gfx_mesh_morpher_itf.h"
#include "includes/GFX/golem_gfx_model_itf.h"
#include "includes/GFX/golem_gfx_renderer_itf.h"
#include "includes/GFX/golem_gfx_texture_sequence_itf.h"
#include "includes/GFX/golem_gfx_track_itf.h"
#include "includes/GFX/golem_gfx_transform_2d_itf.h"
#include "includes/GFX/golem_gfx_transform_srt_itf.h"

CGFX_Model_Itf* CGFX_Helper::FindModel(CGFX_Model_Itf* in_pParent, const GString& in_sName)
{
   for (UINT32 i = 0; i < in_pParent->Get_Nb_Children(); ++i)
   {
      CGFX_Model_Itf* l_pChild = in_pParent->Get_Child(i);
      if (l_pChild->Name() == in_sName)
         return l_pChild;
   }
   return NULL;
}

CGFX_Model_Itf* CGFX_Helper::FindModelRecurse(CGFX_Model_Itf* in_pParent, const GString& in_sName)
{
   CGFX_Model_Itf* l_pModel = FindModel(in_pParent, in_sName);
   if (l_pModel)
      return l_pModel;

   for (UINT32 i = 0; i < in_pParent->Get_Nb_Children(); ++i)
   {
      l_pModel = FindModelRecurse(in_pParent->Get_Child(i), in_sName);
      if (l_pModel)
         return l_pModel;
   }
   return NULL;
}

void CGFX_Helper::ComputeBoundingBox(CGFX_Model_Itf* in_pModel, Geometry::GBox<REAL32>& out_BBox)
{
   GMatrix4x4<REAL32> l_Transform;
   l_Transform.LoadIdentity();
   if (!ComputeBoundingBox(in_pModel, out_BBox, l_Transform))
      out_BBox = Geometry::GBox<REAL32>();
}

bool CGFX_Helper::ComputeBoundingBox(CGFX_Model_Itf* in_pModel, Geometry::GBox<REAL32>& out_BBox,
                                    const GMatrix4x4<REAL32>& in_Transform)
{
   GMatrix4x4<REAL32> l_Transform(in_Transform);
   bool l_bFound = false;
   CGFX_Transform_Itf* l_pTransform = in_pModel->Get_Transform();
   if (l_pTransform)
   {
      l_pTransform->Update();
      l_pTransform->Update_Matrix(l_Transform);
   }

   CGFX_Primitive_Itf* l_pPrimitive = in_pModel->Get_Primitive();
   if (l_pPrimitive)
   {
      Geometry::GBox<REAL32> l_Box;
      switch (l_pPrimitive->Type())
      {
      case GFX::TYPE_MESH:
      case GFX::TYPE_MESH_COMPLEX:
      {
         l_bFound = ComputeBoundingBox(static_cast<GFX::GMesh*>(l_pPrimitive), l_Box);
         if (l_bFound)
         {
            GVector3D<REAL32> l_Corners[8];
            l_Box.Corners(l_Corners);
            const GVector3D<REAL32> l_FirstCorner = l_Transform * l_Corners[0];
            out_BBox = Geometry::GBox<REAL32>(l_FirstCorner);
            for (UINT32 i = 1; i < ARRAYSIZE(l_Corners); ++i)
               out_BBox.Union(l_Transform * l_Corners[i]);
         }
         break;
      }
      }
   }

   for (UINT32 i = 0; i < in_pModel->Get_Nb_Children(); ++i)
   {
      Geometry::GBox<REAL32> l_Box;
      if (ComputeBoundingBox(in_pModel->Get_Child(i), l_Box, l_Transform))
      {
         if (l_bFound)
            out_BBox.Union(l_Box);
         else
            out_BBox = l_Box;
         l_bFound = true;
      }
   }
   return l_bFound;
}

bool CGFX_Helper::ComputeBoundingBox(GFX::GMesh* in_pMesh, Geometry::GBox<REAL32>& out_BBox)
{
   if (in_pMesh)
   {
      const Geometry::GShape& l_Shape = in_pMesh->Shape();
      if (l_Shape.NbPositions())
      {
         out_BBox = Geometry::GBox<REAL32>(l_Shape.Position(0));
         for (UINT32 i = 1; i < l_Shape.NbPositions(); ++i)
            out_BBox.Union(l_Shape.Position(i));
         return true;
      }
   }
   return false;
}

bool CGFX_Helper::ScaleHierarchy(CGFX_Model_Itf* in_Model, REAL32 in_Scale)
{
   CGFX_Primitive_Itf* l_pPrimitive = in_Model->Get_Primitive();
   if (l_pPrimitive)
   {
      GFX::GMesh* l_pMesh = NULL;
      const UINT32 l_Type = l_pPrimitive->Type();
      if (l_Type == GFX::TYPE_MESH || l_Type == GFX::TYPE_MESH_COMPLEX)
         l_pMesh = static_cast<GFX::GMesh*>(l_pPrimitive);
      else if (l_Type == GFX::TYPE_MESH_MORPHER)
      {
         CGFX_Mesh_Morpher_Itf* l_pMorpher = static_cast<CGFX_Mesh_Morpher_Itf*>(l_pPrimitive);
         for (UINT32 i = 0; i < l_pMorpher->Nb_Deform_Shapes(); ++i)
         {
            for (UINT32 j = 0; j < l_pMorpher->Deform_Shape(i).NbPositions(); ++j)
               l_pMorpher->Deform_Shape(i).Position(j) *= in_Scale;
         }
         l_pMesh = l_pMorpher->Get_Initial_Mesh();
      }

      if (l_pMesh)
      {
         for (UINT32 i = 0; i < l_pMesh->Shape().NbPositions(); ++i)
            l_pMesh->Shape().Position(i) *= in_Scale;
      }
   }

   CGFX_Transform_Itf* l_pTransform = in_Model->Get_Transform();
   if (l_pTransform)
   {
      switch (l_pTransform->Type())
      {
      case GFX::TYPE_TRANSFORM_SRT:
      {
         CGFX_Transform_SRT_Itf* l_pSRT = static_cast<CGFX_Transform_SRT_Itf*>(l_pTransform);
         l_pSRT->Translation().X = l_pSRT->Translation().X * in_Scale;
         l_pSRT->Translation().Y = l_pSRT->Translation().Y * in_Scale;
         l_pSRT->Translation().Z = l_pSRT->Translation().Z * in_Scale;
         break;
      }
      case GFX::TYPE_TRANSFORM_2D:
      {
         CGFX_Transform_2D_Itf* l_p2D = static_cast<CGFX_Transform_2D_Itf*>(l_pTransform);
         l_p2D->Position().X = l_p2D->Position().X * in_Scale;
         l_p2D->Position().Y = l_p2D->Position().Y * in_Scale;
         break;
      }
      default:
      {
         GMatrix4x4<REAL32> l_Transform(l_pTransform->Get_Matrix());
         l_Transform(3, 0) *= in_Scale;
         l_Transform(3, 1) *= in_Scale;
         l_Transform(3, 2) *= in_Scale;
         l_pTransform->Set_Matrix(l_Transform);
         break;
      }
      }
   }

   for (UINT32 i = 0; i < in_Model->Get_Nb_Children(); ++i)
      ScaleHierarchy(in_Model->Get_Child(i), in_Scale);
   return true;
}

bool CGFX_Helper::ScaleAction(CGFX_Action_Itf* in_Action, REAL32 in_Scale)
{
   UINT32 l_iBufferSize = 256;
   // BUG: The temporary key buffer is never freed.
   UINT8* l_pBuffer = (UINT8*)malloc(l_iBufferSize);
   for (UINT32 i = 0; i < in_Action->Get_Nb_Animations(); ++i)
   {
      CGFX_Animation_Itf* l_pAnimation = in_Action->Get_Animation(i);
      const GFX::EParameter_Type l_Type = l_pAnimation->Get_Connected_Parameter_Type();
      if (l_Type == GFX::PARAM_TRANSLATION_X || l_Type == GFX::PARAM_TRANSLATION_Y ||
          l_Type == GFX::PARAM_TRANSLATION_Z || l_Type == GFX::PARAM_POSITION_X ||
          l_Type == GFX::PARAM_POSITION_Y)
      {
         const UINT32 l_iPitch = l_pAnimation->Get_Data_Pitch();
         const UINT32 l_iOffset = l_pAnimation->Get_Data_Value_Offset();
         if (l_iBufferSize < l_pAnimation->Get_Data_Size())
         {
            l_iBufferSize = l_pAnimation->Get_Data_Size();
            l_pBuffer = (UINT8*)realloc(l_pBuffer, l_iBufferSize);
         }
         l_pAnimation->Fill_Data(l_pBuffer);
         for (UINT32 j = 0; j < l_pAnimation->Get_Nb_Data_Keys(); ++j)
            *reinterpret_cast<REAL32*>(l_pBuffer + l_iOffset + j * l_iPitch) *= in_Scale;
         l_pAnimation->Setup_Data(l_pBuffer, l_pAnimation->Get_Data_Size());
      }
   }
   return true;
}

void CGFX_Helper::AdjustActionLength(CGFX_Action_Itf* in_pAction)
{
   if (!in_pAction)
      return;

   REAL32 l_Length = in_pAction->Length();
   UINT32 l_iBufferSize = 1024;
   // BUG: Only buffers replaced during growth are deleted.
   UINT8* l_pBuffer = new UINT8[l_iBufferSize];
   for (UINT32 i = 0; i < in_pAction->Get_Nb_Animations(); ++i)
   {
      CGFX_Animation_Itf* l_pAnimation = in_pAction->Get_Animation(i);
      const UINT32 l_iKeys = l_pAnimation->Get_Nb_Data_Keys();
      if (l_iKeys)
      {
         const UINT32 l_iPitch = l_pAnimation->Get_Data_Pitch();
         if (l_iPitch)
         {
            if (l_iBufferSize < l_pAnimation->Get_Data_Size())
            {
               l_iBufferSize = l_pAnimation->Get_Data_Size();
               SAFE_DELETE_ARRAY(l_pBuffer);
               l_pBuffer = new UINT8[5 * l_iBufferSize / 4];
            }
            l_pAnimation->Fill_Data(l_pBuffer);
            const REAL32 l_LastTime = *reinterpret_cast<REAL32*>(l_pBuffer + l_iPitch * (l_iKeys - 1));
            l_Length = max(l_Length, l_LastTime);
         }
      }
   }
   in_pAction->Length(l_Length);
}

GFX::GMaterial* CGFX_Helper::CreateCompleteMaterial(GFX::EVSType in_VSType, GFX::EPSType in_PSType,
                                                   GFX::GDefaultVertexShader** out_pVShader,
                                                   GFX::GCascadePixelShader** out_pPShader)
{
   GFX::GMaterial* l_pMaterial = m_pRenderer->CreateMaterial();
   l_pMaterial->NbPasses(1);
   GFX::GDefaultVertexShader* l_pVShader = m_pRenderer->CreateDefaultVertexShader();
   l_pMaterial->VertexShader(0, l_pVShader);
   l_pVShader->Diffuse() = GColorRGBReal(1.f, 1.f, 1.f, 1.f);
   l_pVShader->Specular() = GColorRGBReal(1.f, 1.f, 1.f, 1.f);
   l_pVShader->Ambient() = GColorRGBReal(1.f, 1.f, 1.f, 1.f);
   l_pVShader->Emissive() = GColorRGBReal(0.f, 0.f, 0.f, 0.f);
   l_pVShader->Power() = 0.f;
   CGFX_Parameter& l_LightEnable = l_pVShader->LightEnable();
   if (in_VSType == GFX::VSTYPE_DEF_LIGHT)
      l_LightEnable = 1.f;
   else
      l_LightEnable = 0.f;
   l_pVShader->SpecularEnable() = 0.f;
   l_pVShader->DiffuseSource(GFX::SOURCE_COLOR_DIFFUSE);
   l_pVShader->SpecularSource(GFX::SOURCE_COLOR_SPECULAR);
   l_pVShader->EmissiveSource(GFX::SOURCE_MATERIAL);
   l_pVShader->AmbientSource(GFX::SOURCE_MATERIAL);

   GFX::GCascadePixelShader* l_pPShader = CreateCascadeShader(in_PSType);
   l_pMaterial->PixelShader(0, l_pPShader);
   if (out_pVShader)
      *out_pVShader = l_pVShader;
   else
      l_pVShader->Release();
   if (out_pPShader)
      *out_pPShader = l_pPShader;
   else if (l_pPShader)
      l_pPShader->Release();
   return l_pMaterial;
}

GFX::GCascadePixelShader* CGFX_Helper::CreateCascadeShader(GFX::EPSType in_PSType)
{
   if (in_PSType >= GFX::PSTYPE_COUNT)
      return NULL;

   GFX::GCascadePixelShader* l_pShader = m_pRenderer->CreateCascadePixelShader();
   switch (in_PSType)
   {
   case GFX::PSTYPE_DEF_DIFFUSE:
   {
      l_pShader->NbStages(1);
      GFX::GCascadeStage* l_pStage = l_pShader->Stage(0);
      l_pStage->ColorOperation(GFX::OPERATOR_SELECT_ARG_2);
      l_pStage->ColorArgument2(GFX::ARG_DIFFUSE);
      l_pStage->AlphaOperation(GFX::OPERATOR_SELECT_ARG_2);
      l_pStage->AlphaArgument2(GFX::ARG_DIFFUSE);
      l_pStage->Destination(GFX::ARG_DEST_CURRENT);
      break;
   }
   case GFX::PSTYPE_DEF_FACTOR:
   {
      l_pShader->NbStages(1);
      GFX::GCascadeStage* l_pStage = l_pShader->Stage(0);
      l_pStage->ColorOperation(GFX::OPERATOR_SELECT_ARG_2);
      l_pStage->ColorArgument2(GFX::ARG_COLOR_FACTOR);
      l_pStage->AlphaOperation(GFX::OPERATOR_SELECT_ARG_2);
      l_pStage->AlphaArgument2(GFX::ARG_COLOR_FACTOR);
      l_pStage->Destination(GFX::ARG_DEST_CURRENT);
      break;
   }
   case GFX::PSTYPE_DEF_SIMPLE_TXTR:
   {
      l_pShader->NbStages(1);
      l_pShader->NbTextureSamplers(1);
      GFX::GCascadeStage* l_pStage = l_pShader->Stage(0);
      l_pStage->ColorOperation(GFX::OPERATOR_MULTIPLY);
      l_pStage->ColorArgument1(GFX::ARG_TEXTURE);
      l_pStage->ColorArgument2(GFX::ARG_DIFFUSE);
      l_pStage->AlphaOperation(GFX::OPERATOR_MULTIPLY);
      l_pStage->AlphaArgument1(GFX::ARG_TEXTURE);
      l_pStage->AlphaArgument2(GFX::ARG_DIFFUSE);
      l_pStage->Destination(GFX::ARG_DEST_CURRENT);
      l_pStage->StageSampler(0);
      break;
   }
   case GFX::PSTYPE_DEF_DUAL_TXTR:
   {
      l_pShader->NbStages(2);
      l_pShader->NbTextureSamplers(2);
      GFX::GCascadeStage* l_pStage = l_pShader->Stage(0);
      l_pStage->ColorOperation(GFX::OPERATOR_MULTIPLY);
      l_pStage->ColorArgument1(GFX::ARG_TEXTURE);
      l_pStage->ColorArgument2(GFX::ARG_DIFFUSE);
      l_pStage->AlphaOperation(GFX::OPERATOR_MULTIPLY);
      l_pStage->AlphaArgument1(GFX::ARG_TEXTURE);
      l_pStage->AlphaArgument2(GFX::ARG_DIFFUSE);
      l_pStage->Destination(GFX::ARG_DEST_CURRENT);
      l_pStage->StageSampler(0);

      l_pStage = l_pShader->Stage(1);
      l_pStage->ColorOperation(GFX::OPERATOR_MULTIPLY);
      l_pStage->ColorArgument1(GFX::ARG_TEXTURE);
      l_pStage->ColorArgument2(GFX::ARG_CURRENT);
      l_pStage->AlphaOperation(GFX::OPERATOR_MULTIPLY);
      l_pStage->AlphaArgument1(GFX::ARG_TEXTURE);
      l_pStage->AlphaArgument2(GFX::ARG_CURRENT);
      l_pStage->Destination(GFX::ARG_DEST_CURRENT);
      l_pStage->StageSampler(1);
      break;
   }
   }
   return l_pShader;
}

CGFX_Track_Itf* CGFX_Helper::CreateConsoleCarretAnimation(CGFX_Console_Itf* in_Console,
                                                        REAL32 in_VisibleTime, REAL32 in_NonVisibleTime)
{
   if (!in_Console)
      return NULL;

   CGFX_Track_Itf* l_pTrack = m_pRenderer->Create_Track();
   CGFX_Action_Itf* l_pAction = m_pRenderer->Create_Action();
   if (in_NonVisibleTime <= 0.f)
   {
      CGFX_Animation_Static_Itf* l_pStatic = m_pRenderer->Create_Animation_Static();
      l_pStatic->Connect(in_Console, GFX::PARAM_VISIBILITY);
      l_pStatic->Value() = 1.f;
      l_pAction->Add_Animation(l_pStatic);
      l_pAction->Length(1.f);
      l_pStatic->Release();
   }
   else if (in_VisibleTime <= 0.f)
   {
      CGFX_Animation_Static_Itf* l_pStatic = m_pRenderer->Create_Animation_Static();
      l_pStatic->Connect(in_Console, GFX::PARAM_VISIBILITY);
      l_pStatic->Value() = 0.f;
      l_pAction->Add_Animation(l_pStatic);
      l_pAction->Length(1.f);
      l_pStatic->Release();
   }
   else
   {
      CGFX_Animation_Constant_Itf* l_pConstant = m_pRenderer->Create_Animation_Constant();
      l_pConstant->Connect(in_Console, GFX::PARAM_VISIBILITY);
      CGFX_Key_Constant l_Keys[2] = {{0.f, 1.f}, {in_VisibleTime, 0.f}};
      l_pConstant->Setup_Keys(l_Keys, 2);
      l_pAction->Add_Animation(l_pConstant);
      l_pAction->Length(in_VisibleTime + in_NonVisibleTime);
      l_pConstant->Release();
   }
   l_pTrack->Set_Action(l_pAction);
   l_pTrack->Playback_Count(0.f);
   l_pAction->Release();
   return l_pTrack;
}

CGFX_Animation_Linear_Itf* CGFX_Helper::AnimateTextureSequence(GFX::GTextureSequence* in_pSequence,
                                                               GFX::GTextureSequenceController* in_pController,
                                                               REAL32 in_fFrameRate, REAL32 in_fStartTime)
{
   if (in_pSequence)
   {
      CGFX_Animation_Linear_Itf* l_pAnimation = m_pRenderer->Create_Animation_Linear();
      in_pController->AnimateByFrame(false);
      CGFX_Key_Linear l_Keys[2] = {{in_fStartTime, 0.f}, {in_pSequence->NbFrames() / in_fFrameRate + in_fStartTime, 1.f}};
      l_pAnimation->Setup_Keys(l_Keys, 2);
      l_pAnimation->Connect(in_pController, GFX::PARAM_FRAME);
      return l_pAnimation;
   }
   return NULL;
}
