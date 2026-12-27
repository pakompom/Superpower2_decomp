#include "golem_pch.hpp"

namespace SP2
{
GCountry::GCountry()
{
   memset(m_sCode, 0, COUNTRY_CODE_SIZE);
   memset(m_sFlag, 0, COUNTRY_FLAG_SIZE);
   m_pPlayer = NULL;
   m_bIsActive = true;
}

GCountry::~GCountry()
{
}

void GCountry::Id(INT16 in_iID)
{
   m_iId = in_iID;
}

INT16 GCountry::Id() const
{
   return m_iId;
}

void GCountry::Name(const GString& in_sName)
{
   m_sName = in_sName;
}

const GString& GCountry::Name() const
{
   return m_sName;
}

void GCountry::Code(WCHAR* in_sCode)
{
   memcpy(m_sCode, in_sCode, sizeof(m_sCode));
}

void GCountry::Code(GString in_sCode)
{
   memcpy(m_sCode, in_sCode.c_str(), sizeof(m_sCode));
}

const WCHAR* GCountry::Code() const
{
   return m_sCode;
}

void GCountry::Flag(WCHAR* in_sFlag)
{
   // The original wide-string overload stores eight characters starting at the code buffer.
   memcpy(m_sCode, in_sFlag, sizeof(m_sFlag));
}

void GCountry::Flag(GString in_sFlag)
{
   memcpy(m_sFlag, in_sFlag.c_str(), sizeof(m_sFlag));
}

const WCHAR* GCountry::Flag() const
{
   return m_sFlag;
}

SDK::GPlayer* GCountry::Player()
{
   return m_pPlayer;
}

void GCountry::Player(SDK::GPlayer* in_pPlayer)
{
   m_pPlayer = in_pPlayer;
}

bool GCountry::IsActive()
{
   return m_bIsActive;
}

bool GCountry::IsActive() const
{
   return m_bIsActive;
}

void GCountry::IsActive(bool in_bActive)
{
   m_bIsActive = in_bActive;
}
}
