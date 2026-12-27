#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"

namespace SDK
{
   GGenericNetworkClient::GGenericNetworkClient()
   {
      m_fPing = 0.0;
      m_tcpTool = NULL;
      m_connected = false;
      m_bIsReceivingThreadRunning = false;
      const GString l_sMacAddress("");
      m_MacAddress = l_sMacAddress;
   }

   GGenericNetworkClient::~GGenericNetworkClient()
   {
      SAFE_DELETE(m_tcpTool);
   }

   GAME_MSG GGenericNetworkClient::Initialize()
   {
      if(!m_tcpTool->Send(reinterpret_cast<const INT8*>(&m_iId), sizeof(m_iId)))
      {
         const GString l_sError(m_tcpTool->LastErrorMessage());
         g_Joshua.Log(l_sError, MSGTYPE_ERROR);
      }
      return GAME_OK;
   }

   GAME_MSG GGenericNetworkClient::Iterate(void*)
   {
      return GAME_OK;
   }

   GAME_MSG GGenericNetworkClient::Shutdown()
   {
      Terminate(false);
      m_tcpTool->Close();
      SAFE_DELETE(m_tcpTool);
      return GAME_OK;
   }

   bool GGenericNetworkClient::Set_Socket(INT32 in_iSocket)
   {
      m_tcpTool = new GSimpleNetwork(in_iSocket);
      m_connected = true;
      return true;
   }

   void GGenericNetworkClient::Send(const INT8* in_pDataToSend, UINT32 in_iDataSize)
   {
      if(!m_tcpTool->Send(in_pDataToSend, in_iDataSize))
      {
         const GString l_sError(m_tcpTool->LastErrorMessage());
         g_Joshua.Log(l_sError, MSGTYPE_ERROR);
      }
   }

   GAME_MSG GGenericNetworkClient::SendEventToRealClient(GGameEventSPtr in_Event)
   {
      if(in_Event->m_iSource == Id())
         return GAME_OK;

      INT32 l_iSize = 0;
      GSPtrINT8 l_Data = g_Joshua.GameEventToStream(in_Event, l_iSize);
      if(!m_tcpTool->GetSocket())
         return GAME_ERROR_CONNECTION_LOST;

      if(!m_tcpTool->Send(l_Data.get(), l_iSize))
      {
         g_Joshua.Log(m_tcpTool->LastErrorMessage(), MSGTYPE_ERROR);
         m_tcpTool->Close();
         g_Joshua.Log("Couldnt send the game event through the network, GGenericNetworkClient::SendEventToRealClient ",
                      MSGTYPE_ERROR);
         m_connected = false;
         return GAME_ERROR_CONNECTION_LOST;
      }
      return GAME_OK;
   }

   void GGenericNetworkClient::Process(void*)
   {
      g_Joshua.Log(GString(L"Processing Client Messages : ") + GString(m_iId));
      m_bIsReceivingThreadRunning = true;
      while(m_status != e_Thread_Terminating)
      {
         INT32 l_iPacketSize;
         {
            INT32 l_iHeaderSize = sizeof(INT32);
            GSPtrINT8 l_Header = m_tcpTool->ReceiveLen(l_iHeaderSize);
            if(!l_Header.get())
            {
               g_Joshua.Log(m_tcpTool->LastErrorMessage(), MSGTYPE_ERROR);
               m_connected = false;
               break;
            }
            l_iPacketSize = *reinterpret_cast<const INT32*>(l_Header.get()) - sizeof(INT32);
         }

         INT32 l_iBytesToRead = l_iPacketSize;
         GSPtrINT8 l_Data = m_tcpTool->ReceiveLen(l_iBytesToRead);
         if(!l_Data.get())
         {
            g_Joshua.Log(m_tcpTool->LastErrorMessage(), MSGTYPE_ERROR);
            m_connected = false;
            break;
         }
         if(l_iBytesToRead < l_iPacketSize)
         {
            g_Joshua.Log("Received less than what we were supposed to read, something is wrong", MSGTYPE_ERROR);
            continue;
         }

         GGameEventSPtr l_Event = g_Joshua.StreamToGameEvent(l_Data, l_iPacketSize);
         if(l_Event->m_iSource == Id())
            g_Joshua.RaiseEvent(l_Event);
      }
      m_status = e_Thread_Inactive;
      m_bIsReceivingThreadRunning = false;
   }

   bool GGenericNetworkClient::IsReceivingThreadRunning()
   {
      return m_bIsReceivingThreadRunning;
   }

   void GGenericNetworkClient::InternetAddress(const sockaddr_in& in_Address)
   {
      m_InternetAddress = in_Address;
   }

   const sockaddr_in& GGenericNetworkClient::InternetAddress()
   {
      return m_InternetAddress;
   }

   void GGenericNetworkClient::MacAddress(GString& in_sMacAddress)
   {
      m_MacAddress = in_sMacAddress;
   }

   const GString& GGenericNetworkClient::MacAddress()
   {
      return m_MacAddress;
   }

   void GGenericNetworkClient::UpdatePing(REAL64 in_fNewPingValue)
   {
      m_fPing = in_fNewPingValue;
   }

   REAL64 GGenericNetworkClient::Ping() const
   {
      return m_fPing;
   }
}
