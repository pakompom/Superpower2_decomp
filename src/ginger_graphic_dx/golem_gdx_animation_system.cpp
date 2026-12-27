#include "golem_pch.hpp"

#include "golem_gdx_animation_system.h"
#include "golem_gdx_renderer_context.h"

#include "includes/GFX/golem_gfx_action_itf.h"
#include "includes/GFX/golem_gfx_track_itf.h"

using namespace GFX;

CGDX_Animation_System::CGDX_Animation_System()
   : CGFX_Animation_System_Itf(TYPE_ANIMATION_SYSTEM)
{
   m_StartTime = 0.f;
   m_Time = 0.f;
   m_Playing = false;
}

CGDX_Animation_System::~CGDX_Animation_System()
{
   for (vector<GPlayingAction>::iterator i = m_Actions.begin(); i != m_Actions.end(); ++i)
      i->m_Action->Release();
   for (vector<CGFX_Track_Itf*>::iterator i = m_Tracks.begin(); i != m_Tracks.end(); ++i)
      (*i)->Release();
}

bool CGDX_Animation_System::Update_Animations(REAL32 in_Time)
{
   const REAL32 l_Time = Get_Animation_Time(in_Time);

   for (vector<GPlayingAction>::iterator i = m_Actions.begin(); i != m_Actions.end(); ++i)
   {
      const GPlayingAction l_Action = *i;
      if (l_Action.m_Playing)
         l_Action.m_Action->Update_Animations(l_Time - l_Action.m_StartTime);
   }

   bool l_HasSoloTrack = false;
   for (vector<CGFX_Track_Itf*>::iterator i = m_Tracks.begin(); i != m_Tracks.end(); ++i)
   {
      if (l_HasSoloTrack)
         break;
      if ((*i)->Track_State() == TRACK_SOLO)
         l_HasSoloTrack = true;
   }

   for (vector<CGFX_Track_Itf*>::iterator i = m_Tracks.begin(); i != m_Tracks.end(); ++i)
   {
      if ((*i)->Get_Mixing_Type() == MIX_QUICK &&
          (*i)->Track_State() != TRACK_MUTE &&
          (!l_HasSoloTrack || (*i)->Track_State() == TRACK_SOLO) &&
          (((*i)->Get_Start_Time() <= l_Time && (*i)->Get_Stop_Time() >= l_Time) ||
           (*i)->Get_Stop_Time() < 0.f))
      {
         (*i)->Clear_Animated_Data();
      }
   }

   for (vector<CGFX_Track_Itf*>::iterator i = m_Tracks.begin(); i != m_Tracks.end(); ++i)
   {
      if ((*i)->Track_State() == TRACK_MUTE ||
          (l_HasSoloTrack && (*i)->Track_State() != TRACK_SOLO))
      {
         continue;
      }

      bool l_Update = true;
      if ((*i)->Get_Start_Time() <= l_Time)
      {
         if (!((*i)->Get_Stop_Time() >= l_Time || (*i)->Get_Stop_Time() < 0.f))
            l_Update = (*i)->ExtrapolationAfter();
      }
      else
         l_Update = (*i)->ExtrapolationBefore();

      if (l_Update)
         (*i)->Update_Animations(l_Time);
   }
   return true;
}

bool CGDX_Animation_System::Play_Animation()
{
   if (!m_Playing)
   {
      m_Playing = true;
      m_StartTime = GDX::g_Info.m_Clock.GetTime() - m_Time;
   }
   return true;
}

bool CGDX_Animation_System::Stop_Animation()
{
   if (m_Playing)
   {
      m_Time = GDX::g_Info.m_Clock.GetTime() - m_StartTime;
      m_Playing = false;
   }
   return true;
}

REAL32 CGDX_Animation_System::Get_Animation_Time() const
{
   if (m_Playing)
      return GDX::g_Info.m_Clock.GetTime() - m_StartTime;
   return m_Time;
}

REAL32 CGDX_Animation_System::Get_Animation_Time(REAL32 in_RefTime) const
{
   if (m_Playing)
      return in_RefTime - m_StartTime;
   return m_Time;
}

bool CGDX_Animation_System::Set_Animation_Time(REAL32 in_Time)
{
   m_Time = in_Time;
   if (m_Playing)
      m_StartTime = GDX::g_Info.m_Clock.GetTime() - m_Time;
   return true;
}

bool CGDX_Animation_System::Play_Action(UINT32 in_Index)
{
   if (in_Index < m_Actions.size())
   {
      m_Actions[in_Index].m_StartTime = Get_Animation_Time();
      m_Actions[in_Index].m_Playing = true;
      return true;
   }
   return false;
}

bool CGDX_Animation_System::Stop_Action(UINT32 in_Index)
{
   if (in_Index < m_Actions.size())
   {
      m_Actions[in_Index].m_Playing = false;
      return true;
   }
   return false;
}

bool CGDX_Animation_System::Stop_All_Actions()
{
   for (vector<GPlayingAction>::iterator i = m_Actions.begin(); i != m_Actions.end(); ++i)
      i->m_Playing = false;
   return true;
}

REAL32 CGDX_Animation_System::Get_Action_Time(UINT32 in_Index) const
{
   if (in_Index >= m_Actions.size() || !m_Actions[in_Index].m_Playing)
      return 0.f;
   return Get_Animation_Time() - m_Actions[in_Index].m_StartTime;
}

bool CGDX_Animation_System::Set_Action_Time(UINT32 in_Index, REAL32 in_Time)
{
   if (in_Index >= m_Actions.size() || !m_Actions[in_Index].m_Playing)
      return false;
   m_Actions[in_Index].m_StartTime = Get_Animation_Time() - in_Time;
   return true;
}

UINT32 CGDX_Animation_System::Get_Nb_Actions() const
{
   return static_cast<UINT32>(m_Actions.size());
}

UINT32 CGDX_Animation_System::Get_Action_Index(CGFX_Action_Itf* in_Action) const
{
   if (!in_Action)
      return INVALID_INDEX;
   for (UINT32 i = 0; i < m_Actions.size(); ++i)
      if (m_Actions[i].m_Action == in_Action)
         return i;
   return INVALID_INDEX;
}

CGFX_Action_Itf* CGDX_Animation_System::Get_Action(UINT32 in_Index)
{
   if (in_Index >= m_Actions.size())
      return NULL;
   return m_Actions[in_Index].m_Action;
}

bool CGDX_Animation_System::Clear_Actions()
{
   for (vector<GPlayingAction>::iterator i = m_Actions.begin(); i != m_Actions.end(); ++i)
      i->m_Action->Release();
   m_Actions.clear();
   return true;
}

UINT32 CGDX_Animation_System::Add_Action(CGFX_Action_Itf* in_Action)
{
   if (!in_Action)
      return INVALID_INDEX;
   in_Action->Inc_Ref();
   GPlayingAction l_Action = {in_Action, Get_Animation_Time(), false};
   m_Actions.push_back(l_Action);
   return static_cast<UINT32>(m_Actions.size() - 1);
}

bool CGDX_Animation_System::Remove_Action(CGFX_Action_Itf* in_Action)
{
   if(!in_Action)
      return false;

   vector<GPlayingAction>::iterator l_Action = m_Actions.begin();
   while(l_Action != m_Actions.end() && in_Action != l_Action->m_Action)
      ++l_Action;
   if(l_Action == m_Actions.end())
      return false;

   l_Action->m_Action->Release();
   m_Actions.erase(l_Action);
   return true;
}

bool CGDX_Animation_System::Remove_Action_At(UINT32 in_Index)
{
   if (in_Index >= m_Actions.size())
      return false;
   vector<GPlayingAction>::iterator i = m_Actions.begin() + in_Index;
   i->m_Action->Release();
   m_Actions.erase(i);
   return true;
}

UINT32 CGDX_Animation_System::Get_Nb_Tracks() const
{
   return static_cast<UINT32>(m_Tracks.size());
}

UINT32 CGDX_Animation_System::Get_Track_Index(CGFX_Track_Itf* in_Track) const
{
   if (in_Track)
   {
      for (UINT32 i = 0; i < m_Tracks.size(); ++i)
         if (m_Tracks[i] == in_Track)
            return i;
   }
   return INVALID_INDEX;
}

CGFX_Track_Itf* CGDX_Animation_System::Get_Track(UINT32 in_Index)
{
   if (in_Index >= m_Tracks.size())
      return NULL;
   return m_Tracks[in_Index];
}

bool CGDX_Animation_System::Clear_Tracks()
{
   for (vector<CGFX_Track_Itf*>::iterator i = m_Tracks.begin(); i != m_Tracks.end(); ++i)
      (*i)->Release();
   m_Tracks.clear();
   return true;
}

UINT32 CGDX_Animation_System::Add_Track(CGFX_Track_Itf* in_Track)
{
   if (!in_Track)
      return INVALID_INDEX;
   in_Track->Inc_Ref();
   m_Tracks.push_back(in_Track);
   return static_cast<UINT32>(m_Tracks.size() - 1);
}

bool CGDX_Animation_System::Remove_Track(CGFX_Track_Itf* in_Track)
{
   if(!in_Track)
      return false;

   vector<CGFX_Track_Itf*>::iterator l_Track = m_Tracks.begin();
   while(l_Track != m_Tracks.end() && in_Track != *l_Track)
      ++l_Track;
   if(l_Track == m_Tracks.end())
      return false;

   (*l_Track)->Release();
   m_Tracks.erase(l_Track);
   return true;
}

bool CGDX_Animation_System::Remove_Track_At(UINT32 in_Index)
{
   if (in_Index >= m_Tracks.size())
      return false;
   vector<CGFX_Track_Itf*>::iterator i = m_Tracks.begin() + in_Index;
   (*i)->Release();
   m_Tracks.erase(i);
   return true;
}
