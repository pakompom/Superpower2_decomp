#include "golem_pch.hpp"

#include "golem_gdx_particle_system.h"

#include "includes/GFX/golem_gfx_animation_itf.h"
#include "includes/GFX/golem_gfx_mesh_itf.h"

class CGDX_Animation_Particle : public CGFX_Animation_Itf
{
public:
   explicit CGDX_Animation_Particle(CGDX_Particle_System* in_System)
      : CGFX_Animation_Itf(GFX::TYPE_ANIMATION_PARTICLE), m_System(in_System)
   {
   }

   virtual bool Setup()
   {
      return true;
   }

   virtual bool Push_Animation(REAL32 in_Time)
   {
      return m_System->Advance(in_Time);
   }

   virtual bool Push_Animation(REAL32, REAL32&)
   {
      return false;
   }

private:
   CGDX_Particle_System* m_System;
};

static_assert(sizeof(CGDX_Animation_Particle) == 0x40, "GDX particle animation layout");
static_assert(sizeof(CGDX_Particle_System) == 0x27c, "GDX particle system layout");
static_assert(sizeof(CGFX_Particle) == 180, "GFX particle layout");

CGDX_Particle_System::CGDX_Particle_System()
   : CGFX_Particle_System_Itf(GFX::TYPE_PARTICLE_SYSTEM)
{
   Prepared(false);
   m_Animation = new CGDX_Animation_Particle(this);
   m_Seed = 0;
   m_Random.Seed(m_Seed);

   m_EmissionType = GFX::EMISSION_POINT;
   m_EmissionMesh = NULL;
   CGFX_Particle_Type l_DefaultType = {GFX::PARTICLE_QUAD, GFX::ORIENTATION_CAMERA, NULL};
   m_ParticleTypes.push_back(l_DefaultType);

   const GVector3D<REAL32> l_Zero(0.f, 0.f, 0.f);
   const GVector3D<REAL32> l_Gravity(0.f, -9.81f, 0.f);
   const GVector3D<REAL32> l_One(1.f, 1.f, 1.f);
   m_NbParticles = 0.f;
   m_BirthInterval.Min = 0.f;
   m_BirthInterval.Max = 0.f;
   m_Position.Min = l_Zero;
   m_Position.Max = l_Zero;
   m_Speed.Min = l_Zero;
   m_Speed.Max = l_Zero;
   m_Acceleration.Min = l_Gravity;
   m_Acceleration.Max = l_Gravity;
   m_Rotation.Min = l_Zero;
   m_Rotation.Max = l_Zero;
   m_RotationSpeed.Min = l_Zero;
   m_RotationSpeed.Max = l_Zero;
   m_RotationAcceleration.Min = l_Zero;
   m_RotationAcceleration.Max = l_Zero;
   m_Scale.Min = l_One;
   m_Scale.Max = l_One;
   m_ScaleSpeed.Min = l_Zero;
   m_ScaleSpeed.Max = l_Zero;
   m_ScaleAcceleration.Min = l_Zero;
   m_ScaleAcceleration.Max = l_Zero;
   m_LifeAttenuation.Min = 0.f;
   m_LifeAttenuation.Max = 1.f;
   m_LifeAlphaSpeed.Min = 1.f;
   m_LifeAlphaSpeed.Max = 1.f;
   m_LifeAlpha.Min = 0.f;
   m_LifeAlpha.Max = 0.f;
   m_LifeAlphaAcceleration.Min = 0.f;
   m_LifeAlphaAcceleration.Max = 0.f;
   m_Color.Min = GColorRGBReal(1.f, 1.f, 1.f, 1.f);
   m_Color.Max = GColorRGBReal(1.f, 1.f, 1.f, 1.f);
   m_Luminescence.Min = 1.f;
   m_Luminescence.Max = 1.f;
   m_LineTime.Min = 1.f;
   m_LineTime.Max = 1.f;
}

CGDX_Particle_System::~CGDX_Particle_System()
{
   for (UINT32 i = 0; i < m_ParticleTypes.size(); ++i)
   {
      if (m_ParticleTypes[i].m_Object)
         m_ParticleTypes[i].m_Object->Release();
   }
   SAFE_RELEASE(m_EmissionMesh);
   SAFE_RELEASE(m_Animation);
}

void CGDX_Particle_System::PrepareInternal(CGFX_Obj_Itf*)
{
   m_PreviousEmissionMesh = NULL;
   RefreshEmissionMesh();
   m_Time = 0.f;
   m_AllocatedParticles = 0;
   m_NextBirth = -1.f;
   m_Particles.reserve(static_cast<UINT32>(m_NbParticles.Value() * 1.5f));
   Prepared(true);
}

CGFX_Animation_Itf* CGDX_Particle_System::Get_Animation()
{
   return m_Animation;
}

bool CGDX_Particle_System::Randomize()
{
   Set_Seed(GetTickCount());
   return true;
}

bool CGDX_Particle_System::Set_Seed(UINT32 in_Seed)
{
   m_Seed = in_Seed;
   return true;
}

UINT32 CGDX_Particle_System::Get_Seed()
{
   return m_Seed;
}

bool CGDX_Particle_System::Set_Emission_Type(GFX::EParticle_Emission in_Type, GFX::GMesh* in_CustomShape)
{
   switch (in_Type)
   {
   case GFX::EMISSION_POINT:
   case GFX::EMISSION_LINE:
   case GFX::EMISSION_SQUARE:
   case GFX::EMISSION_CIRCLE:
   case GFX::EMISSION_PLANE:
   case GFX::EMISSION_DISC:
   case GFX::EMISSION_BOX:
   case GFX::EMISSION_SPHERE_SURFACE:
   case GFX::EMISSION_CUBE:
   case GFX::EMISSION_SPHERE:
      if (m_EmissionMesh)
      {
         m_EmissionMesh->Release();
         m_EmissionType = in_Type;
         m_EmissionMesh = NULL;
         return true;
      }
      break;
   case GFX::EMISSION_CUSTOM_EDGE:
   case GFX::EMISSION_CUSTOM_SURFACE:
   case GFX::EMISSION_CUSTOM_VOLUME:
      SAFE_RELEASE(m_EmissionMesh);
      m_EmissionMesh = in_CustomShape;
      if (m_EmissionMesh)
         m_EmissionMesh->Inc_Ref();
      break;
   default:
      return false;
   }

   m_EmissionType = in_Type;
   return true;
}

GFX::EParticle_Emission CGDX_Particle_System::Get_Emission_Type()
{
   return m_EmissionType;
}

GFX::GMesh* CGDX_Particle_System::Get_Custom_Shape()
{
   return m_EmissionMesh;
}

namespace
{
   bool ValidParticleType(const CGFX_Particle_Type& in_Type)
   {
      return in_Type.m_Type >= GFX::PARTICLE_LINE &&
             in_Type.m_Type <= GFX::PARTICLE_PRIMITIVE &&
             (in_Type.m_Type != GFX::PARTICLE_PRIMITIVE || in_Type.m_Object != NULL);
   }
}

bool CGDX_Particle_System::Add_Particle_Type(CGFX_Particle_Type in_Type)
{
   if (!ValidParticleType(in_Type))
      return false;

   if (in_Type.m_Object)
      in_Type.m_Object->Inc_Ref();
   m_ParticleTypes.push_back(in_Type);
   return true;
}

bool CGDX_Particle_System::Insert_Particle_Type(CGFX_Particle_Type in_Type, UINT32 in_Index)
{
   if (ValidParticleType(in_Type))
   {
      if (in_Index > m_ParticleTypes.size())
         return Add_Particle_Type(in_Type);

      if (in_Type.m_Object)
         in_Type.m_Object->Inc_Ref();
      m_ParticleTypes.insert(m_ParticleTypes.begin() + in_Index, in_Type);
      return true;
   }
   return false;
}

UINT32 CGDX_Particle_System::Get_Nb_Particle_Types()
{
   return static_cast<UINT32>(m_ParticleTypes.size());
}

CGFX_Particle_Type CGDX_Particle_System::Get_Particle_Type(UINT32 in_Index)
{
   if (in_Index < m_ParticleTypes.size())
      return m_ParticleTypes[in_Index];

   return CGFX_Particle_Type();
}

bool CGDX_Particle_System::Remove_Particle_Type_At(UINT32 in_Index)
{
   if (in_Index >= m_ParticleTypes.size())
      return false;

   vector<CGFX_Particle_Type>::iterator l_Type = m_ParticleTypes.begin() + in_Index;
   if (l_Type->m_Object)
      l_Type->m_Object->Release();
   m_ParticleTypes.erase(l_Type);
   return true;
}

bool CGDX_Particle_System::Clear_Particle_Types()
{
   m_ParticleTypes.clear();
   return true;
}

CGFX_Particle_System_Itf* GDX::CreateParticleSystem()
{
   return new CGDX_Particle_System;
}
