#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "../includes/GFX/golem_gfx_animation_system_itf.h"
#include "../includes/GFX/golem_gfx_console_itf.h"
#include "../includes/GFX/golem_gfx_helper_itf.h"
#include "../includes/GFX/golem_gfx_track_itf.h"

namespace SDK
{
namespace GUI
{
   const GString GConsole::TypeName(L"g_def_console");

   GConsole::GConsole()
      : m_Console(NULL), m_Track(NULL), m_LastConsole(NULL)
   {
   }

   GConsole::~GConsole()
   {
   }

   GBaseObject* GConsole::New()
   {
      return new GConsole;
   }

   bool GConsole::OnCreate()
   {
      GFrame::OnCreate();
      CGFX_Model_Itf* l_pModel = g_Joshua.Renderer()->Create_Model();
      m_Console = g_Joshua.Renderer()->Create_Console();
      l_pModel->Set_Primitive(m_Console);
      m_pModel->Add_Child(l_pModel);
      m_Track = g_Joshua.Renderer()->Helper()->CreateConsoleCarretAnimation(m_Console, 0.5f, 0.5f);
      g_Joshua.GUIManager()->Scene()->Get_Animation_System()->Add_Track(m_Track);
      l_pModel->Release();
      return true;
   }

   bool GConsole::OnDestroy()
   {
      if(m_LastConsole)
      {
         m_LastConsole->RegisterSendCommandFunction(m_Console->RetrieveSendCommandHandler(),
                                                    m_Console->RetrieveSendCommandFunction());
         g_Joshua.Console(m_LastConsole);
         m_LastConsole->Show();
         m_LastConsole = NULL;
      }

      g_Joshua.GUIManager()->Scene()->Get_Animation_System()->Remove_Track(m_Track);
      SAFE_RELEASE(m_Track);
      GFrame::OnDestroy();
      SAFE_RELEASE(m_Console);
      return true;
   }

   bool GConsole::SetAsEngineConsole()
   {
      m_LastConsole = static_cast<Hector::GWin32UIConsole*>(g_Joshua.Console());
      if(m_LastConsole)
      {
         m_Console->RegisterSendCommandFunction(m_LastConsole->RetrieveSendCommandHandler(),
                                                m_LastConsole->RetrieveSendCommandFunction());
         m_LastConsole->Hide();
      }
      g_Joshua.Console(m_Console);
      return true;
   }

   bool GConsole::SetTextColor(GColorRGBInt in_Color)
   {
      m_Console->Text_Color() = in_Color;
      return true;
   }

   EEventStatus::Enum GConsole::OnKeyDown(const GEventData& in_EventData, GBaseObject*)
   {
      m_Console->SendKeyDown(in_EventData.Key());
      return EEventStatus::Handled;
   }

   EEventStatus::Enum GConsole::OnChar(const GEventData& in_EventData, GBaseObject*)
   {
      m_Console->SendChar(in_EventData.Key());
      return EEventStatus::Handled;
   }
}
}
