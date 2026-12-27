#include "golem_pch.hpp"

#include "golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_animation_itf.h"

CGFX_Animation_Itf::CGFX_Animation_Itf(UINT32 in_Type)
   : CGFX_Obj_Itf(in_Type), m_ConnectedObject(NULL), m_ParamType(GFX::PARAM_NONE),
     m_ParamIndex(INVALID_INDEX), m_Parameter(&GFX::g_Parameters.Dummy_Parameter())
{
}

bool CGFX_Animation_Itf::Connect(CGFX_Animated_Obj_Itf* in_Object, GFX::EParameter_Type in_ParamType)
{
   m_ParamIndex = INVALID_INDEX;
   if (in_Object)
   {
      m_ParamType = in_ParamType;
      m_ConnectedObject = in_Object;
      m_Parameter = &in_Object->Parameter(in_ParamType);
      in_Object->Set_Animated(in_ParamType);
   }
   else
   {
      m_ParamType = GFX::PARAM_NONE;
      m_ConnectedObject = NULL;
      m_Parameter = &GFX::g_Parameters.Dummy_Parameter();
   }
   return true;
}

bool CGFX_Animation_Itf::Connect(CGFX_Animated_Obj_Itf* in_Object, const GString& in_ParamName)
{
   if (in_Object)
   {
      m_ParamType = in_Object->Parameter_Type(in_ParamName);
      if (m_ParamType == GFX::PARAM_CUSTOM)
         m_ParamIndex = in_Object->Custom_Parameter_Index(in_ParamName);
      else
         m_ParamIndex = INVALID_INDEX;
      m_ConnectedObject = in_Object;
      m_Parameter = &in_Object->Parameter(in_ParamName);
      in_Object->Set_Animated(m_ParamType);
   }
   else
   {
      m_ParamType = GFX::PARAM_NONE;
      m_ConnectedObject = NULL;
      m_Parameter = &GFX::g_Parameters.Dummy_Parameter();
      m_ParamIndex = INVALID_INDEX;
   }
   return true;
}

bool CGFX_Animation_Itf::Connect_Custom(CGFX_Animated_Obj_Itf* in_Object, UINT32 in_Index)
{
   if (in_Object)
   {
      m_ParamIndex = in_Index;
      m_ParamType = GFX::PARAM_CUSTOM;
      m_ConnectedObject = in_Object;
      m_Parameter = &in_Object->Custom_Parameter(in_Index);
      in_Object->Set_Animated(m_ParamType);
   }
   else
   {
      m_ParamType = GFX::PARAM_NONE;
      m_ConnectedObject = NULL;
      m_Parameter = &GFX::g_Parameters.Dummy_Parameter();
      m_ParamIndex = INVALID_INDEX;
   }
   return true;
}

CGFX_Parameter& CGFX_Animation_Itf::Connected_Parameter()
{
   return *m_Parameter;
}

CGFX_Animated_Obj_Itf* CGFX_Animation_Itf::Get_Connected_Object()
{
   return m_ConnectedObject;
}

GFX::EParameter_Type CGFX_Animation_Itf::Get_Connected_Parameter_Type() const
{
   return m_ParamType;
}

const GString& CGFX_Animation_Itf::Get_Connected_Parameter_Name() const
{
   if (m_ParamType == GFX::PARAM_CUSTOM)
      return m_ConnectedObject->Custom_Parameter_Name(m_ParamIndex);
   return GFX::g_Parameters.Get_Parameter_Name(m_ParamType);
}

UINT32 CGFX_Animation_Itf::Get_Data_Pitch() const
{
   return 0;
}

UINT32 CGFX_Animation_Itf::Get_Data_Value_Offset() const
{
   return 0;
}

UINT32 CGFX_Animation_Itf::Get_Data_Size() const
{
   return 0;
}

UINT32 CGFX_Animation_Itf::Get_Nb_Data_Keys() const
{
   return 0;
}

bool CGFX_Animation_Itf::Fill_Data(UINT8* out_DataArray) const
{
   return true;
}

bool CGFX_Animation_Itf::Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize)
{
   return true;
}

bool CGFX_Animation_Itf::Push_Animation(REAL32 in_Time)
{
   Push_Animation(in_Time, m_Parameter->m_Value);
   return true;
}
