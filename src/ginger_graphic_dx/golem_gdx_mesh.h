#ifndef GOLEM_GDX_MESH_H
#define GOLEM_GDX_MESH_H

#include <d3d9.h>
#include <vector>

#include "includes/GFX/golem_gfx_mesh_itf.h"

class CGDX_Mesh_Morpher;

namespace GDX
{
   class GFacetGroup;
   struct GIndexedDraw;

   class GMesh : public GFX::GMesh
   {
   public:
      GMesh();
      virtual const Hector::Geometry::GShape& Shape() const;
      virtual Hector::Geometry::GShape& Shape();
      virtual UINT32 NbFacetGroups() const;
      virtual void NbFacetGroups(UINT32 in_Count);
      virtual const GFX::GFacetGroup& FacetGroup(UINT32 in_Index) const;
      virtual GFX::GFacetGroup& FacetGroup(UINT32 in_Index);
      virtual void Render(GFX::GRenderContext* in_Context);

      bool PrepareBuffer(DWORD in_Usage, D3DPOOL in_Pool);

   protected:
      ~GMesh();
      virtual void PrepareInternal(CGFX_Obj_Itf* in_Container);

   private:
      friend class ::CGDX_Mesh_Morpher;

      IDirect3DVertexBuffer9* m_VertexBuffer;
      IDirect3DIndexBuffer9* m_IndexBuffer;
      DWORD m_Format;
      UINT32 m_Stride;
      std::vector<GIndexedDraw> m_Draws;
      Hector::Geometry::GShape m_Shape;
      std::vector<GFacetGroup> m_Groups;
   };
}

#endif
