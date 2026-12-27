#ifndef GOLEM_GDX_PARTICLE_SYSTEM_H
#define GOLEM_GDX_PARTICLE_SYSTEM_H

#include "includes/GFX/golem_gfx_particle_system_itf.h"
#include "includes/Hector/golem_random.h"

class CGDX_Animation_Particle;

class CGDX_Particle_System : public CGFX_Particle_System_Itf
{
public:
   CGDX_Particle_System();
   ~CGDX_Particle_System();

   virtual void Render(GFX::GRenderContext* in_Context);
   virtual CGFX_Animation_Itf* Get_Animation();
   virtual bool Randomize();
   virtual bool Set_Seed(UINT32 in_Seed);
   virtual UINT32 Get_Seed();
   virtual bool Set_Emission_Type(GFX::EParticle_Emission in_Type, GFX::GMesh* in_CustomShape = NULL);
   virtual GFX::EParticle_Emission Get_Emission_Type();
   virtual GFX::GMesh* Get_Custom_Shape();

   virtual bool Add_Particle_Type(CGFX_Particle_Type in_Type);
   virtual bool Insert_Particle_Type(CGFX_Particle_Type in_Type, UINT32 in_Index);
   virtual UINT32 Get_Nb_Particle_Types();
   virtual CGFX_Particle_Type Get_Particle_Type(UINT32 in_Index);
   virtual bool Remove_Particle_Type_At(UINT32 in_Index);
   virtual bool Clear_Particle_Types();

   virtual CGFX_Parameter& Nb_Particles() { return m_NbParticles; }
   virtual CGFX_Vector3_Parameter& Min_Position() { return m_Position.Min; }
   virtual CGFX_Vector3_Parameter& Max_Position() { return m_Position.Max; }
   virtual CGFX_Vector3_Parameter& Min_Speed() { return m_Speed.Min; }
   virtual CGFX_Vector3_Parameter& Max_Speed() { return m_Speed.Max; }
   virtual CGFX_Vector3_Parameter& Min_Acceleration() { return m_Acceleration.Min; }
   virtual CGFX_Vector3_Parameter& Max_Acceleration() { return m_Acceleration.Max; }
   virtual CGFX_Vector3_Parameter& Min_Rotation() { return m_Rotation.Min; }
   virtual CGFX_Vector3_Parameter& Max_Rotation() { return m_Rotation.Max; }
   virtual CGFX_Vector3_Parameter& Min_Rotation_Speed() { return m_RotationSpeed.Min; }
   virtual CGFX_Vector3_Parameter& Max_Rotation_Speed() { return m_RotationSpeed.Max; }
   virtual CGFX_Vector3_Parameter& Min_Rotation_Acceleration() { return m_RotationAcceleration.Min; }
   virtual CGFX_Vector3_Parameter& Max_Rotation_Acceleration() { return m_RotationAcceleration.Max; }
   virtual CGFX_Vector3_Parameter& Min_Scale() { return m_Scale.Min; }
   virtual CGFX_Vector3_Parameter& Max_Scale() { return m_Scale.Max; }
   virtual CGFX_Vector3_Parameter& Min_Scale_Speed() { return m_ScaleSpeed.Min; }
   virtual CGFX_Vector3_Parameter& Max_Scale_Speed() { return m_ScaleSpeed.Max; }
   virtual CGFX_Vector3_Parameter& Min_Scale_Acceleration() { return m_ScaleAcceleration.Min; }
   virtual CGFX_Vector3_Parameter& Max_Scale_Acceleration() { return m_ScaleAcceleration.Max; }
   virtual CGFX_Parameter& Min_Life_Attenuation() { return m_LifeAttenuation.Min; }
   virtual CGFX_Parameter& Max_Life_Attenuation() { return m_LifeAttenuation.Max; }
   virtual CGFX_Parameter& Min_Life_Alpha() { return m_LifeAlpha.Min; }
   virtual CGFX_Parameter& Max_Life_Alpha() { return m_LifeAlpha.Max; }
   virtual CGFX_Parameter& Min_Life_Alpha_Speed() { return m_LifeAlphaSpeed.Min; }
   virtual CGFX_Parameter& Max_Life_Alpha_Speed() { return m_LifeAlphaSpeed.Max; }
   virtual CGFX_Parameter& Min_Life_Alpha_Acceleration() { return m_LifeAlphaAcceleration.Min; }
   virtual CGFX_Parameter& Max_Life_Alpha_Acceleration() { return m_LifeAlphaAcceleration.Max; }
   virtual CGFX_Color_Parameter& Min_Color() { return m_Color.Min; }
   virtual CGFX_Color_Parameter& Max_Color() { return m_Color.Max; }
   virtual CGFX_Parameter& Min_Luminescence() { return m_Luminescence.Min; }
   virtual CGFX_Parameter& Max_Luminescence() { return m_Luminescence.Max; }
   virtual CGFX_Parameter& Min_Birth_Interval() { return m_BirthInterval.Min; }
   virtual CGFX_Parameter& Max_Birth_Interval() { return m_BirthInterval.Max; }
   virtual CGFX_Parameter& Min_Line_Time() { return m_LineTime.Min; }
   virtual CGFX_Parameter& Max_Line_Time() { return m_LineTime.Max; }

protected:
   virtual void PrepareInternal(CGFX_Obj_Itf* in_Container);

private:
   friend class CGDX_Animation_Particle;

   template<class T>
   struct GRange
   {
      T Min;
      T Max;
   };

   struct GEdge
   {
      GVector3D<REAL32> Start;
      GVector3D<REAL32> Delta;
      REAL32 CumulativeLength;
      REAL32 InverseLength;
   };

   struct GSurface
   {
      GVector3D<REAL32> A;
      GVector3D<REAL32> B;
      GVector3D<REAL32> C;
      REAL32 CumulativeArea;
      REAL32 InverseArea;
   };

   bool Advance(REAL32 in_Time);
   void RefreshEmissionMesh();
   REAL32 RandomSigned();
   REAL32 Sample(CGFX_Parameter& in_Min, CGFX_Parameter& in_Max);

   CGDX_Animation_Particle* m_Animation;
   REAL32 m_Time;
   GFX::EParticle_Emission m_EmissionType;
   GFX::GMesh* m_EmissionMesh;
   GFX::GMesh* m_PreviousEmissionMesh;
   REAL32 m_TotalEdgeLength;
   vector<GEdge> m_Edges;
   map<UINT32, UINT32> m_EdgeKeys;
   REAL32 m_TotalSurfaceArea;
   vector<GSurface> m_Surfaces;
   CGFX_Parameter m_NbParticles;
   GRange<CGFX_Parameter> m_BirthInterval;
   GRange<CGFX_Vector3_Parameter> m_Position;
   GRange<CGFX_Vector3_Parameter> m_Speed;
   GRange<CGFX_Vector3_Parameter> m_Acceleration;
   GRange<CGFX_Vector3_Parameter> m_Rotation;
   GRange<CGFX_Vector3_Parameter> m_RotationSpeed;
   GRange<CGFX_Vector3_Parameter> m_RotationAcceleration;
   GRange<CGFX_Vector3_Parameter> m_Scale;
   GRange<CGFX_Vector3_Parameter> m_ScaleSpeed;
   GRange<CGFX_Vector3_Parameter> m_ScaleAcceleration;
   GRange<CGFX_Parameter> m_LifeAttenuation;
   GRange<CGFX_Parameter> m_LifeAlpha;
   GRange<CGFX_Parameter> m_LifeAlphaSpeed;
   GRange<CGFX_Parameter> m_LifeAlphaAcceleration;
   GRange<CGFX_Color_Parameter> m_Color;
   GRange<CGFX_Parameter> m_Luminescence;
   GRange<CGFX_Parameter> m_LineTime;
   UINT32 m_AllocatedParticles;
   REAL32 m_NextBirth;
   UINT32 m_Seed;
   Hector::Random::GFull m_Random;
   vector<CGFX_Particle> m_Particles;
   vector<CGFX_Particle_Type> m_ParticleTypes;
};

namespace GDX
{
   CGFX_Particle_System_Itf* CreateParticleSystem();
}

#endif
