#ifndef GOLEM_GDX_TRACK_H
#define GOLEM_GDX_TRACK_H

#include "includes/GFX/golem_gfx_track_itf.h"

class CGDX_Track : public CGFX_Track_Itf
{
public:
   CGDX_Track();
   ~CGDX_Track();

   UINT32 Get_Nb_Parameters() const;
   GFX::EParameter_Type Parameter_Type(UINT32 in_Index) const;
   CGFX_Parameter& Parameter(UINT32 in_Index);
   CGFX_Parameter& Parameter(GFX::EParameter_Type in_Type);

   bool Clear_Animated_Data();
   bool Update_Animations(REAL32 in_Time);
   CGFX_Parameter& Track_State();
   bool Set_Action(CGFX_Action_Itf* in_Action);
   CGFX_Action_Itf* Get_Action();
   bool Playback(GFX::EPlayback_Type in_PlaybackType);
   GFX::EPlayback_Type Playback() const;
   bool Playback_Count(REAL32 in_NbRepeats);
   REAL32 Playback_Count() const;
   bool Set_Start_Time(REAL32 in_Time);
   REAL32 Get_Start_Time() const;
   REAL32 Get_Stop_Time() const;
   bool Reset_Length();
   bool Set_Length_Relative(REAL32 in_Time);
   REAL32 Get_Length_Relative() const;
   bool Set_Length(REAL32 in_Time);
   REAL32 Get_Length() const;
   bool Set_Length_Total(REAL32 in_Time);
   REAL32 Get_Length_Total() const;
   bool Reset_Offset();
   bool Set_Offset_Relative(REAL32 in_Time);
   REAL32 Get_Offset_Relative() const;
   bool Set_Offset(REAL32 in_Time);
   REAL32 Get_Offset() const;
   bool Set_Time_Warp(CGFX_Animation_Itf* in_TimeAnimation);
   CGFX_Animation_Itf* Get_Time_Warp();
   bool Set_Mixing_Type(GFX::ETrack_Mixing_Type in_MixType);
   GFX::ETrack_Mixing_Type Get_Mixing_Type();
   CGFX_Parameter& Mixing_Factor();
   bool ExtrapolationBefore() const;
   void ExtrapolationBefore(bool in_bUseExtrapolationBefore);
   bool ExtrapolationAfter() const;
   void ExtrapolationAfter(bool in_bUseExtrapolationAfter);

private:
   enum EFlags
   {
      EXTRAPOLATE_BEFORE = 1,
      EXTRAPOLATE_AFTER = 2
   };

   CGFX_Parameter m_TrackState;
   GFX::EPlayback_Type m_Playback;
   REAL32 m_PlaybackCount;
   REAL32 m_StartTime;
   REAL32 m_Length;
   REAL32 m_Offset;
   CGFX_Action_Itf* m_Action;
   CGFX_Animation_Itf* m_TimeWarp;
   GFX::ETrack_Mixing_Type m_MixingType;
   CGFX_Parameter m_MixingFactor;
   UINT32 m_Flags;
};

#endif
