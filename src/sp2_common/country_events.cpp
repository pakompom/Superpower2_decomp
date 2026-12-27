#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
SDK::GGameEventSPtr GRequestGameEvent::New()
{
   return SDK::GGameEventSPtr(new GRequestGameEvent);
}

bool GRequestGameEvent::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iRequestID;
   return true;
}

bool GRequestGameEvent::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iRequestID;
   return true;
}

SDK::GGameEventSPtr GAnswerAckGameEvent::New()
{
   return SDK::GGameEventSPtr(new GAnswerAckGameEvent);
}

SDK::GGameEventSPtr GRequestAckGameEvent::New()
{
   return SDK::GGameEventSPtr(new GRequestAckGameEvent);
}

GSynchronizeCountryData::GSynchronizeCountryData()
   : m_pCountryData(NULL), m_bMustFreeCountryData(false)
{
}

GSynchronizeCountryData::~GSynchronizeCountryData()
{
   if(m_bMustFreeCountryData)
      SAFE_DELETE(m_pCountryData);
}

SDK::GGameEventSPtr GSynchronizeCountryData::New()
{
   return SDK::GGameEventSPtr(new GSynchronizeCountryData);
}

bool GSynchronizeCountryData::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   return m_pCountryData->Serialize(out_Buffer);
}

bool GSynchronizeCountryData::Unserialize(GOBuffer& in_Buffer)
{
   if(!m_pCountryData)
   {
      m_bMustFreeCountryData = true;
      m_pCountryData = GDCLInterface::Instance->CreateCountryData();
   }

   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
   {
      SAFE_DELETE(m_pCountryData);
      m_bMustFreeCountryData = false;
      return false;
   }

   return m_pCountryData->Unserialize(in_Buffer);
}

GCountryDataItf* GSynchronizeCountryData::CountryData()
{
   return m_pCountryData;
}

void GSynchronizeCountryData::CountryData(GCountryDataItf* in_pCountryData)
{
   m_pCountryData = in_pCountryData;
   m_bMustFreeCountryData = false;
}

SDK::GGameEventSPtr GRequestCountryStaticData::New()
{
   return SDK::GGameEventSPtr(new GRequestCountryStaticData);
}

SDK::GGameEventSPtr GErrorCountryStaticData::New()
{
   return SDK::GGameEventSPtr(new GErrorCountryStaticData);
}

SDK::GGameEventSPtr GReceiveCountryStaticData::New()
{
   return SDK::GGameEventSPtr(new GReceiveCountryStaticData);
}

bool GReceiveCountryStaticData::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_vStringTableIdsReligions
              << m_vStringTableIdsResources
              << m_vStringTableIdsLanguages
              << m_vStringTableIdsPoliticalParties
              << m_vStringTableIdsGvtType
              << m_vStringTableIdsStatus
              << m_vStringTableIdsObjectiveResults;
   return true;
}

bool GReceiveCountryStaticData::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_vStringTableIdsReligions
             >> m_vStringTableIdsResources
             >> m_vStringTableIdsLanguages
             >> m_vStringTableIdsPoliticalParties
             >> m_vStringTableIdsGvtType
             >> m_vStringTableIdsStatus
             >> m_vStringTableIdsObjectiveResults;
   return true;
}

SDK::GGameEventSPtr GRequestCountryList::New()
{
   return SDK::GGameEventSPtr(new GRequestCountryList);
}

SDK::GGameEventSPtr GReceiveCountryList::New()
{
   return SDK::GGameEventSPtr(new GReceiveCountryList);
}

bool GReceiveCountryList::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << (UINT32)m_vCountries.size();
   for(UINT32 i = 0; i < m_vCountries.size(); ++i)
   {
      out_Buffer << m_vCountries[i].Id() << m_vCountries[i].Name()
                 << GString(m_vCountries[i].Code()) << GString(m_vCountries[i].Flag());
   }
   return true;
}

bool GReceiveCountryList::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   UINT32 l_iCount;
   in_Buffer >> l_iCount;
   m_vCountries.resize(l_iCount);
   for(UINT32 i = 0; i < l_iCount; ++i)
   {
      INT16 l_iCountryID;
      GString l_sName;
      GString l_sCode;
      GString l_sFlag;
      in_Buffer >> l_iCountryID >> l_sName >> l_sCode >> l_sFlag;
      m_vCountries[i].Id(l_iCountryID);
      m_vCountries[i].Name(l_sName);
      m_vCountries[i].Code(l_sCode);
      m_vCountries[i].Flag(l_sFlag);
   }
   return true;
}

SDK::GGameEventSPtr GUpdateData::New()
{
   return SDK::GGameEventSPtr(new GUpdateData);
}

bool GUpdateData::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_vRegionMilitaryChanges;
   out_Buffer << m_vRegionPoliticalChanges;
   out_Buffer << m_vCityChanges;
   out_Buffer << m_vCapitalChanges;
   out_Buffer << m_vAnnexChanges;
   out_Buffer << m_vAnnexRemoved;
   out_Buffer << m_vWarList;
   out_Buffer << m_vPeaceList;
   out_Buffer << m_WarsToRemove;

   out_Buffer << (UINT32)m_vWarChanges.size();
   for(UINT32 i = 0; i < m_vWarChanges.size(); ++i)
      m_vWarChanges[i].Serialize(out_Buffer);
   return true;
}

bool GUpdateData::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_vRegionMilitaryChanges;
   in_Buffer >> m_vRegionPoliticalChanges;
   in_Buffer >> m_vCityChanges;
   in_Buffer >> m_vCapitalChanges;
   in_Buffer >> m_vAnnexChanges;
   in_Buffer >> m_vAnnexRemoved;
   in_Buffer >> m_vWarList;
   in_Buffer >> m_vPeaceList;
   in_Buffer >> m_WarsToRemove;

   UINT32 l_iCount = 0;
   in_Buffer >> l_iCount;
   for(UINT32 i = 0; i < l_iCount; ++i)
   {
      GWar l_War;
      l_War.Unserialize(in_Buffer);
      m_vWarChanges.push_back(l_War);
   }
   return true;
}

SDK::GGameEventSPtr GEventCountryInfo::New()
{
   return SDK::GGameEventSPtr(new GEventCountryInfo);
}

bool GEventCountryInfo::Serialize(GIBuffer& out_Buffer) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_iCountryID << m_fArableLand << m_fForestLand << m_fParksLand << m_fUnusableLand
              << m_iPop15 << m_iPop1565 << m_iPop65 << m_fLandArea << m_fWaterArea << m_fTotalArea
              << m_fHumanDev << m_fHumanDevAverage << m_iClimateStid
              << m_fBirthRate << m_fDeathRate << m_fInfrastructure << m_fTelecommunications;
   return true;
}

bool GEventCountryInfo::Unserialize(GOBuffer& in_Buffer)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_iCountryID >> m_fArableLand >> m_fForestLand >> m_fParksLand >> m_fUnusableLand
             >> m_iPop15 >> m_iPop1565 >> m_iPop65 >> m_fLandArea >> m_fWaterArea >> m_fTotalArea
             >> m_fHumanDev >> m_fHumanDevAverage >> m_iClimateStid
             >> m_fBirthRate >> m_fDeathRate >> m_fInfrastructure >> m_fTelecommunications;
   return true;
}

GConstitutionalFormUpdate::GConstitutionalFormUpdate()
{
}

GConstitutionalFormUpdate::~GConstitutionalFormUpdate()
{
}

SDK::GGameEventSPtr GConstitutionalFormUpdate::New()
{
   return SDK::GGameEventSPtr(new GConstitutionalFormUpdate);
}

bool GConstitutionalFormUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!GRequestAckGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << GetData;
   if(!GetData)
      out_Buffer << CapitalId << GvtType << MartialLaw << CountryId;
   else
      out_Buffer << CountryId << NextElection << CapitalId << GvtType << MartialLaw;
   return true;
}

bool GConstitutionalFormUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!GRequestAckGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> GetData;
   if(!GetData)
      in_Buffer >> CapitalId >> GvtType >> MartialLaw >> CountryId;
   else
      in_Buffer >> CountryId >> NextElection >> CapitalId >> GvtType >> MartialLaw;
   return true;
}

GResourcesUpdate::GResourcesUpdate()
{
}

GResourcesUpdate::~GResourcesUpdate()
{
}

SDK::GGameEventSPtr GResourcesUpdate::New()
{
   return SDK::GGameEventSPtr(new GResourcesUpdate);
}

bool GResourcesUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!GRequestAckGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_bGetData << m_iCountryID << m_iNbResources << m_fGeneralTaxMod;
   if(m_bGetData)
   {
      for(INT32 i = 0; i < m_iNbResources; ++i)
      {
         out_Buffer << i << m_fDemand[i] << m_fProduction[i] << m_fImport[i] << m_fExport[i]
                    << m_fImportDesired[i];
         out_Buffer << m_fExportDesired[i] << m_fGdp[i] << m_fTaxes[i]
                    << m_bGvtCtrl[i] << m_bLegal[i];
         out_Buffer << m_fMarketAvailability[i] << m_fMarketShare[i] << m_bMeetConsumption[i];
      }
   }
   else
   {
      for(INT32 i = 0; i < m_iNbResources; ++i)
      {
         out_Buffer << m_iID[i] << m_fImportDesired[i] << m_fExportDesired[i] << m_fTaxes[i]
                    << m_bGvtCtrl[i] << m_bLegal[i] << m_bMeetConsumption[i];
      }
   }
   return true;
}

bool GResourcesUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!GRequestAckGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_bGetData >> m_iCountryID >> m_iNbResources >> m_fGeneralTaxMod;
   if(m_bGetData)
   {
      for(INT32 i = 0; i < m_iNbResources; ++i)
      {
         in_Buffer >> m_iID[i] >> m_fDemand[i] >> m_fProduction[i] >> m_fImport[i] >> m_fExport[i]
                   >> m_fImportDesired[i];
         in_Buffer >> m_fExportDesired[i] >> m_fGdp[i] >> m_fTaxes[i]
                   >> m_bGvtCtrl[i] >> m_bLegal[i];
         in_Buffer >> m_fMarketAvailability[i] >> m_fMarketShare[i] >> m_bMeetConsumption[i];
      }
   }
   else
   {
      for(INT32 i = 0; i < m_iNbResources; ++i)
      {
         in_Buffer >> m_iID[i] >> m_fImportDesired[i] >> m_fExportDesired[i] >> m_fTaxes[i]
                   >> m_bGvtCtrl[i] >> m_bLegal[i] >> m_bMeetConsumption[i];
      }
   }
   return true;
}

GInternalLawsUpdate::GInternalLawsUpdate()
{
}

GInternalLawsUpdate::~GInternalLawsUpdate()
{
}

SDK::GGameEventSPtr GInternalLawsUpdate::New()
{
   return SDK::GGameEventSPtr(new GInternalLawsUpdate);
}

bool GInternalLawsUpdate::Serialize(GIBuffer& io_Obj) const
{
   if(!GRequestAckGameEvent::Serialize(io_Obj))
      return false;

   io_Obj << m_bGetData;
   if(m_bGetData)
   {
      if(m_iTarget == SDK::Event::ESpecialTargets::Server)
      {
         io_Obj << m_iCountryId;
      }
      else
      {
         io_Obj << (UINT32)m_viType.size() << (UINT32)m_viStatus.size()
                << (UINT32)m_viId.size() << (UINT32)m_vfPerc.size()
                << (UINT32)m_viGvtType.size()
                << m_iCountryId << m_fEmigrationLevel << m_fImmigrationLevel
                << m_bEmigrationClosed << m_bImmigrationClosed << m_iGvtType;
         for(UINT32 i = 0; i < m_viType.size(); ++i)
            io_Obj << m_viType[i];
         for(UINT32 i = 0; i < m_viStatus.size(); ++i)
            io_Obj << m_viStatus[i];
         for(UINT32 i = 0; i < m_viId.size(); ++i)
            io_Obj << m_viId[i];
         for(UINT32 i = 0; i < m_vfPerc.size(); ++i)
            io_Obj << m_vfPerc[i];
         for(UINT32 i = 0; i < m_viGvtType.size(); ++i)
            io_Obj << m_viGvtType[i];
         for(UINT32 i = 0; i < EInternalLaws::ItemCount; ++i)
            io_Obj << m_vbLaws[i];
      }
   }
   else if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      io_Obj << (UINT32)m_viType.size() << (UINT32)m_viStatus.size() << (UINT32)m_viId.size()
             << m_iCountryId << m_bEmigrationClosed << m_bImmigrationClosed;
      for(UINT32 i = 0; i < m_viType.size(); ++i)
         io_Obj << m_viType[i];
      for(UINT32 i = 0; i < m_viStatus.size(); ++i)
         io_Obj << m_viStatus[i];
      for(UINT32 i = 0; i < m_viId.size(); ++i)
         io_Obj << m_viId[i];
      for(UINT32 i = 0; i < EInternalLaws::ItemCount; ++i)
         io_Obj << m_vbLaws[i];
   }
   return true;
}

bool GInternalLawsUpdate::Unserialize(GOBuffer& io_Obj)
{
   if(!GRequestAckGameEvent::Unserialize(io_Obj))
      return false;

   UINT32 l_iTypeSize = 0;
   UINT32 l_iStatusSize = 0;
   UINT32 l_iIdSize = 0;
   UINT32 l_iPercSize = 0;
   UINT32 l_iGvtTypeSize = 0;

   io_Obj >> m_bGetData;
   if(!m_bGetData)
   {
      if(m_iTarget == SDK::Event::ESpecialTargets::Server)
      {
         io_Obj >> l_iTypeSize >> l_iStatusSize >> l_iIdSize >> m_iCountryId
                >> m_bEmigrationClosed >> m_bImmigrationClosed;
         INT32 l_iTemp;
         bool l_bTemp;
         for(UINT32 i = 0; i < l_iTypeSize; ++i)
         {
            io_Obj >> l_iTemp;
            m_viType.push_back(l_iTemp);
         }
         for(UINT32 i = 0; i < l_iTypeSize; ++i)
         {
            io_Obj >> l_iTemp;
            m_viStatus.push_back(l_iTemp);
         }
         for(UINT32 i = 0; i < l_iTypeSize; ++i)
         {
            io_Obj >> l_iTemp;
            m_viId.push_back(l_iTemp);
         }
         for(UINT32 i = 0; i < EInternalLaws::ItemCount; ++i)
         {
            io_Obj >> l_bTemp;
            m_vbLaws[i] = l_bTemp;
         }
      }
   }
   else
   {
      if(m_iTarget == SDK::Event::ESpecialTargets::Server)
      {
         io_Obj >> m_iCountryId;
      }
      else
      {
         bool l_bTemp;
         io_Obj >> l_iTypeSize >> l_iStatusSize >> l_iIdSize >> l_iPercSize >> l_iGvtTypeSize
                >> m_iCountryId >> m_fEmigrationLevel >> m_fImmigrationLevel
                >> m_bEmigrationClosed >> m_bImmigrationClosed >> m_iGvtType;
         INT32 l_iTemp;
         for(UINT32 i = 0; i < l_iTypeSize; ++i)
         {
            io_Obj >> l_iTemp;
            m_viType.push_back(l_iTemp);
         }
         for(UINT32 i = 0; i < l_iTypeSize; ++i)
         {
            io_Obj >> l_iTemp;
            m_viStatus.push_back(l_iTemp);
         }
         for(UINT32 i = 0; i < l_iTypeSize; ++i)
         {
            io_Obj >> l_iTemp;
            m_viId.push_back(l_iTemp);
         }
         for(UINT32 i = 0; i < l_iTypeSize; ++i)
         {
            REAL32 l_fTemp;
            io_Obj >> l_fTemp;
            m_vfPerc.push_back(l_fTemp);
         }
         for(UINT32 i = 0; i < l_iGvtTypeSize; ++i)
         {
            UINT8 l_iTemp2;
            io_Obj >> l_iTemp2;
            m_viGvtType.push_back(l_iTemp2);
         }
         for(UINT32 i = 0; i < EInternalLaws::ItemCount; ++i)
         {
            io_Obj >> l_bTemp;
            m_vbLaws[i] = l_bTemp;
         }
      }
   }
   return true;
}

GEconomicHealthUpdate::GEconomicHealthUpdate()
{
}

GEconomicHealthUpdate::~GEconomicHealthUpdate()
{
}

SDK::GGameEventSPtr GEconomicHealthUpdate::New()
{
   return SDK::GGameEventSPtr(new GEconomicHealthUpdate);
}

bool GEconomicHealthUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!GRequestAckGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_bGetData << m_iCountryId;
   if(!m_bGetData)
   {
      if(m_iTarget == SDK::Event::ESpecialTargets::Server)
      {
         out_Buffer << m_fInterestLevel << m_fIncomeTax;
      }
   }
   else if(m_iTarget != SDK::Event::ESpecialTargets::Server)
   {
      out_Buffer << m_fIncomeTax << m_fInterestLevel << m_fUnemploymentRate
                 << m_fPovertyRate << m_fGdp;
      out_Buffer << m_iPopulation << m_fInflation << m_fInflationVar;
   }

   return true;
}

bool GEconomicHealthUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!GRequestAckGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_bGetData >> m_iCountryId;
   if(!m_bGetData)
   {
      if(m_iTarget == SDK::Event::ESpecialTargets::Server)
      {
         in_Buffer >> m_fInterestLevel >> m_fIncomeTax;
      }
   }
   else if(m_iTarget != SDK::Event::ESpecialTargets::Server)
   {
      in_Buffer >> m_fIncomeTax >> m_fInterestLevel >> m_fUnemploymentRate
                >> m_fPovertyRate >> m_fGdp;
      in_Buffer >> m_iPopulation >> m_fInflation >> m_fInflationVar;
   }

   return true;
}

GBudgetUpdate::GBudgetUpdate()
{
}

GBudgetUpdate::~GBudgetUpdate()
{
}

SDK::GGameEventSPtr GBudgetUpdate::New()
{
   return SDK::GGameEventSPtr(new GBudgetUpdate);
}

bool GBudgetUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!GRequestAckGameEvent::Serialize(out_Buffer))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      out_Buffer << CountryId;
      out_Buffer << BudgetExpenseInfrastructure;
      out_Buffer << BudgetExpensePropaganda;
      out_Buffer << BudgetExpenseEnvironment;
      out_Buffer << BudgetExpenseHealthcare;
      out_Buffer << BudgetExpenseEducation;
      out_Buffer << BudgetExpenseTelecom;
      out_Buffer << BudgetExpenseGovernment;
      out_Buffer << BudgetExpenseImf;
      out_Buffer << BudgetExpenseResearch;
      out_Buffer << BudgetExpenseTourism;
   }

   return true;
}

bool GBudgetUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!GRequestAckGameEvent::Unserialize(in_Buffer))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      in_Buffer >> CountryId;
      in_Buffer >> BudgetExpenseInfrastructure;
      in_Buffer >> BudgetExpensePropaganda;
      in_Buffer >> BudgetExpenseEnvironment;
      in_Buffer >> BudgetExpenseHealthcare;
      in_Buffer >> BudgetExpenseEducation;
      in_Buffer >> BudgetExpenseTelecom;
      in_Buffer >> BudgetExpenseGovernment;
      in_Buffer >> BudgetExpenseImf;
      in_Buffer >> BudgetExpenseResearch;
      in_Buffer >> BudgetExpenseTourism;
   }

   return true;
}

GUnitResearchUpdate::GUnitResearchUpdate()
{
   SetData = false;
}

GUnitResearchUpdate::~GUnitResearchUpdate()
{
}

SDK::GGameEventSPtr GUnitResearchUpdate::New()
{
   return SDK::GGameEventSPtr(new GUnitResearchUpdate);
}

bool GUnitResearchUpdate::Serialize(GIBuffer& out_Buffer) const
{
   if(!GRequestAckGameEvent::Serialize(out_Buffer))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      out_Buffer << m_iCountryId;
      out_Buffer << SetData;
      if(SetData)
      {
         out_Buffer << m_fBudgetGround << m_fBudgetNaval << m_fBudgetNuclear << m_fBudgetAir;
         out_Buffer.push(reinterpret_cast<const INT8*>(m_fBudget), sizeof(m_fBudget));
      }
   }
   else
   {
      out_Buffer << m_fBudgetGround << m_fBudgetNaval << m_fBudgetNuclear << m_fBudgetAir;
      out_Buffer.push(reinterpret_cast<const INT8*>(m_fBudget), sizeof(m_fBudget));
      out_Buffer.push(reinterpret_cast<const INT8*>(m_fMaxValues), sizeof(m_fMaxValues));
   }

   return true;
}

bool GUnitResearchUpdate::Unserialize(GOBuffer& in_Buffer)
{
   if(!GRequestAckGameEvent::Unserialize(in_Buffer))
      return false;

   if(m_iTarget == SDK::Event::ESpecialTargets::Server)
   {
      in_Buffer >> m_iCountryId;
      in_Buffer >> SetData;
      if(SetData)
      {
         in_Buffer >> m_fBudgetGround >> m_fBudgetNaval >> m_fBudgetNuclear >> m_fBudgetAir;
         in_Buffer.pop(reinterpret_cast<INT8*>(m_fBudget), sizeof(m_fBudget));
      }
   }
   else
   {
      in_Buffer >> m_fBudgetGround >> m_fBudgetNaval >> m_fBudgetNuclear >> m_fBudgetAir;
      in_Buffer.pop(reinterpret_cast<INT8*>(m_fBudget), sizeof(m_fBudget));
      in_Buffer.pop(reinterpret_cast<INT8*>(m_fMaxValues), sizeof(m_fMaxValues));
   }

   return true;
}

SDK::GGameEventSPtr GUpdateAdvisorSettings::New()
{
   return SDK::GGameEventSPtr(new GUpdateAdvisorSettings);
}

bool GUpdateAdvisorSettings::Serialize(GIBuffer& out_Buffer) const
{
   if(!GRequestAckGameEvent::Serialize(out_Buffer))
      return false;

   out_Buffer << m_eEconAdvisorStatus << m_ePoliAdvisorStatus << m_eMiliAdvisorStatus;
   return true;
}

bool GUpdateAdvisorSettings::Unserialize(GOBuffer& in_Buffer)
{
   if(!GRequestAckGameEvent::Unserialize(in_Buffer))
      return false;

   in_Buffer >> m_eEconAdvisorStatus >> m_ePoliAdvisorStatus >> m_eMiliAdvisorStatus;
   return true;
}

GGetCountryParties::GGetCountryParties()
{
   m_iCountryId = 0;
   m_vPartyList.clear();
}

GGetCountryParties::~GGetCountryParties()
{
}

SDK::GGameEventSPtr GGetCountryParties::New()
{
   return SDK::GGameEventSPtr(new GGetCountryParties);
}

bool GGetCountryParties::Serialize(GIBuffer& io_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(io_Obj))
      return false;

   io_Obj << m_iCountryId;
   io_Obj << (UINT32)m_vPartyList.size();
   for(UINT32 i = 0; i < m_vPartyList.size(); ++i)
      m_vPartyList[i].Serialize(io_Obj);
   return true;
}

bool GGetCountryParties::Unserialize(GOBuffer& io_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(io_Obj))
      return false;

   UINT32 l_iSize;
   io_Obj >> m_iCountryId;
   io_Obj >> l_iSize;
   m_vPartyList.resize(l_iSize);
   for(UINT32 i = 0; i < l_iSize; ++i)
      m_vPartyList[i].Unserialize(io_Obj);
   return true;
}
}
}
