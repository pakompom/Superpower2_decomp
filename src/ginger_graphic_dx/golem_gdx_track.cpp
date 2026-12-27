#include "golem_pch.hpp"

#include "golem_gdx_track.h"

#include "gfx/golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_action_itf.h"
#include "includes/GFX/golem_gfx_animation_itf.h"

#include <float.h>
#include <math.h>

using namespace GFX;

CGDX_Track::CGDX_Track()
   : CGFX_Track_Itf(TYPE_TRACK)
{
   m_TrackState = 0.f;
   m_Playback = PLAYBACK_FORWARD;
   m_PlaybackCount = 1.f;
   m_StartTime = 0.f;
   m_Length = 0.f;
   m_Offset = 0.f;
   m_Action = NULL;
   m_TimeWarp = NULL;
   m_MixingType = MIX_NONE;
   m_MixingFactor = 1.f;
   m_Flags = 0;
}

CGDX_Track::~CGDX_Track()
{
   SAFE_RELEASE(m_Action);
   SAFE_RELEASE(m_TimeWarp);
}

UINT32 CGDX_Track::Get_Nb_Parameters() const
{
   return 1;
}

EParameter_Type CGDX_Track::Parameter_Type(UINT32 in_Index) const
{
   return in_Index == 0 ? PARAM_TRACK_STATE : PARAM_NONE;
}

CGFX_Parameter& CGDX_Track::Parameter(UINT32 in_Index)
{
   return in_Index != 0 ? g_Parameters.Dummy_Parameter() : m_TrackState;
}

CGFX_Parameter& CGDX_Track::Parameter(EParameter_Type in_Type)
{
   return in_Type != PARAM_TRACK_STATE ? g_Parameters.Dummy_Parameter() : m_TrackState;
}

bool CGDX_Track::Clear_Animated_Data()
{
   if (m_Action)
   {
      const UINT32 l_Count = m_Action->Get_Nb_Animations();
      for (UINT32 i = 0; i < l_Count; ++i)
         m_Action->Get_Animation(i)->Connected_Parameter() = 0.f;
   }
   return true;
}

bool CGDX_Track::Update_Animations(REAL32 in_Time)
{
   if (!m_Action)
      return true;

   REAL32 l_Time = 0.f;
   if (m_Length > 0.f)
   {
      const REAL32 l_TimeScale = m_Action->Length() / m_Length;
      const REAL32 l_End = m_Action->Length() * m_PlaybackCount;
      l_Time = (in_Time - m_StartTime) * l_TimeScale;
      if (l_Time >= 0.f)
      {
         if (l_End > 0.f && l_End < l_Time)
         {
            l_Time = l_End;
            if ((m_Flags & EXTRAPOLATE_AFTER) == 0)
               return true;
         }
      }
      else if ((m_Flags & EXTRAPOLATE_BEFORE) == 0)
         return true;

      l_Time += m_Offset;
      switch (m_Playback)
      {
      case PLAYBACK_FORWARD:
         if (m_PlaybackCount > 1.f)
            l_Time = fmod(l_Time, m_Action->Length());
         else if (m_PlaybackCount == 0.f)
         {
            const REAL32 l_Repeat = static_cast<REAL32>(static_cast<UINT32>(l_Time / m_Action->Length()));
            l_Time -= m_Action->Length() * l_Repeat;
            m_StartTime = in_Time - l_Time / l_TimeScale;
         }
         break;
      case PLAYBACK_REVERSE:
         if (m_PlaybackCount > 1.f || m_PlaybackCount == 0.f)
            l_Time = fmod(l_Time, m_Action->Length());
         l_Time = m_Action->Length() - l_Time;
         break;
      case PLAYBACK_PING_PONG:
      {
         const REAL32 l_Period = 2.f * m_Action->Length();
         l_Time = fmod(l_Time, l_Period);
         if (l_Time > m_Action->Length())
            l_Time = 2.f * m_Action->Length() - l_Time;
         break;
      }
      case PLAYBACK_PING_PONG_REVERSE:
      {
         const REAL32 l_Period = 2.f * m_Action->Length();
         l_Time = fmod(l_Time, l_Period);
         if (l_Time > m_Action->Length())
            l_Time = 2.f * m_Action->Length() - l_Time;
         l_Time = m_Action->Length() - l_Time;
         break;
      }
      }

      if (m_TimeWarp)
      {
         REAL32 l_WarpedTime = 0.f;
         m_TimeWarp->Push_Animation(l_Time / m_Action->Length(), l_WarpedTime);
         l_Time = m_Action->Length() * l_WarpedTime;
      }
   }

   if (m_MixingType == MIX_QUICK)
   {
      const UINT32 l_Count = m_Action->Get_Nb_Animations();
      for (UINT32 i = 0; i < l_Count; ++i)
      {
         CGFX_Animation_Itf* l_Animation = m_Action->Get_Animation(i);
         REAL32 l_Value;
         l_Animation->Push_Animation(l_Time, l_Value);
         l_Value = m_MixingFactor * l_Value;
         l_Animation->Connected_Parameter() = l_Animation->Connected_Parameter() + l_Value;
      }
      return true;
   }

   if (m_MixingType != MIX_NORMALIZE)
      m_Action->Update_Animations(l_Time);
   return true;
}

CGFX_Parameter& CGDX_Track::Track_State()
{
   return m_TrackState;
}

bool CGDX_Track::Set_Action(CGFX_Action_Itf* in_Action)
{
   SAFE_RELEASE(m_Action);
   if (in_Action)
   {
      m_Action = in_Action;
      m_Action->Inc_Ref();
      Reset_Length();
      Reset_Offset();
   }
   return true;
}

CGFX_Action_Itf* CGDX_Track::Get_Action()
{
   return m_Action;
}

bool CGDX_Track::Playback(EPlayback_Type in_PlaybackType)
{
   m_Playback = in_PlaybackType;
   return true;
}

EPlayback_Type CGDX_Track::Playback() const
{
   return m_Playback;
}

bool CGDX_Track::Playback_Count(REAL32 in_NbRepeats)
{
   if (in_NbRepeats <= 0.f)
      m_PlaybackCount = 0.f;
   else
      m_PlaybackCount = in_NbRepeats;
   return true;
}

REAL32 CGDX_Track::Playback_Count() const
{
   return m_PlaybackCount;
}

bool CGDX_Track::Set_Start_Time(REAL32 in_Time)
{
   m_StartTime = in_Time;
   return true;
}

REAL32 CGDX_Track::Get_Start_Time() const
{
   return m_StartTime;
}

REAL32 CGDX_Track::Get_Stop_Time() const
{
   const REAL32 l_Length = Get_Length_Total();
   if (l_Length < 0.f)
      return FLT_MAX;
   return m_StartTime + l_Length;
}

bool CGDX_Track::Reset_Length()
{
   if (m_Action)
      m_Length = m_Action->Length();
   else
      m_Length = 0.f;
   return true;
}

bool CGDX_Track::Set_Length_Relative(REAL32 in_Time)
{
   if (m_Action)
   {
      const REAL32 l_Time = max(in_Time, 0.f);
      m_Length = m_Action->Length() * l_Time;
   }
   else
      m_Length = 0.f;
   return true;
}

REAL32 CGDX_Track::Get_Length_Relative() const
{
   if (m_Action)
      return m_Length / m_Action->Length();
   return 0.f;
}

bool CGDX_Track::Set_Length(REAL32 in_Time)
{
   const REAL32 l_Time = max(in_Time, 0.f);
   m_Length = l_Time;
   return true;
}

REAL32 CGDX_Track::Get_Length() const
{
   return m_Length;
}

bool CGDX_Track::Set_Length_Total(REAL32 in_Time)
{
   if (m_PlaybackCount <= 0.f)
      return false;
   const REAL32 l_Time = max(in_Time, 0.f);
   m_Length = l_Time / m_PlaybackCount;
   return true;
}

REAL32 CGDX_Track::Get_Length_Total() const
{
   if (m_PlaybackCount <= 0.f)
      return -1.f;
   return m_Length * m_PlaybackCount;
}

bool CGDX_Track::Reset_Offset()
{
   m_Offset = 0.f;
   return true;
}

bool CGDX_Track::Set_Offset_Relative(REAL32 in_Time)
{
   m_Offset = m_Action ? m_Action->Length() * in_Time : 0.f;
   return true;
}

REAL32 CGDX_Track::Get_Offset_Relative() const
{
   if (m_Action)
      return m_Offset / m_Action->Length();
   return 0.f;
}

bool CGDX_Track::Set_Offset(REAL32 in_Time)
{
   m_Offset = in_Time;
   return true;
}

REAL32 CGDX_Track::Get_Offset() const
{
   return m_Offset;
}

bool CGDX_Track::Set_Time_Warp(CGFX_Animation_Itf* in_TimeAnimation)
{
   SAFE_RELEASE(m_TimeWarp);
   if (in_TimeAnimation)
   {
      m_TimeWarp = in_TimeAnimation;
      m_TimeWarp->Inc_Ref();
   }
   return true;
}

CGFX_Animation_Itf* CGDX_Track::Get_Time_Warp()
{
   return m_TimeWarp;
}

bool CGDX_Track::Set_Mixing_Type(ETrack_Mixing_Type in_MixType)
{
   m_MixingType = in_MixType;
   return true;
}

ETrack_Mixing_Type CGDX_Track::Get_Mixing_Type()
{
   return m_MixingType;
}

CGFX_Parameter& CGDX_Track::Mixing_Factor()
{
   return m_MixingFactor;
}

bool CGDX_Track::ExtrapolationBefore() const
{
   return (m_Flags & EXTRAPOLATE_BEFORE) ? true : false;
}

void CGDX_Track::ExtrapolationBefore(bool in_bUseExtrapolationBefore)
{
   if (in_bUseExtrapolationBefore)
      m_Flags |= EXTRAPOLATE_BEFORE;
   else
      m_Flags &= ~EXTRAPOLATE_BEFORE;
}

bool CGDX_Track::ExtrapolationAfter() const
{
   return (m_Flags & EXTRAPOLATE_AFTER) ? true : false;
}

void CGDX_Track::ExtrapolationAfter(bool in_bUseExtrapolationAfter)
{
   if (in_bUseExtrapolationAfter)
      m_Flags |= EXTRAPOLATE_AFTER;
   else
      m_Flags &= ~EXTRAPOLATE_AFTER;
}
