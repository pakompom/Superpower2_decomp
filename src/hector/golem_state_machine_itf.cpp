#include "golem_pch.hpp"

namespace Hector
{
   GStateMachineItf::GStateMachineItf()
   {
      m_iActualState = -1;
      m_pActualStateCachedPtr = NULL;
   }

   GStateMachineItf::~GStateMachineItf()
   {
   }

   void GStateMachineItf::RegisterState(GState* in_pState, INT32 in_iStateID)
   {
      m_mapStates[in_iStateID] = in_pState;
      in_pState->m_pMachine = this;
   }

   void GStateMachineItf::UnregisterState(INT32 in_iStateID)
   {
      stdext::hash_map<INT32, GState*>::iterator l_It = m_mapStates.find(in_iStateID);
      l_It->second->m_pMachine = NULL;
      m_mapStates.erase(l_It);
   }

   INT32 GStateMachineItf::ActualState() const
   {
      return m_iActualState;
   }

   bool GStateMachineItf::ChangeState(INT32 in_iStateID)
   {
      if(m_pActualStateCachedPtr)
      {
         if(!m_pActualStateCachedPtr->CanTransitTo(in_iStateID))
            return false;
         m_pActualStateCachedPtr->OnExit();
      }

      m_pActualStateCachedPtr = m_mapStates[in_iStateID];
      m_iActualState = in_iStateID;
      m_pActualStateCachedPtr->OnEnter();
      return true;
   }

   void GStateMachineItf::Iterate()
   {
      if(m_pActualStateCachedPtr)
         m_pActualStateCachedPtr->OnIterate();
   }
}
