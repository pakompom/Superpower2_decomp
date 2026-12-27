#ifndef GOLEM_GDX_DISPLAY_FACTORY_H
#define GOLEM_GDX_DISPLAY_FACTORY_H

#ifdef CreateWindow
#undef CreateWindow
#endif

class CGFX_2D_Multiple_Line_List_Itf;
class CGFX_Console_Itf;
class CGFX_Text_2D_Itf;
class CGFX_Viewport_Itf;

namespace GFX
{
   class GWindow;
}

namespace GDX
{
   CGFX_Console_Itf* CreateConsole();
   CGFX_Text_2D_Itf* CreateText2D();
   GFX::GWindow* CreateWindow();
}

#endif
