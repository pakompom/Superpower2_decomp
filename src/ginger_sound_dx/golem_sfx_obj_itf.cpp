#include "golem_pch.hpp"

#include "includes/SFX/golem_sfx_obj_itf.h"

CSFX_Obj_TypeID_Manager::CSFX_Obj_TypeID_Manager()
{
}

CSFX_Obj_TypeID_Manager::~CSFX_Obj_TypeID_Manager()
{
    ClearAll();
}

bool CSFX_Obj_TypeID_Manager::Insert(CSFX_Obj_Itf* in_pObj)
{
    if (!in_pObj)
        return false;

    map<UINT32, CSFX_Type_ID_Container>::iterator l_Type;
    if ((l_Type = m_MapTypeObject.find(in_pObj->Type())) == m_MapTypeObject.end())
    {
        m_MapTypeObject.insert(make_pair(in_pObj->Type(), CSFX_Type_ID_Container()));
        l_Type = m_MapTypeObject.find(in_pObj->Type());
    }

    CSFX_Type_ID_Container& l_Objects = l_Type->second;
    if (l_Objects.m_New_ID != 1)
    {
        map<UINT32, CSFX_Type_ID_Node>::const_iterator l_Object;
        if ((l_Object = l_Objects.m_MapID_SFX.find(in_pObj->Id())) != l_Objects.m_MapID_SFX.end())
            return false;
    }

    l_Objects.m_MapID_SFX.insert(make_pair(in_pObj->Id(), CSFX_Type_ID_Node(in_pObj->Handle(), in_pObj)));
    return true;
}

bool CSFX_Obj_TypeID_Manager::Remove(CSFX_Obj_Itf* in_pObj)
{
    if (!in_pObj)
        return false;

    map<UINT32, CSFX_Type_ID_Container>::iterator l_Type;
    if ((l_Type = m_MapTypeObject.find(in_pObj->Type())) == m_MapTypeObject.end())
        return false;

    map<UINT32, CSFX_Type_ID_Node>::const_iterator l_Object;
    if ((l_Object = l_Type->second.m_MapID_SFX.find(in_pObj->Id())) == l_Type->second.m_MapID_SFX.end())
        return false;
    if (in_pObj != l_Object->second.m_ObjectPtr)
        return false;

    l_Type->second.m_MapID_SFX.erase(l_Object);
    return true;
}

CSFX_Obj_Itf* CSFX_Obj_TypeID_Manager::SFX_Obj(CSFX_Obj_Handle in_Handle)
{
    map<UINT32, CSFX_Type_ID_Container>::iterator l_Type = m_MapTypeObject.find(in_Handle.m_Type);
    if (l_Type == m_MapTypeObject.end())
        return NULL;

    map<UINT32, CSFX_Type_ID_Node>::const_iterator l_Object = l_Type->second.m_MapID_SFX.find(in_Handle.m_ID);
    if (l_Object == l_Type->second.m_MapID_SFX.end())
        return NULL;
    return l_Object->second.m_ObjectPtr;
}

UINT32 CSFX_Obj_TypeID_Manager::New_ID(UINT32 in_iType)
{
    map<UINT32, CSFX_Type_ID_Container>::iterator l_Type = m_MapTypeObject.find(in_iType);
    if (l_Type == m_MapTypeObject.end())
        return 1;
    return ++l_Type->second.m_New_ID;
}

bool CSFX_Obj_TypeID_Manager::ClearAll()
{
    for (map<UINT32, CSFX_Type_ID_Container>::iterator l_Type = m_MapTypeObject.begin();
         l_Type != m_MapTypeObject.end(); ++l_Type)
    {
        l_Type->second.m_MapID_SFX.clear();
    }
    return true;
}
