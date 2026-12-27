#ifndef GOLEM_GDX_CASCADE_STAGE_H
#define GOLEM_GDX_CASCADE_STAGE_H

#include "includes/GFX/golem_gfx_default_shader_itf.h"

namespace GDX
{
   class GCascadeStage : public GFX::GCascadeStage
   {
   public:
      GCascadeStage();
      GCascadeStage(const GCascadeStage& in_Stage);
      GCascadeStage& operator=(const GCascadeStage& in_Stage);
      ~GCascadeStage();

      virtual bool ColorOperation(GFX::ECascadeOperator in_ColorOp);
      virtual GFX::ECascadeOperator ColorOperation();

      virtual bool ColorArgument0(GFX::ECascadeArgument in_ColorArg);
      virtual GFX::ECascadeArgument ColorArgument0();

      virtual bool ColorArgument1(GFX::ECascadeArgument in_ColorArg);
      virtual GFX::ECascadeArgument ColorArgument1();

      virtual bool ColorArgument2(GFX::ECascadeArgument in_ColorArg);
      virtual GFX::ECascadeArgument ColorArgument2();

      virtual bool AlphaOperation(GFX::ECascadeOperator in_AlphaOp);
      virtual GFX::ECascadeOperator AlphaOperation();

      virtual bool AlphaArgument0(GFX::ECascadeArgument in_AlphaArg);
      virtual GFX::ECascadeArgument AlphaArgument0();

      virtual bool AlphaArgument1(GFX::ECascadeArgument in_AlphaArg);
      virtual GFX::ECascadeArgument AlphaArgument1();

      virtual bool AlphaArgument2(GFX::ECascadeArgument in_AlphaArg);
      virtual GFX::ECascadeArgument AlphaArgument2();

      virtual bool Destination(GFX::ECascadeDestination in_Dest);
      virtual GFX::ECascadeDestination Destination();

      virtual CGFX_Transform_Itf* Transform();
      virtual bool Transform(CGFX_Transform_Itf* in_pTransform);

      virtual GFX::ECascadeTransformType TransformType();
      virtual bool TransformType(GFX::ECascadeTransformType in_TransType);

      virtual UINT32 TextureCoordIndex();
      virtual bool TextureCoordIndex(UINT32 in_iIndex);

      virtual UINT32 StageSampler();
      virtual bool StageSampler(UINT32 in_iSamplerID);

      bool UsesSampler() const;
      bool Apply(UINT32 in_iStage, UINT32 in_iSamplerCount);
      bool UpdateTransform(UINT32 in_iStage);

   private:
      GFX::ECascadeOperator m_ColorOperation;
      GFX::ECascadeArgument m_ColorArgument0;
      GFX::ECascadeArgument m_ColorArgument1;
      GFX::ECascadeArgument m_ColorArgument2;
      GFX::ECascadeOperator m_AlphaOperation;
      GFX::ECascadeArgument m_AlphaArgument0;
      GFX::ECascadeArgument m_AlphaArgument1;
      GFX::ECascadeArgument m_AlphaArgument2;
      GFX::ECascadeDestination m_Destination;
      UINT32 m_iStageSampler;
      CGFX_Transform_Itf* m_pTransform;
      GFX::ECascadeTransformType m_TransformType;
      UINT32 m_iTextureCoordIndex;
      bool m_bUsesSampler;
   };
}

#endif
