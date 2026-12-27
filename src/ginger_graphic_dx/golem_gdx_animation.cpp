#include "golem_pch.hpp"

#include "golem_gdx_animation.h"

CGDX_Action::CGDX_Action()
   : CGFX_Action_Itf(GFX::TYPE_ACTION)
{
   m_Length = 0.f;
}

CGDX_Action::~CGDX_Action()
{
   Clear_Animations();
}

bool CGDX_Action::Length(REAL32 in_Length)
{
   m_Length = in_Length;
   return true;
}

REAL32 CGDX_Action::Length()
{
   return m_Length;
}

bool CGDX_Action::Update_Animations(REAL32 in_Time)
{
   for (vector<CGFX_Animation_Itf*>::iterator i = m_Animations.begin(); i != m_Animations.end(); ++i)
      (*i)->Push_Animation(in_Time);
   return true;
}

bool CGDX_Action::Add_Animation(CGFX_Animation_Itf* in_Animation)
{
   if (in_Animation)
   {
      in_Animation->Inc_Ref();
      m_Animations.push_back(in_Animation);
   }
   return true;
}

bool CGDX_Action::Remove_Animation(CGFX_Animation_Itf* in_Animation)
{
   if(!in_Animation)
      return false;

   vector<CGFX_Animation_Itf*>::iterator l_Animation = m_Animations.begin();
   while(in_Animation != *l_Animation && l_Animation != m_Animations.end())
      ++l_Animation;
   if(l_Animation == m_Animations.end())
      return false;

   (*l_Animation)->Release();
   m_Animations.erase(l_Animation);
   return true;
}

bool CGDX_Action::Remove_Animation_At(UINT32 in_Index)
{
   if (in_Index >= m_Animations.size())
      return false;
   vector<CGFX_Animation_Itf*>::iterator i = m_Animations.begin() + in_Index;
   (*i)->Release();
   m_Animations.erase(i);
   return true;
}

bool CGDX_Action::Clear_Animations()
{
   for (vector<CGFX_Animation_Itf*>::iterator i = m_Animations.begin(); i != m_Animations.end(); ++i)
      (*i)->Release();
   m_Animations.clear();
   return true;
}

UINT32 CGDX_Action::Get_Nb_Animations()
{
   return (UINT32)m_Animations.size();
}

CGFX_Animation_Itf* CGDX_Action::Get_Animation(UINT32 in_Index)
{
   if (in_Index >= m_Animations.size())
      return NULL;
   return m_Animations[in_Index];
}

UINT32 CGDX_Action::Get_Animation_Index(CGFX_Animation_Itf* in_Animation)
{
   if (in_Animation)
   {
      for (UINT32 i = 0; i < m_Animations.size(); ++i)
      {
         if (m_Animations[i] == in_Animation)
            return i;
      }
   }
   return INVALID_INDEX;
}

CGDX_Animation_Static::CGDX_Animation_Static()
   : CGFX_Animation_Static_Itf(GFX::TYPE_ANIMATION_STATIC), m_Value(0.f)
{
}

UINT32 CGDX_Animation_Static::Get_Data_Pitch() const
{
   return sizeof(REAL32);
}

UINT32 CGDX_Animation_Static::Get_Data_Value_Offset() const
{
   return 0;
}

UINT32 CGDX_Animation_Static::Get_Data_Size() const
{
   return sizeof(REAL32);
}

UINT32 CGDX_Animation_Static::Get_Nb_Data_Keys() const
{
   return 1;
}

bool CGDX_Animation_Static::Fill_Data(UINT8* out_DataArray) const
{
   *reinterpret_cast<REAL32*>(out_DataArray) = m_Value;
   return true;
}

bool CGDX_Animation_Static::Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize)
{
   if (in_DataSize >= sizeof(REAL32))
      return Set_Value(*reinterpret_cast<REAL32*>(in_DataArray));
   return false;
}

bool CGDX_Animation_Static::Setup()
{
   return true;
}

bool CGDX_Animation_Static::Push_Animation(REAL32 in_Time, REAL32& out_Value)
{
   out_Value = m_Value;
   return true;
}

bool CGDX_Animation_Static::Set_Value(REAL32 in_StaticValue)
{
   m_Value = in_StaticValue;
   return true;
}

REAL32 CGDX_Animation_Static::Get_Value() const
{
   return m_Value;
}

REAL32& CGDX_Animation_Static::Value()
{
   return m_Value;
}

namespace
{
   template<typename TKey>
   bool CompareKeyTime(const TKey& in_Left, const TKey& in_Right)
   {
      return in_Left.m_Time < in_Right.m_Time;
   }
}

CGDX_Animation_Constant::CGDX_Animation_Constant()
   : CGFX_Animation_Constant_Itf(GFX::TYPE_ANIMATION_CONSTANT)
{
}

CGDX_Animation_Constant::~CGDX_Animation_Constant()
{
}

UINT32 CGDX_Animation_Constant::Get_Data_Pitch() const
{
   return sizeof(CGFX_Key_Constant);
}

UINT32 CGDX_Animation_Constant::Get_Data_Value_Offset() const
{
   return offsetof(CGFX_Key_Constant, m_Value);
}

UINT32 CGDX_Animation_Constant::Get_Data_Size() const
{
   return Get_Nb_Keys() * sizeof(CGFX_Key_Constant);
}

UINT32 CGDX_Animation_Constant::Get_Nb_Data_Keys() const
{
   return Get_Nb_Keys();
}

bool CGDX_Animation_Constant::Fill_Data(UINT8* out_DataArray) const
{
   return Fill_Array_Keys(reinterpret_cast<CGFX_Key_Constant*>(out_DataArray));
}

bool CGDX_Animation_Constant::Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize)
{
   return Setup_Keys(reinterpret_cast<CGFX_Key_Constant*>(in_DataArray), in_DataSize / sizeof(CGFX_Key_Constant));
}

bool CGDX_Animation_Constant::Setup_Keys(CGFX_Key_Constant* in_Keys, UINT32 in_NbKeys)
{
   if (!in_NbKeys)
   {
      m_Keys.clear();
      return true;
   }
   if (!in_Keys)
      return false;

   m_Keys.clear();
   m_Keys.resize(in_NbKeys);
   for (UINT32 i = 0; i < in_NbKeys; ++i)
      m_Keys[i] = in_Keys[i];
   return Setup();
}

UINT32 CGDX_Animation_Constant::Add_Key(CGFX_Key_Constant in_Key)
{
   m_Keys.push_back(in_Key);
   return (UINT32)m_Keys.size() - 1;
}

bool CGDX_Animation_Constant::Remove_Key(UINT32 in_Index)
{
   if (in_Index < m_Keys.size())
   {
      m_Keys.erase(m_Keys.begin() + in_Index);
      return true;
   }
   return false;
}

UINT32 CGDX_Animation_Constant::Get_Nb_Keys() const
{
   return (UINT32)m_Keys.size();
}

bool CGDX_Animation_Constant::Clear_Keys()
{
   m_Keys.clear();
   return true;
}

bool CGDX_Animation_Constant::Fill_Array_Keys(CGFX_Key_Constant* out_KeyArray) const
{
   if (!out_KeyArray)
      return false;
   for (UINT32 i = 0; i < m_Keys.size(); ++i)
      *out_KeyArray++ = m_Keys[i];
   return true;
}

bool CGDX_Animation_Constant::Get_Key(UINT32 in_Index, CGFX_Key_Constant& out_Key) const
{
   if (in_Index >= m_Keys.size())
      return false;
   out_Key = m_Keys[in_Index];
   return true;
}

bool CGDX_Animation_Constant::Set_Key(UINT32 in_Index, CGFX_Key_Constant& in_Key)
{
   if (in_Index >= m_Keys.size())
      return false;
   m_Keys[in_Index] = in_Key;
   return true;
}

CGFX_Key_Constant& CGDX_Animation_Constant::Key(UINT32 in_Index)
{
   static CGFX_Key_Constant l_Dummy;
   if (in_Index >= m_Keys.size())
      return l_Dummy;
   return m_Keys[in_Index];
}

CGDX_Animation_Linear::CGDX_Animation_Linear()
   : CGFX_Animation_Linear_Itf(GFX::TYPE_ANIMATION_LINEAR)
{
}

CGDX_Animation_Linear::~CGDX_Animation_Linear()
{
}

UINT32 CGDX_Animation_Linear::Get_Data_Pitch() const
{
   return sizeof(CGFX_Key_Linear);
}

UINT32 CGDX_Animation_Linear::Get_Data_Value_Offset() const
{
   return offsetof(CGFX_Key_Linear, m_Value);
}

UINT32 CGDX_Animation_Linear::Get_Data_Size() const
{
   return Get_Nb_Keys() * sizeof(CGFX_Key_Linear);
}

UINT32 CGDX_Animation_Linear::Get_Nb_Data_Keys() const
{
   return Get_Nb_Keys();
}

bool CGDX_Animation_Linear::Fill_Data(UINT8* out_DataArray) const
{
   return Fill_Array_Keys(reinterpret_cast<CGFX_Key_Linear*>(out_DataArray));
}

bool CGDX_Animation_Linear::Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize)
{
   return Setup_Keys(reinterpret_cast<CGFX_Key_Linear*>(in_DataArray), in_DataSize / sizeof(CGFX_Key_Linear));
}

bool CGDX_Animation_Linear::Setup_Keys(CGFX_Key_Linear* in_Keys, UINT32 in_NbKeys)
{
   if (!in_NbKeys)
   {
      m_Keys.clear();
      return true;
   }
   if (!in_Keys)
      return false;

   m_Keys.clear();
   m_Keys.resize(in_NbKeys);
   for (UINT32 i = 0; i < in_NbKeys; ++i)
      m_Keys[i] = in_Keys[i];
   return Setup();
}

UINT32 CGDX_Animation_Linear::Add_Key(CGFX_Key_Linear in_Key)
{
   m_Keys.push_back(in_Key);
   return (UINT32)m_Keys.size() - 1;
}

bool CGDX_Animation_Linear::Remove_Key(UINT32 in_Index)
{
   if (in_Index < m_Keys.size())
   {
      m_Keys.erase(m_Keys.begin() + in_Index);
      return true;
   }
   return false;
}

UINT32 CGDX_Animation_Linear::Get_Nb_Keys() const
{
   return (UINT32)m_Keys.size();
}

bool CGDX_Animation_Linear::Clear_Keys()
{
   m_Keys.clear();
   return true;
}

bool CGDX_Animation_Linear::Fill_Array_Keys(CGFX_Key_Linear* out_KeyArray) const
{
   if (!out_KeyArray)
      return false;
   for (UINT32 i = 0; i < m_Keys.size(); ++i)
      *out_KeyArray++ = m_Keys[i];
   return true;
}

bool CGDX_Animation_Linear::Get_Key(UINT32 in_Index, CGFX_Key_Linear& out_Key) const
{
   if (in_Index >= m_Keys.size())
      return false;
   out_Key = m_Keys[in_Index];
   return true;
}

bool CGDX_Animation_Linear::Set_Key(UINT32 in_Index, CGFX_Key_Linear& in_Key)
{
   if (in_Index >= m_Keys.size())
      return false;
   m_Keys[in_Index] = in_Key;
   return true;
}

CGFX_Key_Linear& CGDX_Animation_Linear::Key(UINT32 in_Index)
{
   static CGFX_Key_Linear l_Dummy;
   if (in_Index >= m_Keys.size())
      return l_Dummy;
   return m_Keys[in_Index];
}

CGDX_Animation_Cubic::CGDX_Animation_Cubic()
   : CGFX_Animation_Cubic_Itf(GFX::TYPE_ANIMATION_CUBIC), m_iLastSegment(0)
{
}

CGDX_Animation_Cubic::~CGDX_Animation_Cubic()
{
}

UINT32 CGDX_Animation_Cubic::Get_Data_Pitch() const
{
   return sizeof(CGFX_Key_Cubic);
}

UINT32 CGDX_Animation_Cubic::Get_Data_Value_Offset() const
{
   return offsetof(CGFX_Key_Cubic, m_Value);
}

UINT32 CGDX_Animation_Cubic::Get_Data_Size() const
{
   return Get_Nb_Keys() * sizeof(CGFX_Key_Cubic);
}

UINT32 CGDX_Animation_Cubic::Get_Nb_Data_Keys() const
{
   return Get_Nb_Keys();
}

bool CGDX_Animation_Cubic::Fill_Data(UINT8* out_DataArray) const
{
   return Fill_Array_Keys(reinterpret_cast<CGFX_Key_Cubic*>(out_DataArray));
}

bool CGDX_Animation_Cubic::Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize)
{
   return Setup_Keys(reinterpret_cast<CGFX_Key_Cubic*>(in_DataArray), in_DataSize / sizeof(CGFX_Key_Cubic));
}

bool CGDX_Animation_Cubic::Setup_Keys(CGFX_Key_Cubic* in_Keys, UINT32 in_NbKeys)
{
   if (!in_NbKeys)
   {
      m_Keys.clear();
      return true;
   }
   if (!in_Keys)
      return false;

   m_Keys.clear();
   m_Keys.resize(in_NbKeys);
   for (UINT32 i = 0; i < in_NbKeys; ++i)
      m_Keys[i] = in_Keys[i];
   return Setup();
}

UINT32 CGDX_Animation_Cubic::Add_Key(CGFX_Key_Cubic in_Key)
{
   m_Keys.push_back(in_Key);
   return (UINT32)m_Keys.size() - 1;
}

bool CGDX_Animation_Cubic::Remove_Key(UINT32 in_Index)
{
   if (in_Index < m_Keys.size())
   {
      m_Keys.erase(m_Keys.begin() + in_Index);
      return true;
   }
   return false;
}

UINT32 CGDX_Animation_Cubic::Get_Nb_Keys() const
{
   return (UINT32)m_Keys.size();
}

bool CGDX_Animation_Cubic::Clear_Keys()
{
   m_Keys.clear();
   return true;
}

bool CGDX_Animation_Cubic::Fill_Array_Keys(CGFX_Key_Cubic* out_KeyArray) const
{
   if (!out_KeyArray)
      return false;
   for (UINT32 i = 0; i < m_Keys.size(); ++i)
      *out_KeyArray++ = m_Keys[i];
   return true;
}

bool CGDX_Animation_Cubic::Get_Key(UINT32 in_Index, CGFX_Key_Cubic& out_Key) const
{
   if (in_Index >= m_Keys.size())
      return false;
   out_Key = m_Keys[in_Index];
   return true;
}

bool CGDX_Animation_Cubic::Set_Key(UINT32 in_Index, CGFX_Key_Cubic& in_Key)
{
   if (in_Index >= m_Keys.size())
      return false;
   m_Keys[in_Index] = in_Key;
   return true;
}

CGFX_Key_Cubic& CGDX_Animation_Cubic::Key(UINT32 in_Index)
{
   static CGFX_Key_Cubic l_Dummy;
   if (in_Index >= m_Keys.size())
      return l_Dummy;
   return m_Keys[in_Index];
}

bool CGDX_Animation_Constant::Setup()
{
   sort(m_Keys.begin(), m_Keys.end(), CompareKeyTime<CGFX_Key_Constant>);
   return true;
}

bool CGDX_Animation_Constant::Push_Animation(REAL32 in_Time, REAL32& out_Value)
{
   if (m_Keys.size() > 0)
   {
      if (m_Keys.front().m_Time > in_Time)
         out_Value = m_Keys.front().m_Value;
      else if (m_Keys.back().m_Time <= in_Time)
         out_Value = m_Keys.back().m_Value;
      else
      {
         UINT32 i = 1;
         while (m_Keys[i].m_Time < in_Time)
            ++i;
         out_Value = m_Keys[i - 1].m_Value;
      }
   }
   return true;
}

bool CGDX_Animation_Linear::Setup()
{
   sort(m_Keys.begin(), m_Keys.end(), CompareKeyTime<CGFX_Key_Linear>);
   return true;
}

bool CGDX_Animation_Linear::Push_Animation(REAL32 in_Time, REAL32& out_Value)
{
   if (m_Keys.size() > 0)
   {
      if (m_Keys[0].m_Time > in_Time)
         out_Value = m_Keys[0].m_Value;
      else if (m_Keys[m_Keys.size() - 1].m_Time <= in_Time)
         out_Value = m_Keys[m_Keys.size() - 1].m_Value;
      else
      {
         UINT32 i = 1;
         while (m_Keys[i].m_Time < in_Time)
            ++i;
         const REAL32 l_Time = m_Keys[i].m_Time;
         const REAL32 l_Value = m_Keys[i].m_Value;
         out_Value = l_Value - (l_Time - in_Time) * (l_Value - m_Keys[i - 1].m_Value) /
                     (l_Time - m_Keys[i - 1].m_Time);
      }
   }
   return true;
}

bool CGDX_Animation_Cubic::Setup()
{
   if (m_Keys.size() < 2)
   {
      m_Segments.clear();
      return true;
   }

   sort(m_Keys.begin(), m_Keys.end(), CompareKeyTime<CGFX_Key_Cubic>);
   m_Segments.clear();
   m_Segments.resize(m_Keys.size() - 1);
   for (UINT32 i = 0; i < m_Keys.size() - 1; ++i)
   {
      const REAL32 l_Duration = m_Keys[i + 1].m_Time - m_Keys[i].m_Time;
      m_Segments[i].m_Time[0] = m_Keys[i].m_Time;
      m_Segments[i].m_Time[1] = m_Keys[i].m_OutLength > 0.0 ?
         m_Keys[i].m_OutLength * l_Duration + m_Keys[i].m_Time : m_Keys[i].m_Time;
      m_Segments[i].m_Time[2] = m_Keys[i + 1].m_InLength > 0.0 ?
         m_Keys[i + 1].m_Time - m_Keys[i + 1].m_InLength * l_Duration : m_Keys[i + 1].m_Time;
      m_Segments[i].m_Time[3] = m_Keys[i + 1].m_Time;
      m_Segments[i].m_Value[0] = m_Keys[i].m_Value;
      m_Segments[i].m_Value[1] = m_Keys[i].m_OutLength > 0.0 ?
         m_Keys[i].m_OutLength * m_Keys[i].m_OutTan * l_Duration + m_Keys[i].m_Value : m_Keys[i].m_Value;
      // BUG: The incoming handle uses the next key's outgoing length and tangent.
      m_Segments[i].m_Value[2] = m_Keys[i + 1].m_InLength > 0.0 ?
         m_Keys[i + 1].m_Value - l_Duration * (m_Keys[i + 1].m_OutLength * m_Keys[i + 1].m_OutTan) :
         m_Keys[i + 1].m_Value;
      m_Segments[i].m_Value[3] = m_Keys[i + 1].m_Value;
   }
   return true;
}

namespace
{
   REAL32 g_BezierBasis[4][4] = {
      {-1.f, 3.f, -3.f, 1.f},
      {3.f, -6.f, 3.f, 0.f},
      {-3.f, 3.f, 0.f, 0.f},
      {1.f, 0.f, 0.f, 0.f}
   };

   REAL32 EvaluateCubic(const REAL32* in_Coefficients, REAL32 in_T)
   {
      return in_Coefficients[0] * in_T * in_T * in_T + in_Coefficients[1] * in_T * in_T +
         in_Coefficients[2] * in_T + in_Coefficients[3];
   }
}

bool CGDX_Animation_Cubic::Push_Animation(REAL32 in_Time, REAL32& out_Value)
{
   if (!m_Segments.empty())
   {
      if (m_Segments[0].m_Time[0] >= in_Time)
         out_Value = m_Segments[0].m_Value[0];
      else if (m_Segments[m_Segments.size() - 1].m_Time[3] <= in_Time)
         out_Value = m_Segments[m_Segments.size() - 1].m_Value[3];
      else
      {
         UINT32 i = 0;
         if (m_Segments[m_iLastSegment].m_Time[0] < in_Time)
            i = m_iLastSegment;
         while (m_Segments[i].m_Time[3] < in_Time)
            ++i;

         REAL32 l_Coefficients[4];
         memset(l_Coefficients, 0, sizeof(l_Coefficients));
         for (INT32 j = 0; j < 4; ++j)
            for (INT32 k = 0; k < 4; ++k)
               l_Coefficients[k] += g_BezierBasis[j][k] * m_Segments[i].m_Time[j];

         REAL32 l_T = 0.5f;
         REAL32 l_Step = 0.25f;
         // BUG: If the step rounds away before reaching the tolerance, this never terminates.
         while (fabs(EvaluateCubic(l_Coefficients, l_T) - in_Time) > 0.000001)
         {
            if (EvaluateCubic(l_Coefficients, l_T) > in_Time)
               l_T -= l_Step;
            else
               l_T += l_Step;
            l_Step *= 0.5;
         }

         memset(l_Coefficients, 0, sizeof(l_Coefficients));
         for (INT32 j = 0; j < 4; ++j)
            for (INT32 k = 0; k < 4; ++k)
               l_Coefficients[k] += g_BezierBasis[j][k] * m_Segments[i].m_Value[j];
         out_Value = EvaluateCubic(l_Coefficients, l_T);
         m_iLastSegment = i;
      }
   }
   return true;
}
