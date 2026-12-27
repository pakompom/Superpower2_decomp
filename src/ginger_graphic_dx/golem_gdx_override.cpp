#include "golem_pch.hpp"

#include <d3d9.h>

#include "golem_gdx_material.h"
#include "golem_gdx_render_state_collection.h"
#include "golem_gdx_renderer.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_resource_factory.h"
#include "golem_gdx_texture_manager.h"
#include "golem_gdx_texture_sequence_controller.h"
#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_override_ps_cascade_itf.h"
#include "includes/GFX/golem_gfx_override_rstate_itf.h"
#include "includes/GFX/golem_gfx_override_tsampler_itf.h"
#include "includes/GFX/golem_gfx_override_txtr_seq_control_itf.h"
#include "includes/GFX/golem_gfx_transform_itf.h"

namespace GDX
{
   using namespace GFX;

   namespace
   {
      UINT32 g_InvalidOverrideRenderState;
   }

   class GOverrideRState : public GFX::GOverrideRState
   {
   public:
      GOverrideRState() : GFX::GOverrideRState(TYPE_OVERRIDE_RSTATE) {}

      virtual void Apply(SOverrideContext* in_Context)
      {
         for(UINT32 i = 0; i < m_Overrides.size(); ++i)
         {
            const UINT32 l_State = m_Overrides[i];
            g_Info.m_RenderDevice->SetRenderState(g_RenderStates[l_State], m_States[l_State]);
         }
         ++in_Context->m_RenderStateChanges;
      }
      virtual bool ClearAllOverrides()
      {
         m_Overrides.clear();
         return true;
      }
      virtual UINT32 NbRStateOverrides() { return static_cast<UINT32>(m_Overrides.size()); }
      virtual bool AddOverrideOnRState(ERenderStateType in_State)
      {
         if(in_State >= RSTATE_COUNT)
            return false;
         vector<UINT32>::iterator l_It = m_Overrides.begin();
         while(l_It != m_Overrides.end() && *l_It != static_cast<UINT32>(in_State))
            ++l_It;
         if(l_It == m_Overrides.end())
         {
            const UINT32 l_State = static_cast<UINT32>(in_State);
            m_Overrides.push_back(l_State);
         }
         return true;
      }
      virtual bool RemoveOverrideOnRState(ERenderStateType in_State)
      {
         vector<UINT32>::iterator l_It = m_Overrides.begin();
         while(l_It != m_Overrides.end() && *l_It != static_cast<UINT32>(in_State))
            ++l_It;
         if(l_It != m_Overrides.end())
         {
            m_Overrides.erase(l_It);
            return true;
         }
         return false;
      }
      virtual UINT32& OverridenRState(ERenderStateType in_State)
      {
         if(static_cast<UINT32>(in_State) >= RSTATE_COUNT)
            return g_InvalidOverrideRenderState;
         return m_States[in_State];
      }
      ~GOverrideRState() {}

   private:
      UINT32 m_States[RSTATE_COUNT];
      vector<UINT32> m_Overrides;
   };

   class GOverridePSCascade : public GFX::GOverridePSCascade
   {
      struct GStageTransform
      {
         UINT32 m_Stage;
         CGFX_Transform_Itf* m_pTransform;
         GStageTransform(UINT32 in_Stage, CGFX_Transform_Itf* in_pTransform)
            : m_Stage(in_Stage), m_pTransform(in_pTransform) {}
         bool operator==(UINT32 in_Stage) const { return m_Stage == in_Stage; }
      };
      typedef vector<GStageTransform> GStageTransforms;

   public:
      GOverridePSCascade() : GFX::GOverridePSCascade(TYPE_OVERRIDE_PS_CASCADE), m_UseColorFactor(false) {}

      virtual UINT32 Get_Nb_Parameters() const { return ARRAYSIZE(s_Parameters); }
      virtual EParameter_Type Parameter_Type(UINT32 in_Index) const
      {
         return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
      }
      virtual CGFX_Parameter& Parameter(UINT32 in_Index)
      {
         if(in_Index < ARRAYSIZE(s_Parameters))
            return s_Parameters[in_Index].Parameter(this);
         return g_Parameters.Dummy_Parameter();
      }
      virtual CGFX_Parameter& Parameter(EParameter_Type in_Type)
      {
         switch(in_Type)
         {
         case PARAM_COLOR_FACTOR_R: return m_ColorFactor.R;
         case PARAM_COLOR_FACTOR_G: return m_ColorFactor.G;
         case PARAM_COLOR_FACTOR_B: return m_ColorFactor.B;
         case PARAM_COLOR_FACTOR_A: return m_ColorFactor.A;
         }
         return g_Parameters.Dummy_Parameter();
      }
      virtual void Apply(SOverrideContext* in_Context)
      {
         if(m_UseColorFactor)
         {
            const GColorRGBInt l_Color(static_cast<GColorRGBReal>(m_ColorFactor));
            g_Info.m_RenderDevice->SetRenderState(D3DRS_TEXTUREFACTOR, TextureFactor(l_Color));
            ++in_Context->m_PixelShaderChanges;
         }
         for(UINT32 i = 0; i < m_Transforms.size(); ++i)
         {
            const UINT32 l_Stage = m_Transforms[i].m_Stage;
            CGFX_Transform_Itf* l_Transform = m_Transforms[i].m_pTransform;
            if(l_Transform)
            {
               l_Transform->Update();
               GMatrix4x4<REAL32> l_Matrix(l_Transform->Get_Matrix());
               l_Matrix(2, 0) = l_Matrix(3, 0);
               l_Matrix(2, 1) = l_Matrix(3, 1);
               l_Matrix(2, 2) = 1.f;
               l_Matrix(2, 3) = 0.f;
               g_Info.m_RenderDevice->SetTransform(static_cast<D3DTRANSFORMSTATETYPE>(D3DTS_TEXTURE0 + l_Stage),
                                            reinterpret_cast<const D3DMATRIX*>(&l_Matrix));
               g_Info.m_RenderDevice->SetTextureStageState(l_Stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_COUNT2);
            }
            else
            {
               g_Info.m_RenderDevice->SetTextureStageState(l_Stage, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
            }
            ++in_Context->m_PixelShaderChanges;
         }
      }
      virtual void UseColorFactorOverride(bool in_Use) { m_UseColorFactor = in_Use; }
      virtual bool UseColorFactorOverride() const { return m_UseColorFactor; }
      virtual CGFX_Color_Parameter& ColorFactorOverride() { return m_ColorFactor; }
      virtual bool AddUVTransformOverride(UINT32 in_Stage, CGFX_Transform_Itf* in_Transform)
      {
         GStageTransforms::iterator l_It = find(m_Transforms.begin(), m_Transforms.end(), in_Stage);
         if(l_It == m_Transforms.end())
         {
            const GStageTransform l_Transform(in_Stage, in_Transform);
            if(in_Transform)
               in_Transform->Inc_Ref();
            m_Transforms.push_back(l_Transform);
         }
         else
         {
            SAFE_RELEASE(l_It->m_pTransform);
            l_It->m_pTransform = in_Transform;
            if(in_Transform)
               in_Transform->Inc_Ref();
         }
         return true;
      }
      virtual bool RemoveUVTransformOverride(UINT32 in_Stage)
      {
         GStageTransforms::iterator l_It = m_Transforms.begin();
         while(l_It != m_Transforms.end() && l_It->m_Stage != in_Stage)
            ++l_It;
         if(l_It == m_Transforms.end())
            return false;
         SAFE_RELEASE(l_It->m_pTransform);
         m_Transforms.erase(l_It);
         return true;
      }
      virtual CGFX_Transform_Itf* UVTransformOverride(UINT32 in_Stage) const
      {
         GStageTransforms::const_iterator l_It = m_Transforms.begin();
         while(l_It != m_Transforms.end() && l_It->m_Stage != in_Stage)
            ++l_It;
         if(l_It == m_Transforms.end())
            return NULL;
         return l_It->m_pTransform;
      }
      virtual bool UVTransformIsOverriden(UINT32 in_Stage) const
      {
         GStageTransforms::const_iterator l_It = m_Transforms.begin();
         while(l_It != m_Transforms.end() && l_It->m_Stage != in_Stage)
            ++l_It;
         return l_It != m_Transforms.end() ? true : false;
      }

   protected:
      ~GOverridePSCascade()
      {
         for(UINT32 i = 0; i < m_Transforms.size(); ++i)
            SAFE_RELEASE(m_Transforms[i].m_pTransform);
      }

   private:
      static SShaderParameter s_Parameters[4];

      GStageTransforms m_Transforms;
      bool m_UseColorFactor;
      CGFX_Color_Parameter m_ColorFactor;
   };

   SShaderParameter GOverridePSCascade::s_Parameters[4] = {
      {PARAM_COLOR_FACTOR_R, offsetof(GOverridePSCascade, m_ColorFactor.R)},
      {PARAM_COLOR_FACTOR_G, offsetof(GOverridePSCascade, m_ColorFactor.G)},
      {PARAM_COLOR_FACTOR_B, offsetof(GOverridePSCascade, m_ColorFactor.B)},
      {PARAM_COLOR_FACTOR_A, offsetof(GOverridePSCascade, m_ColorFactor.A)},
   };

   class GOverrideTSampler : public GFX::GOverrideTSampler
   {
   public:
      GOverrideTSampler();

      virtual void Apply(SOverrideContext* in_Context)
      {
         GTextureSampler* l_Sampler = static_cast<GTextureSampler*>(in_Context->m_PixelShader->TextureSampler(m_SamplerIndex));
         if(l_Sampler)
         {
            STextureSamplerContext l_Context = {l_Sampler->Stage()};
            if((m_Overrides & ~TSOVERRIDE_TEXTURE) != 0)
               m_OverrideSampler->Apply(&l_Context);
            else if((m_Overrides & TSOVERRIDE_TEXTURE) != 0)
            {
               CGFX_Texture_Itf* l_Texture = m_OverrideSampler->Texture();
               g_Info.m_TextureManager->BindTexture(l_Texture, l_Context.m_Stage);
            }
            ++in_Context->m_TextureChanges;
         }
      }
      virtual bool OriginalTextureSamplerID(UINT32 in_Index)
      {
         m_SamplerIndex = in_Index;
         return true;
      }
      virtual UINT32 OriginalTextureSamplerID() { return m_SamplerIndex; }
      virtual bool ClearAllOverrides()
      {
         m_Overrides = 0;
         return true;
      }
      virtual bool AddOverrides(UINT32 in_Overrides)
      {
         m_Overrides |= in_Overrides & TSOVERRIDE_MASK;
         return true;
      }
      virtual UINT32 Overrides() { return m_Overrides; }
      virtual bool RemoveOverrides(UINT32 in_Overrides)
      {
         m_Overrides &= ~in_Overrides;
         return true;
      }
      virtual GFX::GTextureSampler* OverrideTextureSampler() { return m_OverrideSampler; }

   protected:
      ~GOverrideTSampler();

   private:
      UINT32 m_SamplerIndex;
      UINT32 m_Overrides;
      GFX::GTextureSampler* m_OverrideSampler;
   };

   class GOverrideTxtrSeqControl : public GFX::GOverrideTxtrSeqControl
   {
   public:
      GOverrideTxtrSeqControl();

      virtual void Apply(SOverrideContext* in_Context)
      {
         if(!m_Sequence)
            return;

         GTextureSampler* l_Sampler = NULL;
         for(UINT32 i = 0; i < in_Context->m_PixelShader->NbTextureSamplers() && !l_Sampler; ++i)
         {
            l_Sampler = static_cast<GTextureSampler*>(in_Context->m_PixelShader->TextureSampler(i));
            if(l_Sampler->Texture() != m_Sequence)
               l_Sampler = NULL;
         }

         if(l_Sampler)
         {
            const REAL32 l_Frame = m_SequenceFrame->Value();
            const UINT32 l_Stage = l_Sampler->Stage();
            *m_SequenceFrame = m_OverrideController->Frame();
            g_Info.m_TextureManager->BindTexture(m_Sequence, l_Stage);
            *m_SequenceFrame = l_Frame;
            ++in_Context->m_TextureChanges;
         }
      }
      virtual GFX::GTextureSequence* TextureSequence() { return m_Sequence; }
      virtual void TextureSequence(GFX::GTextureSequence* in_Sequence)
      {
         SAFE_RELEASE(m_Sequence);
         m_SequenceFrame = NULL;
         if(in_Sequence)
         {
            m_Sequence = in_Sequence;
            m_Sequence->Inc_Ref();
            m_SequenceFrame = &m_Sequence->Controller()->Frame();
         }
      }
      virtual GFX::GTextureSequenceController* OverrideController() { return m_OverrideController; }

   protected:
      ~GOverrideTxtrSeqControl();

   private:
      GFX::GTextureSequenceController* m_OverrideController;
      GFX::GTextureSequence* m_Sequence;
      CGFX_Parameter* m_SequenceFrame;
   };

   GOverrideTSampler::GOverrideTSampler()
      : GFX::GOverrideTSampler(TYPE_OVERRIDE_TSAMPLER), m_SamplerIndex(INVALID_INDEX),
        m_Overrides(0), m_OverrideSampler(new GTextureSampler)
   {
   }

   GOverrideTSampler::~GOverrideTSampler()
   {
      SAFE_RELEASE(m_OverrideSampler);
   }

   GOverrideTxtrSeqControl::GOverrideTxtrSeqControl()
      : GFX::GOverrideTxtrSeqControl(TYPE_OVERRIDE_TXTR_SEQ_CONTROL),
        m_OverrideController(new GTextureSequenceController), m_Sequence(NULL), m_SequenceFrame(NULL)
   {
   }

   GOverrideTxtrSeqControl::~GOverrideTxtrSeqControl()
   {
      SAFE_RELEASE(m_OverrideController);
      SAFE_RELEASE(m_Sequence);
   }

   static_assert(sizeof(GOverrideRState) == 0x94, "GDX render-state override layout");
   static_assert(sizeof(GOverridePSCascade) == 0x68, "GDX cascade shader override layout");
   static_assert(sizeof(GOverrideTSampler) == 0x50, "GDX texture sampler override layout");
   static_assert(sizeof(GOverrideTxtrSeqControl) == 0x50, "GDX sequence controller override layout");

   GFX::GOverrideRState* CreateOverrideRState() { return new GOverrideRState; }
   GFX::GOverridePSCascade* CreateOverridePSCascade() { return new GOverridePSCascade; }
}

GFX::GOverrideTSampler* CGDX_Renderer::CreateOverrideTSampler()
{
   return new GDX::GOverrideTSampler;
}

GFX::GOverrideTxtrSeqControl* CGDX_Renderer::CreateOverrideTxtrSeqControl()
{
   return new GDX::GOverrideTxtrSeqControl;
}
