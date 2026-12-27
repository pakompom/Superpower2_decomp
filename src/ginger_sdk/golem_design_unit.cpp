#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
namespace Combat
{
namespace Design
{
   GUnit::GUnit()
   {
      m_iId = 0;
   }

   GUnit::~GUnit()
   {
   }

   void GUnit::Set(UINT32 in_iId, const GString& in_sName)
   {
      m_iId = in_iId;
      m_sName = in_sName;
   }

   void GUnit::Get(UINT32& out_iId, GString& out_sName) const
   {
      out_iId = m_iId;
      out_sName = m_sName;
   }

   UINT32 GUnit::Id() const
   {
      return m_iId;
   }

   const GString& GUnit::Name() const
   {
      return m_sName;
   }

   void GUnit::Id(UINT32 in_iId)
   {
      m_iId = in_iId;
   }

   void GUnit::Name(const GString& in_sName)
   {
      m_sName = in_sName;
   }

   bool GUnit::Serialize(GIBuffer& out_Buffer) const
   {
      out_Buffer << m_iId << m_sName;
      return true;
   }

   bool GUnit::Unserialize(GOBuffer& in_Buffer)
   {
      in_Buffer >> m_iId >> m_sName;
      return true;
   }
}
}
}
