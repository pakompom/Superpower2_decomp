#ifndef GOLEM_GDX_MATERIAL_H
#define GOLEM_GDX_MATERIAL_H

#include <d3d9.h>
#include "includes/GFX/golem_gfx_material_itf.h"

namespace GFX
{
   struct SOverrideContext
   {
      GRenderStateCollection* m_RenderStates;
      GVertexShader* m_VertexShader;
      GPixelShader* m_PixelShader;
      UINT32 m_RenderStateChanges;
      UINT32 m_VertexShaderChanges;
      UINT32 m_PixelShaderChanges;
      UINT32 m_TextureChanges;
   };

   struct SPixelShaderContext
   {
      enum EApplyFlags
      {
         APPLY_STAGES = 1,
         APPLY_SAMPLERS = 2,
         APPLY_COLOR_FACTOR = 4,
         APPLY_ALL = APPLY_STAGES | APPLY_SAMPLERS | APPLY_COLOR_FACTOR
      };

      UINT32 m_ApplyFlags;
   };

   struct STextureSamplerContext
   {
      UINT32 m_Stage;
   };

   class GOverride;
   class GRenderContext;
   class GTextureSequenceController;
}

namespace GDX
{
   inline void CopyColor(const CGFX_Color_Parameter& in_Color, D3DCOLORVALUE& out_Color)
   {
      static_assert(sizeof(CGFX_Color_Parameter) == sizeof(D3DCOLORVALUE), "D3D material color size");
      static_assert(offsetof(CGFX_Color_Parameter, R) == offsetof(D3DCOLORVALUE, r) &&
                    offsetof(CGFX_Color_Parameter, G) == offsetof(D3DCOLORVALUE, g) &&
                    offsetof(CGFX_Color_Parameter, B) == offsetof(D3DCOLORVALUE, b) &&
                    offsetof(CGFX_Color_Parameter, A) == offsetof(D3DCOLORVALUE, a), "D3D material color layout");
      memcpy(&out_Color, &in_Color, sizeof(out_Color));
   }

   inline D3DCOLOR TextureFactor(const GColorRGBInt& in_Color)
   {
      static_assert(sizeof(in_Color) == sizeof(D3DCOLOR), "D3D texture factor size");
      D3DCOLOR l_Factor;
      memcpy(&l_Factor, &in_Color, sizeof(l_Factor));
      return l_Factor;
   }

   struct SShaderParameter
   {
      GFX::EParameter_Type m_Type;
      size_t m_Offset;

      CGFX_Parameter& Parameter(void* in_Object) const
      {
         return *reinterpret_cast<CGFX_Parameter*>(static_cast<UINT8*>(in_Object) + m_Offset);
      }
   };

   class GTextureSampler : public GFX::GTextureSampler
   {
   public:
      GTextureSampler();

      virtual UINT32 Get_Nb_Parameters() const;
      virtual GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
      virtual CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);
      virtual CGFX_Parameter& Parameter(UINT32 in_Index);
      virtual bool Texture(CGFX_Texture_Itf* in_Texture);
      virtual CGFX_Texture_Itf* Texture();
      virtual bool MagnificationFilter(GFX::EFilterType in_Filter);
      virtual GFX::EFilterType MagnificationFilter();
      virtual bool MinificationFilter(GFX::EFilterType in_Filter);
      virtual GFX::EFilterType MinificationFilter();
      virtual bool AddressingModeU(GFX::EAddressingMode in_Mode);
      virtual GFX::EAddressingMode AddressingModeU();
      virtual bool AddressingModeV(GFX::EAddressingMode in_Mode);
      virtual GFX::EAddressingMode AddressingModeV();
      virtual bool AddressingModeW(GFX::EAddressingMode in_Mode);
      virtual GFX::EAddressingMode AddressingModeW();
      virtual CGFX_Color_Parameter& BorderColor();
      virtual void Apply(GFX::STextureSamplerContext* in_Context);

      UINT32 Stage() const { return m_Stage; }

   protected:
      ~GTextureSampler();

   private:
      static SShaderParameter s_Parameters[4];

      GFX::EFilterType m_MagFilter;
      GFX::EFilterType m_MinFilter;
      GFX::EAddressingMode m_AddressU;
      GFX::EAddressingMode m_AddressV;
      GFX::EAddressingMode m_AddressW;
      CGFX_Color_Parameter m_BorderColor;
      CGFX_Texture_Itf* m_Texture;
      UINT32 m_Stage;
   };

   class GMaterialManager : public CGFX_Obj_Itf
   {
      // Internal renderer IDs sit between the SDK's TYPE_COUNT and TYPE_USER.
      static const UINT32 TYPE_MATERIAL_MANAGER = 46;

   public:
      GMaterialManager();
      ~GMaterialManager();

      void Context(GFX::GRenderContext* in_Context);
      UINT32 NbPasses() const;
      GFX::SOverrideContext& OverrideContext() { return m_Overrides; }
      bool Apply(UINT32 in_Pass);

   private:
      GFX::GRenderContext* m_Context;
      GFX::GMaterial* m_Material;
      GFX::SOverrideContext m_Overrides;
      vector<GFX::GOverride*> m_OverridesApplied;
   };
}

#endif
