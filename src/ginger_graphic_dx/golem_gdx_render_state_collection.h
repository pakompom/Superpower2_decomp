#ifndef GOLEM_GDX_RENDER_STATE_COLLECTION_H
#define GOLEM_GDX_RENDER_STATE_COLLECTION_H

#include <d3d9.h>

#include "includes/GFX/golem_gfx_render_state_collection_itf.h"

struct IDirect3DStateBlock9;

namespace GDX
{
   extern D3DRENDERSTATETYPE g_RenderStates[GFX::RSTATE_COUNT];

   class GRenderStateCollection : public GFX::GRenderStateCollection
   {
   public:
      GRenderStateCollection();

      virtual const UINT32& Value(GFX::ERenderStateType in_RenderState) const;
      virtual UINT32& Value(GFX::ERenderStateType in_RenderState);

      virtual bool Animate(GFX::ERenderStateType in_RenderState, bool in_bAnimated);
      virtual bool Animate(GFX::ERenderStateType in_RenderState) const;

      bool Apply();

   protected:
      ~GRenderStateCollection();

   private:
      GRenderStateCollection(const GRenderStateCollection&);
      GRenderStateCollection& operator=(const GRenderStateCollection&);

      bool CreateStateBlock();
      static void ReleaseStateBlock(CGFX_Obj_Itf* in_Object);
      static void RestoreStateBlock(CGFX_Obj_Itf* in_Object);

      UINT32 m_States[GFX::RSTATE_COUNT];
      std::vector<UINT32> m_AnimatedStates;
      IDirect3DStateBlock9* m_pStateBlock;
   };
}

#endif
