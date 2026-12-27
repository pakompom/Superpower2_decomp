#include "golem_pch.hpp"

namespace SP2
{
News::GInfo::GInfo()
{
    m_iCountryA = 0;
    m_iCountryB = 0;
    m_fGameTime = g_Joshua.GameTime();
    m_eCategory = ECategory::Undefined;
    m_eType = EType::Undefined;
    m_iPriority = 0;
}

News::GInfo::~GInfo()
{
}

bool News::GInfo::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_iCountryA << m_iCountryB << m_fGameTime
               << m_eCategory << m_eType << m_iPriority;
    out_Buffer << m_vNumbers << m_vStrings;
    return true;
}

bool News::GInfo::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_iCountryA >> m_iCountryB >> m_fGameTime
              >> m_eCategory >> m_eType >> m_iPriority;
    in_Buffer >> m_vNumbers >> m_vStrings;
    return true;
}

GString News::GInfo::ToString() const
{
    GString l_sSentence = GDALInterface::Instance->GetString(
        GDALInterface::Instance->FindNewsStringID(m_eType));
    if(m_eType == EType::DisbandUnits ||
       m_eType == EType::StartProductionUnits ||
       m_eType == EType::CancelProductionUnits ||
       m_eType == EType::BoughtUnits ||
       m_eType == EType::OrderedUnits)
    {
        SDK::Combat::Design::GUnit* l_pDesign = g_Joshua.UnitManager().UnitDesign(m_vStrings[0]);
        if(!l_pDesign)
            return L"";

        GString l_sFirstChange = l_sSentence.ReplaceNextPattern(GString(m_vNumbers[0]), NUMBER_PATTERN);
        l_sSentence = l_sFirstChange.ReplaceNextPattern(l_pDesign->Name(), UNIT_PATTERN);
    }
    else
    {
        switch(m_eType)
        {
        case EType::LongTermTreatySigned:
        {
            if(m_vStrings.size() < 1)
                return L"";
            const INT32 l_iStringID = m_vStrings[0];
            if(l_iStringID)
                l_sSentence = l_sSentence.ReplaceNextPattern(GDALInterface::Instance->GetString(l_iStringID), STRING_PATTERN);
            break;
        }

        case EType::PublicControlRes:
        case EType::PrivateControlRes:
        case EType::RaiseTaxRes:
        case EType::LowerTaxRes:
        case EType::REResourceDiscoveryOre:
        case EType::TakenMilitaryControl:
        case EType::AnnexedRegions:
        case EType::IllegalizedRes:
        case EType::LegalizedRes:
        case EType::SignedTreatySingle:
        case EType::SignedTreatyTwo:
        case EType::ProposedTreaty:
        case EType::BattleOver:
        case EType::LegalizedLaw:
        case EType::IllegalizedLaw:
        case EType::Elections:
            if(m_vStrings.size() < 1)
                return L"";
            l_sSentence = l_sSentence.ReplaceNextPattern(GDALInterface::Instance->GetString(m_vStrings[0]), STRING_PATTERN);
            break;

        case EType::ChangedGovernmentType:
        case EType::MoveCapital:
        {
            if(m_vStrings.size() < 2)
                return L"";
            GString l_sSecondString = GDALInterface::Instance->GetString(m_vStrings[1]);
            if(l_sSecondString.empty())
            {
                l_sSentence = L"";
            }
            else
            {
                l_sSentence = l_sSentence.ReplaceNextPattern(GDALInterface::Instance->GetString(m_vStrings[0]), STRING_PATTERN);
                l_sSentence = l_sSentence.ReplaceNextPattern(GDALInterface::Instance->GetString(m_vStrings[1]), STRING_PATTERN);
            }
            break;
        }

        case EType::ChangeSuffrage:
        case EType::REAvalanche:
            if(m_vNumbers.size() < 2)
                return L"";
            l_sSentence = l_sSentence.ReplaceNextPattern(GString(m_vNumbers[0]), NUMBER_PATTERN);
            l_sSentence = l_sSentence.ReplaceNextPattern(GString(m_vNumbers[1]), NUMBER_PATTERN);
            break;

        case EType::REEarthquake:
        case EType::REFlood:
        case EType::REHeatwave:
        case EType::REHurricane:
        case EType::RELandslide:
        case EType::REStorm:
        case EType::RETidalwave:
        case EType::RETornado:
        case EType::RETsunami:
        case EType::RETyphoon:
        case EType::REVolcanicEruption:
        case EType::REEpidemic:
        case EType::REFamine:
        case EType::REChemicalSpill:
            if(m_vNumbers.size() < 1)
                return L"";
            l_sSentence = l_sSentence.ReplaceNextPattern(GString(m_vNumbers[0]), NUMBER_PATTERN);
            break;

        case EType::NuclearAttacks:
            if(m_vNumbers.size() < 1)
                return L"";
            l_sSentence = l_sSentence.ReplaceNextPattern(GString(m_vNumbers[0]), NUMBER_PATTERN);
            l_sSentence = l_sSentence.ReplaceNextPattern(GDALInterface::Instance->GetString(m_vStrings[0]), STRING_PATTERN);
            break;

        case EType::ChangeStatusLanguage:
        case EType::ChangeStatusReligion:
        case EType::ChangeStatusPoliticalParties:
            if(m_vStrings.size() < 3)
                return L"";
            l_sSentence = l_sSentence.ReplaceNextPattern(GDALInterface::Instance->GetString(m_vStrings[0]), STRING_PATTERN);
            l_sSentence = l_sSentence.ReplaceNextPattern(GDALInterface::Instance->GetString(m_vStrings[1]), STRING_PATTERN);
            l_sSentence = l_sSentence.ReplaceNextPattern(GDALInterface::Instance->GetString(m_vStrings[2]), STRING_PATTERN);
            break;
        }
    }

    if(l_sSentence.length() == 0)
        return GString(L"");
    else
        return l_sSentence;
}
}
