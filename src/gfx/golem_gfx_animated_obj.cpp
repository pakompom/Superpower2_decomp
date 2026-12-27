#include "golem_pch.hpp"

#include "golem_gfx_objects.h"
#include "includes/GFX/golem_gfx_animation_itf.h"

namespace GFX
{
   const wchar_t* PARAM_NAMES[PARAM_CUSTOM] = {
      L"", L"Visibility", L"Active", L"Translation.X",
      L"Translation.Y", L"Translation.Z", L"Rotation.X", L"Rotation.Y",
      L"Rotation.Z", L"Scale.X", L"Scale.Y", L"Scale.Z",
      L"Position.X", L"Position.Y", L"Size.X", L"Size.Y",
      L"Fov", L"AspectRatio", L"NearPlane", L"FarPlane",
      L"LookAt.X", L"LookAt.Y", L"LookAt.Z", L"UpVector.X",
      L"UpVector.Y", L"UpVector.Z", L"Falloff", L"Range",
      L"AttenuationConstant", L"AttenuationLinear", L"AttenuationSquared", L"Color.R",
      L"Color.G", L"Color.B", L"Color.A", L"LightEnable",
      L"LightSpecularEnable", L"Diffuse.R", L"Diffuse.G", L"Diffuse.B",
      L"Diffuse.A", L"Specular.R", L"Specular.G", L"Specular.B",
      L"Specular.A", L"SpecularPower", L"Emissive.R", L"Emissive.G",
      L"Emissive.B", L"Emissive.A", L"Ambient.R", L"Ambient.G",
      L"Ambient.B", L"Ambient.A", L"GlobalAmbient.R", L"GlobalAmbient.G",
      L"GlobalAmbient.B", L"GlobalAmbient.A", L"ColorFactor.R", L"ColorFactor.G",
      L"ColorFactor.B", L"ColorFactor.A", L"BlendFactor.R", L"BlendFactor.G",
      L"BlendFactor.B", L"BlendFactor.A", L"BorderColor.R", L"BorderColor.G",
      L"BorderColor.B", L"BorderColor.A", L"ClearColor.R", L"ClearColor.G",
      L"ClearColor.B", L"ClearColor.A", L"ClearDepthValue", L"Frame",
      L"DeformationFactor.0", L"DeformationFactor.1", L"DeformationFactor.2", L"DeformationFactor.3",
      L"DeformationFactor.4", L"DeformationFactor.5", L"DeformationFactor.6", L"DeformationFactor.7",
      L"DeformationFactor.8", L"DeformationFactor.9", L"DeformationFactor.10", L"DeformationFactor.11",
      L"DeformationFactor.12", L"DeformationFactor.13", L"DeformationFactor.14", L"DeformationFactor.15",
      L"DeformationFactor.16", L"DeformationFactor.17", L"DeformationFactor.18", L"DeformationFactor.19",
      L"DeformationFactor.20", L"DeformationFactor.21", L"DeformationFactor.22", L"DeformationFactor.23",
      L"DeformationFactor.24", L"DeformationFactor.25", L"DeformationFactor.26", L"DeformationFactor.27",
      L"DeformationFactor.28", L"DeformationFactor.29", L"DeformationFactor.30", L"DeformationFactor.31",
      L"TrackState"
   };

   CGFX_Parameter_Manager g_Parameters;
}

using namespace GFX;

CGFX_Parameter_Manager::CGFX_Parameter_Manager()
{
   m_ParamNames[PARAM_NONE] = PARAM_NAMES[PARAM_NONE];
   for (UINT32 i = 1; i < PARAM_CUSTOM; ++i)
   {
      m_ParamNames[i] = PARAM_NAMES[i];
      m_ParamNameMap.insert(make_pair(m_ParamNames[i], static_cast<EParameter_Type>(i)));
   }
}

CGFX_Parameter& CGFX_Parameter_Manager::Dummy_Parameter()
{
   return m_Dummy;
}

const GString& CGFX_Parameter_Manager::Get_Parameter_Name(EParameter_Type in_Type) const
{
   if (in_Type < PARAM_CUSTOM)
      return m_ParamNames[in_Type];

   return m_ParamNames[PARAM_NONE];
}

EParameter_Type CGFX_Parameter_Manager::Get_Parameter_Type(const GString& in_Name) const
{
   CParamStr_Map::const_iterator l_It = m_ParamNameMap.find(in_Name);
   if (l_It != m_ParamNameMap.end())
      return l_It->second;
   return PARAM_NONE;
}

CGFX_Animated_Obj_Itf::CGFX_Animated_Obj_Itf(UINT32 in_Type)
   : CGFX_Obj_Itf(in_Type)
{
   m_Animated = false;
}

UINT32 CGFX_Animated_Obj_Itf::Get_Nb_Parameters() const
{
   return 0;
}

EParameter_Type CGFX_Animated_Obj_Itf::Parameter_Type(UINT32) const
{
   return PARAM_NONE;
}

EParameter_Type CGFX_Animated_Obj_Itf::Parameter_Type(const GString& in_ParamName) const
{
   EParameter_Type l_Type = g_Parameters.Get_Parameter_Type(in_ParamName);
   if (l_Type == PARAM_NONE && Custom_Parameter_Index(in_ParamName) != INVALID_INDEX)
      return PARAM_CUSTOM;

   return l_Type;
}

const GString& CGFX_Animated_Obj_Itf::Parameter_Name(UINT32 in_Index) const
{
   return g_Parameters.Get_Parameter_Name(Parameter_Type(in_Index));
}

CGFX_Parameter& CGFX_Animated_Obj_Itf::Parameter(UINT32)
{
   return g_Parameters.Dummy_Parameter();
}

CGFX_Parameter& CGFX_Animated_Obj_Itf::Parameter(EParameter_Type)
{
   return g_Parameters.Dummy_Parameter();
}

CGFX_Parameter& CGFX_Animated_Obj_Itf::Parameter(const GString& in_ParamName)
{
   return Parameter(g_Parameters.Get_Parameter_Type(in_ParamName));
}

UINT32 CGFX_Animated_Obj_Itf::Get_Nb_Custom_Parameters() const
{
   return static_cast<UINT32>(m_CustomParams.size());
}

bool CGFX_Animated_Obj_Itf::Clear_Custom_Parameters()
{
   m_CustomParams.clear();
   return true;
}

UINT32 CGFX_Animated_Obj_Itf::Add_Custom_Parameter(const GString& in_ParamName)
{
   if (in_ParamName.empty())
      return INVALID_INDEX;

   const UINT32 l_Count = static_cast<UINT32>(m_CustomParams.size());
   for (UINT32 i = 0; i < l_Count; ++i)
   {
      if (m_CustomParams[i].second.empty())
      {
         m_CustomParams[i].first.Value(0.0f);
         m_CustomParams[i].second = in_ParamName;
         return i;
      }
   }

   m_CustomParams.resize(l_Count + 1);
   m_CustomParams[l_Count].first.Value(0.0f);
   m_CustomParams[l_Count].second = in_ParamName;
   return l_Count;
}

bool CGFX_Animated_Obj_Itf::Remove_Custom_Parameter(UINT32 in_ParamIndex)
{
   if (in_ParamIndex >= m_CustomParams.size())
      return false;

   const GString l_Empty(L"");
   m_CustomParams[in_ParamIndex].second = l_Empty;
   return true;
}

bool CGFX_Animated_Obj_Itf::Remove_Custom_Parameter(const GString& in_ParamName)
{
   // The original loop keeps comparing the first entry after a name miss.
   vector<pair<CGFX_Parameter, GString> >::iterator l_It = m_CustomParams.begin();
   while (l_It != m_CustomParams.end())
   {
      if (l_It->second == in_ParamName)
      {
         const GString l_Empty(L"");
         l_It->second = l_Empty;
         return true;
      }
   }
   return false;
}

UINT32 CGFX_Animated_Obj_Itf::Custom_Parameter_Index(const GString& in_ParamName) const
{
   for (UINT32 i = 0; i < m_CustomParams.size(); ++i)
      if (m_CustomParams[i].second == in_ParamName)
         return i;

   return INVALID_INDEX;
}

const GString& CGFX_Animated_Obj_Itf::Custom_Parameter_Name(UINT32 in_ParamIndex) const
{
   if (in_ParamIndex >= m_CustomParams.size())
      return g_Parameters.Get_Parameter_Name(PARAM_NONE);

   return m_CustomParams[in_ParamIndex].second;
}

CGFX_Parameter& CGFX_Animated_Obj_Itf::Custom_Parameter(UINT32 in_ParamIndex)
{
   return m_CustomParams[in_ParamIndex].first;
}

CGFX_Parameter& CGFX_Animated_Obj_Itf::Custom_Parameter(const GString& in_ParamName)
{
   for (UINT32 i = 0; i < m_CustomParams.size(); ++i)
      if (m_CustomParams[i].second == in_ParamName)
         return m_CustomParams[i].first;

   return g_Parameters.Dummy_Parameter();
}

bool CGFX_Animated_Obj_Itf::Find_Animation()
{
   static const UINT32 l_Types[] = {
      TYPE_ANIMATION_CONSTANT, TYPE_ANIMATION_CUBIC, TYPE_ANIMATION_LINEAR,
      TYPE_ANIMATION_PARTICLE, TYPE_ANIMATION_STATIC, TYPE_UNKNOWN
   };

   for (UINT32 i = 0; i < sizeof(l_Types) / sizeof(l_Types[0]); ++i)
   {
      const UINT32 l_LastId = g_Objects.Last_ID(l_Types[i]);
      for (UINT32 l_Id = 0; l_Id <= l_LastId; ++l_Id)
      {
         CGFX_Animation_Itf* l_Animation =
            static_cast<CGFX_Animation_Itf*>(g_Objects.GFX_Obj(CGFX_Obj_Handle(l_Types[i], l_Id)));
         if (l_Animation && l_Animation->Get_Connected_Object() == this)
            return true;
      }
   }
   return false;
}

bool CGFX_Animated_Obj_Itf::Refresh()
{
   return true;
}

bool CGFX_Animated_Obj_Itf::Connect_Animation(CGFX_Animation_Itf* in_Animation, EParameter_Type in_ParamType)
{
   if (in_Animation->Connect(this, in_ParamType))
   {
      m_Animated = true;
      return true;
   }
   return false;
}

bool CGFX_Animated_Obj_Itf::Connect_Animation(CGFX_Animation_Itf* in_Animation, const GString& in_ParamName)
{
   if (in_Animation->Connect(this, in_ParamName))
   {
      m_Animated = true;
      return true;
   }
   return false;
}

bool CGFX_Animated_Obj_Itf::Connect_Custom_Parameter_Animation(CGFX_Animation_Itf* in_Animation, UINT32 in_ParamIndex)
{
   if (in_Animation->Connect_Custom(this, in_ParamIndex))
   {
      m_Animated = true;
      return true;
   }
   return false;
}
