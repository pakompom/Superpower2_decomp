#include "video_config_dialog.h"
#include "display_enumeration.h"
#include "resource.h"

BEGIN_MESSAGE_MAP(GVideoConfigDlg, CDialog)
   ON_WM_PAINT()
   ON_WM_QUERYDRAGICON()
   ON_BN_CLICKED(IDOK, OnConfirm)
   ON_BN_CLICKED(IDC_FULLSCREEN, OnFullscreenClicked)
   ON_CBN_SELCHANGE(IDC_COLOR_DEPTH, OnColorDepthChanged)
   ON_CBN_SELCHANGE(IDC_ADAPTER, OnAdapterChanged)
END_MESSAGE_MAP()

void GVideoConfigDlg::DoDataExchange(CDataExchange* exchange)
{
   DDX_Control(exchange, IDC_ADAPTER, m_adapter);
   DDX_Control(exchange, IDC_RESOLUTION, m_resolution);
   DDX_Control(exchange, IDC_COLOR_DEPTH, m_colorDepth);
   DDX_Control(exchange, IDC_FULLSCREEN, m_fullscreenCheck);
}

void GVideoConfigDlg::OnPaint()
{
   if(IsIconic())
   {
      CPaintDC dc(this);
      SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);
      const int iconWidth = GetSystemMetrics(SM_CXICON);
      const int iconHeight = GetSystemMetrics(SM_CYICON);
      CRect bounds(0, 0, 0, 0);
      GetClientRect(&bounds);
      const int x = (bounds.Width() - iconWidth + 1) / 2;
      const int y = (bounds.Height() - iconHeight + 1) / 2;
      dc.DrawIcon(x, y, m_icon);
   }
   else
   {
      CDialog::OnPaint();
   }
}

HCURSOR GVideoConfigDlg::OnQueryDragIcon()
{
   return static_cast<HCURSOR>(m_icon);
}

void GVideoConfigDlg::OnConfirm()
{
   m_selectedAdapter = m_adapter.GetCurSel();
   m_selectedMode = m_modeIndices[m_resolution.GetCurSel()];
   m_use16BitColor = m_colorDepth.GetCurSel() == 0;
   m_fullscreen = m_fullscreenCheck.GetCheck();
   OnOK();
}

void GVideoConfigDlg::OnFullscreenClicked()
{
}

void GVideoConfigDlg::OnColorDepthChanged()
{
   char label[256];
   const int adapterIndex = m_adapter.GetCurSel();
   const UINT oldModeIndex = m_modeIndices[m_resolution.GetCurSel()];
   const int count = m_resolution.GetCount();
   for(int i = 0; i < count; ++i)
      m_resolution.DeleteString(0);
   m_modeIndices.clear();

   const std::vector<D3DDISPLAYMODE>& modes = DXUTGetEnumeration()->GetAdapterInfoList()->at(adapterIndex)->modes;
   int selection = -1;
   const UINT refreshRate = modes[oldModeIndex].RefreshRate;
   const UINT width = modes[oldModeIndex].Width;
   const UINT height = modes[oldModeIndex].Height;
   const D3DFORMAT format = m_colorDepth.GetCurSel() ? D3DFMT_X8R8G8B8 : D3DFMT_R5G6B5;
   for(UINT i = 0; i < modes.size(); ++i)
   {
      if(modes[i].Format == format)
      {
         wsprintfA(label, "%dx%d %dHz", modes[i].Width, modes[i].Height, modes[i].RefreshRate);
         m_resolution.AddString(label);
         if(modes[i].RefreshRate == refreshRate && modes[i].Width == width && modes[i].Height == height)
            selection = static_cast<int>(m_modeIndices.size());
         const UINT modeIndex = i;
         m_modeIndices.push_back(modeIndex);
      }
   }
   m_resolution.SetCurSel(selection < 0 ? 0 : selection);
}

void GVideoConfigDlg::OnAdapterChanged()
{
   OnColorDepthChanged();
}
