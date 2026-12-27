#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GAddUnitDesign::GAddUnitDesign()
{
   m_iDesignerId = 0;
}

GAddUnitDesign::~GAddUnitDesign()
{
}

SDK::GGameEventSPtr GAddUnitDesign::New()
{
   return SDK::GGameEventSPtr(new GAddUnitDesign);
}

bool GAddUnitDesign::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iDesignerId << m_sName << m_iUnitType
              << m_iArmor << m_iCountermeasures << m_iGunDamage << m_iGunPrecision << m_iGunRange
              << m_iMissileDamage << m_iMissilePayload << m_iMissilePrecision << m_iMissileRange
              << m_iSensors << m_iSpeed << m_iStealth << m_Variations;
   return true;
}

bool GAddUnitDesign::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iDesignerId >> m_sName >> m_iUnitType
             >> m_iArmor >> m_iCountermeasures >> m_iGunDamage >> m_iGunPrecision >> m_iGunRange
             >> m_iMissileDamage >> m_iMissilePayload >> m_iMissilePrecision >> m_iMissileRange
             >> m_iSensors >> m_iSpeed >> m_iStealth >> m_Variations;
   return true;
}

GBattleOverviewUnitActionUpdate::GBattleOverviewUnitActionUpdate()
{
}

GBattleOverviewUnitActionUpdate::~GBattleOverviewUnitActionUpdate()
{
}

SDK::GGameEventSPtr GBattleOverviewUnitActionUpdate::New()
{
   return SDK::GGameEventSPtr(new GBattleOverviewUnitActionUpdate);
}

bool GBattleOverviewUnitActionUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCountryId << m_iCombatId << m_bRetreat;
   for(UINT32 i = 0; i < EUnitType::TotalCount; ++i)
      out_Buffer << m_bAttack[i];
   return true;
}

bool GBattleOverviewUnitActionUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCountryId >> m_iCombatId >> m_bRetreat;
   for(UINT32 i = 0; i < EUnitType::TotalCount; ++i)
      in_Buffer >> m_bAttack[i];
   return true;
}

GMilitaryMainUpdate::GMilitaryMainUpdate()
{
   StartNuclearResearch = false;
   StartAmdsResearch = false;
}

GMilitaryMainUpdate::~GMilitaryMainUpdate()
{
}

SDK::GGameEventSPtr GMilitaryMainUpdate::New()
{
   return SDK::GGameEventSPtr(new GMilitaryMainUpdate);
}

bool GMilitaryMainUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << StartAmdsResearch << StartNuclearResearch;
   if(StartNuclearResearch)
      out_Buffer << CountryId;
   if(StartAmdsResearch)
      out_Buffer << CountryId;
   return true;
}

bool GMilitaryMainUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> StartAmdsResearch >> StartNuclearResearch;
   if(StartNuclearResearch)
      in_Buffer >> CountryId;
   if(StartAmdsResearch)
      in_Buffer >> CountryId;
   return true;
}

SDK::GGameEventSPtr GCombatOver::New()
{
   return SDK::GGameEventSPtr(new GCombatOver);
}

bool GCombatOver::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   if(!m_ArenaInfo.Serialize(out_Buffer))
      return false;
   return true;
}

bool GCombatOver::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   if(!m_ArenaInfo.Unserialize(in_Buffer))
      return false;
   return true;
}
}
}
