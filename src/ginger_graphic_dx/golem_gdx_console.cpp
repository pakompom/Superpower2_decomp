#include "golem_pch.hpp"

#include <d3dx9.h>

#include "golem_gdx_display_factory.h"
#include "golem_gdx_material.h"
#include "golem_gdx_render_context.h"
#include "golem_gdx_renderer_context.h"
#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_console_itf.h"
#include "includes/Hector/golem_mutex.h"

class CGDX_Console : public CGFX_Console_Itf
{
public:
   CGDX_Console();
   ~CGDX_Console();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);
   CGFX_Parameter& Parameter(UINT32 in_Index);
   void Render(GFX::GRenderContext* in_Context);
   CGFX_Color_Parameter& Text_Color();
   CGFX_Parameter& Carret_Visibility();
   bool SendKeyDown(INT32 in_VirtualKey);
   bool SendChar(INT32 in_Char);

   bool RegisterSendCommandFunction(void* in_Instance, CALLBACK_HANDLER_bool_crGS in_Function);
   UINT32 NbCommandHistory() const;
   bool NbCommandHistory(UINT32 in_Count);
   UINT32 NbOutputLines() const;
   bool NbOutputLines(UINT32 in_Count);
   bool Print(const GString& in_Text);

protected:
   void PrepareInternal(CGFX_Obj_Itf* in_Container);

private:
   static GDX::SShaderParameter s_Parameters[5];
   static wchar_t s_Caret[2];
   static void ReleaseFontDeviceObjects(CGFX_Obj_Itf* in_Object);
   static void RestoreFontDeviceObjects(CGFX_Obj_Itf* in_Object);

   CGFX_Color_Parameter m_Color;
   CGFX_Parameter m_CaretVisibility;
   GString m_Command;
   UINT32 m_MaxHistory;
   vector<GString> m_History;
   UINT32 m_HistoryIndex;
   UINT32 m_MaxLines;
   vector<GString> m_Lines;
   void* m_SendCommandHandler;
   CALLBACK_HANDLER_bool_crGS m_SendCommandFunction;
   GMutex m_Lock;
   ID3DXFont* m_Font;
};

static_assert(sizeof(CGDX_Console) == 0xd8, "GDX console layout");
static_assert(sizeof(CGFX_Color_Parameter) == sizeof(GColorRGBReal), "GDX console color layout");

GDX::SShaderParameter CGDX_Console::s_Parameters[] = {
   {GFX::PARAM_COLOR_R, offsetof(CGDX_Console, m_Color.R)},
   {GFX::PARAM_COLOR_G, offsetof(CGDX_Console, m_Color.G)},
   {GFX::PARAM_COLOR_B, offsetof(CGDX_Console, m_Color.B)},
   {GFX::PARAM_COLOR_A, offsetof(CGDX_Console, m_Color.A)},
   {GFX::PARAM_VISIBILITY, offsetof(CGDX_Console, m_CaretVisibility)},
};

wchar_t CGDX_Console::s_Caret[2] = L"_";

CGDX_Console::CGDX_Console()
   : CGFX_Console_Itf(GFX::TYPE_CONSOLE)
{
   m_Lock.Lock();
   Prepared(false);
   m_Color = GColorRGBReal(0.f, 0.f, 0.f, 0.f);
   m_CaretVisibility = 1.f;
   m_Font = NULL;
   m_MaxHistory = INVALID_INDEX;
   m_MaxLines = INVALID_INDEX;
   m_HistoryIndex = 0;
   {
      const GString l_Command(L"]_");
      m_Command = l_Command;
   }
   m_SendCommandFunction = NULL;
   m_SendCommandHandler = NULL;
   GDX::g_Info.RegisterDeviceResource(this, ReleaseFontDeviceObjects, RestoreFontDeviceObjects);
   m_Lock.Unlock();
}

CGDX_Console::~CGDX_Console()
{
   GDX::UnregisterDeviceResource(this);
   SAFE_RELEASE(m_Font);
}

void CGDX_Console::ReleaseFontDeviceObjects(CGFX_Obj_Itf* in_Object)
{
   CGDX_Console* l_pConsole = static_cast<CGDX_Console*>(in_Object);
   if (l_pConsole->m_Font)
      l_pConsole->m_Font->OnLostDevice();
}

void CGDX_Console::RestoreFontDeviceObjects(CGFX_Obj_Itf* in_Object)
{
   CGDX_Console* l_pConsole = static_cast<CGDX_Console*>(in_Object);
   if (l_pConsole->m_Font)
      l_pConsole->m_Font->OnResetDevice();
}

void CGDX_Console::PrepareInternal(CGFX_Obj_Itf*)
{
   SAFE_RELEASE(m_Font);
   if (D3DXCreateFontW(GDX::g_Info.m_RenderDevice, -12, 0, 0, 1, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                       DEFAULT_QUALITY, DEFAULT_PITCH, L"Courier new", &m_Font) != D3D_OK)
   {
      m_Font = NULL;
      return;
   }
   D3DXFONT_DESCW l_Desc;
   m_Font->GetDescW(&l_Desc);
   Prepared(true);
}

UINT32 CGDX_Console::Get_Nb_Parameters() const
{
   return ARRAYSIZE(s_Parameters);
}

GFX::EParameter_Type CGDX_Console::Parameter_Type(UINT32 in_Index) const
{
   return in_Index < ARRAYSIZE(s_Parameters) ? s_Parameters[in_Index].m_Type : GFX::PARAM_NONE;
}

CGFX_Parameter& CGDX_Console::Parameter(GFX::EParameter_Type in_Type)
{
   switch (in_Type)
   {
   // BUG: The typed lookup shifts the color channels by one relative to s_Parameters.
   case GFX::PARAM_COLOR_R: return m_Color.A;
   case GFX::PARAM_COLOR_G: return m_Color.R;
   case GFX::PARAM_COLOR_B: return m_Color.G;
   case GFX::PARAM_COLOR_A: return m_Color.B;
   case GFX::PARAM_VISIBILITY: return m_CaretVisibility;
   default: return GFX::g_Parameters.Dummy_Parameter();
   }
}

CGFX_Parameter& CGDX_Console::Parameter(UINT32 in_Index)
{
   if (in_Index < ARRAYSIZE(s_Parameters))
      return s_Parameters[in_Index].Parameter(this);
   return GFX::g_Parameters.Dummy_Parameter();
}

CGFX_Color_Parameter& CGDX_Console::Text_Color()
{
   return m_Color;
}

CGFX_Parameter& CGDX_Console::Carret_Visibility()
{
   return m_CaretVisibility;
}

bool CGDX_Console::RegisterSendCommandFunction(void* in_Instance, CALLBACK_HANDLER_bool_crGS in_Function)
{
   m_SendCommandFunction = in_Function;
   m_SendCommandHandler = in_Instance;
   return true;
}

UINT32 CGDX_Console::NbCommandHistory() const
{
   return m_MaxHistory;
}

bool CGDX_Console::NbCommandHistory(UINT32 in_Count)
{
   m_MaxHistory = in_Count;
   if (m_History.size() > in_Count)
      m_History.resize(in_Count);
   return true;
}

UINT32 CGDX_Console::NbOutputLines() const
{
   return m_MaxLines;
}

bool CGDX_Console::NbOutputLines(UINT32 in_Count)
{
   m_Lock.Lock();
   m_MaxLines = in_Count;
   if (m_Lines.size() > in_Count)
      m_Lines.resize(in_Count);
   m_Lock.Unlock();
   return true;
}

bool CGDX_Console::Print(const GString& in_Text)
{
   m_Lock.Lock();
   if (m_Lines.size() >= m_MaxLines && m_Lines.size() > 0)
      m_Lines.erase(m_Lines.begin());
   m_Lines.push_back(in_Text);
   m_Lock.Unlock();
   return true;
}

bool CGDX_Console::SendKeyDown(INT32 in_VirtualKey)
{
   switch (in_VirtualKey)
   {
   case VK_PRIOR:
   case VK_NEXT:
      break;
   case VK_UP:
      if (m_HistoryIndex)
         --m_HistoryIndex;
      if (m_History.size() > 0)
         m_Command = m_History[m_HistoryIndex];
      break;
   case VK_DOWN:
      if (++m_HistoryIndex < m_History.size())
      {
         m_Command = m_History[m_HistoryIndex];
      }
      else
      {
         m_HistoryIndex = m_History.size();
         const GString l_Command(L"]_");
         m_Command = l_Command;
      }
      break;
   default:
      return false;
   }
   return true;
}

bool CGDX_Console::SendChar(INT32 in_Char)
{
   switch (in_Char)
   {
   case VK_BACK:
      if (m_Command.size() > 2)
         m_Command = m_Command.substr(0, m_Command.size() - 1);
      break;
   case VK_RETURN:
      if (m_Command.size() > 2)
      {
         if (m_History.size() >= m_MaxHistory && m_History.size() > 0)
            m_History.erase(m_History.begin());
         m_History.push_back(m_Command);
         m_HistoryIndex = m_History.size();
         if (m_SendCommandHandler && m_SendCommandFunction)
            (static_cast<GCallbackHandlerItf*>(m_SendCommandHandler)->*m_SendCommandFunction)(m_Command.substr(1, m_Command.size() - 2));
      }
      m_Command = L"]_";
      break;
   default:
      if (in_Char >= L' ')
      {
         m_Command.back() = static_cast<wchar_t>(in_Char);
         m_Command += s_Caret;
      }
      break;
   }
   return true;
}

void CGDX_Console::Render(GFX::GRenderContext* in_Context)
{
   Prepare(NULL);
   if (!m_Font)
      return;

   wchar_t l_Caret = L'_';
   if (m_CaretVisibility == 0.f)
      l_Caret = L' ';
   m_Command.back() = l_Caret;
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
   GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);

   const GMatrix4x4<REAL32>& l_Transform = *in_Context->m_VertexShaderContext.m_Transform;
   LONG l_Remaining = static_cast<LONG>(l_Transform(1, 1));
   m_Lock.Lock();
   INT32 i = m_Lines.size();
   const GColorRGBInt l_Color = reinterpret_cast<const GColorRGBReal&>(m_Color);
   const D3DCOLOR l_TextColor = D3DCOLOR_ARGB(l_Color.A, l_Color.R, l_Color.G, l_Color.B);
   if (GDX::DeviceCaps().RasterCaps & D3DPRASTERCAPS_SCISSORTEST)
   {
      RECT l_Rect;
      l_Rect.top = min(max(static_cast<LONG>(l_Transform(3, 1)), 0L), static_cast<LONG>(GDX::g_Info.m_CurrentMode.m_Resolution.y));
      l_Rect.left = min(max(static_cast<LONG>(l_Transform(3, 0)), 0L), static_cast<LONG>(GDX::g_Info.m_CurrentMode.m_Resolution.x));
      l_Rect.bottom = min(l_Rect.top + static_cast<LONG>(l_Transform(1, 1)), static_cast<LONG>(GDX::g_Info.m_CurrentMode.m_Resolution.y));
      l_Rect.right = min(l_Rect.left + static_cast<LONG>(l_Transform(0, 0)), static_cast<LONG>(GDX::g_Info.m_CurrentMode.m_Resolution.x));
      GDX::g_Info.m_RenderDevice->SetScissorRect(&l_Rect);
      GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, TRUE);
   }

   if (l_Remaining > 0)
   {
      do
      {
         if (i < 0)
            break;

         const GString* l_pText;
         DWORD l_Format;
         if (i == static_cast<INT32>(m_Lines.size()))
         {
            l_Format = DT_NOCLIP | DT_SINGLELINE;
            l_pText = &m_Command;
         }
         else
         {
            l_Format = DT_NOCLIP | DT_WORDBREAK;
            l_pText = &m_Lines[i];
         }

         RECT l_Rect;
         SetRect(&l_Rect, 0, 0, static_cast<LONG>(l_Transform(0, 0)), 0);
         m_Font->DrawTextW(NULL, l_pText->c_str(), -1, &l_Rect, l_Format | DT_CALCRECT, 0);
         l_Rect.top = static_cast<LONG>(l_Transform(3, 1)) - l_Rect.bottom + l_Remaining;
         l_Remaining -= l_Rect.bottom;
         l_Rect.bottom += l_Rect.top;
         l_Rect.left = static_cast<LONG>(l_Transform(3, 0));
         if (i == static_cast<INT32>(m_Lines.size()))
         {
            const LONG l_Width = static_cast<LONG>(l_Transform(0, 0));
            if (l_Rect.right > l_Width)
               l_Rect.left += l_Width - l_Rect.right;
         }
         l_Rect.right += l_Rect.left;
         m_Font->DrawTextW(NULL, l_pText->c_str(), -1, &l_Rect, l_Format, l_TextColor);
         --i;
      } while (l_Remaining > 0);
   }
   m_Lock.Unlock();

   if (GDX::DeviceCaps().RasterCaps & D3DPRASTERCAPS_SCISSORTEST)
   {
      if (in_Context->m_ScissorEnabled)
         GDX::g_Info.m_RenderDevice->SetScissorRect(&in_Context->m_Scissor);
      else
         GDX::g_Info.m_RenderDevice->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
   }
}

CGFX_Console_Itf* GDX::CreateConsole()
{
   return new CGDX_Console;
}
