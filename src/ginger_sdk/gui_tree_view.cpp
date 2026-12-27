#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_helper_itf.h"
#include "../includes/GFX/golem_gfx_mesh_complex_itf.h"
#include "../includes/GFX/golem_gfx_override_tsampler_itf.h"
#include "../includes/GFX/golem_gfx_transform_2d_itf.h"

namespace SDK
{
namespace GUI
{
   const GString GTreeView::TypeName(L"g_def_treev");

   void GTreeBranches::add(GTreeBranch* in_pBranch, GTreeBranch* in_pInsertBefore)
   {
      if(in_pInsertBefore)
      {
         for(iterator l_Position = begin(); l_Position != end(); ++l_Position)
         {
            if(*l_Position == in_pInsertBefore)
            {
               insert(l_Position, in_pBranch);
               break;
            }
         }
      }
      else
      {
         push_back(in_pBranch);
      }
      m_node->Modified();
   }

   void GTreeBranches::erase(GTreeBranch* in_pBranch)
   {
      for(iterator l_Position = begin(); l_Position != end(); ++l_Position)
      {
         if(*l_Position == in_pBranch)
         {
            vector<GTreeBranch*>::erase(l_Position);
            m_node->Modified();
            return;
         }
      }
   }

   void GTreeBranches::erase_at(difference_type in_iIndex)
   {
      vector<GTreeBranch*>::erase(begin() + in_iIndex);
      m_node->Modified();
   }

   void GTreeBranches::clear()
   {
      vector<GTreeBranch*>::clear();
      m_node->Modified();
   }

   GTreeBranch* GTreeBranches::FindNodeWithValue(GTreeBranch* in_pRoot, void* in_pValue)
   {
      if(in_pRoot->m_pValue == in_pValue)
         return in_pRoot;

      GTreeBranches& l_Branches = in_pRoot->Nodes();
      for(iterator l_It = l_Branches.begin(); l_It != l_Branches.end(); ++l_It)
      {
         GTreeBranch* l_pMatch = FindNodeWithValue(*l_It, in_pValue);
         if(l_pMatch)
            return l_pMatch;
      }
      return NULL;
   }

   GTreeBranch::~GTreeBranch()
   {
      while(m_Nodes.size())
      {
         delete m_Nodes[0];
         m_Nodes.erase_at(0);
      }
      if(!m_View->DestroyingObject() && m_Item)
      {
         g_Joshua.GUIManager()->ReleaseObjectAsync(m_Item);
         m_Item = NULL;
      }
   }

   void* GTreeBranch::Value()
   {
      return m_pValue;
   }

   void GTreeBranch::Value(void* in_pValue)
   {
      m_pValue = in_pValue;
   }

   GTreeBranch* GTreeBranch::ParentBranch()
   {
      return m_pParentNode;
   }

   void GTreeBranch::Modified()
   {
      if(!m_View->DestroyingObject())
         m_View->Update();
   }

   void GTreeBranch::ExpandCollapseInternal(bool in_bExpand, bool in_bRecurse)
   {
      m_Expanded = in_bExpand;
      if(m_Nodes.size() && in_bRecurse)
      {
         for(GTreeBranches::iterator l_It = m_Nodes.begin(); l_It != m_Nodes.end(); ++l_It)
            (*l_It)->Expand(true);
      }
   }

   void GTreeBranch::Expand(bool in_bRecurse)
   {
      ExpandCollapseInternal(true, in_bRecurse);
      if(m_Nodes.size())
         m_View->Update();
   }

   void GTreeBranch::Collapse(bool in_bRecurse)
   {
      ExpandCollapseInternal(false, in_bRecurse);
      if(m_Nodes.size())
         m_View->Update();
   }

   void GTreeBranch::Toggle()
   {
      if(m_Expanded)
         Collapse();
      else
         Expand();
   }

   GTreeView::GTreeView()
      : GTreeBranch(NULL, this), m_NodeType(""), m_SelectedNode(NULL), m_ImageSize(1, 1), m_ItemHeight(20), m_ItemIndent(25),
        m_ShowPlusMinus(true), m_bDestroyingObject(false), m_bFlatTreeView(false)
   {
      for(UINT32 l_Index = 0; l_Index <= ETI_Last; ++l_Index)
         m_Textures[l_Index] = NULL;
   }

   GBaseObject* GTreeView::New()
   {
      return new GTreeView;
   }

   bool GTreeView::OnCreate()
   {
      if(!GFrame::OnCreate())
         return false;

      m_iNbVisibleNode = (numeric_limits<INT16>::max)();
      m_iStartNode = 0;
      m_TreeModel = g_Joshua.Renderer()->Create_Model();
      m_TreeMesh = g_Joshua.Renderer()->CreateMeshComplex();
      m_Transform = g_Joshua.Renderer()->Create_Transform_2D();
      m_Transform->Position().X = 0.f;
      m_Transform->Position().Y = 0.f;
      m_Transform->Size().X = static_cast<REAL32>(Width());
      m_Transform->Size().Y = static_cast<REAL32>(Height());
      m_Material = g_Joshua.Renderer()->Helper()->CreateCompleteMaterial(GFX::VSTYPE_DEF_NO_LIGHT,
                                                                                    GFX::PSTYPE_DEF_SIMPLE_TXTR);
      GFX::GRenderStateCollection* l_pStates = m_Material->RenderStates(0);
      l_pStates->Value(GFX::RSTATE_ALPHA_BLEND_ENABLE) = 1;
      l_pStates->Value(GFX::RSTATE_ALPHA_SOURCE_BLEND) = GFX::BLEND_SRCALPHA;
      l_pStates->Value(GFX::RSTATE_ALPHA_DEST_BLEND) = GFX::BLEND_INVSRCALPHA;

      GFile l_File;
      g_Joshua.FileManager()->File(L"images/new/transparent.RC#000159.png", l_File);
      CGFX_Texture_Itf* l_pDefaultTexture = g_Joshua.Renderer()->TextureManager()->Create_Texture(l_File, false, L"TreeView");
      m_Material->PixelShader(0)->TextureSampler(0)->Texture(l_pDefaultTexture);
      m_Material->PixelShader(0)->TextureSampler(0)->AddressingModeU(GFX::ADDRESS_CLAMP);
      m_Material->PixelShader(0)->TextureSampler(0)->AddressingModeV(GFX::ADDRESS_CLAMP);
      m_TreeModel->Set_Primitive(m_TreeMesh);
      m_TreeModel->Set_Material(m_Material);
      m_TreeModel->Set_Transform(m_Transform);
      if(l_pDefaultTexture)
         l_pDefaultTexture->Release();
      OnResize();
      return true;
   }

   bool GTreeView::OnDestroy()
   {
      SAFE_RELEASE(m_TreeModel);
      SAFE_RELEASE(m_TreeMesh);
      SAFE_RELEASE(m_Transform);
      SAFE_RELEASE(m_Material);
      for(UINT32 l_Index = 0; l_Index <= ETI_Last; ++l_Index)
         SAFE_RELEASE(m_Textures[l_Index]);
      m_bDestroyingObject = true;
      return GFrame::OnDestroy();
   }

   GTreeBranch* GTreeView::CreateNode()
   {
      if(m_NodeType.empty())
         return NULL;

      static UINT32 l_iNextNode = 0;
      GTreeBranch* l_pBranch = new GTreeBranch(
         CREATE_GUI_OBJECT(m_NodeType, GString(L"NODE") + GString(l_iNextNode++), this, false, true), this);
      l_pBranch->m_Expanded = false;
      return l_pBranch;
   }

   void GTreeView::SetImage(ETreeImages in_Image, const GString& in_Filename)
   {
      m_Images[in_Image] = in_Filename;
      SAFE_RELEASE(m_Textures[in_Image]);
      GFile l_File;
      if(g_Joshua.FileManager()->File(in_Filename, l_File))
      {
         m_Textures[in_Image] = g_Joshua.Renderer()->TextureManager()->Create_Texture(l_File, true, in_Filename);
         m_ImageSize.x = m_Textures[in_Image]->PartialWidth();
         m_ImageSize.y = m_Textures[in_Image]->PartialHeight();
      }
   }

   void GTreeView::ItemType(const GString& in_Type)
   {
      if(m_NodeType.empty())
         m_NodeType = in_Type;
   }

   void GTreeView::ImageSize(INT32 in_iX, INT32 in_iY)
   {
      m_ImageSize.x = in_iX;
      m_ImageSize.y = in_iY;
      OnResize();
   }

   void GTreeView::ItemHeight(INT16 in_iHeight)
   {
      m_ItemHeight = in_iHeight;
      OnResize();
   }

   void GTreeView::ItemIndent(INT16 in_iIndent)
   {
      m_ItemIndent = in_iIndent;
      OnResize();
   }

   void GTreeView::StartNode(INT16 in_iStart)
   {
      m_iStartNode = in_iStart;
   }

   void GTreeView::NbVisibleNode(INT16 in_iCount)
   {
      m_iNbVisibleNode = in_iCount;
   }

   void GTreeView::StretchImage(bool in_bX, bool in_bY)
   {
      m_bStretchImageX = in_bX;
      m_bStretchImageY = in_bY;
      OnResize();
   }

   void GTreeView::FlatTreeView(bool in_bEnabled)
   {
      m_bFlatTreeView = in_bEnabled;
   }

   void GTreeView::ShowPlusMinus(bool in_bEnabled)
   {
      m_ShowPlusMinus = in_bEnabled;
      m_View->Update();
   }

   void GTreeView::Show()
   {
      GBaseObject::Show();
      Update();
   }

   void GTreeView::SelectedNode(GTreeBranch* in_pNode, bool in_bNodeDoubleClicked)
   {
      GEventData l_Event;
      l_Event.Data = this;
      l_Event.Mouse.IsDoubleClick = in_bNodeDoubleClicked;
      if(in_pNode == m_SelectedNode && in_bNodeDoubleClicked)
         m_pOwner->FireCustomEvent(ECustomEvents::OnNodeDoubleClicked, l_Event);
      else if(in_pNode != m_SelectedNode)
      {
         if(m_SelectedNode)
            m_pOwner->FireCustomEvent(ECustomEvents::OnNodeUnSelected, l_Event);
         m_SelectedNode = in_pNode;
         if(in_pNode)
            m_pOwner->FireCustomEvent(ECustomEvents::OnNodeSelected, l_Event);
      }
   }

   void GTreeView::CountVisibleRecursive(INT32& in_iCount, GTreeBranch* in_pBranch)
   {
      ++in_iCount;
      if(in_pBranch->Expanded())
      {
         GTreeBranches& l_Branches = in_pBranch->Nodes();
         for(GTreeBranches::iterator l_It = l_Branches.begin(); l_It != l_Branches.end(); ++l_It)
            CountVisibleRecursive(in_iCount, *l_It);
      }
   }

   INT32 GTreeView::CountVisible()
   {
      INT32 l_iCount = 0;
      CountVisibleRecursive(l_iCount, m_View);
      return max(l_iCount - 1, 1);
   }

   GTreeBranch* GTreeView::FindNode(UINT32& in_iIndex, GTreeBranch* in_pRoot)
   {
      if(!in_pRoot)
         in_pRoot = this;
      GTreeBranches& l_Branches = in_pRoot->Nodes();
      for(GTreeBranches::iterator l_It = l_Branches.begin(); l_It != l_Branches.end(); ++l_It)
      {
         GTreeBranch* l_pBranch = *l_It;
         if(in_iIndex-- == 0 || (l_pBranch->Expanded() && (l_pBranch = FindNode(in_iIndex, l_pBranch))))
            return l_pBranch;
      }
      return NULL;
   }

   EEventStatus::Enum GTreeView::OnMouseDown(const GEventData& in_EventData, GBaseObject* in_pCaller)
   {
      if(in_pCaller || !in_EventData.Mouse.Actor.Bits.Left)
         return EEventStatus::Callback;

      UINT32 l_iIndex = in_EventData.Y() / m_ItemHeight;
      GTreeBranch* l_pNode = FindNode(l_iIndex);
      if(!l_pNode)
         return EEventStatus::Callback;
      if(in_EventData.X() > l_pNode->Item()->Left())
         SelectedNode(l_pNode, in_EventData.Mouse.IsDoubleClick);
      else if(in_EventData.X() > l_pNode->Item()->Left() - m_ItemIndent)
      {
         GEventData l_Event;
         l_Event.Mouse = in_EventData.Mouse;
         l_Event.Keyboard = in_EventData.Keyboard;
         l_Event.Data = l_pNode;
         l_pNode->Toggle();
         if(l_pNode->Expanded())
            m_pOwner->FireCustomEvent(ECustomEvents::OnNodeExpand, l_Event);
         else
            m_pOwner->FireCustomEvent(ECustomEvents::OnNodeCollapse, l_Event);
      }
      else
         OnResize();

      return EEventStatus::Callback;
   }

   void GTreeView::OnResize()
   {
      const REAL32 l_fWidth = static_cast<REAL32>(Width());
      m_Transform->Size().X = l_fWidth;
      const REAL32 l_fHeight = static_cast<REAL32>(Height());
      m_Transform->Size().Y = l_fHeight;
      m_GridSize.x = static_cast<LONG>(ceil(static_cast<REAL64>(Width()) / m_ItemIndent));
      m_GridSize.y = static_cast<LONG>(ceil(static_cast<REAL64>(Height()) / m_ItemHeight));
      m_TreeMesh->NbFacetGroups(m_GridSize.x * m_GridSize.y);

      const UINT32 l_NbPositions = (m_GridSize.x + 1) * (m_GridSize.y + 1);
      m_TreeMesh->Shape().NbPositions(l_NbPositions);
      m_TreeMesh->Shape().NbTxtrs(1);
      m_TreeMesh->Shape().NbUVCoords(0, 4);
      const GVector2D<REAL32> l_TextureSize(
         pow(2.f, ceil(log(static_cast<REAL32>(m_ImageSize.x)) / log(2.f))),
         pow(2.f, ceil(log(static_cast<REAL32>(m_ImageSize.y)) / log(2.f))));
      const GVector2D<REAL32> l_MinUV(0.5 / l_TextureSize.x, 0.5 / l_TextureSize.y);
      GVector2D<REAL32> l_MaxUV;
      l_MaxUV.x = (!m_bStretchImageX ? m_ImageSize.x / l_TextureSize.x : m_ItemIndent / l_TextureSize.x) + l_MinUV.x;
      l_MaxUV.y = (!m_bStretchImageY ? m_ImageSize.y / l_TextureSize.y : m_ItemHeight / l_TextureSize.y) + l_MinUV.y;
      m_TreeMesh->Shape().UVCoord(0, 0) = GVector2D<REAL32>(l_MinUV.x, l_MinUV.y);
      m_TreeMesh->Shape().UVCoord(0, 1) = GVector2D<REAL32>(l_MinUV.x, l_MaxUV.y);
      m_TreeMesh->Shape().UVCoord(0, 2) = GVector2D<REAL32>(l_MaxUV.x, l_MaxUV.y);
      m_TreeMesh->Shape().UVCoord(0, 3) = GVector2D<REAL32>(l_MaxUV.x, l_MinUV.y);

      const GVector2D<REAL32> l_Step(static_cast<REAL32>(m_ItemIndent) / Width(),
                                      static_cast<REAL32>(m_ItemHeight) / Height());
      for(INT32 l_iRow = 0; l_iRow <= m_GridSize.y; ++l_iRow)
      {
         for(INT32 l_iColumn = 0; l_iColumn <= m_GridSize.x; ++l_iColumn)
         {
            m_TreeMesh->Shape().Position(l_iRow * (m_GridSize.x + 1) + l_iColumn).Set(
               l_iColumn * l_Step.x, l_iRow * l_Step.y, 0.f);
         }
      }

      for(INT32 l_iRow = 0; l_iRow < m_GridSize.y; ++l_iRow)
      {
         for(INT32 l_iColumn = 0; l_iColumn < m_GridSize.x; ++l_iColumn)
         {
            GFX::GFacetGroupComplex& l_Facet = m_TreeMesh->FacetGroupComplex(l_iRow * m_GridSize.x + l_iColumn);
            if(!l_Facet.NbOverrides())
            {
               GFX::GOverrideTSampler* l_pOverride = g_Joshua.Renderer()->CreateOverrideTSampler();
               l_pOverride->OriginalTextureSamplerID(0);
               l_pOverride->AddOverrides(GFX::TSOVERRIDE_TEXTURE);
               l_Facet.AddOverride(l_pOverride);
               l_pOverride->Release();
            }
            l_Facet.Positions().Type(Geometry::FACETS_TRIANGLE, true);
            Geometry::GFacetList& l_Positions = l_Facet.Positions();
            l_Positions.NbIndexes(6);
            l_Positions.Index(0) = l_iRow * (m_GridSize.x + 1) + l_iColumn;
            l_Positions.Index(1) = l_iRow * (m_GridSize.x + 1) + l_iColumn + 1;
            l_Positions.Index(2) = (l_iRow + 1) * (m_GridSize.x + 1) + l_iColumn;
            l_Positions.Index(3) = l_iRow * (m_GridSize.x + 1) + l_iColumn + 1;
            l_Positions.Index(4) = (l_iRow + 1) * (m_GridSize.x + 1) + l_iColumn + 1;
            l_Positions.Index(5) = (l_iRow + 1) * (m_GridSize.x + 1) + l_iColumn;
            l_Facet.UVCoords(0).NbIndexes(6);
            l_Facet.UVCoords(0).Index(0) = 0;
            l_Facet.UVCoords(0).Index(1) = 3;
            l_Facet.UVCoords(0).Index(2) = 1;
            l_Facet.UVCoords(0).Index(3) = 3;
            l_Facet.UVCoords(0).Index(4) = 2;
            l_Facet.UVCoords(0).Index(5) = 1;
         }
      }
      m_pModel->Add_Child(m_TreeModel);
      Update();
   }

   void GTreeView::DoLayout(GTreeBranch* in_pBase, UINT16& io_iTop, UINT16 in_iIndent,
                            bool in_bParentExpanded, vector<ETreeImages>& io_States)
   {
      if(m_bFlatTreeView)
         in_iIndent = 0;
      while(static_cast<INT32>(io_States.size()) < in_iIndent + 2)
         io_States.push_back(ETI_Empty);
      for(GTreeBranches::iterator l_It = in_pBase->Nodes().begin(); l_It != in_pBase->Nodes().end(); ++l_It)
      {
         GTreeBranch* l_pBranch = *l_It;
         const GTreeBranches::iterator l_Next = l_It + 1;
         io_States[in_iIndent] = l_Next == in_pBase->Nodes().end() ? ETI_Empty : ETI_Trunk;
         if(l_pBranch->m_pParentNode == in_pBase && !in_pBase->Expanded() && !in_pBase->m_pParentNode)
            in_pBase->Expand();

         if(in_pBase->Expanded() && in_bParentExpanded)
         {
            const INT32 l_iRow = io_iTop - m_iStartNode;
            if(l_iRow < 0)
            {
               GBaseObject* l_pItem = l_pBranch->Item();
               if(l_pItem->Visible())
                  l_pItem->Hide();
               ++io_iTop;
            }
            else
            {
               l_pBranch->Item()->Position(m_ItemIndent * (in_iIndent + (m_View->m_ShowPlusMinus ? 1 : 0)), l_iRow * m_ItemHeight);
               GBaseObject* l_pItem = l_pBranch->Item();
               const INT32 l_iWidth = Width();
               l_pItem->Size(l_iWidth - m_ItemIndent * (in_iIndent + (m_View->m_ShowPlusMinus ? 1 : 0)), m_ItemHeight);
               for(INT32 l_iColumn = 0; l_iColumn < m_GridSize.x; ++l_iColumn)
               {
                  GFX::GFacetGroup& l_Facet = m_TreeMesh->FacetGroup((io_iTop - m_iStartNode) * m_GridSize.x + l_iColumn);
                  if(l_iColumn <= in_iIndent)
                  {
                     l_Facet.Visibility() = 1.f;
                     GFX::GOverrideTSampler* l_pOverride = static_cast<GFX::GOverrideTSampler*>(l_Facet.Override(0));
                     if(l_iColumn == in_iIndent)
                     {
                        if(l_pBranch->Nodes().size())
                        {
                           if(l_pBranch->Expanded())
                              l_pOverride->OverrideTextureSampler()->Texture(m_Textures[ETI_Collapse]);
                           else
                              l_pOverride->OverrideTextureSampler()->Texture(m_Textures[ETI_Expand]);
                        }
                        else if(m_bFlatTreeView)
                        {
                           if(l_Next == in_pBase->Nodes().end())
                              l_pOverride->OverrideTextureSampler()->Texture(m_Textures[ETI_Last]);
                           else
                              l_pOverride->OverrideTextureSampler()->Texture(m_Textures[ETI_Branch]);
                        }
                        else
                           l_pOverride->OverrideTextureSampler()->Texture(m_Textures[ETI_Leaf]);
                     }
                     else if(l_iColumn == in_iIndent - 1)
                     {
                        l_pOverride->OverrideTextureSampler()->Texture(
                           m_Textures[l_Next == in_pBase->Nodes().end() ? ETI_Last : ETI_Branch]);
                     }
                     else
                        l_pOverride->OverrideTextureSampler()->Texture(m_Textures[io_States[l_iColumn + 1]]);
                  }
                  else
                  {
                     l_Facet.Visibility() = 0.f;
                  }
               }
               ++io_iTop;
               l_pItem = l_pBranch->Item();
               if(!l_pItem->Visible())
                  l_pItem->Show();
               if(io_iTop == m_iStartNode + m_iNbVisibleNode)
                  in_bParentExpanded = false;
            }
         }
         else
         {
            GBaseObject* l_pItem = l_pBranch->Item();
            if(l_pItem->Visible())
               l_pItem->Hide();
         }
         l_pBranch->m_pParentNode = in_pBase;
         DoLayout(l_pBranch, io_iTop, in_iIndent + 1, in_bParentExpanded && in_pBase->Expanded(), io_States);
      }
   }

   bool GTreeView::Update()
   {
      UINT16 l_iTop = 0;
      vector<ETreeImages> l_States;
      l_States.push_back(ETI_Empty);
      m_iNbVisibleNode = 0;
      m_View->DoLayout(m_View, l_iTop, 0, true, l_States);
      for(; l_iTop < m_GridSize.y; ++l_iTop)
      {
         for(INT32 l_iColumn = 0; l_iColumn < m_GridSize.x; ++l_iColumn)
            m_TreeMesh->FacetGroup(l_iTop * m_GridSize.x + l_iColumn).Visibility() = 0.f;
      }
      return true;
   }
}
}
