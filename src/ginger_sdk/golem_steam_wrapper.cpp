#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_steam_wrapper.h"

namespace
{
   Achievement_t g_Achievements[NB_ACHIEVEMENTS] =
   {
      _ACH_ID(ACHIEVEMENT_1, "ACHIEVEMENT_1"),
      _ACH_ID(ACHIEVEMENT_2, "ACHIEVEMENT_2"),
      _ACH_ID(ACHIEVEMENT_3, "ACHIEVEMENT_3"),
      _ACH_ID(ACHIEVEMENT_4, "ACHIEVEMENT_4"),
      _ACH_ID(ACHIEVEMENT_5, "ACHIEVEMENT_5"),
      _ACH_ID(ACHIEVEMENT_6, "ACHIEVEMENT_6"),
      _ACH_ID(ACHIEVEMENT_7, "ACHIEVEMENT_7"),
      _ACH_ID(ACHIEVEMENT_8, "ACHIEVEMENT_8"),
      _ACH_ID(ACHIEVEMENT_9, "ACHIEVEMENT_9"),
      _ACH_ID(ACHIEVEMENT_10, "ACHIEVEMENT_10"),
      _ACH_ID(ACHIEVEMENT_11, "ACHIEVEMENT_11"),
      _ACH_ID(ACHIEVEMENT_12, "ACHIEVEMENT_12"),
      _ACH_ID(ACHIEVEMENT_13, "ACHIEVEMENT_13"),
      _ACH_ID(ACHIEVEMENT_14, "ACHIEVEMENT_14")
   };
   CSteamAchievements* g_pSteamAchievements = NULL;
}

CSteamAchievements::CSteamAchievements(Achievement_t* in_pAchievements, int in_iNbAchievements)
   : m_iAppID(0), m_bInitialized(false),
     m_CallbackUserStatsReceived(this, &CSteamAchievements::OnUserStatsReceived),
     m_CallbackUserStatsStored(this, &CSteamAchievements::OnUserStatsStored),
     m_CallbackAchievementStored(this, &CSteamAchievements::OnAchievementStored)
{
   m_iAppID = SteamUtils()->GetAppID();
   m_pAchievements = in_pAchievements;
   m_iNumAchievements = in_iNbAchievements;
   RequestStats();
}

bool CSteamAchievements::RequestStats()
{
   if(!SteamUserStats() || !SteamUser() || !SteamUser()->BLoggedOn())
      return false;
   return SteamUserStats()->RequestCurrentStats();
}

bool CSteamAchievements::SetAchievement(const GSString& in_sID)
{
   if(!m_bInitialized)
      return false;
   SteamUserStats()->SetAchievement(in_sID.c_str());
   return SteamUserStats()->StoreStats();
}

void CSteamAchievements::OnUserStatsReceived(UserStatsReceived_t* in_pStats)
{
   if(m_iAppID != in_pStats->m_nGameID || in_pStats->m_eResult != k_EResultOK)
      return;

   m_bInitialized = true;
   for(int i = 0; i < m_iNumAchievements; ++i)
   {
      Achievement_t& l_Achievement = m_pAchievements[i];
      SteamUserStats()->GetAchievement(l_Achievement.m_pchAchievementID.c_str(), &l_Achievement.m_bAchieved);
      l_Achievement.m_rgchName = SteamUserStats()->GetAchievementDisplayAttribute(l_Achievement.m_pchAchievementID.c_str(), "name");
      l_Achievement.m_rgchDescription = SteamUserStats()->GetAchievementDisplayAttribute(l_Achievement.m_pchAchievementID.c_str(), "desc");
   }
}

void CSteamAchievements::OnUserStatsStored(UserStatsStored_t*)
{
}

void CSteamAchievements::OnAchievementStored(UserAchievementStored_t*)
{
}

GSteamWrapper::GSteamWrapper()
{
   mLanguage = "english";
   mInitiated = false;
   mSteamPresent = false;
}

GSteamWrapper::~GSteamWrapper()
{
}

void GSteamWrapper::Init()
{
   if(SteamAPI_Init())
   {
      GSString l_sLanguage(SteamApps()->GetCurrentGameLanguage());
      if(l_sLanguage == "german" || l_sLanguage == "french" || l_sLanguage == "italian" ||
         l_sLanguage == "russian" || l_sLanguage == "spanish")
         mLanguage = l_sLanguage;

      g_pSteamAchievements = new CSteamAchievements(g_Achievements, NB_ACHIEVEMENTS);
      mSteamPresent = true;
   }
   mInitiated = true;
}

void GSteamWrapper::Shutdown()
{
   if(mInitiated)
   {
      SteamAPI_Shutdown();
      delete g_pSteamAchievements;
      mInitiated = false;
      mSteamPresent = false;
   }
}

void GSteamWrapper::Iterate()
{
   if(mSteamPresent)
      SteamAPI_RunCallbacks();
}

void GSteamWrapper::PassAchievement(int in_iID)
{
   if(mSteamPresent && (UINT32)in_iID <= NB_ACHIEVEMENTS - 1 && g_pSteamAchievements)
      g_pSteamAchievements->SetAchievement(g_Achievements[in_iID].m_pchAchievementID);
}
