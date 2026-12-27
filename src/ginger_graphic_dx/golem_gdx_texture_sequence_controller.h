#ifndef GOLEM_GDX_TEXTURE_SEQUENCE_CONTROLLER_H
#define GOLEM_GDX_TEXTURE_SEQUENCE_CONTROLLER_H

#include "includes/GFX/golem_gfx_texture_sequence_itf.h"

namespace GDX
{
   class GTextureSequenceController : public GFX::GTextureSequenceController
   {
   public:
      GTextureSequenceController();
      ~GTextureSequenceController();

      virtual UINT32 Get_Nb_Parameters() const;
      virtual GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
      virtual CGFX_Parameter& Parameter(UINT32 in_Index);
      virtual CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);
      virtual bool IsAnimatedByFrame() const { return m_AnimateByFrame; }
      virtual void AnimateByFrame(bool in_Value) { m_AnimateByFrame = in_Value; }
      virtual CGFX_Parameter& Frame() { return m_Frame; }

   private:
      CGFX_Parameter m_Frame;
      bool m_AnimateByFrame;
   };
}

#endif
