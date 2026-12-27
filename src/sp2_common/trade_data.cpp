#include "golem_pch.hpp"

namespace SP2
{
GTradeTechnologie::GTradeTechnologie(EUnitCategory::Enum in_eType,
                                   EUnitDesignCharacteristics::Enum in_eName,
                                   INT8 in_iLevel)
{
   m_eTechType = in_eType;
   m_eTechName = in_eName;
   m_iTechLevel = in_iLevel;
}

GTradeTechnologie::~GTradeTechnologie()
{
}

bool GTradeTechnologie::operator==(const GTradeTechnologie& in_TradeTech) const
{
   return m_iTechLevel == in_TradeTech.m_iTechLevel && m_eTechName == in_TradeTech.m_eTechName;
}

bool GTradeTechnologie::operator<(const GTradeTechnologie& in_TradeTech) const
{
   if(m_eTechType < in_TradeTech.m_eTechType)
      return true;
   if(m_eTechType == in_TradeTech.m_eTechType)
   {
      if(m_eTechName < in_TradeTech.m_eTechName)
         return true;
   }
   return false;
}

bool GTradeTechnologie::operator>(const GTradeTechnologie& in_TradeTech) const
{
   if(m_eTechType > in_TradeTech.m_eTechType)
      return true;
   if(m_eTechType == in_TradeTech.m_eTechType)
   {
      if(m_eTechName > in_TradeTech.m_eTechName)
         return true;
   }
   return false;
}

UINT32 GTradeTechnologie::CurrentTechTypeStrId() const
{
   UINT32 l_iStrId = 0;
   if(m_eTechType != EUnitCategory::Undefined)
      l_iStrId = c_iUnitCategoryStringID[m_eTechType];
   return l_iStrId;
}

UINT32 GTradeTechnologie::CurrentTechNameStrId() const
{
   UINT32 l_iStrId = 0;
   if(m_eTechName != EUnitDesignCharacteristics::Undefined)
      l_iStrId = c_iUnitDesignCharacteristicsStringID[m_eTechName];
   return l_iStrId;
}

bool GTradeTechnologie::Serialize(GIBuffer& out_Buffer) const
{
   INT32 l_iType = (INT32)m_eTechType;
   INT32 l_iName = (INT32)m_eTechName;
   out_Buffer << l_iType << l_iName << m_iTechLevel;
   return true;
}

bool GTradeTechnologie::Unserialize(GOBuffer& in_Buffer)
{
   INT32 l_iType, l_iName;
   in_Buffer >> l_iType >> l_iName >> m_iTechLevel;
   m_eTechType = (EUnitCategory::Enum)l_iType;
   m_eTechName = (EUnitDesignCharacteristics::Enum)l_iName;
   return true;
}

GTradeDataForOneSide::GTradeDataForOneSide()
{
   m_iCountryId = TradeValues::c_iNoCountry;
   Reset();
}

GTradeDataForOneSide::~GTradeDataForOneSide()
{
}

void GTradeDataForOneSide::Reset()
{
   m_fMoney = 0;
   m_fTotalMoney = 0;
   m_RegionsValues.clear();
   m_TechnologiesValues.clear();
}

bool GTradeDataForOneSide::Serialize(GIBuffer& out_Buffer) const
{
   out_Buffer << m_iCountryId << m_fMoney << m_RegionsValues;
   out_Buffer << (UINT32)m_TechnologiesValues.size();
   for(GTechnologiesValues::const_iterator l_It = m_TechnologiesValues.begin();
       l_It != m_TechnologiesValues.end(); l_It++)
   {
      l_It->first.Serialize(out_Buffer);
      out_Buffer << l_It->second;
   }
   out_Buffer << m_fTotalMoney;
   return true;
}

bool GTradeDataForOneSide::Unserialize(GOBuffer& in_Buffer)
{
   m_TechnologiesValues.clear();
   in_Buffer >> m_iCountryId >> m_fMoney >> m_RegionsValues;
   UINT32 l_iSize;
   in_Buffer >> l_iSize;
   for(UINT32 i = 0; i < l_iSize; i++)
   {
      REAL64 l_fMoney = 0;
      GTradeTechnologie l_TradeTech;
      l_TradeTech.Unserialize(in_Buffer);
      in_Buffer >> l_fMoney;
      m_TechnologiesValues[l_TradeTech] = l_fMoney;
   }
   in_Buffer >> m_fTotalMoney;
   return true;
}

void GTradeDataForOneSide::Money(const REAL64& in_fMoney)
{
   RemoveValueFromTrade(m_fMoney);
   m_fMoney = in_fMoney;
   AddValueToTrade(in_fMoney);
}

void GTradeDataForOneSide::AddValueToTrade(const REAL64& in_fMoney)
{
   m_fTotalMoney += in_fMoney;
}

void GTradeDataForOneSide::RemoveValueFromTrade(const REAL64& in_fMoney)
{
   m_fTotalMoney -= in_fMoney;
}

REAL64 GTradeDataForOneSide::GetTotalValue() const
{
   return m_fTotalMoney;
}

REAL64 GTradeDataForOneSide::Calculate()
{
   m_fTotalMoney = 0.0;
   for(GRegionsValues::const_iterator l_It = m_RegionsValues.begin();
       l_It != m_RegionsValues.end(); ++l_It)
      m_fTotalMoney += l_It->second;

   for(GTechnologiesValues::const_iterator l_It = m_TechnologiesValues.begin();
       l_It != m_TechnologiesValues.end(); ++l_It)
      m_fTotalMoney += l_It->second;

   m_fTotalMoney += m_fMoney;
   return m_fTotalMoney;
}

bool GTradeDataForOneSide::IsRegionInTrade(INT32 in_iRegionId)
{
   return in_iRegionId > TradeValues::c_iNoRegion && m_RegionsValues.count(in_iRegionId) > 0;
}

void GTradeDataForOneSide::AddRegion(INT32 in_iRegionId, const REAL64& in_fMoney)
{
   m_RegionsValues[in_iRegionId] = in_fMoney;
   AddValueToTrade(in_fMoney);
}

void GTradeDataForOneSide::RemoveRegion(INT32 in_iRegionId)
{
   if(IsRegionInTrade(in_iRegionId))
   {
      RemoveValueFromTrade(m_RegionsValues[in_iRegionId]);
      m_RegionsValues.erase(in_iRegionId);
   }
}

void GTradeDataForOneSide::UpdateRegionValue(INT32 in_iRegionId, const REAL64& in_fMoney)
{
   if(IsRegionInTrade(in_iRegionId))
      m_RegionsValues[in_iRegionId] = in_fMoney;
}

REAL64 GTradeDataForOneSide::GetRegionValue(INT32 in_iRegionId)
{
   if(IsRegionInTrade(in_iRegionId))
      return m_RegionsValues[in_iRegionId];
   return 0.0;
}

bool GTradeDataForOneSide::IsTechnologieInTrade(const GTradeTechnologie& in_TradeTech)
{
   return m_TechnologiesValues.count(in_TradeTech) > 0;
}

void GTradeDataForOneSide::RemoveTechnologie(const GTradeTechnologie& in_TradeTech)
{
   if(IsTechnologieInTrade(in_TradeTech))
   {
      RemoveValueFromTrade(m_TechnologiesValues[in_TradeTech]);
      m_TechnologiesValues.erase(in_TradeTech);
   }
}

void GTradeDataForOneSide::AddTechnologie(const GTradeTechnologie& in_TradeTech, const REAL64& in_fMoney)
{
   RemoveTechnologie(in_TradeTech);
   m_TechnologiesValues[in_TradeTech] = in_fMoney;
   AddValueToTrade(in_fMoney);
}

void GTradeDataForOneSide::UpdateTechnologieValue(const GTradeTechnologie& in_TradeTech, const REAL64& in_fMoney)
{
   AddTechnologie(in_TradeTech, in_fMoney);
}

REAL64 GTradeDataForOneSide::GetTechnologieValue(const GTradeTechnologie& in_TradeTech)
{
   if(IsTechnologieInTrade(in_TradeTech))
      return m_TechnologiesValues[in_TradeTech];
   return 0.0;
}

GTradeData::GTradeData()
{
   Init();
}

GTradeData::~GTradeData()
{
}

void GTradeData::Init()
{
   m_SideA.Reset();
   m_SideB.Reset();
   m_eTradeStatus = ETradeStatus::None;
}

GTradeDataForOneSide& GTradeData::GetTradeDataFromSide(bool in_bFromSideA)
{
   if(in_bFromSideA)
      return GetSideA();
   return GetSideB();
}

ETradeStatus::Enum GTradeData::Status() const
{
   return m_eTradeStatus;
}

void GTradeData::Status(ETradeStatus::Enum in_eStatus)
{
   m_eTradeStatus = in_eStatus;
}

REAL64 GTradeData::GetTradeEvalPercentage(bool in_bFromSideA) const
{
   REAL64 l_fSideA = m_SideA.GetTotalValue();
   REAL64 l_fSideB = m_SideB.GetTotalValue();
   REAL64 l_fTotal = l_fSideA + l_fSideB;
   REAL64 l_fPercentage = 0.5f;
   if(l_fTotal > 0)
   {
      if(in_bFromSideA)
         l_fPercentage = l_fSideB / l_fTotal;
      else
         l_fPercentage = l_fSideA / l_fTotal;
   }
   return l_fPercentage;
}

ETradeEvaluationResults::Enum GTradeData::EvaluateTrade(bool in_bFromSideA) const
{
   REAL64 l_fPercentage = GetTradeEvalPercentage(in_bFromSideA);
   if(l_fPercentage < 0.25f)
      return ETradeEvaluationResults::VeryUnfair;
   if(l_fPercentage < 0.4f)
      return ETradeEvaluationResults::Unfair;
   if(l_fPercentage <= 0.6f)
      return ETradeEvaluationResults::Fair;
   if(l_fPercentage <= 0.75f)
      return ETradeEvaluationResults::MoreThanFair;
   return ETradeEvaluationResults::WayBetterThanFair;
}

bool GTradeData::Serialize(GIBuffer& out_Buffer) const
{
   m_SideA.Serialize(out_Buffer);
   m_SideB.Serialize(out_Buffer);
   out_Buffer << (INT32)m_eTradeStatus;
   return true;
}

bool GTradeData::Unserialize(GOBuffer& in_Buffer)
{
   m_SideA.Unserialize(in_Buffer);
   m_SideB.Unserialize(in_Buffer);
   INT32 l_iStatus;
   in_Buffer >> l_iStatus;
   m_eTradeStatus = (ETradeStatus::Enum)l_iStatus;
   return true;
}
}
