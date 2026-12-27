#include "golem_pch.hpp"

namespace Hector
{
   GSimpleNetwork::GSimpleNetwork(int socket)
   {
      m_Socket = socket;
      m_hostname = "";
      m_myIP = "";
   }

   GSimpleNetwork::GSimpleNetwork()
   {
      m_Socket = 0;
      m_hostname = "";
      m_myIP = "";
   }

   GSimpleNetwork::~GSimpleNetwork()
   {
      Close();
   }

   int GSimpleNetwork::FetchHostInfo(UINT16 Port)
   {
      char host[256];
      if(gethostname(host, sizeof(host)) == SOCKET_ERROR)
      {
         GetAndPrintError(" when getting local host name.");
         return 1;
      }

      hostent* l_pHost = gethostbyname(host);
      if(!l_pHost)
      {
         GetAndPrintError("Yow! Bad host lookup.");
         return 1;
      }

      in_addr addr;
      addr.s_addr = *reinterpret_cast<unsigned long*>(l_pHost->h_addr_list[0]);
      m_myIP = inet_ntoa(addr);
      m_hostname = host;
      return 0;
   }

   string GSimpleNetwork::GetIPAddress()
   {
      return m_myIP;
   }

   string GSimpleNetwork::GetHostName()
   {
      return m_hostname;
   }

   bool GSimpleNetwork::SetIPAddress(string ip)
   {
      m_myIP = ip;
      return true;
   }

   bool GSimpleNetwork::SetHostName(string hostname)
   {
      m_hostname = hostname;
      return true;
   }

   int GSimpleNetwork::Connect(string IPaddress, UINT16 Port)
   {
      if(m_Socket)
         closesocket(m_Socket);

      m_Socket = static_cast<int>(socket(AF_INET, SOCK_STREAM, 0));
      if(m_Socket < 0)
      {
         GetAndPrintError("Socket Creation");
         return 0;
      }

      sockaddr_in address;
      address.sin_family = AF_INET;
      address.sin_port = htons(Port);
      hostent* l_pHost = gethostbyname(IPaddress.c_str());
      if(!l_pHost)
      {
         GetAndPrintError("gethostbyname()");
         return 0;
      }

      address.sin_addr = *reinterpret_cast<in_addr*>(l_pHost->h_addr_list[0]);
      if(connect(m_Socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0)
      {
         GetAndPrintError("Connection (while trying to connect)");
         return 0;
      }
      return m_Socket;
   }

   bool GSimpleNetwork::Send(const string& data)
   {
      if(!m_Socket)
      {
         m_sLastError = string("Cannot send data, Socket not created ");
         return false;
      }
      if(strcmp(data.c_str(), "") != 0)
      {
         if(send(m_Socket, data.c_str(), static_cast<int>(data.length()) + 1, MSG_OOB) < 0)
         {
            GetAndPrintError("Sending data");
            return false;
         }
         return true;
      }

      m_sLastError = "Cannot send null string";
      return false;
   }

   bool GSimpleNetwork::Send(const INT8* data, INT32 size)
   {
      if(!m_Socket)
      {
         m_sLastError = string("Cannot send data, Socket not created ");
         return false;
      }

      if(data)
      {
         while(size > 0)
         {
            int l_iSent = send(m_Socket, reinterpret_cast<const char*>(data), size, 0);
            // BUG: A socket error moves data backwards before the failure check.
            data += l_iSent;
            size -= l_iSent;
            if(l_iSent <= 0)
            {
               GetAndPrintError("Sending data");
               return false;
            }
         }
         return true;
      }
      return false;
   }

   int GSimpleNetwork::GetSocket()
   {
      return m_Socket;
   }

   void GSimpleNetwork::SetSocket(int sss)
   {
      m_Socket = sss;
   }

   bool GSimpleNetwork::PrepareServer(UINT16 Port, int NbOfConnectionsToQueue)
   {
      if(!m_Socket)
      {
         m_Socket = static_cast<int>(socket(AF_INET, SOCK_STREAM, 0));
         if(m_Socket < 0)
         {
            GetAndPrintError("Creating Socket");
            return false;
         }
      }

      sockaddr_in address;
      address.sin_family = AF_INET;
      address.sin_port = htons(Port);
      address.sin_addr.s_addr = INADDR_ANY;
      if(bind(m_Socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) < 0)
      {
         GetAndPrintError("Binding Socket");
         return false;
      }
      if(listen(m_Socket, NbOfConnectionsToQueue) < 0)
      {
         GetAndPrintError("Connections listening");
         return false;
      }
      return true;
   }

   int GSimpleNetwork::AcceptConnection(sockaddr* out_pAddr)
   {
      int l_iLen = 0;
      if(out_pAddr)
         l_iLen = sizeof(sockaddr);
      return static_cast<int>(accept(m_Socket, out_pAddr, &l_iLen));
   }

   int GSimpleNetwork::GetAndPrintError(char* ModuleName)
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

   bool GSimpleNetwork::Close()
   {
      if(!m_Socket)
         return true;

      shutdown(m_Socket, SD_BOTH);
      if(closesocket(m_Socket) == 0)
      {
         m_Socket = 0;
         return true;
      }
      return false;
   }

   bool GSimpleNetwork::InitializeWinsock()
   {
      static bool winsockInitialized = false;
      if(!winsockInitialized)
      {
         WSADATA wsaData;
         if(WSAStartup(MAKEWORD(2, 0), &wsaData) != 0)
         {
            winsockInitialized = false;
            return false;
         }
         winsockInitialized = true;
      }
      return winsockInitialized;
   }

   GSPtrINT8 GSimpleNetwork::ReceiveLen(INT32& recvSize)
   {
      GSPtrINT8 data(new INT8[recvSize]);
      INT8* l_pData = data;
      INT32 l_iRemaining = recvSize;
      while(l_iRemaining > 0)
      {
         int l_iReceived = recv(m_Socket, reinterpret_cast<char*>(l_pData), l_iRemaining, 0);
         if(l_iReceived <= 0)
         {
            if(l_iReceived == 0)
               GetAndPrintError("Connection closed");
            else
               GetAndPrintError("Connection is dead");
            return GSPtrINT8();
         }
         l_iRemaining -= l_iReceived;
         l_pData += l_iReceived;
      }
      return data;
   }

   string GSimpleNetwork::Receive(bool cleaned)
   {
      // BUG: The timeout path leaks this array and both other paths use scalar delete.
      char* l_pBuffer = new char[bufferSize];
      memset(l_pBuffer, 0, bufferSize);
      string returnValue;
      if(recv(m_Socket, l_pBuffer, bufferSize, 0) <= 0)
      {
         if(WSAGetLastError() == WSAETIMEDOUT)
         {
            m_sLastError = string("Receive Timed out");
            return "/TIMEOUT";
         }
         GetAndPrintError("Receiving data (connection is probably dead)");
         SAFE_DELETE(l_pBuffer);
         return "/ERROR";
      }

      returnValue = l_pBuffer;
      size_t l_iLength = strlen(returnValue.c_str());
      if(strcmp(returnValue.c_str(), "") != 0)
         returnValue[l_iLength] = '\0';
      if(cleaned)
         returnValue = RemoveInvalidChars(returnValue, static_cast<int>(l_iLength));
      SAFE_DELETE(l_pBuffer);
      return returnValue;
   }

   string GSimpleNetwork::RemoveInvalidChars(string string, int nbValidChars)
   {
      if(!string.c_str())
         return static_cast<const char*>(NULL);

      for(size_t i = 0;i < string.length();i++)
      {
         if((string[i] < FIRST_INVALID_CHAR_INDEX || string[i] > LAST_INVALID_CHAR_INDEX) &&
            string[i] != '\n' && string[i] != '\r' && string[i] != '\b')
         {
            // BUG: erase takes a count here, so an invalid character at index zero survives.
            string = string.erase(i, i);
         }
      }
      return string;
   }

   bool GSimpleNetwork::SetRcvTimeout(int TimeoutMSEC)
   {
      int timeout = TimeoutMSEC;
      if(setsockopt(m_Socket, SOL_SOCKET, SO_RCVTIMEO,
                    reinterpret_cast<const char*>(&timeout), sizeof(timeout)) != 0)
      {
         GetAndPrintError("Setting socket options (timeout)");
         return false;
      }
      return true;
   }

   bool GSimpleNetwork::SetSndTimeout(int TimeoutMSEC)
   {
      int timeout = TimeoutMSEC;
      if(setsockopt(m_Socket, SOL_SOCKET, SO_SNDTIMEO,
                    reinterpret_cast<const char*>(&timeout), sizeof(timeout)) != 0)
      {
         GetAndPrintError("Setting socket options (timeout)");
         return false;
      }
      return true;
   }

   bool GSimpleNetwork::SetDontLinger()
   {
      if(setsockopt(m_Socket, SOL_SOCKET, SO_DONTLINGER, NULL, 0) != 0)
      {
         GetAndPrintError("Setting socket options (timeout)");
         return false;
      }
      return true;
   }

   GString GSimpleNetwork::LocalIP()
   {
      char host[256];
      if(gethostname(host, sizeof(host)) == SOCKET_ERROR)
         return GString(L"");

      hostent* l_pHost = gethostbyname(host);
      if(!l_pHost)
         return GString(L"");

      in_addr addr;
      addr.s_addr = *reinterpret_cast<unsigned long*>(l_pHost->h_addr_list[0]);
      return GString(inet_ntoa(addr));
   }

   bool GSimpleNetwork::CheckRdyToWrite()
   {
      fd_set l_Set;
      l_Set.fd_array[0] = m_Socket;
      l_Set.fd_count = 1;
      timeval l_TimeOut;
      // BUG: tv_sec is left uninitialized.
      l_TimeOut.tv_usec = 40000;
      if(select(0, NULL, &l_Set, NULL, &l_TimeOut) > 0)
         return true;
      return false;
   }
}
