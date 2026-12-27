#include "golem_pch.hpp"

#include "golem_gdx_renderer_context.h"
#include "includes/GFX/golem_gfx_obj_itf.h"

namespace GDX
{
   bool CGDX_Info::RegisterDeviceResource(CGFX_Obj_Itf* in_Object, GReleaseDeviceResource in_Release,
                                         GRestoreDeviceResource in_Restore)
   {
      GDeviceResource& l_Resource = m_DeviceResources[in_Object->Type()][in_Object->Id()];
      l_Resource.m_Object = in_Object;
      l_Resource.m_Release = in_Release;
      l_Resource.m_Restore = in_Restore;
      return true;
   }

   bool UnregisterDeviceResource(CGFX_Obj_Itf* in_Object)
   {
      GDeviceResourceTypeMap& l_Types = g_Info.m_DeviceResources;
      GDeviceResourceTypeMap::iterator l_Type = l_Types.find(in_Object->Type());
      if (l_Type != l_Types.end())
      {
         GDeviceResourceMap::iterator l_Resource = l_Type->second.find(in_Object->Id());
         if (l_Resource != l_Type->second.end())
            l_Type->second.erase(l_Resource);
      }
      return true;
   }

   bool CGDX_Info::ReleaseDeviceResources()
   {
      for (GDeviceResourceTypeMap::iterator l_Type = m_DeviceResources.begin();
           l_Type != m_DeviceResources.end(); ++l_Type)
      {
         for (GDeviceResourceMap::iterator l_It = l_Type->second.begin(); l_It != l_Type->second.end(); ++l_It)
            if (l_It->second.m_Release)
               l_It->second.m_Release(l_It->second.m_Object);
      }
      return true;
   }

   bool CGDX_Info::RestoreDeviceResources()
   {
      for (GDeviceResourceTypeMap::iterator l_Type = m_DeviceResources.begin();
           l_Type != m_DeviceResources.end(); ++l_Type)
      {
         for (GDeviceResourceMap::iterator l_It = l_Type->second.begin(); l_It != l_Type->second.end(); ++l_It)
            if (l_It->second.m_Restore)
               l_It->second.m_Restore(l_It->second.m_Object);
      }
      return true;
   }
}
