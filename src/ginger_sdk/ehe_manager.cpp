#include "../golem_pch.hpp"
#include "golem_sdk_api.h"

#include "../includes/AI/golem_ehe_action.h"
#include "../includes/AI/golem_ehe_entity.h"
#include "../includes/AI/golem_ehe_manager.h"
#include "../includes/AI/golem_ehe_objective.h"
#include "../includes/AI/golem_ehe_plan.h"
#include "../includes/XML/golem_xml_writer.h"

namespace SDK
{
   namespace EHE
   {
      hash_map<ENTITY_ID, GEntity*> GManager::m_Entities;
      hash_map<OBJECTIVE_ID, GObjective*> GManager::m_Objectives;
      hash_map<ACTION_ID, GAction*> GManager::m_Actions;
      GManager GManager::m_Manager;

      GLogger* GManager::m_pLogger;
      EHE_ITERATION_FUNC_PTR GManager::m_pStartIterationHandlerFunc;
      GEventHandler* GManager::m_pStartIterationHandlerInstance;
      EHE_ITERATION_FUNC_PTR GManager::m_pEndIterationHandlerFunc;
      GEventHandler* GManager::m_pEndIterationHandlerInstance;
      PLAN_CONSTR_FUNCTION GManager::m_pPlanConstrFunc;

      GManager::GManager()
      {
         ClearRegisteredObjects();
         m_pLogger = NULL;
         m_pStartIterationHandlerFunc = NULL;
         m_pStartIterationHandlerInstance = NULL;
         m_pEndIterationHandlerFunc = NULL;
         m_pEndIterationHandlerInstance = NULL;
         m_pPlanConstrFunc = NULL;
      }

      GManager::~GManager()
      {
         Clear();
      }

      void GManager::Clear()
      {
         ClearRegisteredObjects();
         m_pLogger = NULL;
      }

      void GManager::ClearRegisteredObjects()
      {
         DeepCleanKeyedContainer(m_Entities);
         DeepCleanKeyedContainer(m_Objectives);
         DeepCleanKeyedContainer(m_Actions);
      }

      GLogger* GManager::Logger()
      {
         return m_pLogger;
      }

      void GManager::Logger(GLogger* in_pLogger)
      {
         m_pLogger = in_pLogger;
      }

      GEntity* GManager::Entity(ENTITY_ID in_iEntity)
      {
         hash_map<ENTITY_ID, GEntity*>::const_iterator i = m_Entities.find(in_iEntity);
         return i != m_Entities.end() ? i->second : NULL;
      }

      GObjective* GManager::Objective(OBJECTIVE_ID in_iObjective)
      {
         hash_map<OBJECTIVE_ID, GObjective*>::const_iterator i = m_Objectives.find(in_iObjective);
         return i != m_Objectives.end() ? i->second : NULL;
      }

      GAction* GManager::Action(ACTION_ID in_iAction)
      {
         hash_map<ACTION_ID, GAction*>::const_iterator i = m_Actions.find(in_iAction);
         return i != m_Actions.end() ? i->second : NULL;
      }

      const hash_map<ENTITY_ID, GEntity*>& GManager::Entities()
      {
         return m_Entities;
      }

      const hash_map<OBJECTIVE_ID, GObjective*>& GManager::Objectives()
      {
         return m_Objectives;
      }

      const hash_map<ACTION_ID, GAction*>& GManager::Actions()
      {
         return m_Actions;
      }

      void GManager::RemoveEntity(ENTITY_ID in_iEntity)
      {
         hash_map<ENTITY_ID, GEntity*>::iterator i = m_Entities.find(in_iEntity);
         if(i != m_Entities.end())
         {
            delete i->second;
            m_Entities.erase(i);
         }
      }

      void GManager::RemoveObjective(OBJECTIVE_ID in_iObjective)
      {
         hash_map<OBJECTIVE_ID, GObjective*>::iterator i = m_Objectives.find(in_iObjective);
         if(i != m_Objectives.end())
         {
            delete i->second;
            m_Objectives.erase(i);
         }
      }

      void GManager::RemoveAction(ACTION_ID in_iAction)
      {
         hash_map<ACTION_ID, GAction*>::iterator i = m_Actions.find(in_iAction);
         if(i != m_Actions.end())
         {
            delete i->second;
            m_Actions.erase(i);
         }
      }

      void GManager::RegisterEntity(const GEntity& in_Entity)
      {
         RemoveEntity(in_Entity.m_iId);
         GEntity* l_pEntity = new GEntity(in_Entity);
         const ENTITY_ID l_iId = in_Entity.m_iId;
         m_Entities[l_iId] = l_pEntity;
      }

      void GManager::RegisterEntity(ENTITY_ID in_iId, const GString& in_sName,
                                    const GEntity& in_Entity)
      {
         GEntity* l_pEntity = new GEntity(in_Entity);
         l_pEntity->m_iId = in_iId;
         l_pEntity->m_sName = in_sName;
         RemoveEntity(in_iId);
         m_Entities[in_iId] = l_pEntity;
      }

      void GManager::RegisterObjective(const GObjective& in_Objective)
      {
         RemoveObjective(in_Objective.m_iId);
         const OBJECTIVE_ID l_iId = in_Objective.m_iId;
         GObjective*& l_pObjective = m_Objectives[l_iId];
         l_pObjective = in_Objective.Clone();
      }

      void GManager::RegisterObjective(OBJECTIVE_ID in_iId, const GString& in_sName,
                                       bool in_bConditionOnly, const GObjective& in_Objective)
      {
         GObjective* l_pObjective = in_Objective.Clone();
         l_pObjective->m_iId = in_iId;
         l_pObjective->m_sName = in_sName;
         l_pObjective->m_bConditionOnly = in_bConditionOnly;
         RemoveObjective(in_iId);
         m_Objectives[in_iId] = l_pObjective;
      }

      void GManager::RegisterAction(const GAction& in_Action)
      {
         RemoveAction(in_Action.m_iId);
         const ACTION_ID l_iId = in_Action.m_iId;
         GAction*& l_pAction = m_Actions[l_iId];
         l_pAction = in_Action.Clone();
      }

      void GManager::RegisterAction(ACTION_ID in_iId, const GString& in_sName,
                                    const GAction& in_Action)
      {
         GAction* l_pAction = in_Action.Clone();
         l_pAction->m_iId = in_iId;
         l_pAction->m_sName = in_sName;
         RemoveAction(in_iId);
         m_Actions[in_iId] = l_pAction;
      }

      void GManager::RegisterPlanCreationFunc(PLAN_CONSTR_FUNCTION in_pFunc)
      {
         m_pPlanConstrFunc = in_pFunc;
      }

      GPlan* GManager::CreateNewPlan()
      {
         return m_pPlanConstrFunc ? m_pPlanConstrFunc() : new GPlan();
      }

      void GManager::RegisterStartIterationHandler(GEventHandler* in_pHandler,
                                                   EHE_ITERATION_FUNC_PTR in_pFunc)
      {
         m_pStartIterationHandlerFunc = in_pFunc;
         m_pStartIterationHandlerInstance = in_pHandler;
      }

      void GManager::RegisterEndIterationHandler(GEventHandler* in_pHandler,
                                                 EHE_ITERATION_FUNC_PTR in_pFunc)
      {
         m_pEndIterationHandlerFunc = in_pFunc;
         m_pEndIterationHandlerInstance = in_pHandler;
      }

      bool GManager::NewAIIteration(ENTITY_ID in_iEntity)
      {
         if(m_pStartIterationHandlerFunc && m_pStartIterationHandlerInstance)
            return (m_pStartIterationHandlerInstance->*m_pStartIterationHandlerFunc)(in_iEntity);
         return false;
      }

      bool GManager::EndAIIteration(ENTITY_ID in_iEntity)
      {
         if(m_pEndIterationHandlerInstance && m_pEndIterationHandlerFunc)
            return (m_pEndIterationHandlerInstance->*m_pEndIterationHandlerFunc)(in_iEntity);
         return false;
      }

      void GManager::Iterate(ENTITY_ID in_iEntity, TIME in_iCurrentTime)
      {
         if(!NewAIIteration(in_iEntity))
            return;

         GEntity* l_pEntity = Entity(in_iEntity);
         if(!l_pEntity)
            return;

         Log(GString("EHE iteration") + NEWLINE + "ENTITY: " + l_pEntity->Description() +
             NEWLINE + "TIME: " + GString(in_iCurrentTime));
         l_pEntity->FollowPlans(in_iCurrentTime);
         if(l_pEntity->ObjectiveReviewIsDue(in_iCurrentTime))
         {
            l_pEntity->ReviewObjectives();
            l_pEntity->ScheduleNextObjectiveReview(in_iCurrentTime);
         }
         EndAIIteration(in_iEntity);
      }

      bool GManager::LoadEntities(const GString& in_sFileName)
      {
         using namespace XMLTags;

         GXMLParser l_Parser;
         GTree<GXMLNode>* l_pTree = l_Parser.Parse(in_sFileName);
         if(!l_pTree)
         {
            Log("GManager::LoadEntities() : Could not parse XML file " + in_sFileName, MSGTYPE_ERROR);
            return false;
         }

         GTreeNode<GXMLNode>* l_pRoot = l_pTree->Root();
         GEntity l_Defaults;
         CXML_Util l_Reader;
         GTreeNode<GXMLNode>* l_pDefaultNode = l_Reader.Search_Node(l_pRoot, DEFAULT_SETTINGS, GString(), NULL, 1);
         if(l_pDefaultNode)
            l_Defaults.ReadInXMLNode(*l_pDefaultNode);

         GTreeNode<GXMLNode>* l_pEntities = l_Reader.Search_Node(l_pRoot, ENTITY_LIST, GString(), NULL, 1);
         if(l_pEntities)
         {
            GTreeNode<GXMLNode>* l_pChild = l_pEntities->FirstChild();
            while(l_pChild)
            {
               const GXMLNode& l_Node = l_pChild->Data();
               if(l_Node.m_sName == ENTITY)
               {
                  GEntity l_Entity(l_Defaults);
                  GString l_sId;
                  if(l_Node.Attribute(ID, l_sId))
                     l_Entity.m_iId = l_sId.ToINT32();
                  GString l_sName;
                  if(l_Node.Attribute(NAME, l_sName))
                     l_Entity.m_sName = l_sName;
                  l_Entity.ReadInXMLNode(*l_pChild);
                  RegisterEntity(l_Entity);
               }
               l_pChild = l_pEntities->NextChild();
            }
         }

         delete l_pTree;
         return true;
      }

      void GManager::WriteEntities(const GString& in_sFileName)
      {
         using namespace XMLTags;

         GTree<GXMLNode> l_Tree;
         GTreeNode<GXMLNode>* l_pRoot = l_Tree.Root();
         l_pRoot->Data().m_sName = ENTITY_LIST;
         map<ENTITY_ID, GEntity*> l_Entities;
         for(hash_map<ENTITY_ID, GEntity*>::const_iterator i = m_Entities.begin();
              i != m_Entities.end(); ++i)
            l_Entities[i->first] = i->second;
         for(map<ENTITY_ID, GEntity*>::iterator i = l_Entities.begin(); i != l_Entities.end(); ++i)
         {
            GTreeNode<GXMLNode>* l_pEntity = new GTreeNode<GXMLNode>();
            l_pEntity->Data().m_sName = ENTITY;
            i->second->WriteToXMLNode(*l_pEntity);
            l_pRoot->AddChild(l_pEntity);
         }

         GXMLWriter l_Writer;
         l_Writer.write(in_sFileName, l_pRoot);
      }
   }
}
