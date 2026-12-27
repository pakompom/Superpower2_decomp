#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GSetGameObjectives::GSetGameObjectives()
{
}

GSetGameObjectives::~GSetGameObjectives()
{
}

SDK::GGameEventSPtr GSetGameObjectives::New()
{
   return SDK::GGameEventSPtr(new GSetGameObjectives);
}

bool GSetGameObjectives::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << (UINT32)m_vObjectives.size();
   for(UINT32 i = 0; i < m_vObjectives.size(); ++i)
      m_vObjectives[i].Serialize(out_Buffer);

   return true;
}

bool GSetGameObjectives::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   UINT32 l_iSize;
   in_Buffer >> l_iSize;
   m_vObjectives.resize(l_iSize);
   for(UINT32 i = 0; i < m_vObjectives.size(); ++i)
      m_vObjectives[i].Unserialize(in_Buffer);

   return true;
}
}
}
