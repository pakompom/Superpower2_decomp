#pragma once

#include <afxwin.h>
#include <vector>

class GVideoConfigDlg : public CDialog
{
public:
   explicit GVideoConfigDlg(CWnd* parent = NULL);

protected:
   virtual void DoDataExchange(CDataExchange* exchange);
   virtual BOOL OnInitDialog();

   afx_msg void OnPaint();
   afx_msg HCURSOR OnQueryDragIcon();
   afx_msg void OnConfirm();
   afx_msg void OnFullscreenClicked();
   afx_msg void OnColorDepthChanged();
   afx_msg void OnAdapterChanged();

   DECLARE_MESSAGE_MAP()

private:
   HICON m_icon;
   CComboBox m_adapter;
   CComboBox m_resolution;
   CComboBox m_colorDepth;
   CButton m_fullscreenCheck;
   std::vector<UINT> m_modeIndices;

public:
   UINT m_selectedAdapter;
   UINT m_selectedMode;
   BOOL m_use16BitColor;
   BOOL m_fullscreen;
};
