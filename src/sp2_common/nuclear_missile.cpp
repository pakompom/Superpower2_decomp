#include "golem_pch.hpp"

namespace SP2
{
GNukeLaunchRequest::GNukeLaunchRequest()
{
   m_iAttackerID = 0;
   m_iMissileID = 0;
   m_iTargetID = 0;
   m_TargetCoordinates.x = 0.f;
   m_TargetCoordinates.y = 0.f;
   // BUG: Serialize writes m_TargetType even if the caller hasn't set it.
}

GNukeLaunchRequest::~GNukeLaunchRequest()
{
}

bool GNukeLaunchRequest::Serialize(GIBuffer& out_Buffer) const
{
   out_Buffer << m_iAttackerID << m_iTargetID << m_TargetCoordinates << m_iMissileID << m_TargetType;
   return true;
}

bool GNukeLaunchRequest::Unserialize(GOBuffer& in_Buffer)
{
   in_Buffer >> m_iAttackerID >> m_iTargetID >> m_TargetCoordinates >> m_iMissileID >> m_TargetType;
   return true;
}

GNuclearMissile::GNuclearMissile()
{
   m_Position = GVector2D<REAL32>(1000.0f, 1000.0f);
   m_bFromSubmarine = false;
   m_iAttachedSubmarineUnit = 0;
}

GNuclearMissile::~GNuclearMissile()
{
}

GVector2D<REAL32> GNuclearMissile::Position() const
{
   if(!m_bFromSubmarine)
      return m_Position;

   const SDK::Combat::GUnit* l_pSubmarine = g_Joshua.UnitManager().Unit(m_iAttachedSubmarineUnit);
   if(l_pSubmarine)
      return l_pSubmarine->Group()->Position();
   return GVector2D<REAL32>(0.0f, 0.0f);
}

REAL32 GNuclearMissile::RangeKMs() const
{
   GUnitDesign* l_pDesign = (GUnitDesign*)g_Joshua.UnitManager().UnitDesign(m_iDesignID);
   gassert(l_pDesign, "Design ID should be valid for the nuke");
   REAL32 l_fRange = 0.0f;
   if(l_pDesign->MissileRange())
      l_fRange = l_pDesign->Type()->MissileRangeByLevel()[l_pDesign->MissileRange() - 1];
   if(m_bFromSubmarine && !g_Joshua.UnitManager().Unit(m_iAttachedSubmarineUnit))
      return 0.0f;
   return l_fRange;
}

UINT32 GNuclearMissile::Megatons() const
{
   GUnitDesign* l_pDesign = (GUnitDesign*)g_Joshua.UnitManager().UnitDesign(m_iDesignID);
   gassert(l_pDesign, "Design ID should be valid for the nuke");
   if(!l_pDesign->MissileDamage())
      return 0;
   return (UINT32)l_pDesign->Type()->MissileDamageByLevel()[l_pDesign->MissileDamage() - 1];
}

bool GNuclearMissile::Serialize(GIBuffer& out_Buffer) const
{
   out_Buffer << m_iID << m_iDesignID << m_iOwnerID << m_iQty << m_Position
              << m_bFromSubmarine << m_iAttachedSubmarineUnit;
   return true;
}

REAL32 GNuclearMissile::FullDamageRange() const
{
   GUnitDesign* l_pDesign = (GUnitDesign*)g_Joshua.UnitManager().UnitDesign(m_iDesignID);
   gassert(l_pDesign, "Design ID should be valid for the nuke");
   if(!l_pDesign->MissileDamage())
      return 0.0f;
   return l_pDesign->Type()->GunDamageByLevel()[l_pDesign->MissileDamage() - 1];
}

bool GNuclearMissile::Unserialize(GOBuffer& in_Buffer)
{
   in_Buffer >> m_iID >> m_iDesignID >> m_iOwnerID >> m_iQty >> m_Position
             >> m_bFromSubmarine >> m_iAttachedSubmarineUnit;
   return true;
}

GVector2D<REAL32> GNukeTarget::Position() const
{
   switch(m_TargetType)
   {
   case ENuclearTargetType::Civil:
      {
         const SCityInfo* l_pCity = GDALInterface::Instance->City(m_iCityID);
         gassert(l_pCity, "Should be a city with given ID");
         return l_pCity->m_Position;
      }
   case ENuclearTargetType::Military:
      {
         const SDK::Combat::GUnitGroup* l_pGroup = g_Joshua.UnitManager().UnitGroup(m_iUnitGroupID);
         if(!l_pGroup)
         {
            g_Joshua.Log("Tried to nuke a non existing unit group");
            break;
         }
         return l_pGroup->Position();
      }
   case ENuclearTargetType::Specific:
      return m_Position;
   }
   return GVector2D<REAL32>(1000.0f, 1000.0f);
}

bool GLaunchedNuke::Serialize(GIBuffer& out_Buffer) const
{
   m_Missile.Serialize(out_Buffer);
   out_Buffer << m_fLaunchClock << m_fHitClock << m_TargetPosition
              << m_fInterceptionClock << m_iAMDSIntercepted << m_iAMDSLaunched;
   return true;
}

bool GLaunchedNuke::Unserialize(GOBuffer& in_Buffer)
{
   m_Missile.Unserialize(in_Buffer);
   in_Buffer >> m_fLaunchClock >> m_fHitClock >> m_TargetPosition
             >> m_fInterceptionClock >> m_iAMDSIntercepted >> m_iAMDSLaunched;
   return true;
}
}
