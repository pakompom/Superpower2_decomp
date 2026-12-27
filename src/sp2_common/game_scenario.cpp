#include "golem_pch.hpp"
#include "sp2_game_scenario.h"

namespace SP2
{
GGameScenario::GGameScenario()
{
    m_Name = "";
    m_Title = "";
    m_Description = "";
    m_iCountryToPlay = 0;
    m_bGameCompleted = false;
}

GGameScenario::~GGameScenario()
{
}

void GGameScenario::Name(const GString& in_Name)
{
    m_Name = in_Name;
}

const GString& GGameScenario::Name() const
{
    return m_Name;
}

void GGameScenario::Title(const GString& in_Title)
{
    m_Title = in_Title;
}

const GString& GGameScenario::Title()
{
    return m_Title;
}

void GGameScenario::Description(const GString& in_Description)
{
    m_Description = in_Description;
}

const GString& GGameScenario::Description()
{
    return m_Description;
}

void GGameScenario::Tips(const GString& in_Tips)
{
    m_Tips = in_Tips;
}

const GString& GGameScenario::Tips()
{
    return m_Tips;
}

void GGameScenario::Country(UINT32 in_iCountryID)
{
    m_iCountryToPlay = in_iCountryID;
}

UINT32 GGameScenario::Country()
{
    return m_iCountryToPlay;
}

void GGameScenario::AddObjective(GGameObjective* in_pObjective)
{
    m_ObjectviesToComplete.push_back(in_pObjective);
}

const list<GGameObjective*>& GGameScenario::Objectives()
{
    return m_ObjectviesToComplete;
}

void GGameScenario::CompletedObjective(UINT32 in_iObjectiveId, EObjectiveStatus::Enum in_eObjectiveStatus)
{
    switch(in_eObjectiveStatus)
    {
    case EObjectiveStatus::NotReached:
    case EObjectiveStatus::TimedOut:
        m_bGameCompleted = false;
        break;
    case EObjectiveStatus::Reached:
    case EObjectiveStatus::AlwaysReached:
        // BUG: Even the successful statuses clear the scenario completion flag.
        m_bGameCompleted = false;
        break;
    default:
        gassert(false, "Unhandled case");
    }

    for(list<GGameObjective*>::iterator l_It = m_ObjectviesToComplete.begin();
        l_It != m_ObjectviesToComplete.end(); ++l_It)
    {
        GGameObjective* l_pObjective = *l_It;
        if(l_pObjective->m_Id == in_iObjectiveId)
            l_pObjective->m_eObjectiveStatus = in_eObjectiveStatus;
        else
        {
            switch(l_pObjective->m_eObjectiveStatus)
            {
            case EObjectiveStatus::NotReached:
            case EObjectiveStatus::TimedOut:
                m_bGameCompleted = false;
                break;
            case EObjectiveStatus::Reached:
            case EObjectiveStatus::AlwaysReached:
                break;
            default:
                gassert(false, "Unhandled case");
            }
        }
    }
}

bool GGameScenario::IsComplete()
{
    return m_bGameCompleted;
}

void GGameScenario::ClearObjectives()
{
    m_ObjectviesToComplete.clear();
}

void GGameScenario::SetObjectives(vector<GGameObjective>& in_NewObjectives)
{
    for(UINT32 i = 0; i < in_NewObjectives.size(); ++i)
        m_ObjectviesToComplete.push_back(&in_NewObjectives[i]);
}

bool GGameScenario::Serialize(GIBuffer& out_Buffer) const
{
    out_Buffer << m_Name << m_Title << m_Description << m_Tips << m_iCountryToPlay;
    out_Buffer << (UINT32)m_ObjectviesToComplete.size();
    for(list<GGameObjective*>::const_iterator l_It = m_ObjectviesToComplete.begin();
        l_It != m_ObjectviesToComplete.end(); ++l_It)
        (*l_It)->Serialize(out_Buffer);
    return true;
}

bool GGameScenario::Unserialize(GOBuffer& in_Buffer)
{
    in_Buffer >> m_Name >> m_Title >> m_Description >> m_Tips >> m_iCountryToPlay;
    UINT32 l_iObjectiveCount;
    in_Buffer >> l_iObjectiveCount;
    for(UINT32 i = 0; i < l_iObjectiveCount; ++i)
    {
        GGameObjective* l_pObjective = new GGameObjective;
        l_pObjective->Unserialize(in_Buffer);
        m_ObjectviesToComplete.push_back(l_pObjective);
    }
    return true;
}
}
