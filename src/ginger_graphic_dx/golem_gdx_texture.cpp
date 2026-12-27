#include "golem_pch.hpp"

#include <d3dx9.h>

#include "golem_gdx_material.h"
#include "golem_gdx_render_tree.h"
#include "golem_gdx_renderer_context.h"
#include "golem_gdx_resource_factory.h"
#include "golem_gdx_texture_manager.h"
#include "golem_gdx_texture_sequence_controller.h"
#include "gfx/golem_gfx_objects.h"
#include "includes/hector/golem_memory_buffer.h"

namespace GDX
{
   static bool ConvertPixelFormat(EPixelFormat in_Format, D3DFORMAT& out_Format)
   {
      switch (in_Format)
      {
      case PIXELFMT_R8G8B8: out_Format = D3DFMT_R8G8B8; return true;
      case PIXELFMT_A8R8G8B8: out_Format = D3DFMT_A8R8G8B8; return true;
      case PIXELFMT_X8R8G8B8: out_Format = D3DFMT_X8R8G8B8; return true;
      case PIXELFMT_R5G6B5: out_Format = D3DFMT_R5G6B5; return true;
      case PIXELFMT_X1R5G5B5: out_Format = D3DFMT_X1R5G5B5; return true;
      case PIXELFMT_A1R5G5B5: out_Format = D3DFMT_A1R5G5B5; return true;
      case PIXELFMT_A4R4G4B4: out_Format = D3DFMT_A4R4G4B4; return true;
      case PIXELFMT_R3G3B2: out_Format = D3DFMT_R3G3B2; return true;
      case PIXELFMT_A8: out_Format = D3DFMT_A8; return true;
      case PIXELFMT_A8R3G3B2: out_Format = D3DFMT_A8R3G3B2; return true;
      case PIXELFMT_X4R4G4B4: out_Format = D3DFMT_X4R4G4B4; return true;
      case PIXELFMT_A2B10G10R10: out_Format = D3DFMT_A2B10G10R10; return true;
      case PIXELFMT_A8B8G8R8: out_Format = D3DFMT_A8B8G8R8; return true;
      case PIXELFMT_X8B8G8R8: out_Format = D3DFMT_X8B8G8R8; return true;
      case PIXELFMT_G16R16: out_Format = D3DFMT_G16R16; return true;
      case PIXELFMT_A2R10G10B10: out_Format = D3DFMT_A2R10G10B10; return true;
      case PIXELFMT_A16B16G16R16: out_Format = D3DFMT_A16B16G16R16; return true;
      default: out_Format = D3DFMT_UNKNOWN; return false;
      }
   }

   static bool ConvertPixelFormat(D3DFORMAT in_Format, EPixelFormat& out_Format)
   {
      switch (in_Format)
      {
      case D3DFMT_R8G8B8: out_Format = PIXELFMT_R8G8B8; return true;
      case D3DFMT_A8R8G8B8: out_Format = PIXELFMT_A8R8G8B8; return true;
      case D3DFMT_X8R8G8B8: out_Format = PIXELFMT_X8R8G8B8; return true;
      case D3DFMT_R5G6B5: out_Format = PIXELFMT_R5G6B5; return true;
      case D3DFMT_X1R5G5B5: out_Format = PIXELFMT_X1R5G5B5; return true;
      case D3DFMT_A1R5G5B5: out_Format = PIXELFMT_A1R5G5B5; return true;
      case D3DFMT_A4R4G4B4: out_Format = PIXELFMT_A4R4G4B4; return true;
      case D3DFMT_R3G3B2: out_Format = PIXELFMT_R3G3B2; return true;
      case D3DFMT_A8: out_Format = PIXELFMT_A8; return true;
      case D3DFMT_A8R3G3B2: out_Format = PIXELFMT_A8R3G3B2; return true;
      case D3DFMT_X4R4G4B4: out_Format = PIXELFMT_X4R4G4B4; return true;
      case D3DFMT_A2B10G10R10: out_Format = PIXELFMT_A2B10G10R10; return true;
      case D3DFMT_A8B8G8R8: out_Format = PIXELFMT_A8B8G8R8; return true;
      case D3DFMT_X8B8G8R8: out_Format = PIXELFMT_X8B8G8R8; return true;
      case D3DFMT_G16R16: out_Format = PIXELFMT_G16R16; return true;
      case D3DFMT_A2R10G10B10: out_Format = PIXELFMT_A2R10G10B10; return true;
      case D3DFMT_A16B16G16R16: out_Format = PIXELFMT_A16B16G16R16; return true;
      default: out_Format = PIXELFMT_UNKNOWN; return false;
      }
   }

   GTextureSequenceController::GTextureSequenceController()
      : GFX::GTextureSequenceController(GFX::TYPE_TEXTURE_SEQUENCE_CONTROLLER), m_AnimateByFrame(false)
   {
      m_Frame = 0.f;
   }

   GTextureSequenceController::~GTextureSequenceController()
   {
   }

   UINT32 GTextureSequenceController::Get_Nb_Parameters() const { return 1; }

   GFX::EParameter_Type GTextureSequenceController::Parameter_Type(UINT32 in_Index) const
   {
      return in_Index == 0 ? GFX::PARAM_FRAME : GFX::PARAM_NONE;
   }

   CGFX_Parameter& GTextureSequenceController::Parameter(UINT32 in_Index)
   {
      return in_Index != 0 ? GFX::g_Parameters.Dummy_Parameter() : m_Frame;
   }

   CGFX_Parameter& GTextureSequenceController::Parameter(GFX::EParameter_Type in_Type)
   {
      return in_Type != GFX::PARAM_FRAME ? GFX::g_Parameters.Dummy_Parameter() : m_Frame;
   }

   class GTextureSequence : public GFX::GTextureSequence
   {
   public:
      GTextureSequence(const vector<CGFX_Texture_Itf*>& in_Frames)
         : GFX::GTextureSequence(GFX::TYPE_TEXTURE_SEQUENCE)
      {
         m_Controller = new GTextureSequenceController;
         m_Frames.resize(in_Frames.size());
         for (UINT32 i = 0; i < in_Frames.size(); ++i)
            m_Frames[i] = in_Frames[i];
      }

      virtual void* TxtrHandle()
      {
         INT32 l_Frame;
         if(m_Controller->IsAnimatedByFrame())
            l_Frame = static_cast<INT32>(m_Controller->Frame().Value());
         else
            l_Frame = static_cast<INT32>(m_Controller->Frame().Value() * m_Frames.size());
         l_Frame = max(min(l_Frame, static_cast<INT32>(m_Frames.size()) - 1), 0);
         return m_Frames[l_Frame] ? m_Frames[l_Frame]->TxtrHandle() : NULL;
      }

      virtual EPixelFormat ColorFormat() const
      {
         if (!m_Frames.empty())
            return m_Frames.front()->ColorFormat();
         return PIXELFMT_UNKNOWN;
      }
      virtual UINT32 NumMipmap() const
      {
         if (!m_Frames.empty())
            return m_Frames.front()->NumMipmap();
         return 0;
      }
      virtual UINT32 Width() const
      {
         if (!m_Frames.empty())
            return m_Frames.front()->Width();
         return 0;
      }
      virtual UINT32 Height() const
      {
         if (!m_Frames.empty())
            return m_Frames.front()->Height();
         return 0;
      }
      virtual bool IsPartial() const
      {
         if (!m_Frames.empty())
            return m_Frames.front()->IsPartial();
         return false;
      }
      virtual UINT32 PartialWidth() const
      {
         if (!m_Frames.empty())
            return m_Frames.front()->PartialWidth();
         return 0;
      }
      virtual UINT32 PartialHeight() const
      {
         if (!m_Frames.empty())
            return m_Frames.front()->PartialHeight();
         return 0;
      }
      virtual bool GetImage(GImage2D&) { return false; }
      virtual bool GetMipmap(GImage2D&, UINT32) { return false; }
      virtual bool SetImage(GImage2D&) { return false; }
      virtual bool SetMipmap(GImage2D&, UINT32) { return false; }
      virtual bool LockImage(GImage2D*) { return false; }
      virtual bool Unlock() { return false; }
      virtual UINT32 NbFrames() const { return static_cast<UINT32>(m_Frames.size()); }
      virtual CGFX_Texture_Itf* Frame(UINT32 in_Index) { return in_Index < m_Frames.size() ? m_Frames[in_Index] : NULL; }
      virtual GFX::GTextureSequenceController* Controller() { return m_Controller; }

   protected:
      ~GTextureSequence()
      {
         SAFE_RELEASE(m_Controller);
         for (UINT32 i = 0; i < m_Frames.size(); ++i)
            SAFE_RELEASE(m_Frames[i]);
      }

   private:
      vector<CGFX_Texture_Itf*> m_Frames;
      GTextureSequenceController* m_Controller;
   };
}

TextureNameMap CGFX_Texture_Manager_Itf::s_TexturesByName;

CGFX_Texture_Itf::~CGFX_Texture_Itf()
{
   CGFX_Texture_Manager_Itf::s_TexturesByName.erase(Name());
}

bool CGFX_Texture_Itf::Name(const GString& in_Name)
{
   if (CGFX_Texture_Manager_Itf::s_TexturesByName.find(in_Name) == CGFX_Texture_Manager_Itf::s_TexturesByName.end())
   {
      CGFX_Texture_Manager_Itf::s_TexturesByName.erase(Name());
      CGFX_Obj_Itf::Name(in_Name);
      CGFX_Texture_Manager_Itf::s_TexturesByName[Name()] = this;
      return true;
   }
   return false;
}

class CGDX_Texture_2D : public CGFX_Texture_Itf
{
public:
   CGDX_Texture_2D();

   bool Init_With_D3DTexture(IDirect3DTexture9* in_Texture, bool in_Partial, const D3DXIMAGE_INFO& in_Info)
   {
      m_Texture = in_Texture;
      if (in_Texture->GetLevelDesc(0, &m_Description) != D3D_OK)
      {
         GString l_Error("CGDX_Texture_2D::Init_With_D3DTexture() : GetLevelDesc() : ");
         return false;
      }
      m_Source = in_Info;
      m_Partial = in_Partial;
      if (!in_Partial)
      {
         m_Source.Height = m_Description.Height;
         m_Source.Width = m_Description.Width;
      }
      else if (m_Source.Width == m_Description.Width && m_Source.Height == m_Description.Height)
         m_Partial = false;
      return true;
   }

   virtual void* TxtrHandle() { return m_Texture; }
   virtual EPixelFormat ColorFormat() const
   {
      EPixelFormat l_Format;
      GDX::ConvertPixelFormat(m_Description.Format, l_Format);
      return l_Format;
   }
   virtual UINT32 NumMipmap() const { return m_Texture->GetLevelCount(); }
   virtual UINT32 Width() const { return m_Description.Width; }
   virtual UINT32 Height() const { return m_Description.Height; }
   virtual bool IsPartial() const { return m_Partial; }
   virtual UINT32 PartialWidth() const { return m_Source.Width; }
   virtual UINT32 PartialHeight() const { return m_Source.Height; }
   virtual bool GetImage(GImage2D& out_Image)
   {
      EPixelFormat l_Format;
      D3DLOCKED_RECT l_Lock;
      if (!GDX::ConvertPixelFormat(m_Description.Format, l_Format))
         return false;
      if (m_Texture->LockRect(0, &l_Lock, NULL, D3DLOCK_READONLY) != D3D_OK)
         return false;

      const GVector2D<UINT32> l_Size(m_Description.Width, m_Description.Height);
      bool l_Result = false;
      const GVector2D<UINT32> l_Destination(0, 0);
      const Geometry::GRectangle<UINT32> l_Source(0, 0, l_Size.x, l_Size.y);
      if(out_Image.Create(l_Size, l_Format))
      {
         GImage2D* l_Image = GImage2D::AllocObject();
         if(l_Image && l_Image->AttachPixelBuffer(l_Size, l_Format, l_Lock.Pitch, l_Lock.pBits) &&
            l_Image->Blit(out_Image, l_Source, l_Destination))
         {
            l_Result = true;
         }
         GImage2D::FreeObject(l_Image);
      }
      m_Texture->UnlockRect(0);
      return l_Result;
   }
   virtual bool GetMipmap(GImage2D&, UINT32) { return false; }
   virtual bool SetImage(GImage2D& in_Image)
   {
      if (!in_Image.Width() || !in_Image.Height())
         return false;
      IDirect3DSurface9* l_Surface;
      m_Texture->GetSurfaceLevel(0, &l_Surface);
      D3DFORMAT l_Format;
      GDX::ConvertPixelFormat(in_Image.ColorFormat(), l_Format);
      RECT l_Source;
      l_Source.left = l_Source.top = 0;
      l_Source.bottom = in_Image.Height();
      l_Source.right = in_Image.Width();
      D3DXLoadSurfaceFromMemory(l_Surface, NULL, NULL, in_Image.Pixels(), l_Format,
                                 in_Image.Pitch(), NULL, &l_Source, D3DX_FILTER_NONE, 0);
      l_Surface->Release();
      return true;
   }
   virtual bool SetMipmap(GImage2D&, UINT32) { return false; }
   virtual bool LockImage(GImage2D* out_Image)
   {
      if(!out_Image)
         return false;
      EPixelFormat l_Format;
      if(!GDX::ConvertPixelFormat(m_Description.Format, l_Format))
         return false;
      D3DLOCKED_RECT l_Lock;
      if(m_Texture->LockRect(0, &l_Lock, NULL, 0) != D3D_OK)
         return false;

      const GVector2D<UINT32> l_Size(m_Description.Width, m_Description.Height);
      bool l_Result = false;
      if(out_Image->AttachPixelBuffer(l_Size, l_Format, l_Lock.Pitch, l_Lock.pBits))
         l_Result = true;
      return l_Result;
   }
   virtual bool Unlock()
   {
      m_Texture->UnlockRect(0);
      return true;
   }

protected:
   ~CGDX_Texture_2D();

private:
   IDirect3DTexture9* m_Texture;
   D3DSURFACE_DESC m_Description;
   D3DXIMAGE_INFO m_Source;
   bool m_Partial;
};

CGDX_Texture_2D::CGDX_Texture_2D() : CGFX_Texture_Itf(GFX::TYPE_TEXTURE), m_Texture(NULL)
{
}

CGDX_Texture_2D::~CGDX_Texture_2D()
{
   SAFE_RELEASE(m_Texture);
}

class CGDX_Texture_Renderer : public CGFX_Texture_Renderer_Itf
{
public:
   CGDX_Texture_Renderer(EPixelFormat in_Format, UINT32 in_Width, UINT32 in_Height, bool in_Partial)
      : CGFX_Texture_Renderer_Itf(GFX::TYPE_TEXTURE_RENDERER)
   {
      GDX::g_Info.RegisterDeviceResource(this, ReleaseSurface, RestoreSurface);
      m_Frequency = GFX::TXTRENDER_ONCE;
      m_Rendered = false;
      m_Texture = NULL;
      m_RenderSurface = NULL;
      m_Tree = new CGDX_Render_Tree;
      D3DFORMAT l_Format;
      GDX::ConvertPixelFormat(in_Format, l_Format);
      UINT l_Width = in_Width;
      UINT l_Height = in_Height;
      D3DXCheckTextureRequirements(GDX::g_Info.m_RenderDevice, &l_Width, &l_Height, NULL,
                                   D3DUSAGE_RENDERTARGET, &l_Format, D3DPOOL_MANAGED);
      if (D3DXCreateRenderToSurface(GDX::g_Info.m_RenderDevice, l_Width, l_Height, l_Format,
                                    GDX::g_Info.m_PresentationParameters.EnableAutoDepthStencil,
                                    GDX::DepthBufferFormat(), &m_RenderSurface) != D3D_OK)
      {
         GString l_Error("CGDX_Texture_Renderer::CGDX_Texture_Renderer() : D3DXCreateRenderToSurface() : ");
         return;
      }
      if (!m_RenderSurface)
         return;
      m_RenderSurface->OnResetDevice();
      if (m_RenderSurface->GetDesc(&m_Description) != D3D_OK)
      {
         GString l_Error("CGDX_Texture_Renderer::CGDX_Texture_Renderer() : GetDesc() : ");
         return;
      }
      if (D3DXCreateTexture(GDX::g_Info.m_RenderDevice, m_Description.Width, m_Description.Height, 1, 0,
                            m_Description.Format, D3DPOOL_MANAGED, &m_Texture) != D3D_OK)
      {
         GString l_Error("CGDX_Texture_Renderer::CGDX_Texture_Renderer() : D3DXCreateTexture() : ");
         return;
      }
      D3DSURFACE_DESC l_Description;
      m_Texture->GetLevelDesc(0, &l_Description);
      m_Partial = in_Partial;
      m_Size.x = in_Width;
      m_Size.y = in_Height;
      if (!in_Partial)
      {
         m_Size.x = m_Description.Width;
         m_Size.y = m_Description.Height;
      }
      else if (m_Size.x == m_Description.Width && m_Size.y == m_Description.Height)
         m_Partial = false;
   }

   virtual void* TxtrHandle() { return m_Texture; }
   virtual EPixelFormat ColorFormat() const
   {
      EPixelFormat l_Format;
      GDX::ConvertPixelFormat(m_Description.Format, l_Format);
      return l_Format;
   }
   virtual UINT32 NumMipmap() const { return 1; }
   virtual UINT32 Width() const { return m_Description.Width; }
   virtual UINT32 Height() const { return m_Description.Height; }
   virtual bool IsPartial() const { return m_Partial; }
   virtual UINT32 PartialWidth() const { return m_Size.x; }
   virtual UINT32 PartialHeight() const { return m_Size.y; }
   virtual bool GetImage(GImage2D& out_Image)
   {
      EPixelFormat l_Format;
      D3DLOCKED_RECT l_Lock;
      if (!GDX::ConvertPixelFormat(m_Description.Format, l_Format))
         return false;
      if (m_Texture->LockRect(0, &l_Lock, NULL, D3DLOCK_READONLY) != D3D_OK)
         return false;

      const GVector2D<UINT32> l_Size(m_Description.Width, m_Description.Height);
      bool l_Result = false;
      const GVector2D<UINT32> l_Destination(0, 0);
      const Geometry::GRectangle<UINT32> l_Source(0, 0, l_Size.x, l_Size.y);
      if(out_Image.Create(l_Size, l_Format))
      {
         GImage2D* l_Image = GImage2D::AllocObject();
         if(l_Image && l_Image->AttachPixelBuffer(l_Size, l_Format, l_Lock.Pitch, l_Lock.pBits) &&
            l_Image->Blit(out_Image, l_Source, l_Destination))
         {
            l_Result = true;
         }
         GImage2D::FreeObject(l_Image);
      }
      m_Texture->UnlockRect(0);
      return l_Result;
   }
   virtual bool GetMipmap(GImage2D&, UINT32) { return false; }
   virtual bool SetImage(GImage2D& in_Image)
   {
      m_Rendered = true;
      m_Frequency = GFX::TXTRENDER_NEVER;
      if (!in_Image.Width() || !in_Image.Height())
         return false;
      // BUG: GetSurfaceLevel adds a reference that is never released.
      IDirect3DSurface9* l_Surface;
      m_Texture->GetSurfaceLevel(0, &l_Surface);
      D3DFORMAT l_Format;
      GDX::ConvertPixelFormat(in_Image.ColorFormat(), l_Format);
      RECT l_Source;
      l_Source.left = l_Source.top = 0;
      l_Source.bottom = in_Image.Height();
      l_Source.right = in_Image.Width();
      D3DXLoadSurfaceFromMemory(l_Surface, NULL, NULL, in_Image.Pixels(), l_Format,
                                 in_Image.Pitch(), NULL, &l_Source, D3DX_FILTER_NONE, 0);
      return true;
   }
   virtual bool SetMipmap(GImage2D&, UINT32) { return false; }
   virtual bool LockImage(GImage2D* out_Image)
   {
      if(!out_Image)
         return false;
      EPixelFormat l_Format;
      if(!GDX::ConvertPixelFormat(m_Description.Format, l_Format))
         return false;
      D3DLOCKED_RECT l_Lock;
      if(m_Texture->LockRect(0, &l_Lock, NULL, D3DLOCK_READONLY) != D3D_OK)
         return false;

      bool l_Result = false;
      if(out_Image->AttachPixelBuffer(m_Size, l_Format, l_Lock.Pitch, l_Lock.pBits))
         l_Result = true;
      else
         m_Texture->UnlockRect(0);
      return l_Result;
   }
   virtual bool Unlock()
   {
      m_Texture->UnlockRect(0);
      return true;
   }
   virtual bool RenderFrequency(GFX::ETxtrRenderFreq in_Frequency)
   {
      m_Frequency = in_Frequency;
      if (in_Frequency == GFX::TXTRENDER_ONCE)
         m_Rendered = false;
      return true;
   }
   virtual GFX::ETxtrRenderFreq RenderFrequency() const { return m_Frequency; }
   virtual CGFX_Render_Tree_Itf* RenderTree() { return m_Tree; }

   void Render()
   {
      if(m_Frequency != GFX::TXTRENDER_ALWAYS && (m_Frequency != GFX::TXTRENDER_ONCE || m_Rendered))
         return;

      m_Rendered = true;
      IDirect3DSurface9* l_Surface;
      if (m_Texture->GetSurfaceLevel(0, &l_Surface) != D3D_OK)
      {
         GString l_Error("CGDX_Texture_Renderer::Render() : GetSurfaceLevel() : ");
         return;
      }

      // BUG: GetSurfaceLevel adds a reference that is never released.
      D3DVIEWPORT9 l_Viewport;
      D3DVIEWPORT9* l_ViewportPtr = NULL;
      if (m_Partial)
      {
         const UINT l_Width = m_Size.x;
         const UINT l_Height = m_Size.y;
         l_Viewport.MinZ = 0.f;
         l_ViewportPtr = &l_Viewport;
         l_Viewport.MaxZ = 1.f;
         l_Viewport.X = 0;
         l_Viewport.Y = 0;
         l_Viewport.Width = l_Width;
         l_Viewport.Height = l_Height;
      }

      const char* l_Error;
      if (m_RenderSurface->BeginScene(l_Surface, l_ViewportPtr) != D3D_OK)
         l_Error = "CGDX_Texture_Renderer::Render() : BeginScene() : ";
      else
      {
         m_Tree->Render();
         if (m_RenderSurface->EndScene(D3DX_FILTER_NONE) == D3D_OK)
            return;
         l_Error = "CGDX_Texture_Renderer::Render() : EndScene() : ";
      }
      GString l_ErrorMessage(l_Error);
   }

protected:
   ~CGDX_Texture_Renderer();

private:
   static void ReleaseSurface(CGFX_Obj_Itf* in_Object)
   {
      CGDX_Texture_Renderer* l_Renderer = static_cast<CGDX_Texture_Renderer*>(in_Object);
      if (l_Renderer->m_RenderSurface)
         l_Renderer->m_RenderSurface->OnLostDevice();
   }

   static void RestoreSurface(CGFX_Obj_Itf* in_Object)
   {
      CGDX_Texture_Renderer* l_Renderer = static_cast<CGDX_Texture_Renderer*>(in_Object);
      if (l_Renderer->m_RenderSurface)
         l_Renderer->m_RenderSurface->OnResetDevice();
   }

   IDirect3DTexture9* m_Texture;
   ID3DXRenderToSurface* m_RenderSurface;
   D3DXRTS_DESC m_Description;
   GVector2D<UINT32> m_Size;
   bool m_Partial;
   GFX::ETxtrRenderFreq m_Frequency;
   bool m_Rendered;
   CGDX_Render_Tree* m_Tree;
};

CGDX_Texture_Renderer::~CGDX_Texture_Renderer()
{
   GDX::UnregisterDeviceResource(this);
   SAFE_RELEASE(m_RenderSurface);
   SAFE_RELEASE(m_Texture);
   SAFE_RELEASE(m_Tree);
}

CGDX_Texture_Manager::CGDX_Texture_Manager()
   : CGFX_Texture_Manager_Itf(GFX::TYPE_TEXTURE_MANAGER), m_LastTexture(NULL)
{
}

bool CGDX_Texture_Manager::Init() { return true; }

UINT32 CGDX_Texture_Manager::Nb_Texture_Units() { return GDX::DeviceCaps().MaxSimultaneousTextures; }

UINT32 CGDX_Texture_Manager::Max_Texture_Size_X() { return GDX::DeviceCaps().MaxTextureWidth; }

UINT32 CGDX_Texture_Manager::Max_Texture_Size_Y() { return GDX::DeviceCaps().MaxTextureHeight; }

bool CGDX_Texture_Manager::Support_DOT3()
{
   if (GDX::DeviceCaps().TextureOpCaps & D3DTEXOPCAPS_DOTPRODUCT3)
      return true;
   return false;
}

bool CGDX_Texture_Manager::Support_Cube()
{
   if (GDX::DeviceCaps().TextureCaps & D3DPTEXTURECAPS_CUBEMAP)
      return true;
   return false;
}

bool CGDX_Texture_Manager::Support_Compression() { return false; }

bool CGDX_Texture_Manager::Support_NPOT()
{
   if (GDX::DeviceCaps().TextureCaps & D3DPTEXTURECAPS_POW2)
      return false;
   return true;
}

bool CGDX_Texture_Manager::Support_Rectangle()
{
   if (GDX::DeviceCaps().TextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
      return false;
   return true;
}

bool CGDX_Texture_Manager::Support_3DTexture()
{
   if (GDX::DeviceCaps().TextureCaps & D3DPTEXTURECAPS_VOLUMEMAP)
      return true;
   return false;
}

CGFX_Texture_Itf* CGDX_Texture_Manager::CreateTexture(EPixelFormat in_Format, UINT32 in_Width, UINT32 in_Height,
                                                    bool in_Partial, const GString in_Name)
{
   CGFX_Texture_Itf* l_Existing = Get_Texture(in_Name);
   if (l_Existing)
   {
      if (l_Existing->Type() != GFX::TYPE_TEXTURE)
         return NULL;
      l_Existing->Inc_Ref();
      return l_Existing;
   }

   D3DFORMAT l_Format;
   GDX::ConvertPixelFormat(in_Format, l_Format);
   IDirect3DTexture9* l_D3DTexture;
   if (D3DXCreateTexture(GDX::g_Info.m_RenderDevice, in_Width, in_Height, 1, 0, l_Format,
                         D3DPOOL_MANAGED, &l_D3DTexture) != D3D_OK)
      return NULL;

   CGDX_Texture_2D* l_Texture = new CGDX_Texture_2D;
   if (!l_Texture)
      return NULL;
   D3DXIMAGE_INFO l_Info;
   l_Info.Depth = 1;
   l_Info.Width = in_Width;
   l_Info.MipLevels = 1;
   l_Info.Height = in_Height;
   l_Info.Format = l_Format;
   l_Info.ResourceType = D3DRTYPE_TEXTURE;
   l_Info.ImageFileFormat = D3DXIFF_BMP;
   if (!l_Texture->Init_With_D3DTexture(l_D3DTexture, in_Partial, l_Info))
   {
      l_Texture->Release();
      return NULL;
   }
   l_Texture->Name(in_Name);
   return l_Texture;
}

CGFX_Texture_Itf* CGDX_Texture_Manager::Create_Texture(GImage2D& in_Image, bool in_Partial, const GString& in_Name)
{
   CGFX_Texture_Itf* l_Existing = Get_Texture(in_Name);
   if (l_Existing)
   {
      if (l_Existing->Type() != GFX::TYPE_TEXTURE)
         return NULL;
      l_Existing->Inc_Ref();
      return l_Existing;
   }

   D3DFORMAT l_Format;
   GDX::ConvertPixelFormat(in_Image.ColorFormat(), l_Format);
   IDirect3DTexture9* l_D3DTexture;
   if (D3DXCreateTexture(GDX::g_Info.m_RenderDevice, in_Image.Width(), in_Image.Height(), 1, 0,
                         l_Format, D3DPOOL_MANAGED, &l_D3DTexture) != D3D_OK)
      return NULL;

   CGDX_Texture_2D* l_Texture = new CGDX_Texture_2D;
   if (!l_Texture)
      return NULL;
   D3DXIMAGE_INFO l_Info;
   l_Info.Depth = 1;
   l_Info.Width = in_Image.Width();
   l_Info.Height = in_Image.Height();
   l_Info.MipLevels = 1;
   l_Info.Format = l_Format;
   l_Info.ResourceType = D3DRTYPE_TEXTURE;
   l_Info.ImageFileFormat = D3DXIFF_BMP;
   if (!l_Texture->Init_With_D3DTexture(l_D3DTexture, in_Partial, l_Info))
   {
      l_Texture->Release();
      return NULL;
   }
   l_Texture->SetImage(in_Image);
   l_Texture->Name(in_Name);
   return l_Texture;
}

CGFX_Texture_Itf* CGDX_Texture_Manager::Create_Texture(GFile& in_File, bool in_Partial, const GString& in_Name)
{
   CGFX_Texture_Itf* l_Existing = Get_Texture(in_Name);
   if (l_Existing)
   {
      if (l_Existing->Type() != GFX::TYPE_TEXTURE)
         return NULL;
      l_Existing->Inc_Ref();
      return l_Existing;
   }
   GMemoryBuffer l_Buffer;
   if (!l_Buffer.Allocate(static_cast<UINT32>(in_File.Size())))
      return NULL;
   if (!in_File.Open())
      return NULL;
   if (in_File.Read(l_Buffer.Buffer(), static_cast<INT32>(in_File.Size())) < in_File.Size())
      return NULL;
   IDirect3DTexture9* l_D3DTexture;
   D3DXIMAGE_INFO l_Info;
   const DWORD l_Filter = in_Partial ? D3DX_FILTER_NONE : D3DX_FILTER_TRIANGLE;
   if (D3DXCreateTextureFromFileInMemoryEx(GDX::g_Info.m_RenderDevice, l_Buffer.Buffer(), l_Buffer.Size(),
                                          D3DX_DEFAULT, D3DX_DEFAULT, 1, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED,
                                          l_Filter,
                                          D3DX_DEFAULT, 0, &l_Info, NULL, &l_D3DTexture) != D3D_OK)
      return NULL;
   CGDX_Texture_2D* l_Texture = new CGDX_Texture_2D;
   if (!l_Texture)
      return NULL;
   if (!l_Texture->Init_With_D3DTexture(l_D3DTexture, in_Partial, l_Info))
   {
      l_Texture->Release();
      return NULL;
   }
   l_Texture->Name(in_Name);
   in_File.Close();
   return l_Texture;
}

CGFX_Texture_Itf* CGDX_Texture_Manager::Create_Normal_Map(CGFX_Texture_Itf*, REAL32, const GString&) { return NULL; }

GFX::GTextureSequence* CGDX_Texture_Manager::CreateTextureSequence(const vector<GFile>& in_Files, bool in_Partial)
{
   const size_t l_Count = in_Files.size();
   if (!l_Count)
      return NULL;
   vector<CGFX_Texture_Itf*> l_Textures;
   l_Textures.resize(l_Count);
   for (UINT32 i = 0; i < in_Files.size(); ++i)
   {
      GFile l_File(in_Files[i]);
      const GString l_Name = L"GDX_" + l_File.Name();
      l_Textures[i] = Create_Texture(l_File, in_Partial, l_Name);
   }
   return new GDX::GTextureSequence(l_Textures);
}

GFX::GTextureSequence* CGDX_Texture_Manager::CreateTextureSequence(const GString& in_BaseDirectory, const GString& in_Files,
                                                                   bool in_Partial)
{
   vector<GFile> l_Files;
   wchar_t* l_FileList = new wchar_t[in_Files.size() + 1];
   wcscpy(l_FileList, in_Files.c_str());
   for (wchar_t* l_Item = wcstok(l_FileList, L" \t\n\r"); l_Item; )
   {
      GFile l_File;
      if (GDX::EngineInfo()->m_FileManager->File(in_BaseDirectory + l_Item, l_File))
         l_Files.push_back(l_File);
      l_Item = wcstok(NULL, L" \t\n\r");
   }
   delete[] l_FileList;
   return CreateTextureSequence(l_Files, in_Partial);
}

GFX::GTextureSequence* CGDX_Texture_Manager::CreateTextureSequence(GFile& in_File, bool in_Partial)
{
   GMemoryBuffer l_Buffer;
   if(!l_Buffer.Allocate(static_cast<UINT32>(in_File.Size())))
      return NULL;
   if(!in_File.Open())
      return NULL;
   if(in_File.Read(l_Buffer.Buffer(), static_cast<INT32>(in_File.Size())) < in_File.Size())
      return NULL;
   GString l_Directory = in_File.Name();
   INT32 l_Separator = static_cast<INT32>(l_Directory.length()) - 1;
   while(l_Separator >= 0)
   {
      const wchar_t l_Character = l_Directory[l_Separator];
      if(l_Character == L'\\' || l_Character == L'/')
      {
         l_Directory = l_Directory.substr(0, l_Separator + 1);
         break;
      }
      l_Separator -= 1;
   }
   if(l_Separator < 0)
      l_Directory = GString();
   in_File.Close();
   return CreateTextureSequence(l_Directory, reinterpret_cast<const char*>(l_Buffer.Buffer()), in_Partial);
}

CGFX_Texture_Renderer_Itf* CGDX_Texture_Manager::CreateTextureRenderer(EPixelFormat in_Format, UINT32 in_Width, UINT32 in_Height,
                                                                      bool in_Partial, const GString in_Name)
{
   CGFX_Texture_Itf* l_Existing = Get_Texture(in_Name);
   if (l_Existing)
   {
      if (l_Existing->Type() != GFX::TYPE_TEXTURE_RENDERER)
         return NULL;
      l_Existing->Inc_Ref();
      return static_cast<CGDX_Texture_Renderer*>(l_Existing);
   }
   CGDX_Texture_Renderer* l_Texture = new CGDX_Texture_Renderer(in_Format, in_Width, in_Height, in_Partial);
   l_Texture->Name(in_Name);
   l_Texture->Inc_Ref();
   m_Renderers.push_back(l_Texture);
   return l_Texture;
}

bool CGDX_Texture_Manager::UpdateTextureRenderer(CGFX_Texture_Renderer_Itf* in_Texture)
{
   m_LastTexture = NULL;
   static_cast<CGDX_Texture_Renderer*>(in_Texture)->Render();
   return true;
}

CGFX_Texture_Itf* CGDX_Texture_Manager::Get_Texture(const GString& in_Name)
{
   TextureNameMap::iterator l_It = s_TexturesByName.find(in_Name);
   if (l_It == s_TexturesByName.end())
      return NULL;
   return l_It->second;
}

bool CGDX_Texture_Manager::ReleaseTexture(CGFX_Texture_Itf* in_Texture)
{
   if(in_Texture->Type() == GFX::TYPE_TEXTURE_RENDERER)
   {
      if(in_Texture->Ref_Count() > 2)
         return false;

      vector<CGDX_Texture_Renderer*>::iterator l_Renderer = m_Renderers.begin();
      while(l_Renderer != m_Renderers.end() && in_Texture != *l_Renderer)
         ++l_Renderer;
      m_Renderers.erase(l_Renderer);
      in_Texture->Release();
   }
   if(in_Texture->Ref_Count() > 1)
      return false;
   in_Texture->Release();
   return true;
}

bool CGDX_Texture_Manager::UpdateRenderers()
{
   vector<CGDX_Texture_Renderer*>::iterator l_It = m_Renderers.begin();
   while (l_It != m_Renderers.end())
   {
      if ((*l_It)->Ref_Count() == 1)
      {
         (*l_It)->Release();
         l_It = m_Renderers.erase(l_It);
      }
      else
      {
         UpdateTextureRenderer(*l_It);
         ++l_It;
      }
   }
   m_LastTexture = NULL;
   return true;
}

bool CGDX_Texture_Manager::BindTexture(CGFX_Texture_Itf* in_Texture, UINT32 in_Stage)
{
   IDirect3DBaseTexture9* l_Texture = static_cast<IDirect3DBaseTexture9*>(TxtrHandle(in_Texture));
   if (!l_Texture)
      return false;
   if (GDX::g_Info.m_RenderDevice->SetTexture(in_Stage, l_Texture) != D3D_OK)
      return false;
   m_LastTexture = in_Texture;
   return true;
}

CGDX_Texture_Manager::~CGDX_Texture_Manager()
{
   for(vector<CGDX_Texture_Renderer*>::iterator l_Renderer = m_Renderers.begin();
       l_Renderer != m_Renderers.end(); ++l_Renderer)
      SAFE_RELEASE(*l_Renderer);
}

namespace GDX
{
   static_assert(sizeof(GTextureSequenceController) == 0x48, "GDX sequence controller layout");
   static_assert(sizeof(GTextureSequence) == 0x40, "GDX texture sequence layout");
   static_assert(sizeof(CGDX_Texture_2D) == 0x70, "GDX 2D texture layout");
   static_assert(sizeof(CGDX_Texture_Renderer) == 0x60, "GDX texture renderer layout");
   static_assert(sizeof(CGDX_Texture_Manager) == 0x50, "GDX texture manager layout");
}
