#include "golem_pch.hpp"
#include <d3d9.h>

#include "golem_gdx_renderer_context.h"
#include "golem_gdx_render_state_collection.h"

namespace GDX
{
   using namespace GFX;

   D3DRENDERSTATETYPE g_RenderStates[RSTATE_COUNT] = {
      D3DRS_FILLMODE,
      D3DRS_CULLMODE,
      D3DRS_SHADEMODE,
      D3DRS_ZENABLE,
      D3DRS_ZWRITEENABLE,
      D3DRS_ZFUNC,
      D3DRS_ALPHATESTENABLE,
      D3DRS_ALPHAREF,
      D3DRS_ALPHAFUNC,
      D3DRS_ALPHABLENDENABLE,
      D3DRS_BLENDOP,
      D3DRS_SRCBLEND,
      D3DRS_DESTBLEND,
      D3DRS_BLENDFACTOR,
      D3DRS_DITHERENABLE,
      D3DRS_COLORWRITEENABLE
   };

   UINT32 g_DefaultRenderStates[RSTATE_COUNT] = {
      FILL_SOLID,
      CULL_CCW,
      SHADE_GOURAUD,
      TRUE,
      TRUE,
      TEST_LESSEQUAL,
      FALSE,
      0,
      TEST_ALWAYS,
      FALSE,
      BLEND_ADD,
      BLEND_ONE,
      BLEND_ZERO,
      0xFFFFFFFF,
      FALSE,
      COLOR_WRITE_RED | COLOR_WRITE_GREEN | COLOR_WRITE_BLUE | COLOR_WRITE_ALPHA
   };

   UINT32 g_InvalidRenderState;

   static_assert(sizeof(GRenderStateCollection) == 148, "GDX render-state collection layout");

   GRenderStateCollection::GRenderStateCollection()
      : GFX::GRenderStateCollection(TYPE_RENDER_STATE_COLLECTION)
   {
      memcpy(m_States, g_DefaultRenderStates, sizeof(m_States));
      m_pStateBlock = NULL;
      g_Info.RegisterDeviceResource(this, ReleaseStateBlock, RestoreStateBlock);
   }

   GRenderStateCollection::~GRenderStateCollection()
   {
      UnregisterDeviceResource(this);
      SAFE_RELEASE(m_pStateBlock);
   }

   const UINT32& GRenderStateCollection::Value(ERenderStateType in_RenderState) const
   {
      return in_RenderState < RSTATE_COUNT ? m_States[in_RenderState] : g_InvalidRenderState;
   }

   UINT32& GRenderStateCollection::Value(ERenderStateType in_RenderState)
   {
      return in_RenderState < RSTATE_COUNT ? m_States[in_RenderState] : g_InvalidRenderState;
   }

   bool GRenderStateCollection::Animate(ERenderStateType in_RenderState, bool in_bAnimated)
   {
      std::vector<UINT32>::iterator l_State = m_AnimatedStates.begin();
      while (l_State != m_AnimatedStates.end() && *l_State != static_cast<UINT32>(in_RenderState))
         ++l_State;
      // BUG: False toggles membership, while true leaves it unchanged.
      if (l_State != m_AnimatedStates.end())
      {
         if (!in_bAnimated)
            m_AnimatedStates.erase(l_State);
      }
      else if (!in_bAnimated)
      {
         const UINT32 l_RenderState = static_cast<UINT32>(in_RenderState);
         m_AnimatedStates.push_back(l_RenderState);
      }
      return true;
   }

   bool GRenderStateCollection::Animate(ERenderStateType in_RenderState) const
   {
      std::vector<UINT32>::const_iterator l_State = m_AnimatedStates.begin();
      const std::vector<UINT32>::const_iterator l_End = m_AnimatedStates.end();
      while (l_State != l_End && *l_State != static_cast<UINT32>(in_RenderState))
         ++l_State;
      return l_State != l_End ? true : false;
   }

   bool GRenderStateCollection::CreateStateBlock()
   {
      SAFE_RELEASE(m_pStateBlock);
      std::sort(m_AnimatedStates.begin(), m_AnimatedStates.end());

      g_Info.m_RenderDevice->BeginStateBlock();
      std::vector<UINT32>::const_iterator l_Animated = m_AnimatedStates.begin();
      UINT32 l_AnimatedState = INVALID_INDEX;
      if (l_Animated != m_AnimatedStates.end())
         l_AnimatedState = *l_Animated;

      for (UINT32 i = 0; i < RSTATE_COUNT; ++i)
      {
         if (i != l_AnimatedState)
         {
            g_Info.m_RenderDevice->SetRenderState(g_RenderStates[i], m_States[i]);
         }
         else
         {
            ++l_Animated;
            if (l_Animated != m_AnimatedStates.end())
               l_AnimatedState = *l_Animated;
            else
               l_AnimatedState = INVALID_INDEX;
         }
      }
      g_Info.m_RenderDevice->EndStateBlock(&m_pStateBlock);
      return true;
   }

   bool GRenderStateCollection::Apply()
   {
      if (!m_pStateBlock)
      {
         CreateStateBlock();
         if (!m_pStateBlock)
            return false;
      }

      m_pStateBlock->Apply();
      for (UINT32 i = 0; i < m_AnimatedStates.size(); ++i)
      {
         UINT32 l_State = m_AnimatedStates[i];
         g_Info.m_RenderDevice->SetRenderState(g_RenderStates[l_State], m_States[l_State]);
      }
      return true;
   }

   void GRenderStateCollection::ReleaseStateBlock(CGFX_Obj_Itf* in_Object)
   {
      GRenderStateCollection* l_Collection = static_cast<GRenderStateCollection*>(in_Object);
      SAFE_RELEASE(l_Collection->m_pStateBlock);
   }

   void GRenderStateCollection::RestoreStateBlock(CGFX_Obj_Itf* in_Object)
   {
      static_cast<GRenderStateCollection*>(in_Object)->CreateStateBlock();
   }
}
