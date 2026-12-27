#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   GPlayer::GPlayer()
   {
      m_iId = -1;
      m_iModID = -1;
      m_pClient = NULL;
      m_bLocal = true;
      m_bAIControlled = false;
      m_ePlayerStatus = PLAYER_STATUS_IDLE;
   }

   GPlayer::~GPlayer()
   {
   }

   GGameClientItf* GPlayer::Client()
   {
      return m_pClient;
   }

   void GPlayer::Client(GGameClientItf* in_pClient, bool in_bAIControlled)
   {
      m_pClient = in_pClient;
      m_bAIControlled = in_bAIControlled;
   }

   INT32 GPlayer::Id()
   {
      return m_iId;
   }

   void GPlayer::Id(INT32 in_iID)
   {
      m_iId = in_iID;
   }

   INT32 GPlayer::ModID()
   {
      return m_iModID;
   }

   void GPlayer::ModID(INT32 in_iModID)
   {
      m_iModID = in_iModID;
   }

   GString GPlayer::Name()
   {
      return m_sName;
   }

   void GPlayer::Name(const GString& in_sName)
   {
      m_sName = in_sName;
   }

   GString GPlayer::ModName()
   {
      return m_sModName;
   }

   void GPlayer::ModName(const GString& in_sName)
   {
      m_sModName = in_sName;
   }

   bool GPlayer::AIControlled()
   {
      return m_bAIControlled;
   }

   bool GPlayer::Local()
   {
      return m_bLocal;
   }

   void GPlayer::Local(bool in_bIsLocal)
   {
      m_bLocal = in_bIsLocal;
   }

   GEPlayerStatus GPlayer::PlayerStatus()
   {
      return m_ePlayerStatus;
   }

   void GPlayer::PlayerStatus(GEPlayerStatus in_ePlayerStatus)
   {
      m_ePlayerStatus = in_ePlayerStatus;
   }
}
