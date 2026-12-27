#include "golem_pch.hpp"

namespace SP2
{
GDCLInterface* GDCLInterface::Instance = NULL;

GDCLInterface::GDCLInterface(GDALInterface* in_pDAL)
    : m_pDAL(in_pDAL),
      m_pVisitedRegion(NULL),
      m_pCreateCountryDataFunction(NULL)
{
}

GDCLInterface::~GDCLInterface()
{
    SAFE_DELETE_ARRAY(m_pVisitedRegion);
}

void GDCLInterface::InitCacheMemory()
{
    gassert(!m_pVisitedRegion, "Memory already allocated");
    m_pVisitedRegion = new bool[GDALInterface::Instance->NbRegion() + 1];
}

INT32 GDCLInterface::PathFindingHeuristic(const GVector2D<INT32>& in_Start,
                                         const GVector2D<INT32>& in_End,
                                         bool in_bTrueDistance)
{
    const INT32 l_iHorizontal = abs(in_Start.x - in_End.x);
    const INT32 l_iVertical = abs(in_Start.y - in_End.y);
    if(!in_bTrueDistance)
        return (l_iHorizontal + l_iVertical) * 100;
    if(l_iHorizontal && l_iVertical)
        return 140;
    if(l_iHorizontal || l_iVertical)
        return 100;
    return 0;
}

void GDCLInterface::CoordDegreesToKM(GVector2D<REAL32>& io_Coord)
{
    io_Coord.x = io_Coord.x * EARTH_CIRCONFERENCE_AT_EQUATOR / 360.0f;
    io_Coord.y = EARTH_CIRCONFERENCE_AT_EQUATOR * io_Coord.y * 0.5f / 180.0f;
}

void GDCLInterface::CoordKMToDegrees(GVector2D<REAL32>& io_Coord)
{
    io_Coord.x = io_Coord.x * 360.0f / EARTH_CIRCONFERENCE_AT_EQUATOR;
    io_Coord.y = io_Coord.y * 180.0f / (EARTH_CIRCONFERENCE_AT_EQUATOR * 0.5f);
}

UINT32 GDCLInterface::EarthLocateRegion(REAL32 in_fLongitude, REAL32 in_fLatitude)
{
    if(!m_pDAL->CountryView())
    {
        g_Joshua.Log(L"Map engine not loaded, cannot locate id for the given coordinates", MSGTYPE_ERROR);
        return 0;
    }

    const Map::GMultiface* l_pRegion = m_pDAL->CountryView()->Locate(in_fLongitude, in_fLatitude);
    return l_pRegion ? l_pRegion->Id() : 0;
}

REAL32 GDCLInterface::CalculateUnitCost(EUnitType::Enum in_eType,
                                      UINT8 in_iSpeed, UINT8 in_iSensors,
                                      UINT8 in_iGunRange, UINT8 in_iGunPrecision,
                                      UINT8 in_iGunDamage, UINT8 in_iMissilePayload,
                                      UINT8 in_iMissileRange, UINT8 in_iMissilePrecision,
                                      UINT8 in_iMissileDamage, UINT8 in_iStealth,
                                      UINT8 in_iCountermeasures, UINT8 in_iArmor)
{
    // Keep the 32-bit sums before applying the floating-point cost multipliers.
    switch(in_eType)
    {
    case EUnitType::Infantry:
        return static_cast<REAL32>(GDALInterface::Instance->InfantryValue());

    case EUnitType::InfantryVehicle:
    {
        const UINT32 l_iSpeedSquared = in_iSpeed * in_iSpeed;
        const UINT32 l_iSensorsSquared = in_iSensors * in_iSensors;
        const UINT32 l_iGunRangeSquared = in_iGunRange * in_iGunRange;
        const UINT32 l_iGunPrecisionSquared = in_iGunPrecision * in_iGunPrecision;
        const UINT32 l_iGunDamageSquared = in_iGunDamage * in_iGunDamage;
        const UINT32 l_iArmorSquared = in_iArmor * in_iArmor;
        return static_cast<REAL32>(static_cast<REAL32>(
            l_iSpeedSquared * l_iSpeedSquared
          + l_iSensorsSquared * l_iSensorsSquared
          + l_iGunRangeSquared * l_iGunRangeSquared
          + l_iGunPrecisionSquared * l_iGunPrecisionSquared
          + l_iGunDamageSquared * l_iGunDamageSquared
          + l_iArmorSquared * l_iArmorSquared)
          * 1500.0 + 500000.0);
    }

    case EUnitType::AirDefense:
        return static_cast<REAL32>(static_cast<REAL32>(
            in_iGunRange
          + in_iSpeed
          + static_cast<UINT32>(in_iSensors) * in_iSensors
          + static_cast<UINT32>(in_iGunPrecision) * in_iGunPrecision
          + static_cast<UINT32>(in_iGunDamage) * in_iGunDamage
          + static_cast<UINT32>(in_iArmor) * in_iArmor
          + static_cast<UINT32>(in_iMissileRange) * in_iMissileRange
          + static_cast<UINT32>(in_iMissilePayload) * in_iMissilePayload * in_iMissilePayload
          + static_cast<UINT32>(in_iMissilePrecision) * in_iMissilePrecision * in_iMissilePrecision
          + static_cast<UINT32>(in_iMissileDamage) * in_iMissileDamage * in_iMissileDamage)
          * 50000.0 + 250000.0);

    case EUnitType::MobileLauncher:
        return static_cast<REAL32>(static_cast<REAL32>(
            in_iSpeed
          + static_cast<UINT32>(in_iSensors) * in_iSensors
          + static_cast<UINT32>(in_iArmor) * in_iArmor
          + static_cast<UINT32>(in_iMissileRange) * in_iMissileRange
          + static_cast<UINT32>(in_iMissilePayload) * in_iMissilePayload * in_iMissilePayload
          + static_cast<UINT32>(in_iMissilePrecision) * in_iMissilePrecision * in_iMissilePrecision
          + static_cast<UINT32>(in_iMissileDamage) * in_iMissileDamage * in_iMissileDamage)
          * 15000.0 + 250000.0);

    case EUnitType::Tank:
    {
        const UINT32 l_iSpeedSquared = in_iSpeed * in_iSpeed;
        const UINT32 l_iSensorsSquared = in_iSensors * in_iSensors;
        const UINT32 l_iGunRangeSquared = in_iGunRange * in_iGunRange;
        const UINT32 l_iGunPrecisionSquared = in_iGunPrecision * in_iGunPrecision;
        const UINT32 l_iGunDamageSquared = in_iGunDamage * in_iGunDamage;
        const UINT32 l_iArmorSquared = in_iArmor * in_iArmor;
        return static_cast<REAL32>(static_cast<REAL32>(
            l_iSpeedSquared * l_iSpeedSquared
          + l_iSensorsSquared * l_iSensorsSquared
          + l_iGunRangeSquared * l_iGunRangeSquared
          + l_iGunPrecisionSquared * l_iGunPrecisionSquared
          + l_iGunDamageSquared * l_iGunDamageSquared
          + l_iArmorSquared * l_iArmorSquared)
          * 1750.0 + 1000000.0);
    }

    case EUnitType::ArtilleryGun:
        return static_cast<REAL32>(static_cast<REAL32>(
            in_iGunRange
          + in_iSpeed
          + static_cast<UINT32>(in_iSensors) * in_iSensors
          + static_cast<UINT32>(in_iGunPrecision) * in_iGunPrecision
          + static_cast<UINT32>(in_iGunDamage) * in_iGunDamage
          + static_cast<UINT32>(in_iArmor) * in_iArmor)
          * 40000.0 + 50000.0);

    case EUnitType::TransportHelicopter:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iSpeed * in_iSpeed
          + in_iSensors * in_iSensors
          + in_iGunRange * in_iGunRange
          + in_iGunPrecision * in_iGunPrecision
          + in_iGunDamage * in_iGunDamage
          + in_iArmor * in_iArmor
          + in_iCountermeasures * in_iCountermeasures)
          * 400000.0 + 1000000.0);

    case EUnitType::AttackHelicopter:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iGunRange
          + in_iSpeed * in_iSpeed
          + in_iGunPrecision * in_iGunPrecision
          + in_iGunDamage * in_iGunDamage
          + in_iArmor * in_iArmor
          + in_iMissileRange * in_iMissileRange
          + in_iCountermeasures * in_iCountermeasures
          + in_iSensors * in_iSensors * in_iSensors
          + in_iMissilePayload * in_iMissilePayload * in_iMissilePayload
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision
          + in_iMissileDamage * in_iMissileDamage * in_iMissileDamage
          + in_iStealth * in_iStealth * in_iStealth * in_iStealth * in_iStealth)
          * 35000.0 + 2000000.0);

    case EUnitType::ASWHelicopter:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iSpeed * in_iSpeed
          + in_iSensors * in_iSensors
          + in_iArmor * in_iArmor
          + in_iMissileDamage * in_iMissileDamage
          + in_iMissileRange * in_iMissileRange
          + in_iCountermeasures * in_iCountermeasures
          + in_iMissilePayload * in_iMissilePayload * in_iMissilePayload
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision)
          * 250000.0 + 2500000.0);

    case EUnitType::AttackAircraft:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iGunRange
          + in_iSpeed * in_iSpeed
          + in_iGunPrecision * in_iGunPrecision
          + in_iGunDamage * in_iGunDamage
          + in_iArmor * in_iArmor
          + in_iMissileRange * in_iMissileRange
          + in_iCountermeasures * in_iCountermeasures
          + in_iSensors * in_iSensors * in_iSensors
          + in_iMissilePayload * in_iMissilePayload * in_iMissilePayload
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision
          + in_iMissileDamage * in_iMissileDamage * in_iMissileDamage
          + in_iStealth * in_iStealth * in_iStealth * in_iStealth * in_iStealth)
          * 100000.0 + 1000000.0);

    case EUnitType::FighterAircraft:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iGunRange * in_iGunRange
          + in_iCountermeasures * in_iCountermeasures * in_iCountermeasures
          + in_iSpeed * in_iSpeed * in_iSpeed
          + in_iGunPrecision * in_iGunPrecision * in_iGunPrecision
          + in_iGunDamage * in_iGunDamage * in_iGunDamage
          + in_iArmor * in_iArmor * in_iArmor
          + in_iMissileRange * in_iMissileRange * in_iMissileRange
          + in_iSensors * in_iSensors * in_iSensors * in_iSensors
          + in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision
          + in_iMissileDamage * in_iMissileDamage * in_iMissileDamage * in_iMissileDamage
          + in_iStealth * in_iStealth * in_iStealth * in_iStealth * in_iStealth)
          * 75000.0 + 2500000.0);

    case EUnitType::Bomber:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iSpeed * in_iSpeed
          + in_iMissileRange * in_iMissileRange
          + in_iCountermeasures * in_iCountermeasures * in_iCountermeasures
          + in_iSensors * in_iSensors * in_iSensors
          + in_iArmor * in_iArmor * in_iArmor
          + in_iMissilePayload * in_iMissilePayload * in_iMissilePayload
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision
          + in_iMissileDamage * in_iMissileDamage * in_iMissileDamage
          + in_iStealth * in_iStealth * in_iStealth * in_iStealth * in_iStealth * in_iStealth)
          * 500000.0 + 5000000.0);

    case EUnitType::PatrolCraft:
    {
        INT32 l_iCost = in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload;
        l_iCost += in_iMissileRange * in_iMissileRange * in_iMissileRange * in_iMissileRange;
        l_iCost += in_iMissileDamage * in_iMissileDamage * in_iMissileDamage * in_iMissileDamage;
        l_iCost += in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision;
        l_iCost += in_iCountermeasures * in_iCountermeasures * in_iCountermeasures * in_iCountermeasures;
        l_iCost += in_iArmor * in_iArmor * in_iArmor * in_iArmor;
        l_iCost += in_iGunDamage * in_iGunDamage * in_iGunDamage * in_iGunDamage;
        l_iCost += in_iGunPrecision * in_iGunPrecision * in_iGunPrecision * in_iGunPrecision;
        l_iCost += in_iSensors * in_iSensors * in_iSensors * in_iSensors;
        l_iCost += in_iSpeed * in_iSpeed * in_iSpeed * in_iSpeed;
        l_iCost += in_iGunRange * in_iGunRange * in_iGunRange;
        return static_cast<REAL32>(static_cast<REAL64>(l_iCost)
          * 20000.0 + 2000000.0);
    }

    case EUnitType::Corvette:
    {
        INT32 l_iCost = in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload;
        l_iCost += in_iMissileRange * in_iMissileRange * in_iMissileRange * in_iMissileRange;
        l_iCost += in_iMissileDamage * in_iMissileDamage * in_iMissileDamage * in_iMissileDamage;
        l_iCost += in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision;
        l_iCost += in_iCountermeasures * in_iCountermeasures * in_iCountermeasures * in_iCountermeasures;
        l_iCost += in_iArmor * in_iArmor * in_iArmor * in_iArmor;
        l_iCost += in_iGunDamage * in_iGunDamage * in_iGunDamage * in_iGunDamage;
        l_iCost += in_iGunPrecision * in_iGunPrecision * in_iGunPrecision * in_iGunPrecision;
        l_iCost += in_iSensors * in_iSensors * in_iSensors * in_iSensors;
        l_iCost += in_iSpeed * in_iSpeed * in_iSpeed * in_iSpeed;
        l_iCost += in_iGunRange * in_iGunRange * in_iGunRange;
        return static_cast<REAL32>(static_cast<REAL64>(l_iCost)
          * 40000.0 + 7500000.0);
    }

    case EUnitType::Frigate:
    {
        INT32 l_iCost = in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload;
        l_iCost += in_iMissileRange * in_iMissileRange * in_iMissileRange * in_iMissileRange;
        l_iCost += in_iMissileDamage * in_iMissileDamage * in_iMissileDamage * in_iMissileDamage;
        l_iCost += in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision;
        l_iCost += in_iCountermeasures * in_iCountermeasures * in_iCountermeasures * in_iCountermeasures;
        l_iCost += in_iArmor * in_iArmor * in_iArmor * in_iArmor;
        l_iCost += in_iGunDamage * in_iGunDamage * in_iGunDamage * in_iGunDamage;
        l_iCost += in_iGunPrecision * in_iGunPrecision * in_iGunPrecision * in_iGunPrecision;
        l_iCost += in_iSensors * in_iSensors * in_iSensors * in_iSensors;
        l_iCost += in_iSpeed * in_iSpeed * in_iSpeed * in_iSpeed;
        l_iCost += in_iGunRange * in_iGunRange * in_iGunRange;
        return static_cast<REAL32>(static_cast<REAL64>(l_iCost)
          * 50000.0 + 10000000.0);
    }

    case EUnitType::Destroyer:
    {
        INT32 l_iCost = in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload;
        l_iCost += in_iMissileRange * in_iMissileRange * in_iMissileRange * in_iMissileRange;
        l_iCost += in_iMissileDamage * in_iMissileDamage * in_iMissileDamage * in_iMissileDamage;
        l_iCost += in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision;
        l_iCost += in_iCountermeasures * in_iCountermeasures * in_iCountermeasures * in_iCountermeasures;
        l_iCost += in_iArmor * in_iArmor * in_iArmor * in_iArmor;
        l_iCost += in_iGunDamage * in_iGunDamage * in_iGunDamage * in_iGunDamage;
        l_iCost += in_iGunPrecision * in_iGunPrecision * in_iGunPrecision * in_iGunPrecision;
        l_iCost += in_iSensors * in_iSensors * in_iSensors * in_iSensors;
        l_iCost += in_iSpeed * in_iSpeed * in_iSpeed * in_iSpeed;
        l_iCost += in_iGunRange * in_iGunRange * in_iGunRange;
        return static_cast<REAL32>(static_cast<REAL64>(l_iCost)
          * 100000.0 + 50000000.0);
    }

    case EUnitType::AttackSubmarine:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iStealth * in_iStealth * in_iStealth * in_iStealth
          + in_iArmor * in_iArmor * in_iArmor * in_iArmor
          + in_iSensors * in_iSensors * in_iSensors * in_iSensors
          + in_iMissileRange * in_iMissileRange * in_iMissileRange
          + in_iMissileDamage * in_iMissileDamage * in_iMissileDamage
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision
          + in_iMissilePayload * in_iMissilePayload * in_iMissilePayload
          + in_iSpeed * in_iSpeed * in_iSpeed
          + in_iCountermeasures * in_iCountermeasures)
          * 1500000.0 + 25000000.0);

    case EUnitType::BallisticMissileSubmarine:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iStealth * in_iStealth * in_iStealth * in_iStealth
          + in_iArmor * in_iArmor * in_iArmor * in_iArmor
          + in_iSensors * in_iSensors * in_iSensors * in_iSensors
          + in_iMissileRange * in_iMissileRange * in_iMissileRange
          + in_iMissileDamage * in_iMissileDamage * in_iMissileDamage
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision
          + in_iMissilePayload * in_iMissilePayload * in_iMissilePayload
          + in_iSpeed * in_iSpeed * in_iSpeed
          + in_iCountermeasures * in_iCountermeasures)
          * 5000000.0 + 100000000.0);

    case EUnitType::AircraftCarrier:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iSpeed * in_iSpeed
          + in_iCountermeasures * in_iCountermeasures * in_iCountermeasures
          + in_iSensors * in_iSensors * in_iSensors
          + in_iArmor * in_iArmor * in_iArmor
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision
          + in_iMissileDamage * in_iMissileDamage * in_iMissileDamage
          + in_iMissileRange * in_iMissileRange * in_iMissileRange * in_iMissileRange
          + in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload * in_iMissilePayload)
          * 3500000.0 + 1500000000.0);

    case EUnitType::BallisticMissile:
        return static_cast<REAL32>(static_cast<REAL64>(
            in_iCountermeasures * in_iCountermeasures * in_iCountermeasures
          + in_iMissilePrecision * in_iMissilePrecision * in_iMissilePrecision
          + in_iMissileDamage * in_iMissileDamage * in_iMissileDamage
          + in_iMissileRange * in_iMissileRange * in_iMissileRange)
          * 50000.0 + 1000000.0);

    default:
        gassert(false, "Invalid unit type");
        REAL32 l_fCost = static_cast<REAL32>(
            static_cast<REAL64>(in_iSpeed) + static_cast<REAL64>(in_iSensors)
          + static_cast<REAL64>(in_iGunRange) + static_cast<REAL64>(in_iGunPrecision)
          + static_cast<REAL64>(in_iGunDamage) + static_cast<REAL64>(in_iMissilePayload)
          + static_cast<REAL64>(in_iMissileRange) + static_cast<REAL64>(in_iMissilePrecision)
          + static_cast<REAL64>(in_iMissileDamage) + static_cast<REAL64>(in_iStealth)
          + static_cast<REAL64>(in_iCountermeasures) + static_cast<REAL64>(in_iArmor));
        l_fCost = static_cast<REAL32>(l_fCost + 4.0);
        return static_cast<REAL32>(l_fCost * 1000000.0);
    }
}

multimap<UINT32,GNuclearMissile> GDCLInterface::MissilesInRange(const vector<GNuclearMissile>& in_vMissileList,
                                                                const GNukeTarget& in_Target)
{
   multimap<UINT32,GNuclearMissile> l_Missiles;
   for(UINT32 i = 0; i < in_vMissileList.size(); ++i)
   {
      const REAL32 l_fDistance = GDALInterface::DistanceBetween2PointsLatLong(
         in_Target.Position(), in_vMissileList[i].Position());
      if(l_fDistance < in_vMissileList[i].RangeKMs())
         l_Missiles.insert(make_pair(static_cast<UINT32>(l_fDistance), in_vMissileList[i]));
   }
   return l_Missiles;
}

vector<pair<GNukeTarget,vector<GNuclearMissile> > >
GDCLInterface::SelectNuclearTargetsAndAssignMissiles(const vector<GNuclearMissile>& in_vMissileList,
                                                    UINT32 in_iTargetCountry,
                                                    ENuclearTargetType::Enum in_eTargetType,
                                                    UINT32 in_iMaxQtyOfMissilesToAssign,
                                                    bool in_bOptimizeAssignment)
{
   hash_map<GNukeTarget,vector<GNuclearMissile> > l_hAssignedNukes;
   multimap<UINT32,GNukeTarget> l_Targets;
   ListAllNuclearTargets(in_iTargetCountry, in_eTargetType, l_Targets);
   GBinaryHeap<UINT32,GNukeTarget> l_TargetHeap((UINT32)l_Targets.size(), EOrderMethod::OrderDecreasing);
   multimap<UINT32,GNukeTarget>::iterator l_TargetIt = l_Targets.begin();
   for(; l_TargetIt != l_Targets.end(); l_TargetIt++)
      l_TargetHeap.AddNode(l_TargetIt->first, l_TargetIt->second);

   multimap<REAL32,const GNuclearMissile*> l_NonAssignedMissiles;
   for(UINT32 i = 0; i < in_vMissileList.size(); ++i)
   {
      REAL32 l_fRangeKm = in_vMissileList[i].RangeKMs();
      if(l_fRangeKm > 0.0f)
         l_NonAssignedMissiles.insert(make_pair(l_fRangeKm, &in_vMissileList[i]));
   }

   UINT32 l_iAssignedMissilesCount = 0;
   while(l_iAssignedMissilesCount != in_iMaxQtyOfMissilesToAssign)
   {
      GBinaryHeap<UINT32,GNukeTarget>::GHeapNode* l_pBestTarget = l_TargetHeap.TopNode();
      if(!l_pBestTarget || l_NonAssignedMissiles.empty())
         break;
      if(in_bOptimizeAssignment && !l_pBestTarget->Key())
         break;

      bool l_bAssigned = false;
      multimap<REAL32,const GNuclearMissile*>::iterator l_It = l_NonAssignedMissiles.begin();
      for(; l_It != l_NonAssignedMissiles.end(); l_It++)
      {
         REAL32 l_fDistanceKM = GDALInterface::DistanceBetween2PointsLatLong(
            l_pBestTarget->Value().Position(), l_It->second->Position());
         REAL32 l_fMissileRangeKMs = l_It->first;
#ifdef GOLEM_DEBUG
         if(l_fMissileRangeKMs == 0.f)
            g_Joshua.Log("GDCLInterface::SelectNuclearTargetsAndAssignMissiles: Missile has no range " + GString(l_It->second->m_iID));
#endif
         if(l_fMissileRangeKMs >= l_fDistanceKM)
         {
            UINT32 l_iCasualties = EstimateNuclearCasualties(l_pBestTarget->Value(), *l_It->second);
            l_iAssignedMissilesCount++;

            hash_map<GNukeTarget,vector<GNuclearMissile> >::iterator l_MyIt =
               l_hAssignedNukes.find(l_pBestTarget->Value());
            if(l_MyIt == l_hAssignedNukes.end())
            {
               vector<GNuclearMissile> l_vMyVec;
               l_vMyVec.push_back(*l_It->second);
               l_hAssignedNukes[l_pBestTarget->Value()] = l_vMyVec;
            }
            else
               l_MyIt->second.push_back(*l_It->second);

            l_NonAssignedMissiles.erase(l_It);

            UINT32 l_iNewPotentialCasualtiesCount = l_pBestTarget->Key();
            if(!l_iCasualties)
               l_iNewPotentialCasualtiesCount = 0;
            else
            {
               REAL64 l_fRemainingCasualties = (REAL32)l_iNewPotentialCasualtiesCount - (REAL32)l_iCasualties;
               l_iNewPotentialCasualtiesCount = (UINT32)max(0.0, l_fRemainingCasualties);
            }
            l_TargetHeap.UpdateNode(l_pBestTarget, l_iNewPotentialCasualtiesCount, l_pBestTarget->Value());
            l_bAssigned = true;
            break;
         }
      }

      if(!l_bAssigned)
         l_TargetHeap.RemoveTopNode();
   }

   vector<pair<GNukeTarget,vector<GNuclearMissile> > > l_Result;
   hash_map<GNukeTarget,vector<GNuclearMissile> >::iterator l_It = l_hAssignedNukes.begin();
   while(l_It != l_hAssignedNukes.end())
   {
      pair<GNukeTarget,vector<GNuclearMissile> > l_Pair(l_It->first, l_It->second);
      l_Result.push_back(l_Pair);
      ++l_It;
   }
   return l_Result;
}

void GDCLInterface::ListAllNuclearTargets(UINT32 in_iTargetCountry,
                                         ENuclearTargetType::Enum in_eTargetType,
                                         multimap<UINT32,GNukeTarget>& out_Targets)
{
   switch(in_eTargetType)
   {
   case ENuclearTargetType::Civil:
   case ENuclearTargetType::Specific:
      {
         const set<UINT32>& l_vRegionMilitary = GDALInterface::Instance->CountryMilitaryControl(in_iTargetCountry);
         const vector<GRegionControl>& l_vRegions = GDALInterface::Instance->RegionControlArray();
         for(set<UINT32>::const_iterator r = l_vRegionMilitary.begin(); r != l_vRegionMilitary.end(); r++)
         {
            if(l_vRegions[*r].m_iPolitical != in_iTargetCountry)
               continue;
            const vector<UINT32>& l_vRegionCities = GDALInterface::Instance->CitiesInRegion(*r);
            for(UINT32 i = 0; i < l_vRegionCities.size(); ++i)
            {
               const SCityInfo* l_pCity = GDALInterface::Instance->City(l_vRegionCities[i]);
               gassert(l_pCity, "Invalid Nuclear Target : City ID");

               UINT32 l_iTargetScore = l_pCity->m_iPopulation;
               GNukeTarget l_Target;
               l_Target.m_iCityID = l_pCity->m_iId;
               l_Target.m_TargetType = ENuclearTargetType::Civil;
               l_Target.m_iTargetScore = l_iTargetScore;
               l_Target.m_iTargetCountryID = in_iTargetCountry;
               l_Target.m_Position = l_pCity->m_Position;
               out_Targets.insert(make_pair(l_iTargetScore, l_Target));
            }
         }
      }
      break;
   case ENuclearTargetType::Military:
      {
         const set<UINT32>& l_CountryUnitGroupsID = g_Joshua.UnitManager().CountryUnitGroups(in_iTargetCountry);
         set<UINT32>::const_iterator l_It = l_CountryUnitGroupsID.begin();
         while(l_It != l_CountryUnitGroupsID.end())
         {
            const GUnitGroup* l_pGroup = (const GUnitGroup*)g_Joshua.UnitManager().UnitGroup(*l_It);
            gassert(l_pGroup, "Should be a group with the given ID");

            UINT32 l_iTargetScore = (UINT32)(l_pGroup->Value() / c_iMilitaryUnitsNuclearTargetCostRatio);
            GNukeTarget l_Target;
            l_Target.m_iUnitGroupID = l_pGroup->Id();
            l_Target.m_TargetType = ENuclearTargetType::Military;
            l_Target.m_iTargetScore = l_iTargetScore;
            l_Target.m_iTargetCountryID = in_iTargetCountry;
            l_Target.m_Position = l_pGroup->Position();
            out_Targets.insert(make_pair(l_iTargetScore, l_Target));
            ++l_It;
         }
      }
      break;
   default:
      gassert(false, "Should never reach this");
   }
}

UINT32 GDCLInterface::EstimateNuclearCasualties(const GNukeTarget& in_Target,
                                               const GNuclearMissile& in_Missile)
{
   GVector2D<REAL32> l_TargetLocation = in_Target.Position();
   UINT32 l_iTotalCasualties = 0;
   REAL32 l_fFullDamageRange = in_Missile.FullDamageRange();
   REAL32 l_fFullDamageRangeDegrees = KMLengthInDegrees(l_TargetLocation, l_fFullDamageRange);

   switch(in_Target.m_TargetType)
   {
   case ENuclearTargetType::Civil:
      {
         const SCityInfo* l_pCity = GDALInterface::Instance->City(in_Target.m_iCityID);
         gassert(l_pCity, "Trying to nuke an unextisting city");

         REAL32 l_fPopDensity = PopulationDensityBySqKM(l_pCity->m_iPopulation);
         REAL32 l_fCityArea = l_pCity->m_iPopulation / l_fPopDensity;
         REAL32 l_fCityRadiusKM = sqrt(l_fCityArea / (REAL32)Math::PI);
         REAL32 l_fCityRadiusDegree = KMLengthInDegrees(l_pCity->m_Position, l_fCityRadiusKM);
         UINT32 l_iCasualties = 0;
         REAL32 l_fFullAreaKmHit = 0.f;
         REAL32 l_fFullBlastIntersectedArea = AreaOf2IntersectingCircles(
            l_pCity->m_Position, l_fCityRadiusDegree, l_TargetLocation, l_fFullDamageRangeDegrees);
         if(l_fFullBlastIntersectedArea >= 0.0f)
         {
            REAL32 l_fMaxFullBlastAreaDegrees = min(
               (REAL32)(Math::PI * powf(l_fCityRadiusDegree, 2.0f)),
               (REAL32)(Math::PI * powf(l_fFullDamageRangeDegrees, 2.0f)));
            REAL32 l_fAreaPourcentage = l_fFullBlastIntersectedArea / l_fMaxFullBlastAreaDegrees;
            REAL32 l_fMaxFullBlastAreaKm = min(
               (REAL32)(Math::PI * powf(l_fCityRadiusKM, 2.0f)),
               (REAL32)(Math::PI * powf(l_fFullDamageRange, 2.0f)));
            l_fFullAreaKmHit = l_fAreaPourcentage * l_fMaxFullBlastAreaKm;
            l_iCasualties = (UINT32)(l_fFullAreaKmHit * l_fPopDensity);
         }
         l_iTotalCasualties = min(l_iCasualties, (UINT32)l_pCity->m_iPopulation);
      }
      break;
   case ENuclearTargetType::Military:
      {
         const GUnitGroup* l_pUnitGroup = (const GUnitGroup*)g_Joshua.UnitManager().UnitGroup(in_Target.m_iUnitGroupID);
         if(GDALInterface::DistanceBetween2PointsLatLong(l_pUnitGroup->Position(), l_TargetLocation) <= l_fFullDamageRange)
            l_iTotalCasualties = (UINT32)(l_pUnitGroup->Value() / c_iMilitaryUnitsNuclearTargetCostRatio);
      }
      break;
   default:
      gassert(false, "Unhandled case");
   }
   return l_iTotalCasualties;
}

REAL32 GDCLInterface::PopulationDensityBySqKM(UINT32 in_iPopulation)
{
    return pow(static_cast<REAL32>(in_iPopulation), 0.42f) * 10.0f;
}

REAL32 GDCLInterface::AreaOf2IntersectingCircles(const GVector2D<REAL32>& in_Circle1Center,
                                               REAL32 in_fCircle1Radius,
                                               const GVector2D<REAL32>& in_Circle2Center,
                                               REAL32 in_fCircle2Radius)
{
    REAL32 l_fDistance = in_Circle1Center.Distance(in_Circle2Center);
    if(l_fDistance >= (in_fCircle1Radius + in_fCircle2Radius))
        return 0.0f;

    if(l_fDistance + in_fCircle1Radius <= in_fCircle2Radius)
        return (REAL32)(in_fCircle1Radius * in_fCircle1Radius * Math::PI);
    if(l_fDistance + in_fCircle2Radius <= in_fCircle1Radius)
        return (REAL32)(in_fCircle2Radius * in_fCircle2Radius * Math::PI);

    REAL32 l_fSqRadius1 = in_fCircle1Radius * in_fCircle1Radius;
    REAL32 l_fSqRadius2 = in_fCircle2Radius * in_fCircle2Radius;

    // Distances from each center to the midpoint of the common chord.
    REAL32 l_fSqDistance = l_fDistance * l_fDistance;
    REAL32 l_fMidPointRadius1 = (l_fSqDistance - l_fSqRadius2 + l_fSqRadius1)
                                    / (2.f * l_fDistance);
    REAL32 l_fMidPointRadius2 = l_fDistance - l_fMidPointRadius1;

    return (REAL32)(l_fSqRadius2 * acos(l_fMidPointRadius2 / in_fCircle2Radius)
            - l_fMidPointRadius2 * sqrt(l_fSqRadius2 - l_fMidPointRadius2 * l_fMidPointRadius2))
         + (REAL32)(l_fSqRadius1 * acos(l_fMidPointRadius1 / in_fCircle1Radius)
            - l_fMidPointRadius1 * sqrt(l_fSqRadius1 - l_fMidPointRadius1 * l_fMidPointRadius1));
}

REAL32 GDCLInterface::KMLengthInDegrees(const GVector2D<REAL32>& in_Coordinate, REAL32 in_fLength)
{
    REAL32 l_fLatitudeLength = (REAL32)(2.f * in_fLength * Math::PI / EARTH_CIRCONFERENCE_AT_EQUATOR);
    REAL32 l_fLongitudeLength = l_fLatitudeLength / cos((REAL32)(in_Coordinate.y * Math::PI / 180.f));

    return (REAL32)((l_fLatitudeLength + l_fLongitudeLength) * 0.5f * 180.f / Math::PI);
}

UINT32 GDCLInterface::EstimateNuclearCasualties(vector<pair<GNukeTarget,vector<GNuclearMissile> > >& in_TargetsAndMissiles)
{
   UINT32 l_iTotalCasualties = 0;
   for(UINT32 i = 0; i < in_TargetsAndMissiles.size(); ++i)
   {
      UINT32 l_iRemainingPopulation = in_TargetsAndMissiles[i].first.m_iTargetScore;
      for(UINT32 j = 0; j < in_TargetsAndMissiles[i].second.size(); ++j)
      {
         UINT32 l_iCasualties = EstimateNuclearCasualties(in_TargetsAndMissiles[i].first,
                                                         in_TargetsAndMissiles[i].second[j]);
         l_iCasualties = min(l_iCasualties, l_iRemainingPopulation);
         l_iTotalCasualties += l_iCasualties;
         l_iRemainingPopulation -= l_iCasualties;
         if(!l_iRemainingPopulation)
            break;
      }
   }
   return l_iTotalCasualties;
}

bool GDCLInterface::MovePossible(UINT32 in_iCountryMoving, UINT32 in_iStartRegion, UINT32 in_iDestinationRegion) const
{
    UINT16 l_iNbRegion = GDALInterface::Instance->NbRegion();
    memset(m_pVisitedRegion, 0, (l_iNbRegion + 1) * sizeof(bool));

    const GRegionGraphNode* l_pGraph = GDALInterface::Instance->RegionGraph().Graph();
    UINT32 l_iDestinationCountry = GDALInterface::Instance->RegionControl(in_iDestinationRegion).m_iMilitary;
    if(GDALInterface::Instance->DiplomaticStatus(in_iCountryMoving, l_iDestinationCountry) == EDiplomaticStatus::Neutral)
        return false;

    const UINT8* l_StatusMoving = GDALInterface::Instance->CountryDiplomaticStatuses(in_iCountryMoving);
    const UINT8* l_StatusDestination = GDALInterface::Instance->CountryDiplomaticStatuses(l_iDestinationCountry);
    vector<UINT32> l_vRegionsToVisit;
    l_vRegionsToVisit.reserve(20);
    l_vRegionsToVisit.push_back(in_iStartRegion);

    UINT32 l_iCurRegion;
    EDiplomaticStatus::Enum l_iTempStatusMovingRegion = EDiplomaticStatus::Neutral;
    EDiplomaticStatus::Enum l_iTempStatusDestinationRegion = EDiplomaticStatus::Neutral;
    bool l_bFirstCountryTouchesWater = false;
    while(!l_vRegionsToVisit.empty())
    {
        l_iCurRegion = l_vRegionsToVisit.back();
        if(l_iCurRegion == in_iDestinationRegion)
            return true;
        l_vRegionsToVisit.pop_back();

        UINT32 l_iCountry = GDALInterface::Instance->RegionControl(l_iCurRegion).m_iMilitary;
        if(l_iCountry)
        {
            l_iTempStatusDestinationRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusDestination[l_iCountry]);
            l_iTempStatusMovingRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusMoving[l_iCountry]);
        }

        // BUG: The visited check only guards the first alternative in each pass.
        if((!m_pVisitedRegion[l_iCurRegion] && (l_iCurRegion == 0 || l_iTempStatusMovingRegion == EDiplomaticStatus::Hostile))
           || l_iCountry == in_iCountryMoving || l_iCountry == l_iDestinationCountry || l_iCurRegion == in_iStartRegion
           || (l_iTempStatusMovingRegion == EDiplomaticStatus::Allied
               && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                   || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral
                   || l_iTempStatusDestinationRegion == EDiplomaticStatus::Allied))
           || (l_iTempStatusMovingRegion == EDiplomaticStatus::MilitaryAccess
               && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                   || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral)))
        {
            if(l_iCurRegion == 0)
                l_bFirstCountryTouchesWater = true;
            else
            {
                const GRegionGraphNode& l_pCurNode = l_pGraph[l_iCurRegion];
                for(UINT32 n = 0; n < l_pCurNode.m_iNbNeighbors; n++)
                {
                    if(!m_pVisitedRegion[l_pCurNode.m_pNeighborIDs[n]])
                        l_vRegionsToVisit.push_back(l_pCurNode.m_pNeighborIDs[n]);
                }
            }
        }
        m_pVisitedRegion[l_iCurRegion] = true;
    }

    if(!l_bFirstCountryTouchesWater)
        return false;

    // Both sides must reach water for a route that crosses the sea.
    memset(m_pVisitedRegion, 0, (l_iNbRegion + 1) * sizeof(bool));
    l_vRegionsToVisit.reserve(20);
    l_vRegionsToVisit.push_back(in_iDestinationRegion);
    while(!l_vRegionsToVisit.empty())
    {
        l_iCurRegion = l_vRegionsToVisit.back();
        if(l_iCurRegion == 0)
            return true;
        l_vRegionsToVisit.pop_back();

        UINT32 l_iCountry = GDALInterface::Instance->RegionControl(l_iCurRegion).m_iMilitary;
        if(l_iCountry)
        {
            l_iTempStatusDestinationRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusDestination[l_iCountry]);
            l_iTempStatusMovingRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusMoving[l_iCountry]);
        }

        if((!m_pVisitedRegion[l_iCurRegion] && l_iTempStatusMovingRegion == EDiplomaticStatus::Hostile)
           || l_iCountry == in_iCountryMoving || l_iCountry == l_iDestinationCountry || l_iCurRegion == in_iStartRegion
           || (l_iTempStatusMovingRegion == EDiplomaticStatus::Allied
               && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                   || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral
                   || l_iTempStatusDestinationRegion == EDiplomaticStatus::Allied))
           || (l_iTempStatusMovingRegion == EDiplomaticStatus::MilitaryAccess
               && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                   || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral)))
        {
            const GRegionGraphNode& l_pCurNode = l_pGraph[l_iCurRegion];
            for(UINT32 n = 0; n < l_pCurNode.m_iNbNeighbors; n++)
            {
                if(!m_pVisitedRegion[l_pCurNode.m_pNeighborIDs[n]])
                    l_vRegionsToVisit.push_back(l_pCurNode.m_pNeighborIDs[n]);
            }
        }
        m_pVisitedRegion[l_iCurRegion] = true;
    }
    return false;
}

bool GDCLInterface::MoveHostilePossible(UINT32 in_iCountryMoving, UINT32 in_iStartRegion, UINT32 in_iDestinationRegion) const
{
    UINT16 l_iNbRegion = GDALInterface::Instance->NbRegion();
    memset(m_pVisitedRegion, 0, (l_iNbRegion + 1) * sizeof(bool));

    const GRegionGraphNode* l_pGraph = GDALInterface::Instance->RegionGraph().Graph();
    UINT32 l_iDestinationCountry = GDALInterface::Instance->RegionControl(in_iDestinationRegion).m_iMilitary;
    if(GDALInterface::Instance->DiplomaticStatus(in_iCountryMoving, l_iDestinationCountry) == EDiplomaticStatus::Neutral)
        return false;

    const UINT8* l_StatusMoving = GDALInterface::Instance->CountryDiplomaticStatuses(in_iCountryMoving);
    const UINT8* l_StatusDestination = GDALInterface::Instance->CountryDiplomaticStatuses(l_iDestinationCountry);
    vector<UINT32> l_vRegionsToVisit;
    l_vRegionsToVisit.reserve(20);
    l_vRegionsToVisit.push_back(in_iStartRegion);

    UINT32 l_iCurRegion;
    EDiplomaticStatus::Enum l_iTempStatusMovingRegion = EDiplomaticStatus::Neutral;
    EDiplomaticStatus::Enum l_iTempStatusDestinationRegion = EDiplomaticStatus::Neutral;
    bool l_bFirstCountryTouchesWater = false;
    while(!l_vRegionsToVisit.empty())
    {
        l_iCurRegion = l_vRegionsToVisit.back();
        if(l_iCurRegion == in_iDestinationRegion)
            return true;
        l_vRegionsToVisit.pop_back();

        UINT32 l_iCountry = GDALInterface::Instance->RegionControl(l_iCurRegion).m_iMilitary;
        if(l_iCountry)
        {
            l_iTempStatusDestinationRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusDestination[l_iCountry]);
            l_iTempStatusMovingRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusMoving[l_iCountry]);
        }

        if(!m_pVisitedRegion[l_iCurRegion]
           && (l_iCurRegion == 0 || l_StatusMoving[l_iCountry] == EDiplomaticStatus::Hostile
               || l_iCountry == in_iCountryMoving || l_iCurRegion == in_iStartRegion
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::Allied
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::MilitaryAccess
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))))
        {
            if(l_iCurRegion == 0)
                l_bFirstCountryTouchesWater = true;
            else
            {
                const GRegionGraphNode& l_pCurNode = l_pGraph[l_iCurRegion];
                for(UINT32 n = 0; n < l_pCurNode.m_iNbNeighbors; n++)
                {
                    if(!m_pVisitedRegion[l_pCurNode.m_pNeighborIDs[n]])
                        l_vRegionsToVisit.push_back(l_pCurNode.m_pNeighborIDs[n]);
                }
            }
        }
        m_pVisitedRegion[l_iCurRegion] = true;
    }

    if(!l_bFirstCountryTouchesWater)
        return false;

    memset(m_pVisitedRegion, 0, (l_iNbRegion + 1) * sizeof(bool));
    l_vRegionsToVisit.reserve(20);
    l_vRegionsToVisit.push_back(in_iDestinationRegion);
    while(!l_vRegionsToVisit.empty())
    {
        l_iCurRegion = l_vRegionsToVisit.back();
        if(l_iCurRegion == 0)
            return true;
        l_vRegionsToVisit.pop_back();

        UINT32 l_iCountry = GDALInterface::Instance->RegionControl(l_iCurRegion).m_iMilitary;
        if(l_iCountry)
        {
            l_iTempStatusDestinationRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusDestination[l_iCountry]);
            l_iTempStatusMovingRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusMoving[l_iCountry]);
        }

        if(!m_pVisitedRegion[l_iCurRegion]
           && (l_iCountry == in_iCountryMoving || l_iCurRegion == in_iDestinationRegion || l_iCurRegion == in_iStartRegion
               || l_StatusMoving[l_iCountry] == EDiplomaticStatus::Hostile
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::Allied
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::MilitaryAccess
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))))
        {
            const GRegionGraphNode& l_pCurNode = l_pGraph[l_iCurRegion];
            for(UINT32 n = 0; n < l_pCurNode.m_iNbNeighbors; n++)
            {
                if(!m_pVisitedRegion[l_pCurNode.m_pNeighborIDs[n]])
                    l_vRegionsToVisit.push_back(l_pCurNode.m_pNeighborIDs[n]);
            }
        }
        m_pVisitedRegion[l_iCurRegion] = true;
    }
    return false;
}

bool GDCLInterface::MoveHostileFuturePossible(UINT32 in_iCountryMoving, UINT32 in_iStartRegion, UINT32 in_iDestinationRegion) const
{
    UINT16 l_iNbRegion = GDALInterface::Instance->NbRegion();
    memset(m_pVisitedRegion, 0, (l_iNbRegion + 1) * sizeof(bool));

    const GRegionGraphNode* l_pGraph = GDALInterface::Instance->RegionGraph().Graph();
    UINT32 l_iDestinationCountry = GDALInterface::Instance->RegionControl(in_iDestinationRegion).m_iMilitary;
    const UINT8* l_StatusMoving = GDALInterface::Instance->CountryDiplomaticStatuses(in_iCountryMoving);
    const UINT8* l_StatusDestination = GDALInterface::Instance->CountryDiplomaticStatuses(l_iDestinationCountry);
    vector<UINT32> l_vRegionsToVisit;
    l_vRegionsToVisit.reserve(20);
    l_vRegionsToVisit.push_back(in_iStartRegion);

    UINT32 l_iCurRegion;
    EDiplomaticStatus::Enum l_iTempStatusMovingRegion = EDiplomaticStatus::Neutral;
    EDiplomaticStatus::Enum l_iTempStatusDestinationRegion = EDiplomaticStatus::Neutral;
    bool l_bFirstCountryTouchesWater = false;
    while(!l_vRegionsToVisit.empty())
    {
        l_iCurRegion = l_vRegionsToVisit.back();
        if(l_iCurRegion == in_iDestinationRegion)
            return true;
        l_vRegionsToVisit.pop_back();

        UINT32 l_iCountry = GDALInterface::Instance->RegionControl(l_iCurRegion).m_iMilitary;
        if(l_iCountry)
        {
            l_iTempStatusDestinationRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusDestination[l_iCountry]);
            l_iTempStatusMovingRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusMoving[l_iCountry]);
        }

        if(!m_pVisitedRegion[l_iCurRegion]
           && (l_iCurRegion == 0 || l_StatusMoving[l_iCountry] == EDiplomaticStatus::Hostile
               || l_iCountry == in_iCountryMoving || l_iCountry == l_iDestinationCountry || l_iCurRegion == in_iStartRegion
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::Allied
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::MilitaryAccess
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))))
        {
            if(l_iCurRegion == 0)
                l_bFirstCountryTouchesWater = true;
            else
            {
                const GRegionGraphNode& l_pCurNode = l_pGraph[l_iCurRegion];
                for(UINT32 n = 0; n < l_pCurNode.m_iNbNeighbors; n++)
                {
                    if(!m_pVisitedRegion[l_pCurNode.m_pNeighborIDs[n]])
                        l_vRegionsToVisit.push_back(l_pCurNode.m_pNeighborIDs[n]);
                }
            }
        }
        m_pVisitedRegion[l_iCurRegion] = true;
    }

    if(!l_bFirstCountryTouchesWater)
        return false;

    memset(m_pVisitedRegion, 0, (l_iNbRegion + 1) * sizeof(bool));
    l_vRegionsToVisit.reserve(20);
    l_vRegionsToVisit.push_back(in_iDestinationRegion);
    while(!l_vRegionsToVisit.empty())
    {
        l_iCurRegion = l_vRegionsToVisit.back();
        if(l_iCurRegion == 0)
            return true;
        l_vRegionsToVisit.pop_back();

        UINT32 l_iCountry = GDALInterface::Instance->RegionControl(l_iCurRegion).m_iMilitary;
        if(l_iCountry)
        {
            l_iTempStatusDestinationRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusDestination[l_iCountry]);
            l_iTempStatusMovingRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusMoving[l_iCountry]);
        }

        if(!m_pVisitedRegion[l_iCurRegion]
           && (l_iCountry == in_iCountryMoving || l_iCurRegion == in_iDestinationRegion
               || l_StatusMoving[l_iCountry] == EDiplomaticStatus::Hostile
               || l_iCountry == l_iDestinationCountry || l_iCurRegion == in_iStartRegion
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::Allied
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::MilitaryAccess
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))))
        {
            const GRegionGraphNode& l_pCurNode = l_pGraph[l_iCurRegion];
            for(UINT32 n = 0; n < l_pCurNode.m_iNbNeighbors; n++)
            {
                if(!m_pVisitedRegion[l_pCurNode.m_pNeighborIDs[n]])
                    l_vRegionsToVisit.push_back(l_pCurNode.m_pNeighborIDs[n]);
            }
        }
        m_pVisitedRegion[l_iCurRegion] = true;
    }
    return false;
}

UINT32 GDCLInterface::CountryToPassThroughTo(UINT32 in_iCountryID, UINT32 in_iSourceRegion, UINT32 in_iDestinationRegion) const
{
    UINT16 l_iNbRegion = GDALInterface::Instance->NbRegion();
    memset(m_pVisitedRegion, 0, (l_iNbRegion + 1) * sizeof(bool));

    const GRegionGraphNode* l_pGraph = GDALInterface::Instance->RegionGraph().Graph();
    UINT32 l_iDestinationCountry = GDALInterface::Instance->RegionControl(in_iDestinationRegion).m_iMilitary;
    const UINT8* l_StatusMoving = GDALInterface::Instance->CountryDiplomaticStatuses(in_iCountryID);
    const UINT8* l_StatusDestination = GDALInterface::Instance->CountryDiplomaticStatuses(l_iDestinationCountry);
    vector<UINT32> l_vRegionsToVisit;
    l_vRegionsToVisit.reserve(20);
    l_vRegionsToVisit.push_back(in_iSourceRegion);

    UINT32 l_iCurRegion;
    EDiplomaticStatus::Enum l_iTempStatusMovingRegion = EDiplomaticStatus::Neutral;
    EDiplomaticStatus::Enum l_iTempStatusDestinationRegion = EDiplomaticStatus::Neutral;
    bool l_bFirstCountryTouchesWater = false;
    while(!l_vRegionsToVisit.empty())
    {
        l_iCurRegion = l_vRegionsToVisit.back();
        if(l_iCurRegion == in_iDestinationRegion)
            return 0;
        l_vRegionsToVisit.pop_back();

        UINT32 l_iCountry = GDALInterface::Instance->RegionControl(l_iCurRegion).m_iMilitary;
        if(l_iCountry)
        {
            l_iTempStatusDestinationRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusDestination[l_iCountry]);
            l_iTempStatusMovingRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusMoving[l_iCountry]);
        }

        if(!m_pVisitedRegion[l_iCurRegion]
           && (l_iCurRegion == 0 || l_iTempStatusMovingRegion == EDiplomaticStatus::Hostile
               || l_iCountry == in_iCountryID || l_iCountry == l_iDestinationCountry
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::Allied
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::MilitaryAccess
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))))
        {
            if(l_iCurRegion == 0)
                l_bFirstCountryTouchesWater = true;
            else
            {
                const GRegionGraphNode& l_pCurNode = l_pGraph[l_iCurRegion];
                for(UINT32 n = 0; n < l_pCurNode.m_iNbNeighbors; n++)
                {
                    if(!m_pVisitedRegion[l_pCurNode.m_pNeighborIDs[n]])
                        l_vRegionsToVisit.push_back(l_pCurNode.m_pNeighborIDs[n]);
                }
            }
        }
        else if(l_iTempStatusMovingRegion != EDiplomaticStatus::Allied && l_iTempStatusMovingRegion != EDiplomaticStatus::MilitaryAccess)
            return l_iCountry;
        m_pVisitedRegion[l_iCurRegion] = true;
    }

    if(!l_bFirstCountryTouchesWater)
        return 0;

    memset(m_pVisitedRegion, 0, (l_iNbRegion + 1) * sizeof(bool));
    l_vRegionsToVisit.reserve(20);
    l_vRegionsToVisit.push_back(in_iDestinationRegion);
    while(!l_vRegionsToVisit.empty())
    {
        l_iCurRegion = l_vRegionsToVisit.back();
        if(l_iCurRegion == 0)
            return 0;
        l_vRegionsToVisit.pop_back();

        UINT32 l_iCountry = GDALInterface::Instance->RegionControl(l_iCurRegion).m_iMilitary;
        if(l_iCountry)
        {
            l_iTempStatusDestinationRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusDestination[l_iCountry]);
            l_iTempStatusMovingRegion = static_cast<EDiplomaticStatus::Enum>(l_StatusMoving[l_iCountry]);
        }

        if(!m_pVisitedRegion[l_iCurRegion]
           && (l_iCountry == in_iCountryID || l_iCurRegion == in_iDestinationRegion
               || l_iTempStatusMovingRegion == EDiplomaticStatus::Hostile || l_iCountry == l_iDestinationCountry
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::Allied
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))
               || (l_iTempStatusMovingRegion == EDiplomaticStatus::MilitaryAccess
                   && (l_iTempStatusDestinationRegion == EDiplomaticStatus::Hostile
                       || l_iTempStatusDestinationRegion == EDiplomaticStatus::Neutral))))
        {
            const GRegionGraphNode& l_pCurNode = l_pGraph[l_iCurRegion];
            for(UINT32 n = 0; n < l_pCurNode.m_iNbNeighbors; n++)
            {
                if(!m_pVisitedRegion[l_pCurNode.m_pNeighborIDs[n]])
                    l_vRegionsToVisit.push_back(l_pCurNode.m_pNeighborIDs[n]);
            }
        }
        else if(l_iTempStatusMovingRegion != EDiplomaticStatus::Allied && l_iTempStatusMovingRegion != EDiplomaticStatus::MilitaryAccess)
            return l_iCountry;
        m_pVisitedRegion[l_iCurRegion] = true;
    }
    return 0;
}

bool GDCLInterface::IsDeployGroupAtPositionPossible(UINT16 in_iDeployingCountry,
                                                   GVector2D<REAL32> in_DeployPosition,
                                                   bool in_bNavalDeployment)
{
    DEBUG_VALIDATE_COORDINATE(in_DeployPosition);

    const UINT32 l_iCapitalRegion = GDALInterface::Instance->CapitalRegion(in_iDeployingCountry);
    if(!l_iCapitalRegion)
        return false;

    const UINT32 l_iRegion = EarthLocateRegion(in_DeployPosition.x, in_DeployPosition.y);
    if(!in_bNavalDeployment)
    {
        if(l_iRegion)
        {
            const GRegionControl l_CountryControl = GDALInterface::Instance->RegionControl(l_iRegion);
            if(l_CountryControl.m_iMilitary == in_iDeployingCountry &&
               l_CountryControl.m_iPolitical == in_iDeployingCountry)
                return MovePossible(in_iDeployingCountry, l_iCapitalRegion, l_iRegion);
        }
        return false;
    }

    if(l_iRegion)
        return false;

    const vector<UINT32> l_vRegions = GDALInterface::Instance->BombardableRegions(in_iDeployingCountry);
    vector<GVector2D<REAL32> > l_vPossiblePositions;
    for(UINT32 i = 0; i < l_vRegions.size(); ++i)
    {
        const vector<GVector2D<REAL32> > l_vPoints =
            GDALInterface::Instance->RegionBombardmentPoints(l_vRegions[i]);
        for(UINT32 j = 0; j < l_vPoints.size(); ++j)
            l_vPossiblePositions.push_back(l_vPoints[j]);
    }

    for(UINT32 i = 0; i < l_vPossiblePositions.size(); ++i)
    {
        if(GDALInterface::DistanceBetween2PointsLatLong(l_vPossiblePositions[i], in_DeployPosition) < c_fMaximumDistanceForDeployment)
            return true;
    }
    return false;
}

REAL64 GDCLInterface::IncreaseProductionApproxCost(REAL64 in_fPourcOfIncrease, REAL64 in_fCurrentProd) const
{
    return in_fCurrentProd * 10.0 * in_fPourcOfIncrease;
}

GCountryDataItf* GDCLInterface::CreateCountryData()
{
    return m_pCreateCountryDataFunction();
}

void GDCLInterface::RegisterCreateCountryDataMethod(CREATE_COUNTRY_DATA_FUNC in_pFunction)
{
    m_pCreateCountryDataFunction = in_pFunction;
}

void GDCLInterface::CreateSaveDirectory()
{
    string l_sSaveDirectory = (string)(g_Joshua.CurrentMod().m_sPath + c_sSaveGameLocation);
    HANDLE l_Handle = CreateFileA(l_sSaveDirectory.c_str(), GENERIC_READ,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                                  OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if(l_Handle == INVALID_HANDLE_VALUE)
        CreateDirectoryA(l_sSaveDirectory.c_str(), NULL);
    else
        CloseHandle(l_Handle);
}
}
