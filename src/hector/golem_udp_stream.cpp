#include "golem_pch.hpp"

namespace Hector
{
   GUDPStream::GUDPStream() : m_Initialized(false)
   {
   }

   GUDPStream::~GUDPStream()
   {
   }

   bool GUDPStream::Initialize(UINT32 in_iPort)
   {
      if(m_Initialized)
         return true;

      GSimpleNetwork::InitializeWinsock();
      sockaddr_in l_SockAddr = {0};
      m_Socket = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
      if(m_Socket == INVALID_SOCKET)
      {
         GetAndPrintError("UDP socket creation failed");
         return false;
      }

      l_SockAddr.sin_family = AF_INET;
      l_SockAddr.sin_port = htons(static_cast<UINT16>(in_iPort));
      l_SockAddr.sin_addr.s_addr = INADDR_ANY;
      m_Initialized = bind(m_Socket, reinterpret_cast<sockaddr*>(&l_SockAddr), sizeof(l_SockAddr)) != SOCKET_ERROR;
      if(!m_Initialized)
         GetAndPrintError("UDP socket binding failed");

      // BUG: setsockopt is given a BOOL length for a single char.
      char l_bBroadcast = 1;
      setsockopt(m_Socket, SOL_SOCKET, SO_BROADCAST, &l_bBroadcast, sizeof(BOOL));
      return m_Initialized;
   }

   bool GUDPStream::Send(const GOBuffer& in_Buffer, const sockaddr_in& in_DestinationAddr)
   {
      if(!m_Initialized)
      {
         GetAndPrintError("UDP stream not initialized");
         return false;
      }

      UINT32 l_iSize = in_Buffer.Remaining();
      GOBuffer l_Buffer(in_Buffer);
      memcpy(m_DataBuffer, &l_iSize, sizeof(l_iSize));
      l_Buffer.pop(reinterpret_cast<INT8*>(m_DataBuffer + sizeof(l_iSize)), l_iSize);
      int l_iSent = sendto(m_Socket, m_DataBuffer, l_iSize + sizeof(l_iSize), 0,
                           reinterpret_cast<const sockaddr*>(&in_DestinationAddr), sizeof(in_DestinationAddr));
      if(l_iSent <= 0)
      {
         GetAndPrintError("UDP stream not initialized");
         return false;
      }
      return true;
   }

   bool GUDPStream::Recv(GIBuffer& out_Buffer, sockaddr_in& out_From)
   {
      if(!m_Initialized)
         return false;

      int l_RevcFromLength = sizeof(out_From);
      memset(&out_From, 0, sizeof(out_From));
      int l_iReceived = recvfrom(m_Socket, m_DataBuffer, sizeof(m_DataBuffer), 0,
                                 reinterpret_cast<sockaddr*>(&out_From), &l_RevcFromLength);
      if(l_iReceived > 0)
      {
         UINT32 l_iSize = *reinterpret_cast<UINT32*>(m_DataBuffer);
         if(l_iReceived != l_iSize + sizeof(l_iSize) || l_iSize > 512)
            OutputDebugStringW(L"Invalid UDP Packet Received\r\n");
         else
            out_Buffer.push(reinterpret_cast<const INT8*>(m_DataBuffer + sizeof(l_iSize)), l_iSize);
      }
      else if(l_iReceived == SOCKET_ERROR)
      {
         int l_iError = WSAGetLastError();
         if(l_iError != WSAECONNRESET)
            return false;
      }
      return true;
   }

   int GUDPStream::GetAndPrintError(char* ModuleName)
   {
      char* lpMsgBuf = NULL;
      int errorValue = WSAGetLastError();
      if(FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                        NULL, errorValue, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
                        reinterpret_cast<char*>(&lpMsgBuf), 100, NULL))
      {
         m_sLastError = string(ModuleName) + string(" : ") + string(lpMsgBuf);
         LocalFree(lpMsgBuf);
      }
      return errorValue;
   }
}
