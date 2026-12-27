#pragma once

#include <d3d9.h>
#include <vector>

class CD3DEnumAdapterInfo;
class CD3DEnumDeviceInfo;

struct CD3DEnumDeviceSettingsCombo
{
   UINT adapterOrdinal;
   D3DDEVTYPE deviceType;
   D3DFORMAT adapterFormat;
   D3DFORMAT backBufferFormat;
   BOOL windowed;
   std::vector<D3DFORMAT> depthStencilFormats;
   CD3DEnumAdapterInfo* adapter;
   CD3DEnumDeviceInfo* device;
};

class CD3DEnumDeviceInfo
{
public:
   ~CD3DEnumDeviceInfo();

   UINT adapterOrdinal;
   D3DDEVTYPE type;
   D3DCAPS9 caps;
   std::vector<CD3DEnumDeviceSettingsCombo*> settings;
};

class CD3DEnumAdapterInfo
{
public:
   ~CD3DEnumAdapterInfo();

   UINT ordinal;
   D3DADAPTER_IDENTIFIER9 identifier;
   WCHAR description[256];
   std::vector<D3DDISPLAYMODE> modes;
   std::vector<CD3DEnumDeviceInfo*> devices;
};

int __cdecl CompareFunction(const void* left, const void* right);

class CD3DEnumeration
{
public:
   CD3DEnumeration();
   ~CD3DEnumeration();

   std::vector<CD3DEnumAdapterInfo*>* GetAdapterInfoList();
   void SetResolutionMinMax(UINT minWidth, UINT minHeight, UINT maxWidth, UINT maxHeight);
   UINT MinWidth() const { return m_minWidth; }
   UINT MinHeight() const { return m_minHeight; }
   HRESULT Enumerate(IDirect3D9* d3d);

private:
   CD3DEnumeration(const CD3DEnumeration&);
   CD3DEnumeration& operator=(const CD3DEnumeration&);

   void ClearAdapterInfoList();
   void ResetPossibleDepthStencilFormats();
   void ResetPossibleMultisampleTypeList();
   void ResetPossiblePresentIntervalList();
   HRESULT EnumerateDevices(CD3DEnumAdapterInfo* adapter, const std::vector<D3DFORMAT>* adapterFormats);
   HRESULT EnumerateDeviceCombos(CD3DEnumAdapterInfo* adapter, CD3DEnumDeviceInfo* device,
                                 const std::vector<D3DFORMAT>* adapterFormats);
   void BuildDepthStencilFormatList(CD3DEnumDeviceSettingsCombo* settings);

   IDirect3D9* m_d3d;
   bool m_requirePostPixelShaderBlending;
   std::vector<D3DFORMAT> m_depthStencilFormats;
   std::vector<D3DMULTISAMPLE_TYPE> m_multisampleTypes;
   std::vector<UINT> m_presentIntervals;
   bool m_allowSoftwareVertexProcessing;
   bool m_allowHardwareVertexProcessing;
   bool m_allowPureHardwareVertexProcessing;
   bool m_allowMixedVertexProcessing;
   UINT m_minWidth;
   UINT m_maxWidth;
   UINT m_minHeight;
   UINT m_maxHeight;
   UINT m_minRefresh;
   UINT m_maxRefresh;
   UINT m_maxMultisampleQuality;
   std::vector<CD3DEnumAdapterInfo*> m_adapters;
};

CD3DEnumeration* DXUTGetEnumeration();
