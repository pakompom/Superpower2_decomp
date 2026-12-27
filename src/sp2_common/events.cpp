#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
void GGetPlayersList::AdminPlayerID(INT32 in_iAdminID)
{
   m_iPlayerAdminID = in_iAdminID;
}

GChangeGameSpeed::GChangeGameSpeed()
{
   m_fNewSpeed = 0;
}

GChangeGameSpeed::~GChangeGameSpeed()
{
}

SDK::GGameEventSPtr GChangeGameSpeed::New()
{
   return SDK::GGameEventSPtr(new GChangeGameSpeed);
}

bool GChangeGameSpeed::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_fNewSpeed;
   return true;
}

bool GChangeGameSpeed::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_fNewSpeed;
   return true;
}

const REAL64& GChangeGameSpeed::NewSpeed() const
{
   return m_fNewSpeed;
}

void GChangeGameSpeed::NewSpeed(const REAL64& in_fSpeed)
{
   m_fNewSpeed = in_fSpeed;
}

GChangeAIAggressiveness::GChangeAIAggressiveness()
{
   m_fNewAIAggressiveness = 0;
}

GChangeAIAggressiveness::~GChangeAIAggressiveness()
{
}

SDK::GGameEventSPtr GChangeAIAggressiveness::New()
{
   return SDK::GGameEventSPtr(new GChangeAIAggressiveness);
}

bool GChangeAIAggressiveness::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_fNewAIAggressiveness;
   return true;
}

bool GChangeAIAggressiveness::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_fNewAIAggressiveness;
   return true;
}

const REAL32& GChangeAIAggressiveness::AIAggressiveness() const
{
   return m_fNewAIAggressiveness;
}

void GChangeAIAggressiveness::AIAggressiveness(const REAL32& in_fAIAggressiveness)
{
   m_fNewAIAggressiveness = in_fAIAggressiveness;
}

GSendData::GSendData()
{
   m_bOwnsPointers = false;
}

GSendData::~GSendData()
{
   DeletePointers();
}

SDK::GGameEventSPtr GSendData::New()
{
   return SDK::GGameEventSPtr(new GSendData);
}

void GSendData::DeletePointers()
{
   if(m_bOwnsPointers)
   {
      SAFE_DELETE(m_vRegionControlArray);
      SAFE_DELETE(m_vCities);
      SAFE_DELETE(m_vCapitals);
      SAFE_DELETE(m_Annexes);
      SAFE_DELETE_ARRAY(m_pConqueredCountries);
      SAFE_DELETE(m_Treaties);
      SAFE_DELETE(m_Wars);
      SAFE_DELETE(m_CurrentWars);
      SAFE_DELETE(m_ListOfUnitsInTraining);
   }
}

bool GSendData::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << *m_vRegionControlArray;
   out_Buffer << m_vRegionNames;
   out_Buffer << m_vRegionContinent;
   out_Buffer << m_vRegionGeoGroup;
   out_Buffer << m_vRelations;
   out_Buffer << *m_vCities;
   out_Buffer << *m_vCapitals;

   out_Buffer << static_cast<UINT32>(m_Annexes->size());
   for(hash_map<UINT32, GRegionAnnex>::const_iterator l_It = m_Annexes->begin(); l_It != m_Annexes->end(); ++l_It)
      out_Buffer << l_It->second;

   out_Buffer << static_cast<UINT32>(m_vCapitals->size());
   out_Buffer.push(reinterpret_cast<const INT8*>(m_pConqueredCountries), m_vCapitals->size());

   out_Buffer << static_cast<UINT32>(m_Treaties->size());
   for(hash_map<UINT32, GTreaty>::const_iterator l_It = m_Treaties->begin(); l_It != m_Treaties->end(); ++l_It)
   {
      out_Buffer << l_It->first;
      l_It->second.Serialize(out_Buffer);
   }

   out_Buffer << *m_Wars;
   out_Buffer << static_cast<UINT32>(m_CurrentWars->size());
   for(hash_map<UINT32, GWar>::const_iterator l_It = m_CurrentWars->begin(); l_It != m_CurrentWars->end(); ++l_It)
   {
      out_Buffer << l_It->first;
      l_It->second.Serialize(out_Buffer);
   }

   out_Buffer << m_vBombardedRegionsAndPoints;
   out_Buffer << *m_ListOfUnitsInTraining;
   m_GameOptions.Serialize(out_Buffer);
   return true;
}

bool GSendData::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   DeletePointers();
   m_bOwnsPointers = true;
   m_vRegionControlArray = new vector<GRegionControl>;
   m_vCities = new vector<SCityInfo>;
   m_vCapitals = new vector<UINT32>;
   m_Annexes = new hash_map<UINT32, GRegionAnnex>;
   m_Treaties = new hash_map<UINT32, GTreaty>;
   m_Wars = new hash_set<SWarPair>;
   m_CurrentWars = new hash_map<UINT32, GWar>;
   m_ListOfUnitsInTraining = new list<GUnitInTraining>;

   in_Buffer >> *m_vRegionControlArray;
   in_Buffer >> m_vRegionNames;
   in_Buffer >> m_vRegionContinent;
   in_Buffer >> m_vRegionGeoGroup;
   in_Buffer >> m_vRelations;
   in_Buffer >> *m_vCities;
   in_Buffer >> *m_vCapitals;

   {
      UINT32 l_iAnnexCount;
      in_Buffer >> l_iAnnexCount;
      for(UINT32 i = 0; i < l_iAnnexCount; ++i)
      {
         GRegionAnnex l_Annex;
         in_Buffer >> l_Annex;
         m_Annexes->insert(make_pair(l_Annex.m_iAnnexedRegion, l_Annex));
      }
   }

   UINT32 l_iCountryCount;
   in_Buffer >> l_iCountryCount;
   m_pConqueredCountries = new bool[l_iCountryCount];
   in_Buffer.pop(reinterpret_cast<INT8*>(m_pConqueredCountries), l_iCountryCount);

   UINT32 l_iTreatyCount;
   in_Buffer >> l_iTreatyCount;
   for(UINT32 i = 0; i < l_iTreatyCount; ++i)
   {
      UINT32 l_iTreatyID;
      in_Buffer >> l_iTreatyID;
      (*m_Treaties)[l_iTreatyID].Unserialize(in_Buffer);
   }

   in_Buffer >> *m_Wars;
   UINT32 l_iWarCount = 0;
   in_Buffer >> l_iWarCount;
   for(UINT32 i = 0; i < l_iWarCount; ++i)
   {
      UINT32 l_iWarID = 0;
      in_Buffer >> l_iWarID;
      (*m_CurrentWars)[l_iWarID].Unserialize(in_Buffer);
   }

   in_Buffer >> m_vBombardedRegionsAndPoints;
   in_Buffer >> *m_ListOfUnitsInTraining;
   m_GameOptions.Unserialize(in_Buffer);
   return true;
}

SDK::GGameEventSPtr GSaveGame::New()
{
   return SDK::GGameEventSPtr(new GSaveGame);
}

bool GSaveGame::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_sName;
   return true;
}

bool GSaveGame::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_sName;
   return true;
}

SDK::GGameEventSPtr GSaveComplete::New()
{
   return SDK::GGameEventSPtr(new GSaveComplete);
}

bool GSaveComplete::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_sName << m_eResult;
   return true;
}

bool GSaveComplete::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_sName >> m_eResult;
   return true;
}

SDK::GGameEventSPtr GLoadGame::New()
{
   return SDK::GGameEventSPtr(new GLoadGame);
}

bool GLoadGame::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_sName;
   return true;
}

bool GLoadGame::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_sName;
   return true;
}

SDK::GGameEventSPtr GLoadComplete::New()
{
   return SDK::GGameEventSPtr(new GLoadComplete);
}

bool GLoadComplete::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_sName << m_eResult;
   return true;
}

bool GLoadComplete::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_sName >> m_eResult;
   return true;
}

GGetCountryRanks::GGetCountryRanks()
{
   m_iCountryId = 0;
   m_iPoliticRank = 0;
   m_iEconomicRank = 0;
}

GGetCountryRanks::~GGetCountryRanks()
{
}

SDK::GGameEventSPtr GGetCountryRanks::New()
{
   return SDK::GGameEventSPtr(new GGetCountryRanks);
}

bool GGetCountryRanks::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCountryId << m_iPoliticRank << m_iEconomicRank;
   return true;
}

bool GGetCountryRanks::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCountryId >> m_iPoliticRank >> m_iEconomicRank;
   return true;
}

INT16* GGetCountryRanks::CountryId()
{
   return &m_iCountryId;
}

void GGetCountryRanks::CountryId(INT16 in_iCountryId)
{
   m_iCountryId = in_iCountryId;
}

INT16* GGetCountryRanks::PoliticRank()
{
   return &m_iPoliticRank;
}

void GGetCountryRanks::PoliticRank(INT16 in_iPoliticRank)
{
   m_iPoliticRank = in_iPoliticRank;
}

INT16* GGetCountryRanks::EconomicRank()
{
   return &m_iEconomicRank;
}

void GGetCountryRanks::EconomicRank(INT16 in_iEconomicRank)
{
   m_iEconomicRank = in_iEconomicRank;
}

GGetCountriesRanks::GGetCountriesRanks()
{
}

GGetCountriesRanks::~GGetCountriesRanks()
{
}

SDK::GGameEventSPtr GGetCountriesRanks::New()
{
   return SDK::GGameEventSPtr(new GGetCountriesRanks);
}

bool GGetCountriesRanks::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_viCountryID << m_viPoliticRank << m_viMilitaryRank << m_viEconomicRank;
   return true;
}

bool GGetCountriesRanks::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_viCountryID >> m_viPoliticRank >> m_viMilitaryRank >> m_viEconomicRank;
   return true;
}

SDK::GGameEventSPtr GNewGame::New()
{
   return SDK::GGameEventSPtr(new GNewGame);
}

bool GNewGame::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_sDBFileName;
   m_GameOptions.Serialize(out_Buffer);
   return true;
}

bool GNewGame::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_sDBFileName;
   m_GameOptions.Unserialize(in_Buffer);
   return true;
}

SDK::GGameEventSPtr GNewComplete::New()
{
   return SDK::GGameEventSPtr(new GNewComplete);
}

bool GNewComplete::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_sDBFileName << m_eResult;
   return true;
}

bool GNewComplete::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_sDBFileName >> m_eResult;
   return true;
}
}
}
