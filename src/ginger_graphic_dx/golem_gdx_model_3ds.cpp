#include "golem_pch.hpp"

#include "includes/GFX/golem_gfx_obj_itf.h"
#include "includes/GFX/golem_gfx_model_3ds.h"
#include <d3dx9math.h>

namespace
{
   enum E3DSChunk
   {
      CHUNK_COLOR_FLOAT = 0x0010,
      CHUNK_COLOR_BYTE = 0x0011,
      CHUNK_PERCENT_WORD = 0x0030,
      CHUNK_PERCENT_FLOAT = 0x0031,
      CHUNK_EDITOR = 0x3d3d,
      CHUNK_OBJECT = 0x4000,
      CHUNK_TRIANGLE_MESH = 0x4100,
      CHUNK_VERTICES = 0x4110,
      CHUNK_FACES = 0x4120,
      CHUNK_FACE_MATERIAL = 0x4130,
      CHUNK_TEXCOORDS = 0x4140,
      CHUNK_LOCAL_TRANSFORM = 0x4160,
      CHUNK_MAIN = 0x4d4d,
      CHUNK_MATERIAL_NAME = 0xa000,
      CHUNK_AMBIENT = 0xa010,
      CHUNK_DIFFUSE = 0xa020,
      CHUNK_SPECULAR = 0xa030,
      CHUNK_POWER = 0xa040,
      CHUNK_SPECULAR_LEVEL = 0xa041,
      CHUNK_TRANSPARENCY = 0xa050,
      CHUNK_EMISSIVE = 0xa084,
      CHUNK_DIFFUSE_MAP = 0xa200,
      CHUNK_MAP_NAME = 0xa300,
      CHUNK_MATERIAL = 0xafff,
      CHUNK_KEYFRAME = 0xb000,
      CHUNK_MESH_NODE = 0xb002,
      CHUNK_NODE_HEADER = 0xb010,
      CHUNK_PIVOT = 0xb013,
      CHUNK_ROTATION_TRACK = 0xb021,
      CHUNK_SCALE_TRACK = 0xb022,
   };

   char s_MeshNodeName[256];
}

CGFX_Model_3DS_Loader::CGFX_Model_3DS_Loader()
   : m_f(NULL)
{
}

CGFX_Model_3DS_Loader::~CGFX_Model_3DS_Loader()
{
   for (vector<CMesh_3DS>::iterator it = m_Meshes.begin(); it != m_Meshes.end(); ++it)
   {
      // BUG: These arrays use scalar delete throughout the loader.
      // The vertex pointer is checked twice and tangent space is skipped.
      SAFE_DELETE(it->m_Verts);
      SAFE_DELETE(it->m_Verts);
      SAFE_DELETE(it->m_Norms);
      SAFE_DELETE(it->m_TexCoords);
      SAFE_DELETE(it->m_Tris);
      SAFE_DELETE(it->m_roups);
      SAFE_DELETE(it->m_Smooth);
   }
}

UINT32 CGFX_Model_3DS_Loader::Get_Nb_Mesh()
{
   return static_cast<UINT32>(m_Meshes.size());
}

CMesh_3DS* CGFX_Model_3DS_Loader::Get_Mesh(UINT32 in_Index)
{
   return &m_Meshes[in_Index];
}

UINT32 CGFX_Model_3DS_Loader::Get_Nb_Material()
{
   return static_cast<UINT32>(m_Materials.size());
}

CMaterial_3DS* CGFX_Model_3DS_Loader::Get_Material(UINT32 in_Index)
{
   return &m_Materials[in_Index];
}

bool CGFX_Model_3DS_Loader::Load_File()
{
   CChunk_3DS l_Chunk;
   if (ReadChunk(l_Chunk) && l_Chunk.m_ID != CHUNK_MAIN)
   {
      m_f->Close();
      return false;
   }

   ProcessChunk(l_Chunk, C3DS_State());
   m_f->Close();
   RemoveVertexTransform();
   return true;
}

bool CGFX_Model_3DS_Loader::ReadChunk(CChunk_3DS& in_Chunk)
{
   if (!m_f)
      return false;

   in_Chunk.m_BytesRead = m_f->Read(&in_Chunk.m_ID, sizeof(in_Chunk.m_ID));
   in_Chunk.m_BytesRead += m_f->Read(&in_Chunk.m_Lenght, sizeof(in_Chunk.m_Lenght));
   return true;
}

bool CGFX_Model_3DS_Loader::SkipChunk(CChunk_3DS& in_Chunk)
{
   if (!m_f)
      return false;

   m_f->Seek(e_SEEK_CUR, in_Chunk.m_Lenght - in_Chunk.m_BytesRead);
   in_Chunk.m_BytesRead = in_Chunk.m_Lenght;
   return true;
}

bool CGFX_Model_3DS_Loader::ReadWORD(CChunk_3DS& in_Chunk, UINT16& in_Value)
{
   if (!m_f)
      return false;

   in_Chunk.m_BytesRead += m_f->Read(&in_Value, sizeof(in_Value));
   return true;
}

bool CGFX_Model_3DS_Loader::ReadASCII(CChunk_3DS& in_Chunk, char* in_Text)
{
   if (!m_f)
      return false;

   char l_Char = -1;
   do
   {
      m_f->Read(&l_Char, sizeof(l_Char));
      *in_Text++ = l_Char;
      ++in_Chunk.m_BytesRead;
   }
   while (l_Char);
   return true;
}

bool CGFX_Model_3DS_Loader::ReadPercent(CChunk_3DS& in_Chunk, REAL32& in_Value)
{
   CChunk_3DS l_Value;
   if (ReadChunk(l_Value))
   {
      in_Chunk.m_BytesRead += sizeof(l_Value.m_ID) + sizeof(l_Value.m_Lenght);
      if (l_Value.m_ID == CHUNK_PERCENT_WORD)
      {
         UINT16 l_iPercent;
         const UINT32 l_iBytesRead = m_f->Read(&l_iPercent, sizeof(l_iPercent));
         in_Value = static_cast<REAL32>(l_iPercent);
         in_Chunk.m_BytesRead += l_iBytesRead;
         return true;
      }
      if (l_Value.m_ID == CHUNK_PERCENT_FLOAT)
      {
         in_Chunk.m_BytesRead += m_f->Read(&in_Value, sizeof(in_Value));
         return true;
      }

      // BUG: An unrecognized value counts the chunk header twice.
      SkipChunk(l_Value);
      in_Chunk.m_BytesRead += l_Value.m_Lenght;
   }
   return false;
}

bool CGFX_Model_3DS_Loader::ReadColor(CChunk_3DS& in_Chunk, GColorRGBReal& in_Color)
{
   CChunk_3DS l_Value;
   if (!ReadChunk(l_Value))
      return false;

   in_Chunk.m_BytesRead += sizeof(l_Value.m_ID) + sizeof(l_Value.m_Lenght);
   if (l_Value.m_ID == CHUNK_COLOR_BYTE)
   {
      UINT8 l_iRed, l_iGreen, l_iBlue;
      m_f->Read(&l_iRed, sizeof(l_iRed));
      m_f->Read(&l_iGreen, sizeof(l_iGreen));
      m_f->Read(&l_iBlue, sizeof(l_iBlue));
      const GColorRGBReal l_Color(GColorRGBInt(l_iRed, l_iGreen, l_iBlue, 255));
      in_Color = l_Color;
      in_Chunk.m_BytesRead += 3 * sizeof(UINT8);
      return true;
   }
   if (l_Value.m_ID == CHUNK_COLOR_FLOAT)
   {
      m_f->Read(&in_Color.R, sizeof(in_Color.R));
      m_f->Read(&in_Color.G, sizeof(in_Color.G));
      m_f->Read(&in_Color.B, sizeof(in_Color.B));
      in_Color.A = 1.0f;
      in_Chunk.m_BytesRead += 3 * sizeof(REAL32);
      return true;
   }

   // BUG: An unrecognized color counts the chunk header twice.
   SkipChunk(l_Value);
   in_Chunk.m_BytesRead += l_Value.m_Lenght;
   return false;
}

bool CGFX_Model_3DS_Loader::ReadVector3(CChunk_3DS& in_Chunk, GVector3D<REAL32>& in_Vector3)
{
   if (!m_f)
      return false;

   m_f->Read(&in_Vector3.x, sizeof(in_Vector3.x));
   m_f->Read(&in_Vector3.y, sizeof(in_Vector3.y));
   m_f->Read(&in_Vector3.z, sizeof(in_Vector3.z));
   in_Chunk.m_BytesRead += 3 * sizeof(REAL32);
   return true;
}

bool CGFX_Model_3DS_Loader::ReadVector2(CChunk_3DS& in_Chunk, GVector2D<REAL32>& in_Vector2)
{
   if (!m_f)
      return false;

   m_f->Read(&in_Vector2.x, sizeof(in_Vector2.x));
   m_f->Read(&in_Vector2.y, sizeof(in_Vector2.y));
   in_Chunk.m_BytesRead += 2 * sizeof(REAL32);
   return true;
}

bool CGFX_Model_3DS_Loader::ProcessChunk(CChunk_3DS& in_Chunk, C3DS_State in_State)
{
   while (in_Chunk.m_BytesRead < in_Chunk.m_Lenght)
   {
      CChunk_3DS l_Chunk;
      ReadChunk(l_Chunk);
      CMesh_3DS* l_pMesh = in_State.m_CurrentMesh;
      CMaterial_3DS* l_pMaterial = in_State.m_CurrentMaterial;

      switch (l_Chunk.m_ID)
      {
      case CHUNK_EDITOR:
         ProcessChunk(l_Chunk, in_State);
         break;

      case CHUNK_OBJECT:
      {
         CMesh_3DS l_Mesh;
         memset(&l_Mesh, 0, sizeof(l_Mesh));
         C3DS_State l_State = in_State;
         l_Mesh.m_MaterialIndex = INVALID_INDEX;
         ReadASCII(l_Chunk, l_Mesh.m_Name);
         l_State.m_CurrentMesh = &l_Mesh;
         ProcessChunk(l_Chunk, l_State);
         m_Meshes.push_back(l_Mesh);
         break;
      }

      case CHUNK_TRIANGLE_MESH:
         ProcessChunk(l_Chunk, in_State);
         break;

      case CHUNK_VERTICES:
      {
         UINT16 l_iCount = 0;
         ReadWORD(l_Chunk, l_iCount);
         l_pMesh->m_VertCount = l_iCount;
         SAFE_DELETE(l_pMesh->m_Verts);
         l_pMesh->m_Verts = new GVector3D<REAL32>[l_iCount];
         for (UINT16 i = 0; i < l_iCount; ++i)
            ReadVector3(l_Chunk, l_pMesh->m_Verts[i]);
         break;
      }

      case CHUNK_TEXCOORDS:
      {
         UINT16 l_iCount = 0;
         ReadWORD(l_Chunk, l_iCount);
         l_pMesh->m_TexCoordCount = l_iCount;
         SAFE_DELETE(l_pMesh->m_TexCoords);
         l_pMesh->m_TexCoords = new GVector2D<REAL32>[l_iCount];
         for (UINT16 i = 0; i < l_iCount; ++i)
         {
            ReadVector2(l_Chunk, l_pMesh->m_TexCoords[i]);
            l_pMesh->m_TexCoords[i].y *= -1.0f;
         }
         break;
      }

      case CHUNK_FACES:
      {
         UINT16 l_iCount = 0;
         ReadWORD(l_Chunk, l_iCount);
         l_pMesh->m_TriCount = l_iCount;
         SAFE_DELETE(l_pMesh->m_Tris);
         l_pMesh->m_Tris = new GVector3D<INT32>[l_iCount];
         for (UINT16 i = 0; i < l_iCount; ++i)
         {
            UINT16 l_iWord;
            l_Chunk.m_BytesRead += m_f->Read(&l_iWord, sizeof(l_iWord));
            l_pMesh->m_Tris[i].x = l_iWord;
            l_Chunk.m_BytesRead += m_f->Read(&l_iWord, sizeof(l_iWord));
            l_pMesh->m_Tris[i].y = l_iWord;
            l_Chunk.m_BytesRead += m_f->Read(&l_iWord, sizeof(l_iWord));
            l_pMesh->m_Tris[i].z = l_iWord;
            l_Chunk.m_BytesRead += m_f->Read(&l_iWord, sizeof(l_iWord));
         }
         ProcessChunk(l_Chunk, in_State);
         break;
      }

      case CHUNK_FACE_MATERIAL:
         if (l_pMesh)
         {
            char l_MaterialName[256];
            ReadASCII(l_Chunk, l_MaterialName);
            UINT32 i = 0;
            // BUG: Name searches compare the entry before checking the index.
            while (strcmp(m_Materials[i].m_Name, l_MaterialName) && i < m_Materials.size())
               ++i;
            if (i < m_Materials.size())
               l_pMesh->m_MaterialIndex = i;
         }
         SkipChunk(l_Chunk);
         break;

      case CHUNK_LOCAL_TRANSFORM:
         ReadVector3(l_Chunk, l_pMesh->m_Axis[0]);
         ReadVector3(l_Chunk, l_pMesh->m_Axis[1]);
         ReadVector3(l_Chunk, l_pMesh->m_Axis[2]);
         ReadVector3(l_Chunk, l_pMesh->m_Position);
         break;

      case CHUNK_MATERIAL:
      {
         CMaterial_3DS l_Material;
         memset(&l_Material, 0, sizeof(l_Material));
         C3DS_State l_State = in_State;
         l_State.m_CurrentMaterial = &l_Material;
         ProcessChunk(l_Chunk, l_State);
         m_Materials.push_back(l_Material);
         break;
      }

      case CHUNK_MATERIAL_NAME:
         ReadASCII(l_Chunk, l_pMaterial->m_Name);
         break;
      case CHUNK_AMBIENT:
         ReadColor(l_Chunk, l_pMaterial->m_Ambient);
         break;
      case CHUNK_DIFFUSE:
         ReadColor(l_Chunk, l_pMaterial->m_Diffuse);
         break;
      case CHUNK_SPECULAR:
         ReadColor(l_Chunk, l_pMaterial->m_Specular);
         break;
      case CHUNK_POWER:
         ReadPercent(l_Chunk, l_pMaterial->m_Power);
         break;
      case CHUNK_SPECULAR_LEVEL:
         ReadPercent(l_Chunk, l_pMaterial->m_SpecularLevel);
         break;
      case CHUNK_TRANSPARENCY:
         ReadPercent(l_Chunk, l_pMaterial->m_Transparency);
         break;
      case CHUNK_EMISSIVE:
         ReadPercent(l_Chunk, l_pMaterial->m_Emissive);
         break;

      case CHUNK_DIFFUSE_MAP:
      {
         C3DS_State l_State = in_State;
         l_State.m_CurrentMapType = C3DS_State::DIFFUSE;
         ReadPercent(l_Chunk, l_pMaterial->m_DiffuseBlend);
         ProcessChunk(l_Chunk, l_State);
         break;
      }

      case CHUNK_MAP_NAME:
         if (in_State.m_CurrentMapType == C3DS_State::DIFFUSE)
            ReadASCII(l_Chunk, l_pMaterial->m_DiffuseTexture);
         break;

      case CHUNK_KEYFRAME:
         ProcessChunk(l_Chunk, in_State);
         break;

      case CHUNK_MESH_NODE:
         ProcessChunk(l_Chunk, in_State);
         break;

      case CHUNK_NODE_HEADER:
      {
         ReadASCII(l_Chunk, s_MeshNodeName);
         UINT16 l_iWord;
         ReadWORD(l_Chunk, l_iWord);
         ReadWORD(l_Chunk, l_iWord);
         ReadWORD(l_Chunk, l_iWord);
         break;
      }

      case CHUNK_PIVOT:
      {
         UINT32 i = 0;
         while (strcmp(m_Meshes[i].m_Name, s_MeshNodeName) && i < m_Meshes.size())
            ++i;
         if (i < m_Meshes.size())
         {
            GVector3D<REAL32> l_Pivot;
            ReadVector3(l_Chunk, l_Pivot);

            CMesh_3DS& l_Mesh = m_Meshes[i];
            l_Mesh.m_Pivot.x = l_Mesh.m_Axis[0].x * l_Pivot.x + l_Mesh.m_Axis[1].x * l_Pivot.y +
               l_Mesh.m_Axis[2].x * l_Pivot.z + 0.0f;
            l_Mesh.m_Pivot.y = l_Mesh.m_Axis[0].y * l_Pivot.x + l_Mesh.m_Axis[1].y * l_Pivot.y +
               l_Mesh.m_Axis[2].y * l_Pivot.z + 0.0f;
            l_Mesh.m_Pivot.z = l_Mesh.m_Axis[0].z * l_Pivot.x + l_Mesh.m_Axis[1].z * l_Pivot.y +
               l_Mesh.m_Axis[2].z * l_Pivot.z + 0.0f;
         }
         SkipChunk(l_Chunk);
         break;
      }

      case CHUNK_ROTATION_TRACK:
      {
         UINT32 i = 0;
         while (strcmp(m_Meshes[i].m_Name, s_MeshNodeName) && i < m_Meshes.size())
            ++i;
         if (i < m_Meshes.size())
         {
            UINT16 l_iWord;
            for (UINT32 j = 0; j < 10; ++j)
               ReadWORD(l_Chunk, l_iWord);

            l_Chunk.m_BytesRead += m_f->Read(&m_Meshes[i].m_RotAngle, sizeof(m_Meshes[i].m_RotAngle));
            ReadVector3(l_Chunk, m_Meshes[i].m_RotAxis);
         }
         SkipChunk(l_Chunk);
         break;
      }

      case CHUNK_SCALE_TRACK:
      {
         UINT32 i = 0;
         while (strcmp(m_Meshes[i].m_Name, s_MeshNodeName) && i < m_Meshes.size())
            ++i;
         if (i < m_Meshes.size())
         {
            UINT16 l_iWord;
            for (UINT32 j = 0; j < 10; ++j)
               ReadWORD(l_Chunk, l_iWord);

            ReadVector3(l_Chunk, m_Meshes[i].m_Scale);
         }
         SkipChunk(l_Chunk);
         break;
      }

      default:
         SkipChunk(l_Chunk);
         break;
      }

      in_Chunk.m_BytesRead += l_Chunk.m_Lenght;
   }
   return true;
}

bool CGFX_Model_3DS_Loader::RemoveVertexTransform()
{
   for (UINT32 i = 0; i < m_Meshes.size(); ++i)
   {
      CMesh_3DS& l_Mesh = m_Meshes[i];
      D3DXMATRIX l_Matrix;
      memset(&l_Matrix, 0, sizeof(l_Matrix));
      l_Matrix._11 = l_Mesh.m_Axis[0].x;
      l_Matrix._12 = l_Mesh.m_Axis[0].y;
      l_Matrix._13 = l_Mesh.m_Axis[0].z;
      l_Matrix._21 = l_Mesh.m_Axis[1].x;
      l_Matrix._22 = l_Mesh.m_Axis[1].y;
      l_Matrix._23 = l_Mesh.m_Axis[1].z;
      l_Matrix._31 = l_Mesh.m_Axis[2].x;
      l_Matrix._32 = l_Mesh.m_Axis[2].y;
      l_Matrix._33 = l_Mesh.m_Axis[2].z;
      l_Matrix._41 = l_Mesh.m_Position.x;
      l_Matrix._42 = l_Mesh.m_Position.y;
      l_Matrix._43 = l_Mesh.m_Position.z;
      l_Matrix._44 = 1.0f;

      D3DXMATRIX l_Inverse;
      D3DXMatrixInverse(&l_Inverse, NULL, &l_Matrix);
      for (UINT32 j = 0; j < l_Mesh.m_VertCount; ++j)
      {
         const GVector3D<REAL32> l_Vertex = l_Mesh.m_Verts[j] - l_Mesh.m_Pivot;
         l_Mesh.m_Verts[j].x = l_Vertex.x * l_Inverse._11 + l_Vertex.y * l_Inverse._21 +
            l_Vertex.z * l_Inverse._31 + l_Inverse._41;
         l_Mesh.m_Verts[j].y = l_Vertex.x * l_Inverse._12 + l_Vertex.y * l_Inverse._22 +
            l_Vertex.z * l_Inverse._32 + l_Inverse._42;
         l_Mesh.m_Verts[j].z = l_Vertex.x * l_Inverse._13 + l_Vertex.y * l_Inverse._23 +
            l_Vertex.z * l_Inverse._33 + l_Inverse._43;
         l_Mesh.m_Verts[j].z *= -1.0f;
      }
   }
   return true;
}
