#include "display_enumeration.h"

#include <algorithm>
#include <stdlib.h>
#include <string.h>

int __cdecl CompareFunction(const void* left, const void* right)
{
   const D3DDISPLAYMODE* a = static_cast<const D3DDISPLAYMODE*>(left);
   const D3DDISPLAYMODE* b = static_cast<const D3DDISPLAYMODE*>(right);
   if(a->Width > b->Width)
      return 1;
   if(a->Width < b->Width)
      return -1;
   if(a->Height > b->Height)
      return 1;
   if(a->Height < b->Height)
      return -1;
   if(a->Format > b->Format)
      return 1;
   if(a->Format < b->Format)
      return -1;
   if(a->RefreshRate > b->RefreshRate)
      return 1;
   if(a->RefreshRate < b->RefreshRate)
      return -1;
   return 0;
}

std::vector<CD3DEnumAdapterInfo*>* CD3DEnumeration::GetAdapterInfoList()
{
   return &m_adapters;
}

void CD3DEnumeration::SetResolutionMinMax(UINT minWidth, UINT minHeight, UINT maxWidth, UINT maxHeight)
{
   m_minWidth = minWidth;
   m_minHeight = minHeight;
   m_maxWidth = maxWidth;
   m_maxHeight = maxHeight;
}

void CD3DEnumeration::ResetPossibleDepthStencilFormats()
{
   m_depthStencilFormats.clear();
   m_depthStencilFormats.push_back(D3DFMT_D16);
   m_depthStencilFormats.push_back(D3DFMT_D15S1);
   m_depthStencilFormats.push_back(D3DFMT_D24X8);
   m_depthStencilFormats.push_back(D3DFMT_D24S8);
   m_depthStencilFormats.push_back(D3DFMT_D24X4S4);
   m_depthStencilFormats.push_back(D3DFMT_D32);
}

void CD3DEnumeration::ResetPossibleMultisampleTypeList()
{
   m_multisampleTypes.clear();
   m_multisampleTypes.push_back(D3DMULTISAMPLE_NONE);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_NONMASKABLE);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_2_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_3_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_4_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_5_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_6_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_7_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_8_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_9_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_10_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_11_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_12_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_13_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_14_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_15_SAMPLES);
   m_multisampleTypes.push_back(D3DMULTISAMPLE_16_SAMPLES);
}

void CD3DEnumeration::ResetPossiblePresentIntervalList()
{
   m_presentIntervals.clear();
   m_presentIntervals.push_back(D3DPRESENT_INTERVAL_IMMEDIATE);
   m_presentIntervals.push_back(D3DPRESENT_INTERVAL_DEFAULT);
   m_presentIntervals.push_back(D3DPRESENT_INTERVAL_ONE);
   m_presentIntervals.push_back(D3DPRESENT_INTERVAL_TWO);
   m_presentIntervals.push_back(D3DPRESENT_INTERVAL_THREE);
   m_presentIntervals.push_back(D3DPRESENT_INTERVAL_FOUR);
}

CD3DEnumeration::CD3DEnumeration()
   : m_d3d(NULL),
     m_requirePostPixelShaderBlending(true),
     m_minWidth(0),
     m_maxWidth(UINT_MAX),
     m_minHeight(0),
     m_maxHeight(UINT_MAX),
     m_minRefresh(0),
     m_maxRefresh(UINT_MAX),
     m_maxMultisampleQuality(0xffff)
{
   ResetPossibleDepthStencilFormats();
   ResetPossibleMultisampleTypeList();
   ResetPossiblePresentIntervalList();
   m_allowSoftwareVertexProcessing = true;
   m_allowHardwareVertexProcessing = true;
   m_allowPureHardwareVertexProcessing = true;
   m_allowMixedVertexProcessing = false;
}

CD3DEnumDeviceInfo::~CD3DEnumDeviceInfo()
{
   for(size_t i = 0; i < settings.size(); ++i)
      delete settings[i];
   settings.clear();
}

CD3DEnumAdapterInfo::~CD3DEnumAdapterInfo()
{
   for(size_t i = 0; i < devices.size(); ++i)
      delete devices[i];
   devices.clear();
}

void CD3DEnumeration::ClearAdapterInfoList()
{
   for(size_t i = 0; i < m_adapters.size(); ++i)
      delete m_adapters[i];
   m_adapters.clear();
}

CD3DEnumeration::~CD3DEnumeration()
{
   ClearAdapterInfoList();
}

void CD3DEnumeration::BuildDepthStencilFormatList(CD3DEnumDeviceSettingsCombo* settings)
{
   for(size_t i = 0; i < m_depthStencilFormats.size(); ++i)
   {
      const D3DFORMAT depthFormat = m_depthStencilFormats[i];
      if(SUCCEEDED(m_d3d->CheckDeviceFormat(settings->adapterOrdinal, settings->deviceType,
                                            settings->adapterFormat, D3DUSAGE_DEPTHSTENCIL,
                                            D3DRTYPE_SURFACE, depthFormat)) &&
         SUCCEEDED(m_d3d->CheckDepthStencilMatch(settings->adapterOrdinal, settings->deviceType,
                                       settings->adapterFormat, settings->backBufferFormat,
                                       depthFormat)))
         settings->depthStencilFormats.push_back(depthFormat);
   }
}

HRESULT CD3DEnumeration::EnumerateDeviceCombos(CD3DEnumAdapterInfo* adapter, CD3DEnumDeviceInfo* device,
                                              const std::vector<D3DFORMAT>* adapterFormats)
{
   const D3DFORMAT backBufferFormats[] = {
      D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8, D3DFMT_A2R10G10B10,
      D3DFMT_R5G6B5, D3DFMT_A1R5G5B5, D3DFMT_X1R5G5B5,
   };
   for(size_t i = 0; i < adapterFormats->size(); ++i)
   {
      const D3DFORMAT adapterFormat = adapterFormats->at(i);
      for(size_t j = 0; j < ARRAYSIZE(backBufferFormats); ++j)
      {
         const D3DFORMAT backBufferFormat = backBufferFormats[j];
         for(BOOL windowed = FALSE; windowed <= TRUE; ++windowed)
         {
            if(!windowed && adapter->modes.empty())
               continue;
            if(FAILED(m_d3d->CheckDeviceType(adapter->ordinal, device->type, adapterFormat,
                                              backBufferFormat, windowed)))
               continue;
            if(m_requirePostPixelShaderBlending &&
               FAILED(m_d3d->CheckDeviceFormat(adapter->ordinal, device->type, adapterFormat,
                                               D3DUSAGE_QUERY_POSTPIXELSHADER_BLENDING,
                                               D3DRTYPE_TEXTURE, backBufferFormat)))
               continue;

            CD3DEnumDeviceSettingsCombo* settings = new CD3DEnumDeviceSettingsCombo;
            if(!settings)
               return E_OUTOFMEMORY;
            settings->adapterOrdinal = adapter->ordinal;
            settings->deviceType = device->type;
            settings->adapterFormat = adapterFormat;
            settings->backBufferFormat = backBufferFormat;
            settings->windowed = windowed != FALSE;
            BuildDepthStencilFormatList(settings);
            settings->adapter = adapter;
            settings->device = device;
            device->settings.push_back(settings);
         }
      }
   }
   return S_OK;
}

HRESULT CD3DEnumeration::EnumerateDevices(CD3DEnumAdapterInfo* adapter,
                                         const std::vector<D3DFORMAT>* adapterFormats)
{
   const D3DDEVTYPE types[] = { D3DDEVTYPE_HAL, D3DDEVTYPE_SW, D3DDEVTYPE_REF };
   for(size_t i = 0; i < ARRAYSIZE(types); ++i)
   {
      CD3DEnumDeviceInfo* device = new CD3DEnumDeviceInfo;
      if(!device)
         return E_OUTOFMEMORY;
      device->type = types[i];
      if(SUCCEEDED(m_d3d->GetDeviceCaps(adapter->ordinal, device->type, &device->caps)) &&
         SUCCEEDED(EnumerateDeviceCombos(adapter, device, adapterFormats)) &&
         !device->settings.empty())
      {
         adapter->devices.push_back(device);
      }
      else
         delete device;
   }
   return S_OK;
}

HRESULT CD3DEnumeration::Enumerate(IDirect3D9* d3d)
{
   m_d3d = d3d;
   ClearAdapterInfoList();

   std::vector<D3DFORMAT> adapterFormats;
   const D3DFORMAT displayFormats[] = {
      D3DFMT_X8R8G8B8, D3DFMT_X1R5G5B5, D3DFMT_R5G6B5, D3DFMT_A2R10G10B10,
   };
   const UINT adapterCount = d3d->GetAdapterCount();
   for(UINT ordinal = 0; ordinal < adapterCount; ++ordinal)
   {
      CD3DEnumAdapterInfo* adapter = new CD3DEnumAdapterInfo;
      if(!adapter)
         return E_OUTOFMEMORY;
      adapter->ordinal = ordinal;
      d3d->GetAdapterIdentifier(ordinal, 0, &adapter->identifier);
      adapterFormats.clear();

      for(size_t i = 0; i < ARRAYSIZE(displayFormats); ++i)
      {
         const D3DFORMAT format = displayFormats[i];
         const UINT modeCount = d3d->GetAdapterModeCount(ordinal, format);
         for(UINT modeIndex = 0; modeIndex < modeCount; ++modeIndex)
         {
            D3DDISPLAYMODE mode;
            d3d->EnumAdapterModes(ordinal, format, modeIndex, &mode);
            if(mode.Width >= m_minWidth && mode.Height >= m_minHeight &&
               mode.Width <= m_maxWidth && mode.Height <= m_maxHeight &&
               mode.RefreshRate >= m_minRefresh && mode.RefreshRate <= m_maxRefresh)
            {
               adapter->modes.push_back(mode);
               if(std::find(adapterFormats.begin(), adapterFormats.end(), mode.Format) == adapterFormats.end())
                  adapterFormats.push_back(mode.Format);
            }
         }
      }

      D3DDISPLAYMODE desktopMode;
      d3d->GetAdapterDisplayMode(ordinal, &desktopMode);
      if(std::find(adapterFormats.begin(), adapterFormats.end(), desktopMode.Format) == adapterFormats.end())
         adapterFormats.push_back(desktopMode.Format);

      qsort(adapter->modes.data(), adapter->modes.size(), sizeof(D3DDISPLAYMODE), CompareFunction);
      if(SUCCEEDED(EnumerateDevices(adapter, &adapterFormats)) && !adapter->devices.empty())
      {
         m_adapters.push_back(adapter);
      }
      else
         delete adapter;
   }

   bool uniqueDescriptions = true;
   for(size_t i = 0; i < m_adapters.size() && uniqueDescriptions; ++i)
      for(size_t j = i + 1; j < m_adapters.size() && uniqueDescriptions; ++j)
         if(_stricmp(m_adapters[i]->identifier.Description, m_adapters[j]->identifier.Description) == 0)
            uniqueDescriptions = false;

   for(size_t i = 0; i < m_adapters.size(); ++i)
   {
      CD3DEnumAdapterInfo* adapter = m_adapters[i];
      MultiByteToWideChar(CP_ACP, 0, adapter->identifier.Description, -1, adapter->description, 100);
      adapter->description[100] = 0;
      if(!uniqueDescriptions)
      {
         WCHAR suffix[100];
         wsprintfW(suffix, L" (#%d)", adapter->ordinal);
#pragma warning(suppress: 4996) // The description is capped above, with room for the ordinal suffix.
         wcscat(adapter->description, suffix);
      }
   }
   return S_OK;
}

CD3DEnumeration* DXUTGetEnumeration()
{
   static CD3DEnumeration enumeration;
   return &enumeration;
}
