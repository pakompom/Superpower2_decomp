#include "golem_pch.hpp"

#include <d3d9.h>

#include "gfx/golem_gfx_objects.h"
#include "golem_gdx_mesh.h"
#include "includes/GFX/golem_gfx_mesh_morpher_itf.h"
#include "golem_gdx_resource_factory.h"

using namespace GFX;

class CGDX_Mesh_Morpher : public CGFX_Mesh_Morpher_Itf
{
public:
   CGDX_Mesh_Morpher();
   ~CGDX_Mesh_Morpher();

   UINT32 Get_Nb_Parameters() const;
   EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(EParameter_Type in_Type);
   CGFX_Parameter& Parameter(UINT32 in_Index);

   void PrepareInternal(CGFX_Obj_Itf* in_Container);
   void Render(GRenderContext* in_Context);

   GMesh* Get_Initial_Mesh();
   bool Set_Initial_Mesh(GMesh* in_Mesh);
   UINT32 Nb_Deform_Shapes();
   bool Nb_Deform_Shapes(UINT32 in_Count);
   const GShape& Deform_Shape(UINT32 in_Index) const;
   GShape& Deform_Shape(UINT32 in_Index);
   CGFX_Parameter& Get_Deforming_Factor(UINT32 in_Index);

private:
   struct GVertex
   {
      GVector3D<REAL32> m_Position;
      GVector3D<REAL32> m_Normal;
   };

   GMesh* m_InitialMesh;
   UINT32 m_DeformCount;
   GShape m_DeformShapes[MORPHER_MAX_DEFORM_COUNT];
   CGFX_Parameter m_DeformFactors[MORPHER_MAX_DEFORM_COUNT];
   GVertex* m_Vertices[MORPHER_MAX_DEFORM_COUNT + 1];
   UINT32 m_NormalOffset;
   UINT32 m_VertexCount;
};

static_assert(sizeof(CGDX_Mesh_Morpher) == 0x958, "GDX mesh morpher layout");

CGDX_Mesh_Morpher::CGDX_Mesh_Morpher()
   : CGFX_Mesh_Morpher_Itf(TYPE_MESH_MORPHER)
{
   Prepared(false);
   m_InitialMesh = NULL;
   m_DeformCount = 0;
   for (UINT32 i = 0; i < MORPHER_MAX_DEFORM_COUNT; ++i)
   {
      m_Vertices[i] = NULL;
      m_DeformFactors[i] = 0.f;
   }
}

CGDX_Mesh_Morpher::~CGDX_Mesh_Morpher()
{
   SAFE_RELEASE(m_InitialMesh);
}

UINT32 CGDX_Mesh_Morpher::Get_Nb_Parameters() const
{
   return MORPHER_MAX_DEFORM_COUNT;
}

EParameter_Type CGDX_Mesh_Morpher::Parameter_Type(UINT32 in_Index) const
{
   return in_Index < MORPHER_MAX_DEFORM_COUNT ?
      static_cast<EParameter_Type>(PARAM_DEFORMATION_FACTOR_0 + in_Index) : PARAM_NONE;
}

CGFX_Parameter& CGDX_Mesh_Morpher::Parameter(EParameter_Type in_Type)
{
   if (in_Type >= PARAM_DEFORMATION_FACTOR_0)
   {
      return in_Type < PARAM_DEFORMATION_FACTOR_0 + MORPHER_MAX_DEFORM_COUNT ?
         m_DeformFactors[in_Type - PARAM_DEFORMATION_FACTOR_0] : g_Parameters.Dummy_Parameter();
   }
   return g_Parameters.Dummy_Parameter();
}

CGFX_Parameter& CGDX_Mesh_Morpher::Parameter(UINT32 in_Index)
{
   return in_Index < MORPHER_MAX_DEFORM_COUNT ? m_DeformFactors[in_Index] : g_Parameters.Dummy_Parameter();
}

void CGDX_Mesh_Morpher::PrepareInternal(CGFX_Obj_Itf*)
{
   if (!m_InitialMesh || m_InitialMesh->Type() != TYPE_MESH ||
       !static_cast<GDX::GMesh*>(m_InitialMesh)->PrepareBuffer(D3DUSAGE_DYNAMIC, D3DPOOL_DEFAULT))
   {
      return;
   }

   m_NormalOffset = INVALID_INDEX;
   GShape& l_InitialShape = m_InitialMesh->Shape();
   if (l_InitialShape.NbNormals())
      m_NormalOffset = sizeof(GVector3D<REAL32>);
   m_VertexCount = l_InitialShape.NbPositions();
   if (!m_VertexCount)
      return;

   SAFE_DELETE(m_Vertices[0]);
   m_Vertices[0] = new GVertex[m_VertexCount];
   memset(m_Vertices[0], 0, sizeof(GVertex) * m_VertexCount);

   for (UINT32 i = 0; i < l_InitialShape.NbPositions(); ++i)
      m_Vertices[0][i].m_Position = l_InitialShape.Position(i);
   if (m_NormalOffset != INVALID_INDEX)
   {
      for (UINT32 i = 0; i < l_InitialShape.NbNormals(); ++i)
         m_Vertices[0][i].m_Normal = l_InitialShape.Normal(i);
   }

   for (UINT32 i = 0; i < m_DeformCount; ++i)
   {
      SAFE_DELETE(m_Vertices[i + 1]);
      m_Vertices[i + 1] = new GVertex[m_VertexCount];
      memset(m_Vertices[i + 1], 0, sizeof(GVertex) * m_VertexCount);

      for (UINT32 j = 0; j < m_DeformShapes[i].NbPositions(); ++j)
         m_Vertices[i + 1][j].m_Position = m_DeformShapes[i].Position(j) - m_Vertices[0][j].m_Position;
      if(m_DeformShapes[i].NbNormals())
      {
         for (UINT32 j = 0; j < m_DeformShapes[i].NbNormals(); ++j)
            m_Vertices[i + 1][j].m_Normal = m_DeformShapes[i].Normal(j) - m_Vertices[0][j].m_Normal;
      }
   }
}

void CGDX_Mesh_Morpher::Render(GRenderContext* in_Context)
{
   GMesh* l_InitialMesh = m_InitialMesh;
   if (l_InitialMesh->Type() != TYPE_MESH)
      return;

   GDX::GMesh* l_Mesh = static_cast<GDX::GMesh*>(l_InitialMesh);
   if (!l_Mesh->IsPrepared())
      l_Mesh->Prepared(true);
   if (!l_Mesh->m_VertexBuffer)
      return;

   BYTE* l_Vertex;
   l_Mesh->m_VertexBuffer->Lock(0, 0, reinterpret_cast<void**>(&l_Vertex), D3DLOCK_NOOVERWRITE);
   for (UINT32 i = 0; i < m_VertexCount; l_Vertex += l_Mesh->m_Stride, ++i)
   {
      GVector3D<REAL32>* l_Position = reinterpret_cast<GVector3D<REAL32>*>(l_Vertex);
      *l_Position = m_Vertices[0][i].m_Position;

      GVector3D<REAL32>* l_Normal = NULL;
      if (m_NormalOffset != INVALID_INDEX)
      {
         l_Normal = reinterpret_cast<GVector3D<REAL32>*>(l_Vertex + m_NormalOffset);
         *l_Normal = m_Vertices[0][i].m_Normal;
      }

      for (UINT32 j = 0; j < m_DeformCount; ++j)
      {
         const REAL32 l_Factor = m_DeformFactors[j];
         *l_Position += m_Vertices[j + 1][i].m_Position * l_Factor;
         if (l_Normal)
            *l_Normal += m_Vertices[j + 1][i].m_Normal * l_Factor;
      }
   }
   l_Mesh->m_VertexBuffer->Unlock();
   l_Mesh->Render(in_Context);
}

GMesh* CGDX_Mesh_Morpher::Get_Initial_Mesh()
{
   return m_InitialMesh;
}

bool CGDX_Mesh_Morpher::Set_Initial_Mesh(GMesh* in_Mesh)
{
   SAFE_RELEASE(m_InitialMesh);
   if (in_Mesh)
   {
      in_Mesh->Inc_Ref();
      m_InitialMesh = in_Mesh;
   }
   return true;
}

UINT32 CGDX_Mesh_Morpher::Nb_Deform_Shapes()
{
   return m_DeformCount;
}

bool CGDX_Mesh_Morpher::Nb_Deform_Shapes(UINT32 in_Count)
{
   if (in_Count < MORPHER_MAX_DEFORM_COUNT)
      m_DeformCount = in_Count;
   return false;
}

const GShape& CGDX_Mesh_Morpher::Deform_Shape(UINT32 in_Index) const
{
   if (in_Index >= m_DeformCount)
      in_Index = 0;
   return m_DeformShapes[in_Index];
}

GShape& CGDX_Mesh_Morpher::Deform_Shape(UINT32 in_Index)
{
   if (in_Index >= m_DeformCount)
      in_Index = 0;
   return m_DeformShapes[in_Index];
}

CGFX_Parameter& CGDX_Mesh_Morpher::Get_Deforming_Factor(UINT32 in_Index)
{
   return in_Index < m_DeformCount ? m_DeformFactors[in_Index] : m_DeformFactors[0];
}

CGFX_Mesh_Morpher_Itf* GDX::CreateMeshMorpher()
{
   return new CGDX_Mesh_Morpher;
}
