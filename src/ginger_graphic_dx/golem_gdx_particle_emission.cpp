#include "golem_pch.hpp"

#include <d3dx9.h>

#include "golem_gdx_particle_system.h"

#include "includes/GFX/golem_gfx_mesh_itf.h"

void CGDX_Particle_System::RefreshEmissionMesh()
{
   if(m_EmissionMesh == m_PreviousEmissionMesh)
      return;

   m_PreviousEmissionMesh = m_EmissionMesh;
   m_TotalEdgeLength = 0.f;
   m_Edges.clear();
   m_EdgeKeys.clear();
   m_TotalSurfaceArea = 0.f;
   m_Surfaces.clear();

   // BUG: Clearing a custom mesh leaves the previous pointer set, so this refresh can dereference NULL.
   for(UINT32 i = 0; i < m_EmissionMesh->NbFacetGroups(); ++i)
   {
      if(m_EmissionMesh->FacetGroup(i).Facets().Type() == Geometry::FACETS_TRIANGLE &&
         m_EmissionMesh->FacetGroup(i).Facets().Indexed())
      {
         for(UINT32 j = 0; j < m_EmissionMesh->FacetGroup(i).Facets().NbIndexes(); j += 3)
         {
            const INT32 l_A = m_EmissionMesh->FacetGroup(i).Facets().Index(j);
            const INT32 l_B = m_EmissionMesh->FacetGroup(i).Facets().Index(j + 1);
            const INT32 l_C = m_EmissionMesh->FacetGroup(i).Facets().Index(j + 2);
            INT32 l_EdgeIndexes[3][2] = {{l_A, l_B}, {l_B, l_C}, {l_C, l_A}};
            for(UINT32 k = 0; k < 3; ++k)
            {
               const INT32 l_End = l_EdgeIndexes[k][1];
               const INT32 l_Start = l_EdgeIndexes[k][0];
               if(l_Start > l_End)
               {
                  l_EdgeIndexes[k][0] = l_End;
                  l_EdgeIndexes[k][1] = l_Start;
               }

               // BUG: Distinct 32-bit vertex indexes can collide in the two 16-bit halves.
               const UINT32 l_Key = MAKELONG(l_EdgeIndexes[k][0], l_EdgeIndexes[k][1]);
               if(m_EdgeKeys.find(l_Key) == m_EdgeKeys.end())
               {
                  const GVector3D<REAL32> l_StartPosition = m_EmissionMesh->Shape().Position(l_EdgeIndexes[k][0]);
                  const GVector3D<REAL32> l_EndPosition = m_EmissionMesh->Shape().Position(l_EdgeIndexes[k][1]);
                  const GVector3D<REAL32> l_Delta = l_EndPosition - l_StartPosition;
                  GEdge l_Edge;
                  l_Edge.CumulativeLength = m_TotalEdgeLength;
                  // The edge and surface records hold the weight until it is accumulated, then its reciprocal.
                  l_Edge.InverseLength = l_Delta.Length();
                  l_Edge.Start = l_StartPosition;
                  l_Edge.Delta = l_Delta;
                  m_TotalEdgeLength += l_Edge.InverseLength;
                  l_Edge.InverseLength = 1.f / l_Edge.InverseLength;
                  m_EdgeKeys.insert(std::make_pair(l_Key, 0u));
                  m_Edges.push_back(l_Edge);
               }
            }

            GSurface l_Surface;
            l_Surface.A = m_EmissionMesh->Shape().Position(l_A);
            l_Surface.B = m_EmissionMesh->Shape().Position(l_B);
            l_Surface.C = m_EmissionMesh->Shape().Position(l_C);
            const GVector3D<REAL32> l_AB = l_Surface.B - l_Surface.A;
            const GVector3D<REAL32> l_AC = l_Surface.C - l_Surface.A;
            l_Surface.InverseArea = l_AB.CrossProduct(l_AC).Length() * 0.5f;
            l_Surface.CumulativeArea = m_TotalSurfaceArea;
            m_TotalSurfaceArea += l_Surface.InverseArea;
            l_Surface.InverseArea = 1.f / l_Surface.InverseArea;
            m_Surfaces.push_back(l_Surface);
         }

         // Only cumulative weights are used for the end markers.
         GEdge l_EdgeEnd;
         l_EdgeEnd.CumulativeLength = m_TotalEdgeLength;
         m_Edges.push_back(l_EdgeEnd);

         GSurface l_SurfaceEnd;
         l_SurfaceEnd.CumulativeArea = m_TotalSurfaceArea;
         m_Surfaces.push_back(l_SurfaceEnd);
      }
   }
}

inline REAL32 CGDX_Particle_System::RandomSigned()
{
   return m_Random.RandomReal() * 2.f - 1.f;
}

inline REAL32 CGDX_Particle_System::Sample(CGFX_Parameter& in_Min, CGFX_Parameter& in_Max)
{
   return in_Min.Value() + m_Random.RandomReal() * (in_Max.Value() - in_Min.Value());
}

bool CGDX_Particle_System::Advance(REAL32 in_Time)
{
   if(m_NextBirth < 0.f)
   {
      m_NextBirth = 0.f;
      m_Random.Seed(m_Seed);
   }

   const UINT32 l_Count = RoundToInt(m_NbParticles.Value());
   if(m_AllocatedParticles < l_Count)
   {
      if(m_Particles.capacity() < l_Count)
         m_Particles.reserve((3 * l_Count) >> 1);
      m_Particles.resize(l_Count);
      for(UINT32 i = m_AllocatedParticles; i < l_Count; ++i)
      {
         m_Particles[i].m_Life = 0.f;
         m_Particles[i].m_New = true;
      }
      m_AllocatedParticles = l_Count;
   }

   if(in_Time >= m_Time)
   {
      RefreshEmissionMesh();
      for(UINT32 i = 0; i < l_Count; ++i)
      {
         CGFX_Particle& l_Particle = m_Particles[i];
         if(l_Particle.m_Life <= 0.f && m_NextBirth < in_Time)
         {
            l_Particle.m_PositionUpdate = true;
            l_Particle.m_New = false;
            GVector3D<REAL32>& l_StartPos = l_Particle.m_StartPos;
            switch(m_EmissionType)
            {
            case GFX::EMISSION_LINE:
               l_StartPos.x = RandomSigned();
               l_StartPos.y = 0.f;
               l_StartPos.z = 0.f;
               break;
            case GFX::EMISSION_SQUARE:
               {
                  const REAL32 l_Side = m_Random.RandomReal();
                  if(l_Side < 0.25f)
                  {
                     l_StartPos.x = l_Side * 8.f - 1.f;
                     l_StartPos.y = -1.f;
                  }
                  else if(l_Side < 0.5f)
                  {
                     l_StartPos.x = (l_Side - 0.25f) * 8.f - 1.f;
                     l_StartPos.y = 1.f;
                  }
                  else if(l_Side < 0.75f)
                  {
                     l_StartPos.y = (l_Side - 0.5f) * 8.f - 1.f;
                     l_StartPos.x = -1.f;
                  }
                  else
                  {
                     l_StartPos.y = (l_Side - 0.75f) * 8.f - 1.f;
                     l_StartPos.x = 1.f;
                  }
                  l_StartPos.z = 0.f;
               }
               break;
            case GFX::EMISSION_CIRCLE:
               {
                  const REAL32 l_Angle = m_Random.RandomReal() * 2.f * D3DX_PI;
                  l_StartPos.x = cosf(l_Angle);
                  l_StartPos.y = sinf(l_Angle);
                  l_StartPos.z = 0.f;
               }
               break;
            case GFX::EMISSION_PLANE:
               l_StartPos.x = RandomSigned();
               l_StartPos.y = RandomSigned();
               l_StartPos.z = 0.f;
               break;
            case GFX::EMISSION_DISC:
               {
                  l_StartPos.z = 0.f;
                  REAL32 l_X, l_Y;
                  do
                  {
                     l_X = RandomSigned();
                     l_Y = RandomSigned();
                  }
                  while(l_Y * l_Y + l_X * l_X > 1.f);
                  l_StartPos.x = l_X;
                  l_StartPos.y = l_Y;
               }
               break;
            case GFX::EMISSION_BOX:
               {
                  const UINT32 l_Face = static_cast<UINT32>(m_Random.RandomReal() * 6.f);
                  const REAL32 l_U = RandomSigned();
                  const REAL32 l_V = RandomSigned();
                  switch(l_Face)
                  {
                  case 0: l_StartPos.Set(l_U, 1.f, l_V); break;
                  case 1: l_StartPos.Set(l_U, -1.f, l_V); break;
                  case 2: l_StartPos.Set(1.f, l_U, l_V); break;
                  case 3: l_StartPos.Set(-1.f, l_U, l_V); break;
                  // BUG: Both Z faces emit from the positive side.
                  case 4:
                  case 5: l_StartPos.Set(l_U, l_V, 1.f); break;
                  }
               }
               break;
            case GFX::EMISSION_SPHERE_SURFACE:
               {
                  REAL32 l_X, l_Y, l_Z;
                  do
                  {
                     l_X = RandomSigned();
                     l_Y = RandomSigned();
                     l_Z = RandomSigned();
                  }
                  while(l_X * l_X + l_Y * l_Y + l_Z * l_Z > 1.f);
                  GVector3D<REAL32> l_Position(l_X, l_Y, l_Z);
                  l_Position.Normalize();
                  l_StartPos.x = l_Position.x;
                  l_StartPos.y = l_Position.y;
                  l_StartPos.z = l_Position.z;
               }
               break;
            case GFX::EMISSION_CUBE:
               l_StartPos.x = RandomSigned();
               l_StartPos.y = RandomSigned();
               l_StartPos.z = RandomSigned();
               break;
            case GFX::EMISSION_SPHERE:
               {
                  REAL32 l_X, l_Y, l_Z;
                  do
                  {
                     l_X = RandomSigned();
                     l_Y = RandomSigned();
                     l_Z = RandomSigned();
                  }
                  while(l_X * l_X + l_Y * l_Y + l_Z * l_Z > 1.f);
                  l_StartPos.x = l_X;
                  l_StartPos.y = l_Y;
                  l_StartPos.z = l_Z;
               }
               break;
            case GFX::EMISSION_CUSTOM_EDGE:
               if(m_EmissionMesh)
               {
                  const REAL32 l_Distance = m_Random.RandomReal() * m_TotalEdgeLength;
                  const GEdge* l_Edge = &m_Edges[0];
                  const GEdge* l_Next = l_Edge + 1;
                  while(l_Next->CumulativeLength < l_Distance)
                     l_Edge = l_Next++;
                  const REAL32 l_Ratio = (l_Distance - l_Edge->CumulativeLength) * l_Edge->InverseLength;
                  l_StartPos = l_Edge->Start + l_Edge->Delta * l_Ratio;
               }
               else
                  l_StartPos.Set(0.f, 0.f, 0.f);
               break;
            case GFX::EMISSION_CUSTOM_SURFACE:
               if(m_EmissionMesh)
               {
                  const REAL32 l_Area = m_Random.RandomReal() * m_TotalSurfaceArea;
                  const GSurface* l_Surface = &m_Surfaces[0];
                  const GSurface* l_Next = l_Surface + 1;
                  while(l_Next->CumulativeArea < l_Area)
                     l_Surface = l_Next++;

                  REAL32 l_A;
                  REAL32 l_B;
                  REAL32 l_C;
                  do
                  {
                     l_A = m_Random.RandomReal();
                     l_B = m_Random.RandomReal();
                     l_C = 1.f - l_A - l_B;
                  }
                  while(l_C < 0.f);

                  l_StartPos = l_Surface->A * l_A + l_Surface->B * l_B + l_Surface->C * l_C;
               }
               else
                  l_StartPos.Set(0.f, 0.f, 0.f);
               break;
            default:
               l_StartPos.Set(0.f, 0.f, 0.f);
               break;
            }
            l_Particle.m_Position.x = Sample(m_Position.Min.X, m_Position.Max.X);
            l_Particle.m_Position.y = Sample(m_Position.Min.Y, m_Position.Max.Y);
            l_Particle.m_Position.z = Sample(m_Position.Min.Z, m_Position.Max.Z);
            l_Particle.m_Speed.x = Sample(m_Speed.Min.X, m_Speed.Max.X);
            l_Particle.m_Speed.y = Sample(m_Speed.Min.Y, m_Speed.Max.Y);
            l_Particle.m_Speed.z = Sample(m_Speed.Min.Z, m_Speed.Max.Z);
            l_Particle.m_Accel.x = Sample(m_Acceleration.Min.X, m_Acceleration.Max.X);
            l_Particle.m_Accel.y = Sample(m_Acceleration.Min.Y, m_Acceleration.Max.Y);
            l_Particle.m_Accel.z = Sample(m_Acceleration.Min.Z, m_Acceleration.Max.Z);
            l_Particle.m_Rotation.x = Sample(m_Rotation.Min.X, m_Rotation.Max.X);
            l_Particle.m_Rotation.y = Sample(m_Rotation.Min.Y, m_Rotation.Max.Y);
            l_Particle.m_Rotation.z = Sample(m_Rotation.Min.Z, m_Rotation.Max.Z);
            l_Particle.m_RotationSpeed.x = Sample(m_RotationSpeed.Min.X, m_RotationSpeed.Max.X);
            l_Particle.m_RotationSpeed.y = Sample(m_RotationSpeed.Min.Y, m_RotationSpeed.Max.Y);
            l_Particle.m_RotationSpeed.z = Sample(m_RotationSpeed.Min.Z, m_RotationSpeed.Max.Z);
            l_Particle.m_RotationAccel.x = Sample(m_RotationAcceleration.Min.X, m_RotationAcceleration.Max.X);
            l_Particle.m_RotationAccel.y = Sample(m_RotationAcceleration.Min.Y, m_RotationAcceleration.Max.Y);
            l_Particle.m_RotationAccel.z = Sample(m_RotationAcceleration.Min.Z, m_RotationAcceleration.Max.Z);
            l_Particle.m_Scale.x = Sample(m_Scale.Min.X, m_Scale.Max.X);
            l_Particle.m_Scale.y = Sample(m_Scale.Min.Y, m_Scale.Max.Y);
            l_Particle.m_Scale.z = Sample(m_Scale.Min.Z, m_Scale.Max.Z);
            l_Particle.m_ScaleSpeed.x = Sample(m_ScaleSpeed.Min.X, m_ScaleSpeed.Max.X);
            l_Particle.m_ScaleSpeed.y = Sample(m_ScaleSpeed.Min.Y, m_ScaleSpeed.Max.Y);
            l_Particle.m_ScaleSpeed.z = Sample(m_ScaleSpeed.Min.Z, m_ScaleSpeed.Max.Z);
            l_Particle.m_ScaleAccel.x = Sample(m_ScaleAcceleration.Min.X, m_ScaleAcceleration.Max.X);
            l_Particle.m_ScaleAccel.y = Sample(m_ScaleAcceleration.Min.Y, m_ScaleAcceleration.Max.Y);
            l_Particle.m_ScaleAccel.z = Sample(m_ScaleAcceleration.Min.Z, m_ScaleAcceleration.Max.Z);
            l_Particle.m_Color.A = Sample(m_Color.Min.A, m_Color.Max.A);
            l_Particle.m_Color.R = Sample(m_Color.Min.R, m_Color.Max.R);
            l_Particle.m_Color.G = Sample(m_Color.Min.G, m_Color.Max.G);
            l_Particle.m_Color.B = Sample(m_Color.Min.B, m_Color.Max.B);
            l_Particle.m_Luminescence = Sample(m_Luminescence.Min, m_Luminescence.Max);
            l_Particle.m_LineTime = Sample(m_LineTime.Min, m_LineTime.Max);
            l_Particle.m_LifeAttenuation = Sample(m_LifeAttenuation.Min, m_LifeAttenuation.Max);
            l_Particle.m_Life = 1.f;
            l_Particle.m_LifeAlpha = Sample(m_LifeAlpha.Min, m_LifeAlpha.Max);
            l_Particle.m_LifeAlphaSpeed = Sample(m_LifeAlphaSpeed.Min, m_LifeAlphaSpeed.Max);
            l_Particle.m_LifeAlphaAccel = Sample(m_LifeAlphaAcceleration.Min, m_LifeAlphaAcceleration.Max);
            l_Particle.m_Time = m_NextBirth;
            const UINT32 l_iTypeCount = static_cast<UINT32>(m_ParticleTypes.size());
            l_Particle.m_TypeIndex = static_cast<UINT32>(m_Random.RandomReal() * static_cast<REAL32>(l_iTypeCount));
            // Sample() would round the interval to REAL32 before the addition.
            m_NextBirth += m_BirthInterval.Min.Value() + m_Random.RandomReal() *
               (m_BirthInterval.Max.Value() - m_BirthInterval.Min.Value());
         }
      }
   }
   else
      m_NextBirth = in_Time;

   m_Time = in_Time;
   return true;
}
