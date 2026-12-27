#ifndef GOLEM_GDX_DEVICE_RESOURCES_H
#define GOLEM_GDX_DEVICE_RESOURCES_H

#include <hash_map>
#include "includes/Hector/golem_types.h"

class CGFX_Obj_Itf;

namespace GDX
{
   typedef void (*GReleaseDeviceResource)(CGFX_Obj_Itf*);
   typedef void (*GRestoreDeviceResource)(CGFX_Obj_Itf*);

   struct GDeviceResource
   {
      CGFX_Obj_Itf* m_Object;
      GReleaseDeviceResource m_Release;
      GRestoreDeviceResource m_Restore;
   };

   typedef stdext::hash_map<UINT32, GDeviceResource> GDeviceResourceMap;
   typedef stdext::hash_map<UINT32, GDeviceResourceMap> GDeviceResourceTypeMap;

   bool UnregisterDeviceResource(CGFX_Obj_Itf* in_Object);
}

#endif
