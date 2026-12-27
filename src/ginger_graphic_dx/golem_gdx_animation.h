#ifndef GOLEM_GDX_ANIMATION_H
#define GOLEM_GDX_ANIMATION_H

#include "includes/GFX/golem_gfx_action_itf.h"
#include "includes/GFX/golem_gfx_animation_constant_itf.h"
#include "includes/GFX/golem_gfx_animation_cubic_itf.h"
#include "includes/GFX/golem_gfx_animation_linear_itf.h"
#include "includes/GFX/golem_gfx_animation_static_itf.h"

class CGDX_Action : public CGFX_Action_Itf
{
public:
   CGDX_Action();
   ~CGDX_Action();

   bool Length(REAL32 in_Length);
   REAL32 Length();
   bool Update_Animations(REAL32 in_Time);
   bool Add_Animation(CGFX_Animation_Itf* in_Animation);
   bool Remove_Animation(CGFX_Animation_Itf* in_Animation);
   bool Remove_Animation_At(UINT32 in_Index);
   bool Clear_Animations();
   UINT32 Get_Nb_Animations();
   CGFX_Animation_Itf* Get_Animation(UINT32 in_Index);
   UINT32 Get_Animation_Index(CGFX_Animation_Itf* in_Animation);

private:
   REAL32 m_Length;
   vector<CGFX_Animation_Itf*> m_Animations;
};

class CGDX_Animation_Static : public CGFX_Animation_Static_Itf
{
public:
   CGDX_Animation_Static();

   UINT32 Get_Data_Pitch() const;
   UINT32 Get_Data_Value_Offset() const;
   UINT32 Get_Data_Size() const;
   UINT32 Get_Nb_Data_Keys() const;
   bool Fill_Data(UINT8* out_DataArray) const;
   bool Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize);
   bool Setup();
   bool Push_Animation(REAL32 in_Time, REAL32& out_Value);
   bool Set_Value(REAL32 in_StaticValue);
   REAL32 Get_Value() const;
   REAL32& Value();

private:
   REAL32 m_Value;
};

class CGDX_Animation_Constant : public CGFX_Animation_Constant_Itf
{
public:
   CGDX_Animation_Constant();
   ~CGDX_Animation_Constant();

   UINT32 Get_Data_Pitch() const;
   UINT32 Get_Data_Value_Offset() const;
   UINT32 Get_Data_Size() const;
   UINT32 Get_Nb_Data_Keys() const;
   bool Fill_Data(UINT8* out_DataArray) const;
   bool Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize);
   bool Setup();
   bool Push_Animation(REAL32 in_Time, REAL32& out_Value);

   bool Setup_Keys(CGFX_Key_Constant* in_Keys, UINT32 in_NbKeys);
   UINT32 Add_Key(CGFX_Key_Constant in_Key);
   bool Remove_Key(UINT32 in_Index);
   UINT32 Get_Nb_Keys() const;
   bool Clear_Keys();
   bool Fill_Array_Keys(CGFX_Key_Constant* out_KeyArray) const;
   bool Get_Key(UINT32 in_Index, CGFX_Key_Constant& out_Key) const;
   bool Set_Key(UINT32 in_Index, CGFX_Key_Constant& in_Key);
   CGFX_Key_Constant& Key(UINT32 in_Index);

private:
   vector<CGFX_Key_Constant> m_Keys;
};

class CGDX_Animation_Linear : public CGFX_Animation_Linear_Itf
{
public:
   CGDX_Animation_Linear();
   ~CGDX_Animation_Linear();

   UINT32 Get_Data_Pitch() const;
   UINT32 Get_Data_Value_Offset() const;
   UINT32 Get_Data_Size() const;
   UINT32 Get_Nb_Data_Keys() const;
   bool Fill_Data(UINT8* out_DataArray) const;
   bool Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize);
   bool Setup();
   bool Push_Animation(REAL32 in_Time, REAL32& out_Value);

   bool Setup_Keys(CGFX_Key_Linear* in_Keys, UINT32 in_NbKeys);
   UINT32 Add_Key(CGFX_Key_Linear in_Key);
   bool Remove_Key(UINT32 in_Index);
   UINT32 Get_Nb_Keys() const;
   bool Clear_Keys();
   bool Fill_Array_Keys(CGFX_Key_Linear* out_KeyArray) const;
   bool Get_Key(UINT32 in_Index, CGFX_Key_Linear& out_Key) const;
   bool Set_Key(UINT32 in_Index, CGFX_Key_Linear& in_Key);
   CGFX_Key_Linear& Key(UINT32 in_Index);

private:
   vector<CGFX_Key_Linear> m_Keys;
};

class CGDX_Animation_Cubic : public CGFX_Animation_Cubic_Itf
{
public:
   CGDX_Animation_Cubic();
   ~CGDX_Animation_Cubic();

   UINT32 Get_Data_Pitch() const;
   UINT32 Get_Data_Value_Offset() const;
   UINT32 Get_Data_Size() const;
   UINT32 Get_Nb_Data_Keys() const;
   bool Fill_Data(UINT8* out_DataArray) const;
   bool Setup_Data(UINT8* in_DataArray, UINT32 in_DataSize);
   bool Setup();
   bool Push_Animation(REAL32 in_Time, REAL32& out_Value);

   bool Setup_Keys(CGFX_Key_Cubic* in_Keys, UINT32 in_NbKeys);
   UINT32 Add_Key(CGFX_Key_Cubic in_Key);
   bool Remove_Key(UINT32 in_Index);
   UINT32 Get_Nb_Keys() const;
   bool Clear_Keys();
   bool Fill_Array_Keys(CGFX_Key_Cubic* out_KeyArray) const;
   bool Get_Key(UINT32 in_Index, CGFX_Key_Cubic& out_Key) const;
   bool Set_Key(UINT32 in_Index, CGFX_Key_Cubic& in_Key);
   CGFX_Key_Cubic& Key(UINT32 in_Index);

private:
   vector<CGFX_Key_Cubic> m_Keys;

   struct GBezierSegment
   {
      REAL32 m_Time[4];
      REAL32 m_Value[4];
   };

   vector<GBezierSegment> m_Segments;
   UINT32 m_iLastSegment;
};

#endif
