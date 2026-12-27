#ifndef GOLEM_GDX_TEXTURE_MANAGER_H
#define GOLEM_GDX_TEXTURE_MANAGER_H

#include "includes/GFX/golem_gfx_texture_manager_itf.h"

class CGDX_Texture_Renderer;

class CGDX_Texture_Manager : public CGFX_Texture_Manager_Itf
{
public:
   CGDX_Texture_Manager();

   virtual bool Init();
   virtual UINT32 Nb_Texture_Units();
   virtual UINT32 Max_Texture_Size_X();
   virtual UINT32 Max_Texture_Size_Y();
   virtual bool Support_DOT3();
   virtual bool Support_Cube();
   virtual bool Support_Compression();
   virtual bool Support_NPOT();
   virtual bool Support_Rectangle();
   virtual bool Support_3DTexture();

   virtual CGFX_Texture_Itf* CreateTexture(EPixelFormat in_Format, UINT32 in_Width, UINT32 in_Height,
                                           bool in_Partial, const GString in_Name);
   virtual CGFX_Texture_Itf* Create_Texture(GImage2D& in_Image, bool in_Partial, const GString& in_Name);
   virtual CGFX_Texture_Itf* Create_Texture(GFile& in_File, bool in_Partial, const GString& in_Name);
   virtual CGFX_Texture_Itf* Create_Normal_Map(CGFX_Texture_Itf*, REAL32, const GString&);
   virtual GFX::GTextureSequence* CreateTextureSequence(const vector<GFile>& in_Files, bool in_Partial);
   virtual GFX::GTextureSequence* CreateTextureSequence(const GString& in_BaseDirectory, const GString& in_Files,
                                                        bool in_Partial);
   virtual GFX::GTextureSequence* CreateTextureSequence(GFile& in_File, bool in_Partial);
   virtual CGFX_Texture_Renderer_Itf* CreateTextureRenderer(EPixelFormat in_Format, UINT32 in_Width, UINT32 in_Height,
                                                           bool in_Partial, const GString in_Name);
   virtual bool UpdateTextureRenderer(CGFX_Texture_Renderer_Itf* in_Texture);
   virtual CGFX_Texture_Itf* Get_Texture(const GString& in_Name);
   virtual bool ReleaseTexture(CGFX_Texture_Itf* in_Texture);

   bool UpdateRenderers();
   bool BindTexture(CGFX_Texture_Itf* in_Texture, UINT32 in_Stage);

protected:
   ~CGDX_Texture_Manager();

private:
   vector<CGFX_Texture_Itf*> m_Textures;
   vector<CGDX_Texture_Renderer*> m_Renderers;
   CGFX_Texture_Itf* m_LastTexture;
};

#endif
