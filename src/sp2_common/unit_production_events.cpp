#include "golem_pch.hpp"

namespace SP2
{
namespace Event
{
GBuildUnitOrder::GBuildUnitOrder()
{
   m_iDesignID = 0;
   m_iBuildingCountryID = 0;
   m_iDestinationCountryID = 0;
   m_iQuantity = 0;
   m_ePriority = EUnitProductionPriority::Low;
}

GBuildUnitOrder::~GBuildUnitOrder()
{
}

SDK::GGameEventSPtr GBuildUnitOrder::New()
{
   return SDK::GGameEventSPtr(new GBuildUnitOrder);
}

bool GBuildUnitOrder::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << m_iDesignID;
   out_Obj << m_iBuildingCountryID;
   out_Obj << m_iDestinationCountryID;
   out_Obj << m_iQuantity;
   out_Obj << m_iProductionSpeed;
   out_Obj << m_ePriority;
   return true;
}

bool GBuildUnitOrder::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   in_Obj >> m_iDesignID;
   in_Obj >> m_iBuildingCountryID;
   in_Obj >> m_iDestinationCountryID;
   in_Obj >> m_iQuantity;
   in_Obj >> m_iProductionSpeed;
   in_Obj >> m_ePriority;
   return true;
}

GChangeUnitOrder::GChangeUnitOrder()
{
   m_iOrderId = 0;
   m_bCancelOrder = false;
   m_eNewPriority = EUnitProductionPriority::OnHold;
   m_iCountryId = 0;
}

GChangeUnitOrder::~GChangeUnitOrder()
{
}

SDK::GGameEventSPtr GChangeUnitOrder::New()
{
   return SDK::GGameEventSPtr(new GChangeUnitOrder);
}

bool GChangeUnitOrder::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << m_iOrderId;
   out_Obj << m_bCancelOrder;
   out_Obj << m_eNewPriority;
   out_Obj << m_iCountryId;
   return true;
}

bool GChangeUnitOrder::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   in_Obj >> m_iOrderId;
   in_Obj >> m_bCancelOrder;
   in_Obj >> m_eNewPriority;
   in_Obj >> m_iCountryId;
   return true;
}

SDK::GGameEventSPtr GUpdateUnitOrderStatus::New()
{
   return SDK::GGameEventSPtr(new GUpdateUnitOrderStatus);
}

bool GUpdateUnitOrderStatus::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << (UINT32)m_ProductionStatusList.size();
   for(list<GUnitProductionStatus>::const_iterator l_It = m_ProductionStatusList.begin();
       l_It != m_ProductionStatusList.end(); ++l_It)
   {
      out_Obj << l_It->m_ePriority;
      out_Obj << l_It->m_fProgress;
      out_Obj << l_It->m_iDaysLeft;
      out_Obj << l_It->m_iDesignID;
      out_Obj << l_It->m_iQuantity;
      out_Obj << l_It->m_iRequestID;
      out_Obj << l_It->m_bIsUnitBeingBuilt;
      out_Obj << l_It->m_iBuildingCountry;
      out_Obj << l_It->m_iPayingCountry;
   }
   out_Obj << m_fProductionCapacity;
   return true;
}

bool GUpdateUnitOrderStatus::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   UINT32 l_iListSize;
   in_Obj >> l_iListSize;
   for(UINT32 i = 0; i < l_iListSize; ++i)
   {
      GUnitProductionStatus l_ProductionStatus;
      in_Obj >> l_ProductionStatus.m_ePriority;
      in_Obj >> l_ProductionStatus.m_fProgress;
      in_Obj >> l_ProductionStatus.m_iDaysLeft;
      in_Obj >> l_ProductionStatus.m_iDesignID;
      in_Obj >> l_ProductionStatus.m_iQuantity;
      in_Obj >> l_ProductionStatus.m_iRequestID;
      in_Obj >> l_ProductionStatus.m_bIsUnitBeingBuilt;
      in_Obj >> l_ProductionStatus.m_iBuildingCountry;
      in_Obj >> l_ProductionStatus.m_iPayingCountry;
      m_ProductionStatusList.push_back(l_ProductionStatus);
   }
   in_Obj >> m_fProductionCapacity;
   return true;
}

SDK::GGameEventSPtr GRequestProductionQueue::New()
{
   return SDK::GGameEventSPtr(new GRequestProductionQueue);
}

SDK::GGameEventSPtr GDeployUnits::New()
{
   return SDK::GGameEventSPtr(new GDeployUnits);
}

bool GDeployUnits::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << m_DeployementCoordinate;
   out_Obj << (UINT32)m_UnitListToDeploy.size();
   for(list<UINT32>::const_iterator l_It = m_UnitListToDeploy.begin();
       l_It != m_UnitListToDeploy.end(); ++l_It)
   {
      out_Obj << *l_It;
   }
   return true;
}

bool GDeployUnits::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   UINT32 l_iTotalUnitToDeploy;
   in_Obj >> m_DeployementCoordinate;
   in_Obj >> l_iTotalUnitToDeploy;
   for(UINT32 i = 0; i < l_iTotalUnitToDeploy; ++i)
   {
      UINT32 l_iUnitID;
      in_Obj >> l_iUnitID;
      m_UnitListToDeploy.push_back(l_iUnitID);
   }
   return true;
}

SDK::GGameEventSPtr GCancelDeployement::New()
{
   return SDK::GGameEventSPtr(new GCancelDeployement);
}

bool GCancelDeployement::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << (UINT32)m_GroupIdListToCancel.size();
   for(list<UINT32>::const_iterator l_It = m_GroupIdListToCancel.begin();
       l_It != m_GroupIdListToCancel.end(); ++l_It)
   {
      out_Obj << *l_It;
   }
   return true;
}

bool GCancelDeployement::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   UINT32 l_iCount;
   in_Obj >> l_iCount;
   for(UINT32 i = 0; i < l_iCount; ++i)
   {
      UINT32 l_iGroupID;
      in_Obj >> l_iGroupID;
      m_GroupIdListToCancel.push_back(l_iGroupID);
   }
   return true;
}

SDK::GGameEventSPtr GSplitUnits::New()
{
   return SDK::GGameEventSPtr(new GSplitUnits);
}

bool GSplitUnits::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << m_iUnitID;
   out_Obj << m_iQty;
   return true;
}

bool GSplitUnits::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   in_Obj >> m_iUnitID;
   in_Obj >> m_iQty;
   return true;
}

SDK::GGameEventSPtr GRequestForeignBuildingCountryList::New()
{
   return SDK::GGameEventSPtr(new GRequestForeignBuildingCountryList);
}

bool GRequestForeignBuildingCountryList::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   return true;
}

bool GRequestForeignBuildingCountryList::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   return true;
}

SDK::GGameEventSPtr GUpdateForeignBuildingCountryList::New()
{
   return SDK::GGameEventSPtr(new GUpdateForeignBuildingCountryList);
}

bool GUpdateForeignBuildingCountryList::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << m_iForeignBuildingCountryList;
   return true;
}

bool GUpdateForeignBuildingCountryList::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   in_Obj >> m_iForeignBuildingCountryList;
   return true;
}

SDK::GGameEventSPtr GRegisterAsBuildingCountry::New()
{
   return SDK::GGameEventSPtr(new GRegisterAsBuildingCountry);
}

bool GRegisterAsBuildingCountry::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << m_bAcceptForeignCountryOrder;
   return true;
}

bool GRegisterAsBuildingCountry::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   in_Obj >> m_bAcceptForeignCountryOrder;
   return true;
}

SDK::GGameEventSPtr GTrainUnitRequest::New()
{
   return SDK::GGameEventSPtr(new GTrainUnitRequest);
}

bool GTrainUnitRequest::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << (UINT32)m_UnitIdListToTrain.size();
   for(list<UINT32>::const_iterator l_It = m_UnitIdListToTrain.begin();
       l_It != m_UnitIdListToTrain.end(); ++l_It)
   {
      out_Obj << *l_It;
   }
   return true;
}

bool GTrainUnitRequest::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   UINT32 l_iCount;
   in_Obj >> l_iCount;
   for(UINT32 i = 0; i < l_iCount; ++i)
   {
      UINT32 l_iUnitID;
      in_Obj >> l_iUnitID;
      m_UnitIdListToTrain.push_back(l_iUnitID);
   }
   return true;
}

SDK::GGameEventSPtr GDisbandUnitRequest::New()
{
   return SDK::GGameEventSPtr(new GDisbandUnitRequest);
}

bool GDisbandUnitRequest::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << (UINT32)m_UnitIdListToDisband.size();
   for(list<UINT32>::const_iterator l_It = m_UnitIdListToDisband.begin();
       l_It != m_UnitIdListToDisband.end(); ++l_It)
   {
      out_Obj << *l_It;
   }
   return true;
}

bool GDisbandUnitRequest::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   UINT32 l_iCount;
   in_Obj >> l_iCount;
   for(UINT32 i = 0; i < l_iCount; ++i)
   {
      UINT32 l_iUnitID;
      in_Obj >> l_iUnitID;
      m_UnitIdListToDisband.push_back(l_iUnitID);
   }
   return true;
}

SDK::GGameEventSPtr GRequestForSaleUnitList::New()
{
   return SDK::GGameEventSPtr(new GRequestForSaleUnitList);
}

bool GRequestForSaleUnitList::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   return true;
}

bool GRequestForSaleUnitList::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   return true;
}

SDK::GGameEventSPtr GUpdateForSaleUnitList::New()
{
   return SDK::GGameEventSPtr(new GUpdateForSaleUnitList);
}

bool GUpdateForSaleUnitList::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << (UINT32)m_ForSaleUnitIdList.size();
   for(list<UINT32>::const_iterator l_It = m_ForSaleUnitIdList.begin();
       l_It != m_ForSaleUnitIdList.end(); ++l_It)
   {
      out_Obj << *l_It;
   }
   return true;
}

bool GUpdateForSaleUnitList::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   UINT32 l_iCount;
   in_Obj >> l_iCount;
   for(UINT32 i = 0; i < l_iCount; ++i)
   {
      UINT32 l_iUnitID;
      in_Obj >> l_iUnitID;
      m_ForSaleUnitIdList.push_back(l_iUnitID);
   }
   return true;
}

SDK::GGameEventSPtr GTransfertUnit::New()
{
   return SDK::GGameEventSPtr(new GTransfertUnit);
}

bool GTransfertUnit::Serialize(GIBuffer& out_Obj) const
{
   if(!SDK::Event::GGameEvent::Serialize(out_Obj))
      return false;

   out_Obj << m_bForSale;
   out_Obj << m_iUnitId;
   out_Obj << m_iQty;
   return true;
}

bool GTransfertUnit::Unserialize(GOBuffer& in_Obj)
{
   if(!SDK::Event::GGameEvent::Unserialize(in_Obj))
      return false;

   in_Obj >> m_bForSale;
   in_Obj >> m_iUnitId;
   in_Obj >> m_iQty;
   return true;
}
}
}
