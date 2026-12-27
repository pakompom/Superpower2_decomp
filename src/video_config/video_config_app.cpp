#include "video_config_dialog.h"
#include "display_enumeration.h"
#include "resource.h"

#include <atlconv.h>
#include <afxres.h>
#include <process.h>
#include <shellapi.h>

#include "golem_pch.hpp"
#include "golem_xml.h"

class GVideoConfigApp : public CWinApp
{
   friend class GVideoConfigDlg;

public:
   GVideoConfigApp();
   virtual BOOL InitInstance();

protected:
   DECLARE_MESSAGE_MAP()

private:
   IDirect3D9* m_direct3D;
   CTreeXMLNode* m_graphicalConfig;
};

BEGIN_MESSAGE_MAP(GVideoConfigApp, CWinApp)
   ON_COMMAND(ID_HELP, &CWinApp::OnHelp)
END_MESSAGE_MAP()

GVideoConfigApp theApp;

static void LoadUnicodeWrapper()
{
   if(!LoadLibraryA("unicows.dll"))
   {
      MessageBoxA(NULL, "Unicode wrapper not found", "Golemlabs Inc.", MB_ICONERROR);
      _exit(-1);
   }
}

GVideoConfigApp::GVideoConfigApp()
   : m_direct3D(NULL)
{
   OSVERSIONINFOA version;
   version.dwOSVersionInfoSize = sizeof(version);
   if(!GetVersionExA(&version))
      LoadUnicodeWrapper();
   else if(version.dwMajorVersion < 5)
      LoadUnicodeWrapper();

   const UINT direct3D9bSdkVersion = 31;
   m_direct3D = Direct3DCreate9(direct3D9bSdkVersion);
   if(!m_direct3D)
   {
      MessageBoxA(NULL, "DirectX 9.0b is required to run this application", "DirectX Error", MB_ICONWARNING);
      exit(1);
   }

   DXUTGetEnumeration()->SetResolutionMinMax(1024, 768, UINT_MAX, UINT_MAX);
   DXUTGetEnumeration()->Enumerate(m_direct3D);
}

BOOL GVideoConfigApp::InitInstance()
{
   CWinApp::InitInstance();
   SetRegistryKey("Local AppWizard-Generated Applications");

   GXMLParser parser;
   CXML_Util xml;
   GFile configFile;
   GTree<GXMLNode>* config = NULL;
   if(GFileManager::FileOnDisk("joshua.cfg", configFile))
      config = parser.Parse(configFile);

   m_graphicalConfig = NULL;
   if(!config)
   {
      config = new GTree<GXMLNode>;
      config->Root()->Data().m_sName = "MAIN_CONFIG";
      m_graphicalConfig = config->Root()->AddChild(GXMLNode("GRAPHICAL", ""));
   }
   else
   {
      CTreeXMLNode* root = config->Root();
      for(UINT i = 0; i < root->NbChilds() && !m_graphicalConfig; ++i)
      {
         if(root->Child(i)->Data().m_sName == "GRAPHICAL")
            m_graphicalConfig = root->Child(i);
      }
      if(!m_graphicalConfig)
         m_graphicalConfig = root->AddChild(GXMLNode("GRAPHICAL", ""));
   }

   GVideoConfigDlg dialog;
   m_pMainWnd = &dialog;
   if(dialog.DoModal() == IDOK)
   {
      bool hasAdapter = false;
      bool hasWidth = false;
      bool hasHeight = false;
      bool hasRefresh = false;
      bool hasColorDepth = false;
      bool hasFullscreen = false;

      CD3DEnumAdapterInfo* adapter = DXUTGetEnumeration()->GetAdapterInfoList()->at(dialog.m_selectedAdapter);
      const int modeIndex = static_cast<int>(dialog.m_selectedMode);
      for(UINT i = 0; i < m_graphicalConfig->NbChilds(); ++i)
      {
         if(m_graphicalConfig->Child(i)->Data().m_sName == "ADAPTER")
         {
            m_graphicalConfig->Child(i)->Data().m_value = GString(adapter->ordinal);
            hasAdapter = true;
         }
         else if(m_graphicalConfig->Child(i)->Data().m_sName == "WIDTH")
         {
            if(modeIndex > 0 && static_cast<UINT>(modeIndex) < adapter->modes.size())
               m_graphicalConfig->Child(i)->Data().m_value = GString(adapter->modes[modeIndex].Width);
            else
               m_graphicalConfig->Child(i)->Data().m_value = GString(DXUTGetEnumeration()->MinWidth());
            hasWidth = true;
         }
         else if(m_graphicalConfig->Child(i)->Data().m_sName == "HEIGHT")
         {
            if(modeIndex > 0 && static_cast<UINT>(modeIndex) < adapter->modes.size())
               m_graphicalConfig->Child(i)->Data().m_value = GString(adapter->modes[modeIndex].Height);
            else
               m_graphicalConfig->Child(i)->Data().m_value = GString(DXUTGetEnumeration()->MinHeight());
            hasHeight = true;
         }
         else if(m_graphicalConfig->Child(i)->Data().m_sName == "REFRESH")
         {
            m_graphicalConfig->Child(i)->Data().m_value = GString(adapter->modes[modeIndex].RefreshRate);
            hasRefresh = true;
         }
         else if(m_graphicalConfig->Child(i)->Data().m_sName == "COLOR_DEPTH")
         {
            if(dialog.m_use16BitColor)
               m_graphicalConfig->Child(i)->Data().m_value = "16";
            else
               m_graphicalConfig->Child(i)->Data().m_value = "32";
            hasColorDepth = true;
         }
         else if(m_graphicalConfig->Child(i)->Data().m_sName == "FULLSCREEN")
         {
            if(dialog.m_fullscreen)
               m_graphicalConfig->Child(i)->Data().m_value = "TRUE";
            else
               m_graphicalConfig->Child(i)->Data().m_value = "FALSE";
            hasFullscreen = true;
         }
      }

      if(!hasAdapter)
         m_graphicalConfig->AddChild(GXMLNode("ADAPTER", GString(adapter->ordinal)));
      if(!hasWidth)
         m_graphicalConfig->AddChild(GXMLNode("WIDTH", GString(adapter->modes[modeIndex].Width)));
      if(!hasHeight)
         m_graphicalConfig->AddChild(GXMLNode("HEIGHT", GString(adapter->modes[modeIndex].Height)));
      if(!hasRefresh)
         m_graphicalConfig->AddChild(GXMLNode("REFRESH", GString(adapter->modes[modeIndex].RefreshRate)));
      if(!hasColorDepth)
      {
         if(dialog.m_use16BitColor)
            m_graphicalConfig->AddChild(GXMLNode("COLOR_DEPTH", "16"));
         else
            m_graphicalConfig->AddChild(GXMLNode("COLOR_DEPTH", "32"));
      }
      if(!hasFullscreen)
      {
         if(dialog.m_fullscreen)
            m_graphicalConfig->AddChild(GXMLNode("FULLSCREEN", "TRUE"));
         else
            m_graphicalConfig->AddChild(GXMLNode("FULLSCREEN", "FALSE"));
      }

      GXMLWriter writer;
      writer.write("joshua.cfg", config->Root());
      ShellExecuteA(NULL, NULL, "joshua.exe", NULL, NULL, SW_SHOWNORMAL);
   }

   m_direct3D->Release();
   return FALSE;
}

GVideoConfigDlg::GVideoConfigDlg(CWnd* parent)
   : CDialog(IDD_VIDEO_CONFIG, parent)
{
   m_icon = AfxGetApp()->LoadIcon(IDI_VIDEO_CONFIG);
}

BOOL GVideoConfigDlg::OnInitDialog()
{
   CXML_Util xml;
   CDialog::OnInitDialog();
   SetIcon(m_icon, TRUE);
   SetIcon(m_icon, FALSE);

   UINT selectedAdapter = 0;
   GString value;
   if(xml.Get_XML_Node_Value(theApp.m_graphicalConfig, "ADAPTER", value))
      selectedAdapter = value.ToINT32();

   const std::vector<CD3DEnumAdapterInfo*>& adapters = *DXUTGetEnumeration()->GetAdapterInfoList();
   for(UINT i = 0; i < adapters.size(); ++i)
   {
      m_adapter.AddString(ATL::CW2A(adapters.at(i)->description, CP_THREAD_ACP));
      if(adapters.at(i)->ordinal == selectedAdapter)
         selectedAdapter = i;
   }
   m_adapter.SetCurSel(selectedAdapter);

   if(xml.Get_XML_Node_Value(theApp.m_graphicalConfig, "COLOR_DEPTH", value))
   {
      if(value == "32")
         m_colorDepth.SetCurSel(1);
      else
         m_colorDepth.SetCurSel(0);
   }
   else
      m_colorDepth.SetCurSel(0);

   if(xml.Get_XML_Node_Value(theApp.m_graphicalConfig, "FULLSCREEN", value))
   {
      if(value == "TRUE")
         m_fullscreenCheck.SetCheck(TRUE);
      else
         m_fullscreenCheck.SetCheck(FALSE);
   }
   else
      m_fullscreenCheck.SetCheck(TRUE);

   UINT width = 0;
   UINT height = 0;
   UINT refreshRate = 0;
   if(xml.Get_XML_Node_Value(theApp.m_graphicalConfig, "WIDTH", value))
      width = value.ToINT32();
   if(xml.Get_XML_Node_Value(theApp.m_graphicalConfig, "HEIGHT", value))
      height = value.ToINT32();
   if(xml.Get_XML_Node_Value(theApp.m_graphicalConfig, "REFRESH", value))
      refreshRate = value.ToINT32();

   int selection = -1;
   const std::vector<D3DDISPLAYMODE>& modes = adapters.at(selectedAdapter)->modes;
   const D3DFORMAT format = m_colorDepth.GetCurSel() ? D3DFMT_X8R8G8B8 : D3DFMT_R5G6B5;
   for(UINT i = 0; i < modes.size(); ++i)
   {
      if(modes[i].Format == format)
      {
         char label[256];
         if(modes[i].RefreshRate)
            wsprintfA(label, "%dx%d %dHz", modes[i].Width, modes[i].Height, modes[i].RefreshRate);
         else
            wsprintfA(label, "%dx%d", modes[i].Width, modes[i].Height);
         m_resolution.AddString(label);
         if(modes[i].RefreshRate == refreshRate && modes[i].Width == width && modes[i].Height == height)
            selection = static_cast<int>(m_modeIndices.size());
         const UINT modeIndex = i;
         m_modeIndices.push_back(modeIndex);
      }
   }
   m_resolution.SetCurSel(selection < 0 ? 0 : selection);
   return TRUE;
}
