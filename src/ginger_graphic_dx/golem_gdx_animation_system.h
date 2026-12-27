#ifndef GOLEM_GDX_ANIMATION_SYSTEM_H
#define GOLEM_GDX_ANIMATION_SYSTEM_H

#include "includes/GFX/golem_gfx_animation_system_itf.h"

class CGDX_Animation_System : public CGFX_Animation_System_Itf
{
public:
   CGDX_Animation_System();
   ~CGDX_Animation_System();

   bool Update_Animations(REAL32 in_Time);
   bool Play_Animation();
   bool Stop_Animation();
   REAL32 Get_Animation_Time() const;
   REAL32 Get_Animation_Time(REAL32 in_RefTime) const;
   bool Set_Animation_Time(REAL32 in_Time);

   bool Play_Action(UINT32 in_Index);
   bool Stop_Action(UINT32 in_Index);
   bool Stop_All_Actions();
   REAL32 Get_Action_Time(UINT32 in_Index) const;
   bool Set_Action_Time(UINT32 in_Index, REAL32 in_Time);
   UINT32 Get_Nb_Actions() const;
   UINT32 Get_Action_Index(CGFX_Action_Itf* in_Action) const;
   CGFX_Action_Itf* Get_Action(UINT32 in_Index);
   bool Clear_Actions();
   UINT32 Add_Action(CGFX_Action_Itf* in_Action);
   bool Remove_Action(CGFX_Action_Itf* in_Action);
   bool Remove_Action_At(UINT32 in_Index);

   UINT32 Get_Nb_Tracks() const;
   UINT32 Get_Track_Index(CGFX_Track_Itf* in_Track) const;
   CGFX_Track_Itf* Get_Track(UINT32 in_Index);
   bool Clear_Tracks();
   UINT32 Add_Track(CGFX_Track_Itf* in_Track);
   bool Remove_Track(CGFX_Track_Itf* in_Track);
   bool Remove_Track_At(UINT32 in_Index);

private:
   struct GPlayingAction
   {
      CGFX_Action_Itf* m_Action;
      REAL32 m_StartTime;
      bool m_Playing;
   };

   REAL32 m_StartTime;
   REAL32 m_Time;
   bool m_Playing;
   vector<GPlayingAction> m_Actions;
   vector<CGFX_Track_Itf*> m_Tracks;
};

#endif
