#include "golem_pch.hpp"

#include <d3dx9.h>

#include "golem_gdx_renderer_context.h"
#include "golem_gdx_particle_system.h"
#include "golem_gdx_render_context.h"
#include "golem_gdx_material.h"
#include "includes/Hector/golem_pixel.h"

namespace
{
   struct GParticleVertex
   {
      GVector3D<REAL32> Position;
      D3DCOLOR Color;
      GVector2D<REAL32> TexCoord;
   };
}

void CGDX_Particle_System::Render(GFX::GRenderContext* in_Context)
{
   GMatrix4x4<REAL32>* l_OriginalTransform = in_Context->m_VertexShaderContext.m_Transform;
   GParticleVertex l_Quad[4];
   l_Quad[0].Position = GVector3D<REAL32>(-0.5f, -0.5f, 0.f);
   l_Quad[1].Position = GVector3D<REAL32>( 0.5f, -0.5f, 0.f);
   l_Quad[2].Position = GVector3D<REAL32>(-0.5f,  0.5f, 0.f);
   l_Quad[3].Position = GVector3D<REAL32>( 0.5f,  0.5f, 0.f);
   l_Quad[0].TexCoord = GVector2D<REAL32>(0.f, 1.f);
   l_Quad[1].TexCoord = GVector2D<REAL32>(1.f, 1.f);
   l_Quad[2].TexCoord = GVector2D<REAL32>(0.f, 0.f);
   l_Quad[3].TexCoord = GVector2D<REAL32>(1.f, 0.f);

   in_Context->m_FVF = D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1;
   GDX::g_Info.m_RenderDevice->SetFVF(in_Context->m_FVF);
   GDX::MaterialManager()->Context(in_Context);

   GMatrix4x4<REAL32> l_Transform(*in_Context->m_VertexShaderContext.m_View);
   D3DXMATRIX l_CameraBillboard;
   D3DXMATRIX l_WorldBillboard;
   memset(&l_CameraBillboard, 0, sizeof(l_CameraBillboard));
   memset(&l_WorldBillboard, 0, sizeof(l_WorldBillboard));

   const GVector3D<REAL32> l_Forward(l_Transform(0, 2), l_Transform(1, 2), l_Transform(2, 2));
   l_CameraBillboard._31 = l_Forward.x;
   l_CameraBillboard._32 = l_Forward.y;
   l_CameraBillboard._33 = l_Forward.z;
   const GVector3D<REAL32> l_ViewUp(l_Transform(0, 1), l_Transform(1, 1), l_Transform(2, 1));
   GVector3D<REAL32> l_Right = l_ViewUp.CrossProduct(l_Forward);
   l_Right.Normalize();
   l_CameraBillboard._11 = l_Right.x;
   l_CameraBillboard._12 = l_Right.y;
   l_CameraBillboard._13 = l_Right.z;
   const GVector3D<REAL32> l_CameraUp = l_Forward.CrossProduct(l_Right);
   l_CameraBillboard._21 = l_CameraUp.x;
   l_CameraBillboard._22 = l_CameraUp.y;
   l_CameraBillboard._23 = l_CameraUp.z;
   l_CameraBillboard._44 = 1.f;

   l_WorldBillboard._31 = l_Forward.x;
   l_WorldBillboard._32 = l_Forward.y;
   l_WorldBillboard._33 = l_Forward.z;
   l_Right = GVector3D<REAL32>(0.f, 1.f, 0.f).CrossProduct(l_Forward);
   l_Right.Normalize();
   l_WorldBillboard._11 = l_Right.x;
   l_WorldBillboard._12 = l_Right.y;
   l_WorldBillboard._13 = l_Right.z;
   const GVector3D<REAL32> l_WorldUp = l_Forward.CrossProduct(l_Right);
   l_WorldBillboard._21 = l_WorldUp.x;
   l_WorldBillboard._22 = l_WorldUp.y;
   l_WorldBillboard._23 = l_WorldUp.z;
   l_WorldBillboard._44 = 1.f;

   const UINT32 l_Passes = GDX::MaterialManager()->NbPasses();
   const UINT32 l_Count = RoundToInt(m_NbParticles.Value());
   D3DXMATRIX* const l_DXTransform = reinterpret_cast<D3DXMATRIX*>(&l_Transform);
   D3DXMATRIX l_Offset;
   D3DXMATRIX l_Combined;
   D3DXMATRIX l_Transposed;
   const REAL64 l_TwoPi = 2.0 * Math::PI;

   for(UINT32 i = 0; i < l_Count; ++i)
   {
      CGFX_Particle& l_Particle = m_Particles[i];
      const CGFX_Particle_Type& l_Type = m_ParticleTypes[l_Particle.m_TypeIndex];
      if(l_Particle.m_Life > 1.f)
         l_Particle.m_Life = 0.f;
      if(!(l_Particle.m_Life > 0.f))
         continue;

      if(l_Particle.m_PositionUpdate)
      {
         l_Particle.m_Position += l_Particle.m_StartPos;
         D3DXMatrixTranslation(&l_Offset, l_Particle.m_Position.x,
                               l_Particle.m_Position.y, l_Particle.m_Position.z);
         // BUG: After a draw, this can be the previous particle's transform.
         D3DXMatrixMultiply(&l_Combined,
            reinterpret_cast<const D3DXMATRIX*>(in_Context->m_VertexShaderContext.m_Transform), &l_Offset);
         l_Particle.m_Position = GVector3D<REAL32>(l_Combined._41, l_Combined._42, l_Combined._43);
         l_Particle.m_PositionUpdate = false;
      }

      const REAL32 l_Age = m_Time - l_Particle.m_Time;
      const REAL32 l_Life = 1.f - l_Particle.m_LifeAttenuation * l_Age;
      l_Particle.m_Life = l_Life;
      if(!(l_Life > 0.f && l_Life <= 1.f))
         continue;

      GVector3D<REAL32> l_Position = l_Particle.m_Position;
      GVector3D<REAL32> l_Rotation = l_Particle.m_Rotation;
      l_Position += l_Particle.m_Speed * l_Age;
      l_Position += l_Particle.m_Accel * l_Age * l_Age * 0.5f;
      l_Rotation += l_Particle.m_RotationSpeed * l_Age;
      GVector3D<REAL32> l_Scale = l_Particle.m_Scale;
      l_Rotation += l_Particle.m_RotationAccel * l_Age * l_Age * 0.5f;
      l_Scale += l_Particle.m_ScaleSpeed * l_Age;
      l_Scale += l_Particle.m_ScaleAccel * l_Age * l_Age * 0.5f;

      // BUG: Both alpha curves use speed for the quadratic term too.
      const REAL32 l_Alpha = l_Particle.m_LifeAlpha + l_Particle.m_LifeAlphaSpeed * l_Life +
         l_Particle.m_LifeAlphaSpeed * l_Life * l_Life * 0.5f;
      const GColorRGBReal l_Luminescence(l_Particle.m_Luminescence - 1.f);
      GColorRGBReal l_Color = l_Particle.m_Color + l_Luminescence;
      l_Color.A = l_Alpha * l_Particle.m_Color.A;
      D3DCOLOR l_Diffuse;
      GPixelManager::ConvertFromRGBReal(l_Color, PIXELFMT_A8R8G8B8, &l_Diffuse);
      l_Quad[0].Color = l_Diffuse;
      l_Quad[1].Color = l_Diffuse;
      l_Quad[2].Color = l_Diffuse;
      l_Quad[3].Color = l_Diffuse;

      if(l_Type.m_Type == GFX::PARTICLE_LINE)
      {
         const REAL32 l_EndAge = l_Age + l_Particle.m_LineTime;
         GVector3D<REAL32> l_End = l_Particle.m_Position;
         l_End += l_Particle.m_Speed * l_EndAge;
         l_End += l_Particle.m_Accel * l_EndAge * l_EndAge * 0.5f;
         const REAL32 l_EndLife = 1.f - l_EndAge * l_Particle.m_LifeAttenuation;
         const REAL32 l_EndAlpha = l_Particle.m_LifeAlpha + l_Particle.m_LifeAlphaSpeed * l_EndLife +
            l_Particle.m_LifeAlphaSpeed * l_EndLife * l_EndLife * 0.5f;
         l_Color.A = l_EndAlpha * l_Particle.m_Color.A;
         D3DCOLOR l_EndDiffuse;
         GPixelManager::ConvertFromRGBReal(l_Color, PIXELFMT_A8R8G8B8, &l_EndDiffuse);

         GParticleVertex l_Line[2];
         D3DXMatrixIdentity(l_DXTransform);
         l_Line[0].Color = l_Diffuse;
         l_Line[1].Color = l_EndDiffuse;
         in_Context->m_VertexShaderContext.m_Transform = &l_Transform;
         l_Line[0].Position.Set(l_Position.x, l_Position.y, l_Position.z);
         l_Line[0].TexCoord.Set(0.f, 0.f);
         l_Line[1].Position.Set(l_End.x, l_End.y, l_End.z);
         l_Line[1].TexCoord.Set(1.f, 0.f);

         for(UINT32 j = 0; j < l_Passes; ++j)
         {
            GDX::MaterialManager()->Apply(j);
            GDX::g_Info.m_RenderDevice->DrawPrimitiveUP(D3DPT_LINELIST, 1, l_Line, sizeof(GParticleVertex));
         }
      }
      else
      {
         D3DXMatrixScaling(&l_Offset, l_Scale.x, l_Scale.y, l_Scale.z);
         D3DXMATRIX l_Rotate;
         if(l_Type.m_Orientation == GFX::ORIENTATION_CAMERA)
         {
            const REAL32 l_Angle = l_Rotation.x / l_TwoPi;
            D3DXMatrixRotationZ(&l_Rotate, l_Angle);
            D3DXMatrixTranspose(&l_Transposed, &l_Rotate);
            D3DXMatrixMultiply(&l_Combined, &l_Offset, &l_Rotate);
            D3DXMatrixMultiply(l_DXTransform, &l_Combined, &l_CameraBillboard);
         }
         else if(l_Type.m_Orientation == GFX::ORIENTATION_WORLD)
         {
            const REAL32 l_Angle = l_Rotation.x / l_TwoPi;
            D3DXMatrixRotationZ(&l_Rotate, l_Angle);
            D3DXMatrixTranspose(&l_Transposed, &l_Rotate);
            D3DXMatrixMultiply(&l_Combined, &l_Offset, &l_Rotate);
            D3DXMatrixMultiply(l_DXTransform, &l_Combined, &l_WorldBillboard);
         }
         else
         {
            D3DXMatrixRotationX(&l_Rotate, l_Rotation.x);
            D3DXMatrixMultiply(l_DXTransform, &l_Offset, &l_Rotate);
            D3DXMatrixRotationY(&l_Rotate, l_Rotation.y);
            D3DXMatrixMultiply(&l_Combined, l_DXTransform, &l_Rotate);
            D3DXMatrixRotationZ(&l_Rotate, l_Rotation.z);
            D3DXMatrixMultiply(l_DXTransform, &l_Combined, &l_Rotate);
         }

         l_Transform(3, 0) = l_Position.x;
         l_Transform(3, 1) = l_Position.y;
         l_Transform(3, 2) = l_Position.z;
         in_Context->m_VertexShaderContext.m_Transform = &l_Transform;
         if(l_Type.m_Type == GFX::PARTICLE_QUAD)
         {
            for(UINT32 j = 0; j < l_Passes; ++j)
            {
               GDX::MaterialManager()->Apply(j);
               GDX::g_Info.m_RenderDevice->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, l_Quad, sizeof(GParticleVertex));
            }
         }
      }
   }

   in_Context->m_VertexShaderContext.m_Transform = l_OriginalTransform;
}
