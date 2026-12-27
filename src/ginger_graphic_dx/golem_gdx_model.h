#ifndef GOLEM_GDX_MODEL_H
#define GOLEM_GDX_MODEL_H

#include "includes/GFX/golem_gfx_model_itf.h"
#include "golem_gdx_render_context.h"

class CGDX_Model : public CGFX_Model_Itf
{
public:
   CGDX_Model();
   ~CGDX_Model();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(UINT32 in_Index);
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);

   void Render(GFX::GRenderContext* in_Context);
   CGFX_Parameter& Visibility();
   CGFX_Transform_Itf* Get_Transform();
   bool Set_Transform(CGFX_Transform_Itf* in_Transform);
   CGFX_Primitive_Itf* Get_Primitive();
   bool Set_Primitive(CGFX_Primitive_Itf* in_Primitive);
   GFX::GMaterial* Get_Material();
   bool Set_Material(GFX::GMaterial* in_Material);
   CGFX_Model_Itf* Get_Parent();
   bool Add_Child(CGFX_Model_Itf* in_Child);
   bool Insert_Child(CGFX_Model_Itf* in_Child, UINT32 in_Index);
   UINT32 Get_Nb_Children();
   CGFX_Model_Itf* Get_Child(UINT32 in_Index);
   UINT32 Get_Child_Index(CGFX_Model_Itf* in_Child);
   bool Remove_Child(CGFX_Model_Itf* in_Child);
   bool Remove_Child_At(UINT32 in_Index);
   bool Clear_Children();
   bool Bring_To_Front(CGFX_Model_Itf* in_Child);
   bool Send_To_Back(CGFX_Model_Itf* in_Child);
   bool Move_Front(CGFX_Model_Itf* in_Child);
   bool Move_Back(CGFX_Model_Itf* in_Child);
   UINT32 NbOverrides();
   bool AddOverride(GFX::GOverride* in_Override);
   bool RemoveOverride(GFX::GOverride* in_Override);
   bool RemoveOverrideAt(UINT32 in_Index);
   void ClearOverrides();
   GFX::GOverride* Override(UINT32 in_Index);
   void UpdateRenderContext(const GFX::GRenderContext* in_Context);

protected:
   bool Set_Parent(CGFX_Model_Itf* in_Parent);

private:
   CGFX_Parameter m_Visibility;
   CGFX_Transform_Itf* m_Transform;
   CGFX_Primitive_Itf* m_Primitive;
   GFX::GMaterial* m_Material;
   vector<GFX::GOverride*> m_Overrides;
   CGFX_Model_Itf* m_Parent;
   vector<CGFX_Model_Itf*> m_Children;
   GFX::GRenderContext m_Context;
   GMatrix4x4<REAL32> m_Matrix;
   UINT32 m_ContextInUse;
};

#endif
