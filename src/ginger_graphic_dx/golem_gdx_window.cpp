#include "golem_pch.hpp"

#include "golem_gdx_display_factory.h"
#include "golem_gdx_material.h"
#include "golem_gdx_render_context.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_render_state_collection.h"
#include "golem_gdx_texture_manager.h"
#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_default_shader_itf.h"
#include "includes/GFX/golem_gfx_material_itf.h"
#include "includes/GFX/golem_gfx_window_itf.h"

namespace GDX
{
   namespace
   {
      struct GWindowVertex
      {
         GVector3D<REAL32> m_Position;
         GVector2D<REAL32> m_UV;
      };

      const UINT32 WINDOW_FVF = D3DFVF_XYZ | D3DFVF_TEX1;
      GRenderStateCollection* g_WindowStates;
      IDirect3DStateBlock9* g_SolidStateBlock;
      IDirect3DStateBlock9* g_TexturedStateBlock;

      const D3DTEXTUREFILTERTYPE g_ImageFilters[] = {
         D3DTEXF_NONE, D3DTEXF_POINT, D3DTEXF_LINEAR
      };

      const D3DTEXTUREOP g_WindowOperations[] = {
         D3DTOP_SELECTARG1, D3DTOP_SELECTARG1, D3DTOP_SELECTARG2, D3DTOP_ADD,
         D3DTOP_ADDSIGNED, D3DTOP_ADDSIGNED2X, D3DTOP_SUBTRACT, D3DTOP_MODULATE,
         D3DTOP_MODULATE2X, D3DTOP_MODULATE4X, D3DTOP_SELECTARG1,
         D3DTOP_BLENDTEXTUREALPHA, D3DTOP_BLENDFACTORALPHA, D3DTOP_SELECTARG1,
         D3DTOP_SELECTARG1, D3DTOP_SELECTARG1, D3DTOP_SELECTARG1
      };

      const UINT32 g_BorderCoordinates[][2] = {
         {0, 0}, {0, 1}, {0, 2}, {0, 3},
         {1, 0}, {1, 1}, {1, 2}, {1, 3},
         {2, 0}, {2, 1}, {2, 2}, {2, 3},
         {3, 0}, {3, 1}, {3, 2}, {3, 3}
      };

      const WORD g_BorderIndices[] = {
          0,  4,  5,  0,  5,  1,   1,  5,  6,  1,  6,  2,   2,  6,  7,  2,  7,  3,
          4,  8,  9,  4,  9,  5,   5,  9, 10,  5, 10,  6,   6, 10, 11,  6, 11,  7,
          8, 12, 13,  8, 13,  9,   9, 13, 14,  9, 14, 10,  10, 14, 15, 10, 15, 11
      };

      bool ValidWindowOperation(GFX::ECascadeOperator in_Operation)
      {
         return in_Operation == GFX::OPERATOR_SELECT_ARG_1 ||
                in_Operation == GFX::OPERATOR_SELECT_ARG_2 ||
                in_Operation == GFX::OPERATOR_ADD ||
                in_Operation == GFX::OPERATOR_ADD_SIGNED ||
                in_Operation == GFX::OPERATOR_ADD_SIGNED_2X ||
                in_Operation == GFX::OPERATOR_SUBTRACT ||
                in_Operation == GFX::OPERATOR_MULTIPLY ||
                in_Operation == GFX::OPERATOR_MULTIPLY_2X ||
                in_Operation == GFX::OPERATOR_MULTIPLY_4X ||
                in_Operation == GFX::OPERATOR_BLEND_TEXTURE_ALPHA ||
                in_Operation == GFX::OPERATOR_BLEND_FACTOR_ALPHA;
      }

      void CreateWindowStateBlocks()
      {
         g_Info.m_RenderDevice->BeginStateBlock();
         g_Info.m_RenderDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG2);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_RESULTARG, D3DTA_CURRENT);
         g_Info.m_RenderDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
         g_Info.m_RenderDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
         g_Info.m_RenderDevice->EndStateBlock(&g_SolidStateBlock);

         g_Info.m_RenderDevice->BeginStateBlock();
         g_Info.m_RenderDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_TFACTOR);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_TFACTOR);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_RESULTARG, D3DTA_CURRENT);
         g_Info.m_RenderDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
         g_Info.m_RenderDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
         g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
         g_Info.m_RenderDevice->SetSamplerState(0, D3DSAMP_ADDRESSU, D3DTADDRESS_WRAP);
         g_Info.m_RenderDevice->SetSamplerState(0, D3DSAMP_ADDRESSV, D3DTADDRESS_WRAP);
         g_Info.m_RenderDevice->EndStateBlock(&g_TexturedStateBlock);
      }

      void ReleaseWindowStateBlocks(CGFX_Obj_Itf*)
      {
         SAFE_RELEASE(g_SolidStateBlock);
         SAFE_RELEASE(g_TexturedStateBlock);
      }

      void RestoreWindowStateBlocks(CGFX_Obj_Itf*)
      {
         g_WindowStates = new GRenderStateCollection;
         g_WindowStates->Value(GFX::RSTATE_ALPHA_BLEND_ENABLE) = TRUE;
         g_WindowStates->Value(GFX::RSTATE_ALPHA_SOURCE_BLEND) = GFX::BLEND_SRCALPHA;
         g_WindowStates->Value(GFX::RSTATE_ALPHA_DEST_BLEND) = GFX::BLEND_INVSRCALPHA;
         g_WindowStates->Value(GFX::RSTATE_CULL_MODE) = GFX::CULL_NONE;
         CreateWindowStateBlocks();
      }
   }

   class GWindow : public GFX::GWindow
   {
   public:
      GWindow();
      ~GWindow();

      UINT32 Get_Nb_Parameters() const;
      GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
      CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);
      CGFX_Parameter& Parameter(UINT32 in_Index);
      void Render(GFX::GRenderContext* in_Context);

      bool UseModelMaterial();
      void UseModelMaterial(bool in_Value);
      bool SetImage(GFile& in_File);
      bool SetImage(CGFX_Texture_Itf* in_Texture);
      CGFX_Texture_Itf* GetImage();
      bool ClearImage();
      CGFX_Color_Parameter& Color();
      void ChangeBlending(GFX::EBlendMode in_Source, GFX::EBlendMode in_Destination);
      void RestoreBlending();
      bool ColorOperation(GFX::ECascadeOperator in_Operation);
      GFX::ECascadeOperator ColorOperation() const;
      bool AlphaOperation(GFX::ECascadeOperator in_Operation);
      GFX::ECascadeOperator AlphaOperation() const;
      GFX::EFilterType ImageMinFilter();
      bool ImageMinFilter(GFX::EFilterType in_Filter);
      GFX::EFilterType ImageMagFilter();
      bool ImageMagFilter(GFX::EFilterType in_Filter);
      GFX::EBgndType::Enum BackgroundType();
      void BackgroundType(GFX::EBgndType::Enum in_Type);
      CGFX_Parameter& BorderTop();
      CGFX_Parameter& BorderLeft();
      CGFX_Parameter& BorderBottom();
      CGFX_Parameter& BorderRight();
      CGFX_Parameter& RepeatX();
      CGFX_Parameter& RepeatY();
      bool ClipChildren();
      void ClipChildren(bool in_Value);

   private:
      static SShaderParameter s_Parameters[4];

      GFX::EFilterType m_MinFilter;
      GFX::EFilterType m_MagFilter;
      CGFX_Texture_Itf* m_Image;
      CGFX_Color_Parameter m_Color;
      CGFX_Parameter m_BorderTop, m_BorderLeft, m_BorderBottom, m_BorderRight;
      CGFX_Parameter m_RepeatX, m_RepeatY;
      bool m_UseModelMaterial;
      bool m_ChangeBlending;
      GFX::EBgndType::Enum m_BackgroundType;
      bool m_ClipChildren;
      GFX::ECascadeOperator m_ColorOperation;
      GFX::ECascadeOperator m_AlphaOperation;
      GFX::EBlendMode m_SourceBlend, m_DestinationBlend;
   };

   static_assert(sizeof(GWindow) == 0x94, "GDX window layout");

   SShaderParameter GWindow::s_Parameters[] = {
      {GFX::PARAM_COLOR_R, offsetof(GWindow, m_Color.R)},
      {GFX::PARAM_COLOR_G, offsetof(GWindow, m_Color.G)},
      {GFX::PARAM_COLOR_B, offsetof(GWindow, m_Color.B)},
      {GFX::PARAM_COLOR_A, offsetof(GWindow, m_Color.A)},
   };

   GWindow::GWindow()
      : GFX::GWindow(GFX::TYPE_WINDOW)
   {
      if(!g_WindowStates)
      {
         g_WindowStates = new GRenderStateCollection;
         g_WindowStates->Value(GFX::RSTATE_ALPHA_BLEND_ENABLE) = TRUE;
         g_WindowStates->Value(GFX::RSTATE_ALPHA_SOURCE_BLEND) = GFX::BLEND_SRCALPHA;
         g_WindowStates->Value(GFX::RSTATE_ALPHA_DEST_BLEND) = GFX::BLEND_INVSRCALPHA;
         g_WindowStates->Value(GFX::RSTATE_CULL_MODE) = GFX::CULL_NONE;
         g_Info.RegisterDeviceResource(g_WindowStates, ReleaseWindowStateBlocks, RestoreWindowStateBlocks);
         CreateWindowStateBlocks();
      }
      else
      {
         g_WindowStates->Inc_Ref();
      }
      Prepared(true);
      m_MinFilter = GFX::FILTER_POINT;
      m_MagFilter = GFX::FILTER_POINT;
      m_Image = NULL;
      m_BackgroundType = GFX::EBgndType::Normal;
      m_UseModelMaterial = false;
      m_ChangeBlending = false;
      m_Color = GColorRGBReal(1.f, 1.f, 1.f, 1.f);
      m_ClipChildren = false;
      m_BorderTop = 0.f;
      m_ColorOperation = GFX::OPERATOR_SELECT_ARG_1;
      m_BorderLeft = 0.f;
      m_AlphaOperation = GFX::OPERATOR_MULTIPLY;
      m_BorderBottom = 0.f;
      m_BorderRight = 0.f;
      m_RepeatX = 1.f;
      m_RepeatY = 1.f;
   }

   GWindow::~GWindow()
   {
      SAFE_RELEASE(m_Image);
   }

   UINT32 GWindow::Get_Nb_Parameters() const
   {
      return ARRAYSIZE(s_Parameters);
   }

   GFX::EParameter_Type GWindow::Parameter_Type(UINT32 in_Index) const
   {
      return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : GFX::PARAM_NONE;
   }

   CGFX_Parameter& GWindow::Parameter(GFX::EParameter_Type in_Type)
   {
      switch(in_Type)
      {
      case GFX::PARAM_COLOR_R: return m_Color.R;
      case GFX::PARAM_COLOR_G: return m_Color.G;
      case GFX::PARAM_COLOR_B: return m_Color.B;
      case GFX::PARAM_COLOR_A: return m_Color.A;
      default: return GFX::g_Parameters.Dummy_Parameter();
      }
   }

   CGFX_Parameter& GWindow::Parameter(UINT32 in_Index)
   {
      if(in_Index < ARRAYSIZE(s_Parameters))
         return s_Parameters[in_Index].Parameter(this);
      return GFX::g_Parameters.Dummy_Parameter();
   }

   bool GWindow::UseModelMaterial()
   {
      return m_UseModelMaterial;
   }

   void GWindow::UseModelMaterial(bool in_Value)
   {
      m_UseModelMaterial = in_Value;
   }

   bool GWindow::SetImage(GFile& in_File)
   {
      CGFX_Texture_Itf* const l_PreviousImage = m_Image;
      CGFX_Texture_Itf* const l_ExistingImage = g_Info.m_TextureManager->Get_Texture(in_File.Name());
      if(!l_ExistingImage)
         m_Image = g_Info.m_TextureManager->Create_Texture(in_File, true, in_File.Name());
      else
      {
         m_Image = l_ExistingImage;
         m_Image->Inc_Ref();
      }
      if(l_PreviousImage)
         l_PreviousImage->Release();
      return m_Image != NULL;
   }

   bool GWindow::SetImage(CGFX_Texture_Itf* in_Texture)
   {
      CGFX_Texture_Itf* l_PreviousImage = m_Image;
      if(in_Texture)
      {
         m_Image = in_Texture;
         m_Image->Inc_Ref();
      }
      else
         m_Image = NULL;
      SAFE_RELEASE(l_PreviousImage);
      return true;
   }

   CGFX_Texture_Itf* GWindow::GetImage()
   {
      return m_Image;
   }

   bool GWindow::ClearImage()
   {
      SAFE_RELEASE(m_Image);
      return true;
   }

   CGFX_Color_Parameter& GWindow::Color()
   {
      return m_Color;
   }

   void GWindow::ChangeBlending(GFX::EBlendMode in_Source, GFX::EBlendMode in_Destination)
   {
      m_ChangeBlending = true;
      m_SourceBlend = in_Source;
      m_DestinationBlend = in_Destination;
   }

   void GWindow::RestoreBlending()
   {
      m_ChangeBlending = false;
   }

   bool GWindow::ColorOperation(GFX::ECascadeOperator in_Operation)
   {
      if(!ValidWindowOperation(in_Operation))
         return false;
      m_ColorOperation = in_Operation;
      return true;
   }

   GFX::ECascadeOperator GWindow::ColorOperation() const
   {
      return m_ColorOperation;
   }

   bool GWindow::AlphaOperation(GFX::ECascadeOperator in_Operation)
   {
      if(!ValidWindowOperation(in_Operation))
         return false;
      m_AlphaOperation = in_Operation;
      return true;
   }

   GFX::ECascadeOperator GWindow::AlphaOperation() const
   {
      return m_AlphaOperation;
   }

   GFX::EFilterType GWindow::ImageMinFilter()
   {
      return m_MinFilter;
   }

   bool GWindow::ImageMinFilter(GFX::EFilterType in_Filter)
   {
      if(in_Filter >= GFX::FILTER_COUNT)
         return false;
      m_MinFilter = in_Filter;
      return true;
   }

   GFX::EFilterType GWindow::ImageMagFilter()
   {
      return m_MagFilter;
   }

   bool GWindow::ImageMagFilter(GFX::EFilterType in_Filter)
   {
      if(in_Filter >= GFX::FILTER_COUNT)
         return false;
      m_MagFilter = in_Filter;
      return true;
   }

   GFX::EBgndType::Enum GWindow::BackgroundType()
   {
      return m_BackgroundType;
   }

   void GWindow::BackgroundType(GFX::EBgndType::Enum in_Type)
   {
      m_BackgroundType = in_Type;
   }

   CGFX_Parameter& GWindow::BorderTop()
   {
      return m_BorderTop;
   }

   CGFX_Parameter& GWindow::BorderLeft()
   {
      return m_BorderLeft;
   }

   CGFX_Parameter& GWindow::BorderBottom()
   {
      return m_BorderBottom;
   }

   CGFX_Parameter& GWindow::BorderRight()
   {
      return m_BorderRight;
   }

   CGFX_Parameter& GWindow::RepeatX()
   {
      return m_RepeatX;
   }

   CGFX_Parameter& GWindow::RepeatY()
   {
      return m_RepeatY;
   }

   bool GWindow::ClipChildren()
   {
      return m_ClipChildren;
   }

   void GWindow::ClipChildren(bool in_Value)
   {
      m_ClipChildren = in_Value;
   }

   void GWindow::Render(GFX::GRenderContext* in_Context)
   {
      in_Context->m_FVF = WINDOW_FVF;
      g_Info.m_RenderDevice->SetFVF(WINDOW_FVF);
      if(m_UseModelMaterial)
         MaterialManager()->Context(in_Context);
      else
      {
         ++MaterialManager()->OverrideContext().m_RenderStateChanges;
         ++MaterialManager()->OverrideContext().m_VertexShaderChanges;
         ++MaterialManager()->OverrideContext().m_PixelShaderChanges;
         ++MaterialManager()->OverrideContext().m_TextureChanges;
         g_WindowStates->Apply();
         (m_Image ? g_TexturedStateBlock : g_SolidStateBlock)->Apply();
         const GColorRGBInt l_Color = static_cast<GColorRGBReal>(m_Color);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_TEXTUREFACTOR, TextureFactor(l_Color));
         if(m_Image)
         {
            g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_COLOROP, g_WindowOperations[m_ColorOperation]);
            g_Info.m_RenderDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, g_WindowOperations[m_AlphaOperation]);
            g_Info.m_RenderDevice->SetSamplerState(0, D3DSAMP_MAGFILTER, g_ImageFilters[m_MagFilter]);
            g_Info.m_RenderDevice->SetSamplerState(0, D3DSAMP_MINFILTER, g_ImageFilters[m_MinFilter]);
            g_Info.m_TextureManager->BindTexture(m_Image, 0);
         }
         D3DMATRIX l_World;
         memcpy(&l_World, in_Context->m_VertexShaderContext.m_Transform, sizeof(l_World));
         l_World._41 -= 0.5f;
         l_World._42 -= 0.5f;
         g_Info.m_RenderDevice->SetTransform(D3DTS_WORLD, &l_World);
         if(m_ChangeBlending)
         {
            g_Info.m_RenderDevice->SetRenderState(D3DRS_SRCBLEND, m_SourceBlend);
            g_Info.m_RenderDevice->SetRenderState(D3DRS_DESTBLEND, m_DestinationBlend);
         }
      }

      const GMatrix4x4<REAL32>& l_Transform = *in_Context->m_VertexShaderContext.m_Transform;
      if(m_BackgroundType == GFX::EBgndType::Border &&
         l_Transform(0, 0) != 0.f && l_Transform(1, 1) != 0.f && m_Image)
      {
         const REAL32 l_TextureWidth = static_cast<REAL32>(m_Image->Width());
         const REAL32 l_TextureHeight = static_cast<REAL32>(m_Image->Height());
         const REAL32 l_ImageWidth = static_cast<REAL32>(m_Image->PartialWidth());
         const REAL32 l_ImageHeight = static_cast<REAL32>(m_Image->PartialHeight());
         const REAL32 l_InverseTextureWidth = 1.f / l_TextureWidth;
         const REAL32 l_InverseTextureHeight = 1.f / l_TextureHeight;
         const REAL32 l_ImageU = l_ImageWidth / l_TextureWidth;
         const REAL32 l_ImageV = l_ImageHeight / l_TextureHeight;
         const REAL32 l_InverseWidth = 1.f / l_Transform(0, 0);
         const REAL32 l_InverseHeight = 1.f / l_Transform(1, 1);
         const REAL32 l_Top = m_BorderTop * l_InverseHeight;
         const REAL32 l_Left = m_BorderLeft * l_InverseWidth;
         const REAL32 l_Bottom = (l_Transform(1, 1) - m_BorderBottom) * l_InverseHeight;
         const REAL32 l_Right = (l_Transform(0, 0) - m_BorderRight) * l_InverseWidth;
         const REAL32 l_TopV = m_BorderTop * l_InverseTextureHeight;
         const REAL32 l_LeftU = m_BorderLeft * l_InverseTextureWidth;
         const REAL32 l_BottomV = (l_ImageHeight - m_BorderBottom) * l_InverseTextureHeight;
         const REAL32 l_RightU = (l_ImageWidth - m_BorderRight) * l_InverseTextureWidth;

         GWindowVertex l_Vertices[ARRAYSIZE(g_BorderCoordinates)];
         memset(l_Vertices, 0, sizeof(l_Vertices));
         for(UINT32 i = 0; i < ARRAYSIZE(g_BorderCoordinates); ++i)
         {
            switch(g_BorderCoordinates[i][0])
            {
            case 0:
               l_Vertices[i].m_Position.x = 0.f;
               l_Vertices[i].m_UV.x = 0.f;
               break;
            case 1:
               l_Vertices[i].m_Position.x = l_Left;
               l_Vertices[i].m_UV.x = l_LeftU;
               break;
            case 2:
               l_Vertices[i].m_Position.x = l_Right;
               l_Vertices[i].m_UV.x = l_RightU;
               break;
            case 3:
               l_Vertices[i].m_Position.x = 1.f;
               l_Vertices[i].m_UV.x = l_ImageU;
               break;
            }
            switch(g_BorderCoordinates[i][1])
            {
            case 0:
               l_Vertices[i].m_Position.y = 0.f;
               l_Vertices[i].m_UV.y = 0.f;
               break;
            case 1:
               l_Vertices[i].m_Position.y = l_Top;
               l_Vertices[i].m_UV.y = l_TopV;
               break;
            case 2:
               l_Vertices[i].m_Position.y = l_Bottom;
               l_Vertices[i].m_UV.y = l_BottomV;
               break;
            case 3:
               l_Vertices[i].m_Position.y = 1.f;
               l_Vertices[i].m_UV.y = l_ImageV;
               break;
            }
         }
         if(m_UseModelMaterial)
         {
            const UINT32 l_Passes = MaterialManager()->NbPasses();
            for(UINT32 i = 0; i < l_Passes; ++i)
            {
               MaterialManager()->Apply(i);
               g_Info.m_RenderDevice->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, ARRAYSIZE(g_BorderIndices),
                                                              ARRAYSIZE(g_BorderIndices) / 3, g_BorderIndices,
                                                              D3DFMT_INDEX16, l_Vertices, sizeof(GWindowVertex));
            }
         }
         else
         {
            g_Info.m_RenderDevice->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, ARRAYSIZE(g_BorderIndices),
                                                           ARRAYSIZE(g_BorderIndices) / 3, g_BorderIndices,
                                                           D3DFMT_INDEX16, l_Vertices, sizeof(GWindowVertex));
         }
      }
      else
      {
         REAL32 l_U = 1.f;
         REAL32 l_V = 1.f;
         if(m_Image)
         {
            const REAL32 l_TextureWidth = static_cast<REAL32>(m_Image->Width());
            const REAL32 l_TextureHeight = static_cast<REAL32>(m_Image->Height());
            const REAL32 l_ImageWidth = static_cast<REAL32>(m_Image->PartialWidth());
            const REAL32 l_ImageHeight = static_cast<REAL32>(m_Image->PartialHeight());
            switch(m_BackgroundType)
            {
            case GFX::EBgndType::Normal:
               l_U = l_ImageWidth / l_TextureWidth;
               l_V = l_ImageHeight / l_TextureHeight;
               break;
            case GFX::EBgndType::Stretch:
               l_U = m_RepeatX;
               l_V = m_RepeatY;
               break;
            case GFX::EBgndType::Mosaic:
               l_U = l_Transform(0, 0) / l_TextureWidth;
               l_V = l_Transform(1, 1) / l_TextureHeight;
               break;
            }
         }
         GWindowVertex l_Vertices[4];
         memset(l_Vertices, 0, sizeof(l_Vertices));
         l_Vertices[0].m_Position.x = 0.f;
         l_Vertices[0].m_Position.y = 0.f;
         l_Vertices[0].m_UV.x = l_Vertices[0].m_Position.x * l_U;
         l_Vertices[0].m_UV.y = l_Vertices[0].m_Position.y * l_V;
         l_Vertices[1].m_Position.x = 1.f;
         l_Vertices[1].m_Position.y = 0.f;
         l_Vertices[1].m_UV.x = l_Vertices[1].m_Position.x * l_U;
         l_Vertices[1].m_UV.y = l_Vertices[1].m_Position.y * l_V;
         l_Vertices[2].m_Position.x = 0.f;
         l_Vertices[2].m_Position.y = 1.f;
         l_Vertices[2].m_UV.x = l_Vertices[2].m_Position.x * l_U;
         l_Vertices[2].m_UV.y = l_Vertices[2].m_Position.y * l_V;
         l_Vertices[3].m_Position.x = 1.f;
         l_Vertices[3].m_Position.y = 1.f;
         l_Vertices[3].m_UV.x = l_Vertices[3].m_Position.x * l_U;
         l_Vertices[3].m_UV.y = l_Vertices[3].m_Position.y * l_V;
         if(m_UseModelMaterial)
         {
            const UINT32 l_Passes = MaterialManager()->NbPasses();
            for(UINT32 i = 0; i < l_Passes; ++i)
            {
               MaterialManager()->Apply(i);
               g_Info.m_RenderDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, l_Vertices, sizeof(GWindowVertex));
            }
         }
         else
         {
            g_Info.m_RenderDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, l_Vertices, sizeof(GWindowVertex));
         }
      }

      if((DeviceCaps().RasterCaps & D3DPRASTERCAPS_SCISSORTEST) && m_ClipChildren)
      {
         RECT l_Clip;
         if(in_Context->m_ScissorEnabled)
         {
            const RECT& l_Parent = in_Context->m_Scissor;
            l_Clip.top = min(max(static_cast<LONG>(l_Transform(3, 1)), l_Parent.top), LONG(BackBufferHeight()));
            l_Clip.left = min(max(static_cast<LONG>(l_Transform(3, 0)), l_Parent.left), LONG(BackBufferWidth()));
            l_Clip.bottom = min(l_Clip.top + static_cast<LONG>(l_Transform(1, 1)), l_Parent.bottom);
            if(l_Clip.bottom <= l_Clip.top)
               l_Clip.bottom = l_Clip.top;
            l_Clip.right = min(l_Clip.left + static_cast<LONG>(l_Transform(0, 0)), l_Parent.right);
            if(l_Clip.right <= l_Clip.left)
               l_Clip.right = l_Clip.left;
         }
         else
         {
            l_Clip.top = min(max(static_cast<LONG>(l_Transform(3, 1)), 0L), LONG(BackBufferHeight()));
            l_Clip.left = min(max(static_cast<LONG>(l_Transform(3, 0)), 0L), LONG(BackBufferWidth()));
            l_Clip.bottom = min(l_Clip.top + static_cast<LONG>(l_Transform(1, 1)), LONG(BackBufferHeight()));
            l_Clip.right = min(l_Clip.left + static_cast<LONG>(l_Transform(0, 0)), LONG(BackBufferWidth()));
         }
         g_Info.m_RenderDevice->SetScissorRect(&l_Clip);
         g_Info.m_RenderDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
         in_Context->m_Scissor = l_Clip;
         in_Context->m_ScissorEnabled = true;
      }
   }

   GFX::GWindow* CreateWindow()
   {
      return new GWindow;
   }
}
