#include "golem_pch.hpp"
#include <d3d9.h>

#include "golem_gdx_cascade_stage.h"
#include "golem_gdx_renderer_context.h"
#include "includes/GFX/golem_gfx_transform_itf.h"

namespace GDX
{
   using namespace GFX;

   static_assert(sizeof(GMatrix4x4<REAL32>) == sizeof(D3DMATRIX), "Direct3D matrix layout");

   extern const DWORD g_CascadeOperations[OPERATOR_COUNT] = {
      D3DTOP_DISABLE,
      D3DTOP_SELECTARG1,
      D3DTOP_SELECTARG2,
      D3DTOP_ADD,
      D3DTOP_ADDSIGNED,
      D3DTOP_ADDSIGNED2X,
      D3DTOP_SUBTRACT,
      D3DTOP_MODULATE,
      D3DTOP_MODULATE2X,
      D3DTOP_MODULATE4X,
      D3DTOP_BLENDDIFFUSEALPHA,
      D3DTOP_BLENDTEXTUREALPHA,
      D3DTOP_BLENDFACTORALPHA,
      D3DTOP_BLENDCURRENTALPHA,
      D3DTOP_DOTPRODUCT3,
      D3DTOP_MULTIPLYADD,
      D3DTOP_LERP
   };

   extern const DWORD g_CascadeArguments[ARG_COUNT] = {
      D3DTA_CURRENT,
      D3DTA_DIFFUSE,
      D3DTA_SPECULAR,
      D3DTA_TEXTURE,
      D3DTA_TEMP,
      D3DTA_TFACTOR
   };

   extern const DWORD g_CascadeDestinations[ARG_DEST_COUNT] = {
      D3DTA_CURRENT,
      D3DTA_TEMP
   };

   static const UINT32 g_ArgumentModifiers = ARG_MOD_ALPHA_REPLICATE | ARG_MOD_COMPLEMENT;

   static DWORD Direct3DArgument(ECascadeArgument in_Argument)
   {
      const DWORD l_Modifiers = (in_Argument & ARG_MOD_ALPHA_REPLICATE) |
                               ((static_cast<UINT32>(in_Argument) >> 2) &
                                (ARG_MOD_COMPLEMENT >> 2));
      return g_CascadeArguments[in_Argument & ~g_ArgumentModifiers] | (l_Modifiers >> 9);
   }

   GCascadeStage::GCascadeStage()
      : m_ColorOperation(OPERATOR_NONE)
      , m_ColorArgument0(ARG_DIFFUSE)
      , m_ColorArgument1(ARG_DIFFUSE)
      , m_ColorArgument2(ARG_DIFFUSE)
      , m_AlphaOperation(OPERATOR_NONE)
      , m_AlphaArgument0(ARG_DIFFUSE)
      , m_AlphaArgument1(ARG_DIFFUSE)
      , m_AlphaArgument2(ARG_DIFFUSE)
      , m_Destination(ARG_DEST_CURRENT)
      , m_iStageSampler(INVALID_INDEX)
      , m_pTransform(NULL)
      , m_TransformType(TRANSFORM_TYPE_DEFAULT)
      , m_iTextureCoordIndex(0)
      , m_bUsesSampler(false)
   {
   }

   GCascadeStage::GCascadeStage(const GCascadeStage& in_Stage)
      : m_ColorOperation(in_Stage.m_ColorOperation)
      , m_ColorArgument0(in_Stage.m_ColorArgument0)
      , m_ColorArgument1(in_Stage.m_ColorArgument1)
      , m_ColorArgument2(in_Stage.m_ColorArgument2)
      , m_AlphaOperation(in_Stage.m_AlphaOperation)
      , m_AlphaArgument0(in_Stage.m_AlphaArgument0)
      , m_AlphaArgument1(in_Stage.m_AlphaArgument1)
      , m_AlphaArgument2(in_Stage.m_AlphaArgument2)
      , m_Destination(in_Stage.m_Destination)
      , m_iStageSampler(in_Stage.m_iStageSampler)
      , m_pTransform(in_Stage.m_pTransform)
      , m_TransformType(in_Stage.m_TransformType)
      , m_iTextureCoordIndex(in_Stage.m_iTextureCoordIndex)
      , m_bUsesSampler(in_Stage.m_bUsesSampler)
   {
      if (m_pTransform)
         m_pTransform->Inc_Ref();
   }

   GCascadeStage::~GCascadeStage()
   {
      SAFE_RELEASE(m_pTransform);
   }

   GCascadeStage& GCascadeStage::operator=(const GCascadeStage& in_Stage)
   {
      m_ColorOperation = in_Stage.m_ColorOperation;
      m_ColorArgument0 = in_Stage.m_ColorArgument0;
      m_ColorArgument1 = in_Stage.m_ColorArgument1;
      m_ColorArgument2 = in_Stage.m_ColorArgument2;
      m_AlphaOperation = in_Stage.m_AlphaOperation;
      m_AlphaArgument0 = in_Stage.m_AlphaArgument0;
      m_AlphaArgument1 = in_Stage.m_AlphaArgument1;
      m_AlphaArgument2 = in_Stage.m_AlphaArgument2;
      m_Destination = in_Stage.m_Destination;
      m_iStageSampler = in_Stage.m_iStageSampler;
      if (m_pTransform != in_Stage.m_pTransform)
         Transform(in_Stage.m_pTransform);
      m_TransformType = in_Stage.m_TransformType;
      m_iTextureCoordIndex = in_Stage.m_iTextureCoordIndex;
      m_bUsesSampler = in_Stage.m_bUsesSampler;
      return *this;
   }

   bool GCascadeStage::ColorOperation(ECascadeOperator in_ColorOperation)
   {
      if (in_ColorOperation >= OPERATOR_COUNT)
         return false;

      m_ColorOperation = in_ColorOperation;
      return true;
   }

   ECascadeOperator GCascadeStage::ColorOperation()
   {
      return m_ColorOperation;
   }

   // The shipping renderer checks modifier bits on this slot and on the alpha arguments.
   bool GCascadeStage::ColorArgument0(ECascadeArgument in_ColorArgument0)
   {
      if ((in_ColorArgument0 & g_ArgumentModifiers) >= ARG_COUNT)
         return false;

      m_ColorArgument0 = in_ColorArgument0;
      return true;
   }

   ECascadeArgument GCascadeStage::ColorArgument0()
   {
      return m_ColorArgument0;
   }

   bool GCascadeStage::ColorArgument1(ECascadeArgument in_ColorArgument1)
   {
      if ((in_ColorArgument1 & ~g_ArgumentModifiers) >= ARG_COUNT)
         return false;

      m_ColorArgument1 = in_ColorArgument1;
      return true;
   }

   ECascadeArgument GCascadeStage::ColorArgument1()
   {
      return m_ColorArgument1;
   }

   bool GCascadeStage::ColorArgument2(ECascadeArgument in_ColorArgument2)
   {
      if ((in_ColorArgument2 & ~g_ArgumentModifiers) >= ARG_COUNT)
         return false;

      m_ColorArgument2 = in_ColorArgument2;
      return true;
   }

   ECascadeArgument GCascadeStage::ColorArgument2()
   {
      return m_ColorArgument2;
   }

   bool GCascadeStage::AlphaOperation(ECascadeOperator in_AlphaOperation)
   {
      if (in_AlphaOperation >= OPERATOR_COUNT)
         return false;

      m_AlphaOperation = in_AlphaOperation;
      return true;
   }

   ECascadeOperator GCascadeStage::AlphaOperation()
   {
      return m_AlphaOperation;
   }

   bool GCascadeStage::AlphaArgument0(ECascadeArgument in_AlphaArgument0)
   {
      if ((in_AlphaArgument0 & g_ArgumentModifiers) >= ARG_COUNT)
         return false;

      m_AlphaArgument0 = in_AlphaArgument0;
      return true;
   }

   ECascadeArgument GCascadeStage::AlphaArgument0()
   {
      return m_AlphaArgument0;
   }

   bool GCascadeStage::AlphaArgument1(ECascadeArgument in_AlphaArgument1)
   {
      if ((in_AlphaArgument1 & g_ArgumentModifiers) >= ARG_COUNT)
         return false;

      m_AlphaArgument1 = in_AlphaArgument1;
      return true;
   }

   ECascadeArgument GCascadeStage::AlphaArgument1()
   {
      return m_AlphaArgument1;
   }

   bool GCascadeStage::AlphaArgument2(ECascadeArgument in_AlphaArgument2)
   {
      if ((in_AlphaArgument2 & g_ArgumentModifiers) >= ARG_COUNT)
         return false;

      m_AlphaArgument2 = in_AlphaArgument2;
      return true;
   }

   ECascadeArgument GCascadeStage::AlphaArgument2()
   {
      return m_AlphaArgument2;
   }

   bool GCascadeStage::Destination(ECascadeDestination in_Destination)
   {
      if (in_Destination >= ARG_DEST_COUNT)
         return false;

      m_Destination = in_Destination;
      return true;
   }

   ECascadeDestination GCascadeStage::Destination()
   {
      return m_Destination;
   }

   bool GCascadeStage::TransformType(ECascadeTransformType in_TransformType)
   {
      if (in_TransformType >= TRANSFORM_TYPE_COUNT)
         return false;

      m_TransformType = in_TransformType;
      return true;
   }

   ECascadeTransformType GCascadeStage::TransformType()
   {
      return m_TransformType;
   }

   bool GCascadeStage::TextureCoordIndex(UINT32 in_TextureCoordIndex)
   {
      m_iTextureCoordIndex = in_TextureCoordIndex;
      return true;
   }

   UINT32 GCascadeStage::TextureCoordIndex()
   {
      return m_iTextureCoordIndex;
   }

   bool GCascadeStage::StageSampler(UINT32 in_StageSampler)
   {
      m_iStageSampler = in_StageSampler;
      return true;
   }

   UINT32 GCascadeStage::StageSampler()
   {
      return m_iStageSampler;
   }

   CGFX_Transform_Itf* GCascadeStage::Transform()
   {
      return m_pTransform;
   }

   bool GCascadeStage::Transform(CGFX_Transform_Itf* in_pTransform)
   {
      SAFE_RELEASE(m_pTransform);
      if (in_pTransform)
      {
         m_pTransform = in_pTransform;
         m_pTransform->Inc_Ref();
      }

      return true;
   }

   bool GCascadeStage::UsesSampler() const
   {
      return m_bUsesSampler;
   }

   bool GCascadeStage::Apply(UINT32 in_iStage, UINT32 in_iSamplerCount)
   {
      m_bUsesSampler = false;
      if (((m_ColorArgument0 & ~g_ArgumentModifiers) == ARG_TEXTURE ||
           (m_ColorArgument1 & ~g_ArgumentModifiers) == ARG_TEXTURE ||
           (m_ColorArgument2 & ~g_ArgumentModifiers) == ARG_TEXTURE ||
           (m_AlphaArgument0 & ~g_ArgumentModifiers) == ARG_TEXTURE ||
           (m_AlphaArgument1 & ~g_ArgumentModifiers) == ARG_TEXTURE ||
           (m_AlphaArgument2 & ~g_ArgumentModifiers) == ARG_TEXTURE) &&
          m_iStageSampler < in_iSamplerCount)
      {
         m_bUsesSampler = true;
      }

      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_COLOROP, g_CascadeOperations[m_ColorOperation]);
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_COLORARG0, Direct3DArgument(m_ColorArgument0));
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_COLORARG1, Direct3DArgument(m_ColorArgument1));
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_COLORARG2, Direct3DArgument(m_ColorArgument2));
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_ALPHAOP, g_CascadeOperations[m_AlphaOperation]);
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_ALPHAARG0, Direct3DArgument(m_AlphaArgument0));
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_ALPHAARG1, Direct3DArgument(m_AlphaArgument1));
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_ALPHAARG2, Direct3DArgument(m_AlphaArgument2));
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_RESULTARG, g_CascadeDestinations[m_Destination]);
      g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_TEXCOORDINDEX, m_iTextureCoordIndex);
      if (m_bUsesSampler && m_pTransform)
         g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
      else
         g_Info.m_RenderDevice->SetTextureStageState(in_iStage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
      return true;
   }

   bool GCascadeStage::UpdateTransform(UINT32 in_iStage)
   {
      if (m_bUsesSampler && m_pTransform)
      {
         m_pTransform->Update();
         GMatrix4x4<REAL32> l_Matrix(m_pTransform->Get_Matrix());
         l_Matrix(2, 0) = l_Matrix(3, 0);
         l_Matrix(2, 1) = l_Matrix(3, 1);
         l_Matrix(2, 2) = 1.0f;
         l_Matrix(2, 3) = 0.0f;
         g_Info.m_RenderDevice->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + in_iStage),
                                      reinterpret_cast<const D3DMATRIX*>(&l_Matrix));
      }
      return true;
   }
}
