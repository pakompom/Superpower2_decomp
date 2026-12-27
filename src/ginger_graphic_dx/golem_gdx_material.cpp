#include "golem_pch.hpp"

#include <d3d9.h>

#include "golem_gdx_cascade_stage.h"
#include "golem_gdx_material.h"
#include "golem_gdx_render_context.h"
#include "golem_gdx_render_state_collection.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_resource_factory.h"
#include "golem_gdx_texture_manager.h"
#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_model_itf.h"
#include "includes/GFX/golem_gfx_override_itf.h"
#include "includes/GFX/golem_gfx_texture_itf.h"

namespace GDX
{
   using namespace GFX;

   namespace
   {
      const D3DTEXTUREFILTERTYPE g_FilterTypes[] = {D3DTEXF_NONE, D3DTEXF_POINT, D3DTEXF_LINEAR};
      const D3DTEXTUREADDRESS g_AddressModes[] = {D3DTADDRESS_WRAP, D3DTADDRESS_MIRROR, D3DTADDRESS_CLAMP,
                                                D3DTADDRESS_BORDER, D3DTADDRESS_MIRRORONCE};

      DWORD ColorValue(CGFX_Color_Parameter& in_Color)
      {
         DWORD l_Value;
         GPixelManager::ConvertFromRGBReal(static_cast<GColorRGBReal>(in_Color), PIXELFMT_A8R8G8B8, &l_Value);
         return l_Value;
      }
   }

   GTextureSampler::GTextureSampler()
      : GFX::GTextureSampler(TYPE_TEXTURE_SAMPLER), m_MagFilter(FILTER_POINT), m_MinFilter(FILTER_POINT),
        m_AddressU(ADDRESS_WRAP), m_AddressV(ADDRESS_WRAP), m_AddressW(ADDRESS_WRAP)
   {
      m_BorderColor = GColorRGBReal(0.f, 0.f, 0.f, 1.f);
      m_Texture = NULL;
      m_Stage = INVALID_INDEX;
   }

   UINT32 GTextureSampler::Get_Nb_Parameters() const { return ARRAYSIZE(s_Parameters); }

   EParameter_Type GTextureSampler::Parameter_Type(UINT32 in_Index) const
   {
      return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
   }

   CGFX_Parameter& GTextureSampler::Parameter(EParameter_Type in_Type)
   {
      // The renderer's typed sampler lookup accepts color-factor IDs.
      switch (in_Type)
      {
      case PARAM_COLOR_FACTOR_R: return m_BorderColor.R;
      case PARAM_COLOR_FACTOR_G: return m_BorderColor.G;
      case PARAM_COLOR_FACTOR_B: return m_BorderColor.B;
      case PARAM_COLOR_FACTOR_A: return m_BorderColor.A;
      default: return g_Parameters.Dummy_Parameter();
      }
   }

   CGFX_Parameter& GTextureSampler::Parameter(UINT32 in_Index)
   {
      if (in_Index < ARRAYSIZE(s_Parameters))
         return s_Parameters[in_Index].Parameter(this);
      return g_Parameters.Dummy_Parameter();
   }

   bool GTextureSampler::Texture(CGFX_Texture_Itf* in_Texture)
   {
      SAFE_RELEASE(m_Texture);
      if (in_Texture)
      {
         m_Texture = in_Texture;
         m_Texture->Inc_Ref();
      }
      return true;
   }

   CGFX_Texture_Itf* GTextureSampler::Texture() { return m_Texture; }

   bool GTextureSampler::MagnificationFilter(EFilterType in_Filter)
   {
      if (in_Filter >= FILTER_COUNT)
         return false;
      m_MagFilter = in_Filter;
      return true;
   }

   EFilterType GTextureSampler::MagnificationFilter() { return m_MagFilter; }

   bool GTextureSampler::MinificationFilter(EFilterType in_Filter)
   {
      if (in_Filter >= FILTER_COUNT)
         return false;
      m_MinFilter = in_Filter;
      return true;
   }

   EFilterType GTextureSampler::MinificationFilter() { return m_MinFilter; }

   bool GTextureSampler::AddressingModeU(EAddressingMode in_Mode)
   {
      if (in_Mode >= ADDRESS_COUNT)
         return false;
      m_AddressU = in_Mode;
      return true;
   }

   EAddressingMode GTextureSampler::AddressingModeU() { return m_AddressU; }

   bool GTextureSampler::AddressingModeV(EAddressingMode in_Mode)
   {
      if (in_Mode >= ADDRESS_COUNT)
         return false;
      m_AddressV = in_Mode;
      return true;
   }

   EAddressingMode GTextureSampler::AddressingModeV() { return m_AddressV; }

   bool GTextureSampler::AddressingModeW(EAddressingMode in_Mode)
   {
      if (in_Mode >= ADDRESS_COUNT)
         return false;
      m_AddressW = in_Mode;
      return true;
   }

   EAddressingMode GTextureSampler::AddressingModeW() { return m_AddressW; }

   CGFX_Color_Parameter& GTextureSampler::BorderColor() { return m_BorderColor; }

   void GTextureSampler::Apply(STextureSamplerContext* in_Context)
   {
      m_Stage = in_Context->m_Stage;
      g_Info.m_TextureManager->BindTexture(m_Texture, m_Stage);
      g_Info.m_RenderDevice->SetSamplerState(m_Stage, D3DSAMP_BORDERCOLOR, ColorValue(m_BorderColor));
      g_Info.m_RenderDevice->SetSamplerState(m_Stage, D3DSAMP_ADDRESSU, g_AddressModes[m_AddressU]);
      g_Info.m_RenderDevice->SetSamplerState(m_Stage, D3DSAMP_ADDRESSV, g_AddressModes[m_AddressV]);
      g_Info.m_RenderDevice->SetSamplerState(m_Stage, D3DSAMP_ADDRESSW, g_AddressModes[m_AddressW]);
      g_Info.m_RenderDevice->SetSamplerState(m_Stage, D3DSAMP_MAGFILTER, g_FilterTypes[m_MagFilter]);
      g_Info.m_RenderDevice->SetSamplerState(m_Stage, D3DSAMP_MINFILTER, g_FilterTypes[m_MinFilter]);
   }

   GTextureSampler::~GTextureSampler() { SAFE_RELEASE(m_Texture); }

   SShaderParameter GTextureSampler::s_Parameters[4] = {
      {PARAM_BORDER_COLOR_R, offsetof(GTextureSampler, m_BorderColor.R)},
      {PARAM_BORDER_COLOR_G, offsetof(GTextureSampler, m_BorderColor.G)},
      {PARAM_BORDER_COLOR_B, offsetof(GTextureSampler, m_BorderColor.B)},
      {PARAM_BORDER_COLOR_A, offsetof(GTextureSampler, m_BorderColor.A)},
   };

   class GTextureSamplers
   {
   public:
      ~GTextureSamplers();
      bool Resize(UINT32 in_Count);
      UINT32 Size() const { return static_cast<UINT32>(m_Samplers.size()); }
      GTextureSampler* operator[](UINT32 in_Index) const { return m_Samplers[in_Index]; }
      GTextureSampler* At(UINT32 in_Index) const
      {
         const vector<GTextureSampler*>::const_iterator l_Begin = m_Samplers.begin();
         if (in_Index >= static_cast<UINT32>(m_Samplers.end() - l_Begin))
            return NULL;
         return l_Begin[in_Index];
      }

   private:
      vector<GTextureSampler*> m_Samplers;
   };

   GTextureSamplers::~GTextureSamplers()
   {
      for (UINT32 i = 0; i < m_Samplers.size(); ++i)
         SAFE_RELEASE(m_Samplers[i]);
   }

   bool GTextureSamplers::Resize(UINT32 in_Count)
   {
      const UINT32 l_OldCount = static_cast<UINT32>(m_Samplers.size());
      if (in_Count > l_OldCount)
      {
         m_Samplers.resize(in_Count);
         for (UINT32 i = l_OldCount; i < in_Count; ++i)
            m_Samplers[i] = new GTextureSampler;
      }
      else
      {
         for (UINT32 i = in_Count; i < l_OldCount; ++i)
            SAFE_RELEASE(m_Samplers[i]);
         m_Samplers.resize(in_Count);
      }
      return true;
   }

   class GDefaultVertexShader : public GFX::GDefaultVertexShader
   {
   public:
      GDefaultVertexShader()
         : GFX::GDefaultVertexShader(TYPE_DEFAULT_VERTEX_SHADER)
      {
         m_Diffuse = GColorRGBReal(1.f, 1.f, 1.f, 1.f);
         m_Specular = m_Diffuse;
         m_Ambient = m_Diffuse;
         m_Emissive = GColorRGBReal(0.f, 0.f, 0.f, 0.f);
         m_Power = 0.f;
         m_EnableLight = 1.f;
         m_EnableSpecular = 0.f;
         m_DiffuseSource = SOURCE_COLOR_DIFFUSE;
         m_SpecularSource = SOURCE_COLOR_SPECULAR;
         m_EmissiveSource = SOURCE_MATERIAL;
         m_AmbientSource = SOURCE_MATERIAL;
         m_NormalizeNormals = false;
         m_StateBlock = NULL;
         g_Info.RegisterDeviceResource(this, ReleaseStateBlock, RestoreStateBlock);
      }

      virtual UINT32 Get_Nb_Parameters() const { return ARRAYSIZE(s_Parameters); }
      virtual EParameter_Type Parameter_Type(UINT32 in_Index) const
      {
         return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
      }
      virtual CGFX_Parameter& Parameter(UINT32 in_Index)
      {
         if (in_Index < ARRAYSIZE(s_Parameters))
            return s_Parameters[in_Index].Parameter(this);
         return g_Parameters.Dummy_Parameter();
      }
      virtual CGFX_Parameter& Parameter(EParameter_Type in_Type)
      {
         switch (in_Type)
         {
         case PARAM_LIGHT_ENABLE: return m_EnableLight;
         case PARAM_LIGHT_SPECULAR_ENABLE: return m_EnableSpecular;
         case PARAM_DIFFUSE_R: return m_Diffuse.R;
         case PARAM_DIFFUSE_G: return m_Diffuse.G;
         case PARAM_DIFFUSE_B: return m_Diffuse.B;
         case PARAM_DIFFUSE_A: return m_Diffuse.A;
         case PARAM_SPECULAR_R: return m_Specular.R;
         case PARAM_SPECULAR_G: return m_Specular.G;
         case PARAM_SPECULAR_B: return m_Specular.B;
         case PARAM_SPECULAR_A: return m_Specular.A;
         case PARAM_EMISSIVE_R: return m_Emissive.R;
         case PARAM_EMISSIVE_G: return m_Emissive.G;
         case PARAM_EMISSIVE_B: return m_Emissive.B;
         case PARAM_EMISSIVE_A: return m_Emissive.A;
         case PARAM_AMBIENT_R: return m_Ambient.R;
         case PARAM_AMBIENT_G: return m_Ambient.G;
         case PARAM_AMBIENT_B: return m_Ambient.B;
         case PARAM_AMBIENT_A: return m_Ambient.A;
         case PARAM_SPECULAR_POWER: return m_Power;
         default: return g_Parameters.Dummy_Parameter();
         }
      }
      virtual bool Refresh()
      {
         SAFE_RELEASE(m_StateBlock);
         return true;
      }
      virtual void Update(SVertexShaderContext* in_Context)
      {
         g_Info.m_RenderDevice->SetTransform(D3DTS_WORLD, reinterpret_cast<const D3DMATRIX*>(in_Context->m_Transform));
      }
      virtual void Apply(SVertexShaderContext*)
      {
         if (!m_StateBlock)
            CreateStateBlock();
         m_StateBlock->Apply();
         if (Animated())
         {
            SetMaterial();
            SetLighting();
         }
      }
      virtual CGFX_Color_Parameter& Diffuse() { return m_Diffuse; }
      virtual CGFX_Color_Parameter& Specular() { return m_Specular; }
      virtual CGFX_Parameter& Power() { return m_Power; }
      virtual CGFX_Color_Parameter& Emissive();
      virtual CGFX_Color_Parameter& Ambient() { return m_Ambient; }
      virtual CGFX_Parameter& SpecularEnable() { return m_EnableSpecular; }
      virtual CGFX_Parameter& LightEnable() { return m_EnableLight; }
      virtual EMaterialSource DiffuseSource() { return m_DiffuseSource; }
      virtual void DiffuseSource(EMaterialSource in_Source) { ColorSource(m_DiffuseSource, in_Source); }
      virtual EMaterialSource SpecularSource() { return m_SpecularSource; }
      virtual void SpecularSource(EMaterialSource in_Source) { ColorSource(m_SpecularSource, in_Source); }
      virtual EMaterialSource EmissiveSource() { return m_EmissiveSource; }
      virtual void EmissiveSource(EMaterialSource in_Source) { ColorSource(m_EmissiveSource, in_Source); }
      virtual EMaterialSource AmbientSource() { return m_AmbientSource; }
      virtual void AmbientSource(EMaterialSource in_Source) { ColorSource(m_AmbientSource, in_Source); }
      virtual bool NormalizeNormals() { return m_NormalizeNormals; }
      virtual bool NormalizeNormals(bool in_Value)
      {
         if (in_Value != m_NormalizeNormals)
         {
            m_NormalizeNormals = in_Value;
            SAFE_RELEASE(m_StateBlock);
         }
         return true;
      }

   protected:
      ~GDefaultVertexShader();

   private:
      static SShaderParameter s_Parameters[19];

      void ColorSource(EMaterialSource& io_Source, EMaterialSource in_Value)
      {
         if (in_Value < SOURCE_COUNT && in_Value != io_Source)
         {
            io_Source = in_Value;
            SAFE_RELEASE(m_StateBlock);
         }
      }
      void SetMaterial()
      {
         D3DMATERIAL9 l_Material;
         l_Material.Power = m_Power.Value();
         CopyColor(m_Diffuse, l_Material.Diffuse);
         CopyColor(m_Specular, l_Material.Specular);
         CopyColor(m_Emissive, l_Material.Emissive);
         CopyColor(m_Ambient, l_Material.Ambient);
         g_Info.m_RenderDevice->SetMaterial(&l_Material);
      }
      void SetLighting()
      {
         g_Info.m_RenderDevice->SetRenderState(D3DRS_LIGHTING, m_EnableLight.Value() != 0.f);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_SPECULARENABLE, m_EnableSpecular.Value() != 0.f);
      }
      void CreateStateBlock()
      {
         SAFE_RELEASE(m_StateBlock);
         g_Info.m_RenderDevice->BeginStateBlock();
         g_Info.m_RenderDevice->SetRenderState(D3DRS_COLORVERTEX, TRUE);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_NORMALIZENORMALS, m_NormalizeNormals ? TRUE : FALSE);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, m_DiffuseSource);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_SPECULARMATERIALSOURCE, m_SpecularSource);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_EMISSIVEMATERIALSOURCE, m_EmissiveSource);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_AMBIENTMATERIALSOURCE, m_AmbientSource);
         if (!Animated())
         {
            SetMaterial();
            SetLighting();
         }
         g_Info.m_RenderDevice->EndStateBlock(&m_StateBlock);
      }
      static void ReleaseStateBlock(CGFX_Obj_Itf* in_Object)
      {
         GDefaultVertexShader* l_Shader = static_cast<GDefaultVertexShader*>(in_Object);
         SAFE_RELEASE(l_Shader->m_StateBlock);
      }
      static void RestoreStateBlock(CGFX_Obj_Itf* in_Object)
      {
         GDefaultVertexShader* l_Shader = static_cast<GDefaultVertexShader*>(in_Object);
         if (!l_Shader->m_StateBlock)
            l_Shader->CreateStateBlock();
      }

      CGFX_Parameter m_EnableLight;
      CGFX_Parameter m_EnableSpecular;
      CGFX_Color_Parameter m_Diffuse;
      CGFX_Color_Parameter m_Specular;
      CGFX_Color_Parameter m_Emissive;
      CGFX_Color_Parameter m_Ambient;
      CGFX_Color_Parameter m_GlobalAmbient;
      CGFX_Parameter m_Power;
      EMaterialSource m_DiffuseSource;
      EMaterialSource m_SpecularSource;
      EMaterialSource m_EmissiveSource;
      EMaterialSource m_AmbientSource;
      bool m_NormalizeNormals;
      IDirect3DStateBlock9* m_StateBlock;
   };

   GDefaultVertexShader::~GDefaultVertexShader()
   {
      UnregisterDeviceResource(this);
      SAFE_RELEASE(m_StateBlock);
   }

   CGFX_Color_Parameter& GDefaultVertexShader::Emissive()
   {
      return m_Emissive;
   }

   SShaderParameter GDefaultVertexShader::s_Parameters[] = {
      {PARAM_LIGHT_ENABLE, offsetof(GDefaultVertexShader, m_EnableLight)},
      {PARAM_LIGHT_SPECULAR_ENABLE, offsetof(GDefaultVertexShader, m_EnableSpecular)},
      {PARAM_DIFFUSE_R, offsetof(GDefaultVertexShader, m_Diffuse.R)},
      {PARAM_DIFFUSE_G, offsetof(GDefaultVertexShader, m_Diffuse.G)},
      {PARAM_DIFFUSE_B, offsetof(GDefaultVertexShader, m_Diffuse.B)},
      {PARAM_DIFFUSE_A, offsetof(GDefaultVertexShader, m_Diffuse.A)},
      {PARAM_SPECULAR_R, offsetof(GDefaultVertexShader, m_Specular.R)},
      {PARAM_SPECULAR_G, offsetof(GDefaultVertexShader, m_Specular.G)},
      {PARAM_SPECULAR_B, offsetof(GDefaultVertexShader, m_Specular.B)},
      {PARAM_SPECULAR_A, offsetof(GDefaultVertexShader, m_Specular.A)},
      {PARAM_EMISSIVE_R, offsetof(GDefaultVertexShader, m_Emissive.R)},
      {PARAM_EMISSIVE_G, offsetof(GDefaultVertexShader, m_Emissive.G)},
      {PARAM_EMISSIVE_B, offsetof(GDefaultVertexShader, m_Emissive.B)},
      {PARAM_EMISSIVE_A, offsetof(GDefaultVertexShader, m_Emissive.A)},
      {PARAM_AMBIENT_R, offsetof(GDefaultVertexShader, m_Ambient.R)},
      {PARAM_AMBIENT_G, offsetof(GDefaultVertexShader, m_Ambient.G)},
      {PARAM_AMBIENT_B, offsetof(GDefaultVertexShader, m_Ambient.B)},
      {PARAM_AMBIENT_A, offsetof(GDefaultVertexShader, m_Ambient.A)},
      {PARAM_SPECULAR_POWER, offsetof(GDefaultVertexShader, m_Power)},
   };

   class GCascadePixelShader : public GFX::GCascadePixelShader
   {
   public:
      GCascadePixelShader()
         : GFX::GCascadePixelShader(TYPE_CASCADE_PIXEL_SHADER)
      {
         m_ColorFactor = GColorRGBReal(1.f, 1.f, 1.f, 1.f);
         NbStages(1);
         m_Stages[0].ColorOperation(OPERATOR_SELECT_ARG_2);
         m_Stages[0].ColorArgument2(ARG_DIFFUSE);
         m_Stages[0].AlphaOperation(OPERATOR_SELECT_ARG_2);
         m_Stages[0].AlphaArgument2(ARG_DIFFUSE);
         m_Stages[0].Destination(ARG_DEST_CURRENT);
         m_StateBlock = NULL;
         g_Info.RegisterDeviceResource(this, ReleaseStateBlock, RestoreStateBlock);
      }
      virtual UINT32 Get_Nb_Parameters() const { return ARRAYSIZE(s_Parameters); }
      virtual EParameter_Type Parameter_Type(UINT32 in_Index) const
      {
         return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : PARAM_NONE;
      }
      virtual CGFX_Parameter& Parameter(EParameter_Type in_Type)
      {
         switch (in_Type)
         {
         case PARAM_COLOR_FACTOR_R: return m_ColorFactor.R;
         case PARAM_COLOR_FACTOR_G: return m_ColorFactor.G;
         case PARAM_COLOR_FACTOR_B: return m_ColorFactor.B;
         case PARAM_COLOR_FACTOR_A: return m_ColorFactor.A;
         default: return g_Parameters.Dummy_Parameter();
         }
      }
      virtual CGFX_Parameter& Parameter(UINT32 in_Index)
      {
         if (in_Index < ARRAYSIZE(s_Parameters))
            return s_Parameters[in_Index].Parameter(this);
         return g_Parameters.Dummy_Parameter();
      }
      virtual UINT32 NbTextureSamplers() { return m_Samplers.Size(); }
      virtual bool NbTextureSamplers(UINT32 in_Count)
      {
         return m_Samplers.Resize(in_Count);
      }
      virtual GFX::GTextureSampler* TextureSampler(UINT32 in_Index)
      {
         return m_Samplers.At(in_Index);
      }
      virtual void Update(SPixelShaderContext*) {}
      virtual void Apply(SPixelShaderContext* in_Context)
      {
         STextureSamplerContext l_Context;
         if (in_Context->m_ApplyFlags & SPixelShaderContext::APPLY_STAGES)
         {
            if (!m_StateBlock)
               CreateStateBlock();
            m_StateBlock->Apply();
            for (UINT32 i = 0; i < m_Stages.size(); ++i)
               m_Stages[i].UpdateTransform(i);
         }
         if (in_Context->m_ApplyFlags & SPixelShaderContext::APPLY_COLOR_FACTOR)
         {
            GColorRGBInt l_Color;
            l_Color = static_cast<GColorRGBReal>(m_ColorFactor);
            g_Info.m_RenderDevice->SetRenderState(D3DRS_TEXTUREFACTOR, TextureFactor(l_Color));
         }
         if (in_Context->m_ApplyFlags & SPixelShaderContext::APPLY_SAMPLERS)
         {
            for (UINT32 i = 0; i < m_Stages.size(); ++i)
            {
               if (m_Stages[i].UsesSampler())
               {
                  l_Context.m_Stage = i;
                  m_Samplers[m_Stages[i].StageSampler()]->Apply(&l_Context);
               }
            }
         }
      }
      virtual UINT32 NbStages() { return static_cast<UINT32>(m_Stages.size()); }
      virtual bool NbStages(UINT32 in_Count)
      {
         m_Stages.resize(in_Count);
         return true;
      }
      virtual GFX::GCascadeStage* Stage(UINT32 in_Index)
      {
         if (in_Index >= m_Stages.size())
            return NULL;
         SAFE_RELEASE(m_StateBlock);
         return &m_Stages[in_Index];
      }
      virtual CGFX_Color_Parameter& ColorFactor() { return m_ColorFactor; }
      virtual bool Validate()
      {
         SPixelShaderContext l_Context = {SPixelShaderContext::APPLY_ALL};
         Apply(&l_Context);
         DWORD l_PassCount;
         return g_Info.m_RenderDevice->ValidateDevice(&l_PassCount) == D3D_OK;
      }

   protected:
      ~GCascadePixelShader()
      {
         UnregisterDeviceResource(this);
         SAFE_RELEASE(m_StateBlock);
      }

   private:
      static SShaderParameter s_Parameters[4];

      void CreateStateBlock()
      {
         SAFE_RELEASE(m_StateBlock);
         g_Info.m_RenderDevice->BeginStateBlock();
         for (UINT32 i = 0; i < m_Stages.size(); ++i)
            m_Stages[i].Apply(i, m_Samplers.Size());
         if (m_Stages.size() < 8)
         {
            g_Info.m_RenderDevice->SetTextureStageState(static_cast<UINT32>(m_Stages.size()), D3DTSS_COLOROP, D3DTOP_DISABLE);
            g_Info.m_RenderDevice->SetTextureStageState(static_cast<UINT32>(m_Stages.size()), D3DTSS_ALPHAOP, D3DTOP_DISABLE);
         }
         g_Info.m_RenderDevice->EndStateBlock(&m_StateBlock);
      }
      static void ReleaseStateBlock(CGFX_Obj_Itf* in_Object)
      {
         GCascadePixelShader* l_Shader = static_cast<GCascadePixelShader*>(in_Object);
         SAFE_RELEASE(l_Shader->m_StateBlock);
      }
      static void RestoreStateBlock(CGFX_Obj_Itf* in_Object)
      {
         GCascadePixelShader* l_Shader = static_cast<GCascadePixelShader*>(in_Object);
         if (!l_Shader->m_StateBlock)
            l_Shader->CreateStateBlock();
      }

      CGFX_Color_Parameter m_ColorFactor;
      vector<GDX::GCascadeStage> m_Stages;
      GTextureSamplers m_Samplers;
      IDirect3DStateBlock9* m_StateBlock;
   };

   SShaderParameter GCascadePixelShader::s_Parameters[4] = {
      {PARAM_COLOR_FACTOR_R, offsetof(GCascadePixelShader, m_ColorFactor.R)},
      {PARAM_COLOR_FACTOR_G, offsetof(GCascadePixelShader, m_ColorFactor.G)},
      {PARAM_COLOR_FACTOR_B, offsetof(GCascadePixelShader, m_ColorFactor.B)},
      {PARAM_COLOR_FACTOR_A, offsetof(GCascadePixelShader, m_ColorFactor.A)},
   };

   class GMaterial : public GFX::GMaterial
   {
      struct GPass
      {
         GDX::GRenderStateCollection* m_States;
         GVertexShader* m_Vertex;
         GPixelShader* m_Pixel;
      };

   public:
      GMaterial();
      virtual UINT32 NbPasses() { return static_cast<UINT32>(m_Passes.size()); }
      virtual bool NbPasses(UINT32 in_Count)
      {
         const UINT32 l_OldCount = static_cast<UINT32>(m_Passes.size());
         if (in_Count > l_OldCount)
         {
            m_Passes.resize(in_Count);
            for (UINT32 i = l_OldCount; i < in_Count; ++i)
            {
               m_Passes[i].m_States = new GDX::GRenderStateCollection;
               m_Passes[i].m_Vertex = NULL;
               m_Passes[i].m_Pixel = NULL;
            }
         }
         else
         {
            for (UINT32 i = in_Count; i < l_OldCount; ++i)
               ReleasePass(i);
            m_Passes.resize(in_Count);
         }
         return true;
      }
      virtual UINT32 MaximumPass() { return m_MaximumPass; }
      virtual void MaximumPass(UINT32 in_Count) { m_MaximumPass = in_Count; }
      virtual GFX::GRenderStateCollection* RenderStates(UINT32 in_Pass)
      {
         return in_Pass < m_Passes.size() ? m_Passes[in_Pass].m_States : NULL;
      }
      virtual GVertexShader* VertexShader(UINT32 in_Pass)
      {
         return in_Pass < m_Passes.size() ? m_Passes[in_Pass].m_Vertex : NULL;
      }
      virtual bool VertexShader(UINT32 in_Pass, GVertexShader* in_Shader)
      {
         if (in_Pass >= m_Passes.size())
            return false;
         SAFE_RELEASE(m_Passes[in_Pass].m_Vertex);
         if (in_Shader)
         {
            m_Passes[in_Pass].m_Vertex = in_Shader;
            m_Passes[in_Pass].m_Vertex->Inc_Ref();
         }
         return true;
      }
      virtual GPixelShader* PixelShader(UINT32 in_Pass)
      {
         return in_Pass < m_Passes.size() ? m_Passes[in_Pass].m_Pixel : NULL;
      }
      virtual bool PixelShader(UINT32 in_Pass, GPixelShader* in_Shader)
      {
         if (in_Pass >= m_Passes.size())
            return false;
         SAFE_RELEASE(m_Passes[in_Pass].m_Pixel);
         if (in_Shader)
         {
            m_Passes[in_Pass].m_Pixel = in_Shader;
            m_Passes[in_Pass].m_Pixel->Inc_Ref();
         }
         return true;
      }

   protected:
      ~GMaterial()
      {
         for (UINT32 i = 0; i < m_Passes.size(); ++i)
            ReleasePass(i);
      }

   private:
      void ReleasePass(UINT32 in_Pass)
      {
         SAFE_RELEASE(m_Passes[in_Pass].m_States);
         SAFE_RELEASE(m_Passes[in_Pass].m_Vertex);
         SAFE_RELEASE(m_Passes[in_Pass].m_Pixel);
      }

      vector<GPass> m_Passes;
      UINT32 m_MaximumPass;
   };

   GMaterial::GMaterial()
      : GFX::GMaterial(TYPE_MATERIAL), m_MaximumPass(INVALID_INDEX)
   {
   }

   GMaterialManager::GMaterialManager() : CGFX_Obj_Itf(TYPE_MATERIAL_MANAGER) {}

   GMaterialManager::~GMaterialManager()
   {
   }

   void GMaterialManager::Context(GRenderContext* in_Context)
   {
      m_Context = in_Context;
      m_Material = m_Context->m_Material;
   }

   UINT32 GMaterialManager::NbPasses() const
   {
      return min(m_Material->NbPasses(), m_Material->MaximumPass());
   }

   bool GMaterialManager::Apply(UINT32 in_Pass)
   {
      GFX::GRenderStateCollection* l_States = m_Material->RenderStates(in_Pass);
      GVertexShader* l_Vertex = m_Material->VertexShader(in_Pass);
      GPixelShader* l_Pixel = m_Material->PixelShader(in_Pass);
      for (vector<GFX::GOverride*>::iterator l_It = m_OverridesApplied.end(); l_It != m_OverridesApplied.begin();)
      {
         --l_It;
         (*l_It)->Remove(&m_Overrides);
      }

      bool l_StatesChanged = false;
      if (l_States && l_States != m_Overrides.m_RenderStates)
      {
         m_Overrides.m_RenderStates = l_States;
         l_StatesChanged = true;
      }
      if (m_Overrides.m_RenderStateChanges > 0 || l_StatesChanged)
      {
         static_cast<GDX::GRenderStateCollection*>(m_Overrides.m_RenderStates)->Apply();
         m_Overrides.m_RenderStateChanges = 0;
      }
      bool l_VertexChanged = false;
      if (l_Vertex && l_Vertex != m_Overrides.m_VertexShader)
      {
         m_Overrides.m_VertexShader = l_Vertex;
         l_VertexChanged = true;
      }
      m_Overrides.m_VertexShader->Update(&m_Context->m_VertexShaderContext);
      if (m_Overrides.m_VertexShaderChanges > 0 || l_VertexChanged)
      {
         m_Overrides.m_VertexShader->Apply(&m_Context->m_VertexShaderContext);
         m_Overrides.m_VertexShaderChanges = 0;
      }
      bool l_PixelChanged = false;
      if (l_Pixel && l_Pixel != m_Overrides.m_PixelShader)
      {
         m_Overrides.m_PixelShader = l_Pixel;
         l_PixelChanged = true;
      }
      SPixelShaderContext l_PixelContext = {SPixelShaderContext::APPLY_COLOR_FACTOR};
      m_Overrides.m_PixelShader->Update(&l_PixelContext);
      if (m_Overrides.m_PixelShaderChanges > 0 || l_PixelChanged)
      {
         l_PixelContext.m_ApplyFlags = SPixelShaderContext::APPLY_ALL;
         m_Overrides.m_PixelShader->Apply(&l_PixelContext);
         m_Overrides.m_PixelShaderChanges = 0;
         m_Overrides.m_TextureChanges = 0;
      }
      else if (m_Overrides.m_TextureChanges > 0)
      {
         l_PixelContext.m_ApplyFlags = SPixelShaderContext::APPLY_SAMPLERS;
         m_Overrides.m_PixelShader->Apply(&l_PixelContext);
         m_Overrides.m_TextureChanges = 0;
      }
      CGFX_Model_Itf* l_Model = m_Context->m_Model;
      if (l_Model)
      {
         const UINT32 l_Count = l_Model->NbOverrides();
         for (UINT32 i = 0; i < l_Count; ++i)
         {
            GFX::GOverride* l_Override = l_Model->Override(i);
            const UINT32 l_Pass = l_Override->ApplyOnPass();
            if (l_Pass == INVALID_INDEX || l_Pass == in_Pass)
               l_Override->Apply(&m_Overrides);
         }
      }
      return true;
   }

   static_assert(sizeof(GTextureSampler) == 0x6c, "GDX texture sampler layout");
   static_assert(sizeof(GDefaultVertexShader) == 0xb4, "GDX default vertex shader layout");
   static_assert(sizeof(GCascadePixelShader) == 0x74, "GDX cascade pixel shader layout");
   static_assert(sizeof(GMaterial) == 0x54, "GDX material layout");
   static_assert(sizeof(GMaterialManager) == 0x60, "GDX material manager layout");

   GFX::GMaterial* CreateMaterial() { return new GMaterial; }
   GFX::GDefaultVertexShader* CreateDefaultVertexShader() { return new GDefaultVertexShader; }
   GFX::GCascadePixelShader* CreateCascadePixelShader() { return new GCascadePixelShader; }
}
