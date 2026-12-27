#ifndef _GOLEM_STEAM_WRAPPER_TYPES_H_
#define _GOLEM_STEAM_WRAPPER_TYPES_H_

#include "../Hector/golem_string.h"

// local variables
#define NB_ACHIEVEMENTS    14

class GSteamWrapper
{
private:
   bool mInitiated;
   bool mSteamPresent;   

public:
   GSteamWrapper();
   ~GSteamWrapper();

   GSString mLanguage;   // leveled down to those we support

   void Init();
   void Shutdown();
   void Iterate();

   void PassAchievement(int inID);

   bool Initiated() {return mInitiated;}
   bool SteamPresent() {return mSteamPresent;}
};

class GSteamWrapperServer
{
private:
   bool mAchievementState[NB_ACHIEVEMENTS];
public:
   GSteamWrapperServer()
   {
      for(int c = 0; c < NB_ACHIEVEMENTS; c++)
         mAchievementState[c] = false;
   }

   ~GSteamWrapperServer() {}

   void SetAchievementState(int inID, bool inState) {mAchievementState[inID] = inState;}
   bool GetAchievementState(int inID) {return mAchievementState[inID];}
};

#endif
