#include "golem_pch.hpp"

#include "golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_implement_animation_multiple.h"

namespace GFX
{
namespace Implement
{

GAnimationMultiple::GAnimationMultiple()
   : GFX::GAnimationMultiple(TYPE_ANIMATION_MULTIPLE), m_pAnim(NULL)
{
}

GAnimationMultiple::~GAnimationMultiple()
{
   SAFE_RELEASE(m_pAnim);
}

bool GAnimationMultiple::Connect(CGFX_Animated_Obj_Itf*, EParameter_Type)
{
   return false;
}

bool GAnimationMultiple::Connect(CGFX_Animated_Obj_Itf*, const GString&)
{
   return false;
}

bool GAnimationMultiple::Connect_Custom(CGFX_Animated_Obj_Itf*, UINT32)
{
   return false;
}

// The wrapped animation supplies the side effects. These SDK queries return zero.
UINT32 GAnimationMultiple::Get_Data_Pitch() const
{
   if (m_pAnim)
      m_pAnim->Get_Data_Pitch();
   return 0;
}

UINT32 GAnimationMultiple::Get_Data_Value_Offset() const
{
   if (m_pAnim)
      m_pAnim->Get_Data_Value_Offset();
   return 0;
}

UINT32 GAnimationMultiple::Get_Data_Size() const
{
   if (m_pAnim)
      m_pAnim->Get_Data_Size();
   return 0;
}

UINT32 GAnimationMultiple::Get_Nb_Data_Keys() const
{
   if (m_pAnim)
      m_pAnim->Get_Nb_Data_Keys();
   return 0;
}

bool GAnimationMultiple::Fill_Data(UINT8* out_pDataArray) const
{
   if (m_pAnim)
      m_pAnim->Fill_Data(out_pDataArray);
   return false;
}

bool GAnimationMultiple::Setup_Data(UINT8* in_pDataArray, UINT32 in_iDataSize)
{
   if (m_pAnim)
      m_pAnim->Setup_Data(in_pDataArray, in_iDataSize);
   return false;
}

bool GAnimationMultiple::Setup()
{
   if (m_pAnim)
      m_pAnim->Setup();
   return false;
}

bool GAnimationMultiple::Push_Animation(REAL32 in_fTime)
{
   if (m_pAnim)
   {
      // BUG: An empty constant or linear animation can succeed without writing a value.
      REAL32 l_fValue;
      if (m_pAnim->Push_Animation(in_fTime, l_fValue))
      {
         for (UINT32 i = 0; i < m_vParams.size(); ++i)
            *m_vParams[i].m_pParam = l_fValue;
         return true;
      }
   }
   return false;
}

bool GAnimationMultiple::Push_Animation(REAL32 in_fTime, REAL32& out_fValue)
{
   if (m_pAnim)
      return m_pAnim->Push_Animation(in_fTime, out_fValue);
   return false;
}

CGFX_Animation_Itf* GAnimationMultiple::Animation() const
{
   return m_pAnim;
}

void GAnimationMultiple::Animation(CGFX_Animation_Itf* in_pNewAnim)
{
   SAFE_RELEASE(m_pAnim);
   if (in_pNewAnim)
   {
      m_pAnim = in_pNewAnim;
      m_pAnim->Inc_Ref();
   }
}

UINT32 GAnimationMultiple::AddParamConnection(CGFX_Animated_Obj_Itf* in_pObject,
                                              EParameter_Type in_eParamType)
{
   if (in_pObject)
   {
      GParamInfo l_Param;
      l_Param.m_eType = in_eParamType;
      l_Param.m_iCustomID = INVALID_INDEX;
      l_Param.m_pObject = in_pObject;
      l_Param.m_pParam = &in_pObject->Parameter(in_eParamType);
      in_pObject->Set_Animated(l_Param.m_eType);
      m_vParams.push_back(l_Param);
      return static_cast<UINT32>(m_vParams.size() - 1);
   }
   return INVALID_INDEX;
}

UINT32 GAnimationMultiple::AddParamConnection(CGFX_Animated_Obj_Itf* in_pObject,
                                              const GString& in_sParamName)
{
   if (in_pObject)
   {
      GParamInfo l_Param;
      l_Param.m_eType = in_pObject->Parameter_Type(in_sParamName);
      if (l_Param.m_eType == PARAM_CUSTOM)
         l_Param.m_iCustomID = in_pObject->Custom_Parameter_Index(in_sParamName);
      else
         l_Param.m_iCustomID = INVALID_INDEX;
      l_Param.m_pObject = in_pObject;
      l_Param.m_pParam = &in_pObject->Parameter(in_sParamName);
      in_pObject->Set_Animated(l_Param.m_eType);
      m_vParams.push_back(l_Param);
      return static_cast<UINT32>(m_vParams.size() - 1);
   }
   return INVALID_INDEX;
}

UINT32 GAnimationMultiple::AddParamConnectionCustom(CGFX_Animated_Obj_Itf* in_pObject,
                                                    UINT32 in_iIndex)
{
   if (in_pObject)
   {
      GParamInfo l_Param;
      l_Param.m_eType = PARAM_CUSTOM;
      l_Param.m_iCustomID = in_iIndex;
      l_Param.m_pObject = in_pObject;
      l_Param.m_pParam = &in_pObject->Custom_Parameter(in_iIndex);
      in_pObject->Set_Animated(l_Param.m_eType);
      m_vParams.push_back(l_Param);
      return static_cast<UINT32>(m_vParams.size() - 1);
   }
   return INVALID_INDEX;
}

bool GAnimationMultiple::RemoveParamConnection(UINT32 in_iIndex)
{
   if (in_iIndex < m_vParams.size())
   {
      m_vParams.erase(m_vParams.begin() + in_iIndex);
      return true;
   }
   return false;
}

bool GAnimationMultiple::RemoveParamConnection(CGFX_Animated_Obj_Itf* in_pObject,
                                                EParameter_Type in_eParamType)
{
   CGFX_Parameter* l_Param = &in_pObject->Parameter(in_eParamType);
   for (vector<GParamInfo>::iterator i = m_vParams.begin(); i != m_vParams.end(); ++i)
   {
      if (i->m_pObject == in_pObject && i->m_pParam == l_Param)
      {
         m_vParams.erase(i);
         return true;
      }
   }
   return false;
}

void GAnimationMultiple::ClearParamConnections()
{
   m_vParams.clear();
}

CGFX_Parameter& GAnimationMultiple::ConnectedParameter(UINT32 in_iIndex)
{
   return in_iIndex < m_vParams.size() ? *m_vParams[in_iIndex].m_pParam : g_Parameters.Dummy_Parameter();
}

CGFX_Animated_Obj_Itf* GAnimationMultiple::ConnectedObject(UINT32 in_iIndex)
{
   return in_iIndex < m_vParams.size() ? m_vParams[in_iIndex].m_pObject : NULL;
}

EParameter_Type GAnimationMultiple::ConnectedParameterType(UINT32 in_iIndex) const
{
   return in_iIndex < m_vParams.size() ? m_vParams[in_iIndex].m_eType : PARAM_NONE;
}

const GString& GAnimationMultiple::ConnectedParameterName(UINT32 in_iIndex) const
{
   if (in_iIndex >= m_vParams.size())
      return g_Parameters.Get_Parameter_Name(PARAM_NONE);

   const GParamInfo& l_Param = m_vParams[in_iIndex];
   if (l_Param.m_eType == PARAM_CUSTOM)
      return l_Param.m_pObject->Custom_Parameter_Name(l_Param.m_iCustomID);
   return g_Parameters.Get_Parameter_Name(l_Param.m_eType);
}

}
}
