#define INCLUDE_DATABASE
#include "../golem_pch.hpp"
#include "golem_sdk_api.h"
#include "golem_sdk.h"
#include "golem_thq_client_session.h"

namespace
{
   class IMatchmaking
   {
   public:
      virtual UINT32 RequestLobbyList() = 0;
      virtual void SetLobbyListUpdates(bool in_bEnabled) = 0;

   private:
      // The SDK does not use every slot in the THQ matchmaking interface.
      virtual void Slot2() = 0;
      virtual void Slot3() = 0;
      virtual void Slot4() = 0;
      virtual void Slot5() = 0;
      virtual void Slot6() = 0;
      virtual void Slot7() = 0;
      virtual void Slot8() = 0;

   public:
      virtual GTHQID GetLobbyByIndex(UINT32 in_iIndex) = 0;

   private:
      virtual void Slot10() = 0;
      virtual void Slot11() = 0;
      virtual void Slot12() = 0;
      virtual void Slot13() = 0;
      virtual void Slot14() = 0;

   public:
      virtual INT32 GetNumLobbyMembers(GTHQID in_Lobby) = 0;
      virtual GTHQID GetLobbyMemberByIndex(GTHQID in_Lobby, UINT32 in_iIndex) = 0;
      virtual const wchar_t* GetLobbyName(GTHQID in_Lobby) = 0;
      virtual const char* GetLobbyData(GTHQID in_Lobby, const char* in_sKey) = 0;
      virtual bool SetLobbyData(GTHQID in_Lobby, const char* in_sKey, const char* in_sValue) = 0;

   private:
      virtual void Slot20() = 0;
      virtual void Slot21() = 0;
      virtual void Slot22() = 0;

   public:
      virtual INT32 GetLobbyDataInt(GTHQID in_Lobby, const char* in_sKey) = 0;
      virtual bool SetLobbyDataInt(GTHQID in_Lobby, const char* in_sKey, INT32 in_iValue) = 0;

   private:
      virtual void Slot25() = 0;
      virtual void Slot26() = 0;
      virtual void Slot27() = 0;
      virtual void Slot28() = 0;
      virtual void Slot29() = 0;
      virtual void Slot30() = 0;
      virtual void Slot31() = 0;

   public:
      virtual bool RequestLobbyData(GTHQID in_Lobby) = 0;

   private:
      virtual void Slot33() = 0;
      virtual void Slot34() = 0;
      virtual void Slot35() = 0;
      virtual void Slot36() = 0;

   public:
      virtual bool SetLobbyJoinable(GTHQID in_Lobby, bool in_bJoinable) = 0;
      virtual GTHQID GetLobbyOwner(GTHQID in_Lobby) = 0;
   };

   class INetworking
   {
   public:
      virtual bool SendP2PPacket(GTHQID in_Peer, const void* in_pData, UINT32 in_iSize,
                                 INT32 in_iMode, INT32 in_iChannel) = 0;
      virtual bool IsP2PPacketAvailable(UINT32* out_pSize, INT32 in_iChannel) = 0;
      virtual bool ReadP2PPacket(void* out_pData, UINT32 in_iCapacity, UINT32* out_pSize,
                                 GTHQID* out_pPeer, INT32 in_iChannel) = 0;
      virtual bool AcceptP2PSession(GTHQID in_Peer) = 0;
      virtual bool CloseP2PSession(GTHQID in_Peer) = 0;
      virtual bool RequestP2PAddress(GTHQID in_Peer) = 0;
   };

   class IUser
   {
   private:
      virtual void Slot0() = 0;
      virtual void Slot1() = 0;

   public:
      virtual bool RegisterAccount(const char* in_sName, const char* in_sDisplayName,
                                   const char* in_sPassword, const char* in_sEmail) = 0;

   private:
      virtual void Slot3() = 0;

   public:
      virtual bool SignIn(const wchar_t* in_sName, const char* in_sPassword, const char* in_sToken,
                          UINT32 in_iFlags, UINT32 in_iUnknown, UINT32 in_iPriority) = 0;
   };

   extern "C"
   {
      __declspec(dllimport) int __cdecl THQNO_Init(const char*, UINT32, UINT32,
                                                   const char*, const char*, const char*, const char*);
      __declspec(dllimport) void __cdecl THQNO_Shutdown();
      __declspec(dllimport) void __cdecl THQNO_Process();
      __declspec(dllimport) IUser* __cdecl THQNO_User();
      __declspec(dllimport) IMatchmaking* __cdecl THQNO_Matchmaking();
      __declspec(dllimport) INetworking* __cdecl THQNO_Networking();
      __declspec(dllimport) void __cdecl THQNO_RegisterCallback(void*, INT32);
      __declspec(dllimport) void __cdecl THQNO_UnregisterCallback(void*);
   }

   void SetTHQLobbyText(const GTHQID& in_Lobby, const char* in_sKey, const char* in_sValue)
   {
      THQNO_Matchmaking()->SetLobbyData(in_Lobby, in_sKey, in_sValue);
   }

   void SetTHQLobbyText(const GTHQID& in_Lobby, const char* in_sKey, const GSString& in_sValue)
   {
      THQNO_Matchmaking()->SetLobbyData(in_Lobby, in_sKey, in_sValue.c_str());
   }

   void SetTHQLobbyNumber(const GTHQID& in_Lobby, const char* in_sKey, INT32 in_iValue)
   {
      THQNO_Matchmaking()->SetLobbyDataInt(in_Lobby, in_sKey, in_iValue);
   }

   // The Steam client never opens the THQ Online login window.
   // The original hostname and two hex strings are intentionally left blank.
   const GSString g_sTHQServer("");

   void InitializeTHQClientAPI()
   {
      THQNO_Init(g_sTHQServer, 38687, 1, "testServer", "testClient", "", "");
   }

   GString g_sLastSignInName;
   GString g_sLastSignInPassword;
}

struct cCallbackDataInterface
{
   virtual INT32 CallbackID() const = 0;
   virtual UINT32 RequestID() const = 0;
};

template<INT32 in_iCallback>
struct cCallbackData : cCallbackDataInterface
{
   enum { k_iCallback = in_iCallback };
   UINT32 m_iRequest;

   cCallbackData()
      : m_iRequest(0)
   {
   }

   virtual INT32 CallbackID() const { return k_iCallback; }
   virtual UINT32 RequestID() const { return m_iRequest; }
};

struct cOnlineServicesConnecionResultCD : cCallbackData<0>
{
   INT32 m_iResult;
};

struct cOnlineServicesDisconnectedCD : cCallbackData<1>
{
   INT32 m_iResult;
};

struct cRegisterResultCD : cCallbackData<2>
{
   INT32 m_iResult;
   UINT64 m_iUser;
};

struct cSignInResultCD : cCallbackData<3>
{
   INT32 m_iResult;
   UINT64 m_iUser;
   bool m_bNetworkingReady;

   cSignInResultCD(INT32 in_iResult, UINT64 in_iUser, bool in_bNetworkingReady)
      : m_iResult(in_iResult), m_iUser(in_iUser), m_bNetworkingReady(in_bNetworkingReady)
   {
   }
};

struct cLobbyListReceivedCD : cCallbackData<4>
{
   INT32 m_iResult;
   UINT32 m_iCount;
};

struct cLobbyCreatedCD : cCallbackData<5>
{
   INT32 m_iResult;
   UINT64 m_iLobby;
};

struct cLobbyEnterCD : cCallbackData<6>
{
   INT32 m_iResult;
   UINT64 m_iLobby;
   UINT64 m_iMember;
};

struct cLobbyLeaveCD : cCallbackData<7>
{
   UINT64 m_iLobby;
   UINT64 m_iMember;
   UINT64 m_iRelatedMember;
};

struct cLobbyDataUpdateCD : cCallbackData<9>
{
   INT32 m_iResult;
   UINT64 m_iLobby;
};

struct cNewLobbyCD : cCallbackData<11>
{
   UINT64 m_iLobby;
};

struct cLobbyRemovedCD : cCallbackData<12>
{
   UINT64 m_iLobby;
};

struct cP2PSessionConnectFailCD : cCallbackData<16>
{
   GTHQID m_Peer;
};

struct cP2PSessionRequestCD : cCallbackData<17>
{
   GTHQID m_Peer;
};

struct cP2PAddressUpdateCD : cCallbackData<18>
{
   GTHQID m_Peer;
   const char* m_sAddress;
};

static_assert(sizeof(cSignInResultCD) == 32, "THQ sign-in callback Win32 layout");
static_assert(sizeof(cLobbyEnterCD) == 32, "THQ lobby-enter callback Win32 layout");
static_assert(sizeof(cLobbyLeaveCD) == 32, "THQ lobby-leave callback Win32 layout");

namespace
{
   struct GTHQSessionPayload
   {
      UINT64 m_iID;
      vector<UINT64> m_vUsers;
      GSString m_sMessage;

      GTHQSessionPayload()
      {
      }

      explicit GTHQSessionPayload(UINT64 in_iID)
         : m_iID(in_iID)
      {
      }

      GTHQSessionPayload(GSString in_sMessage);

      GTHQSessionPayload(vector<UINT64> in_vUsers)
         : m_vUsers(in_vUsers)
      {
      }
   };

   GTHQSessionPayload::GTHQSessionPayload(GSString in_sMessage)
      : m_sMessage(in_sMessage)
   {
   }

   typedef pair<GSString, GTHQSessionPayload> GTHQSessionEvent;

   static_assert(sizeof(GTHQSessionPayload) == 56, "THQ session payload Win32 layout");
   static_assert(sizeof(GTHQSessionEvent) == 88, "THQ session event Win32 layout");

}

#pragma pack(push, 4)
template<class TOwner, class TResult>
class __declspec(align(8)) CApiCallback
{
   typedef void (TOwner::*TMember)(const TResult&);
   bool m_bRegistered;
   INT32 m_iCallback;
   TOwner* m_pOwner;
   TMember m_pMember;
   INT32 m_iSize;

public:
   CApiCallback()
      : m_pOwner(NULL)
   {
      m_pMember = NULL;
      m_iCallback = TResult::k_iCallback;
      m_bRegistered = false;
      m_iSize = 0;
   }

   ~CApiCallback()
   {
      if(m_bRegistered)
         THQNO_UnregisterCallback(this);
   }

   void Register(TOwner* in_pOwner, TMember in_pMember)
   {
      if(in_pMember)
      {
         if(m_bRegistered)
            THQNO_UnregisterCallback(this);
         m_pOwner = in_pOwner;
         m_pMember = in_pMember;
         m_iSize = 0;
         THQNO_RegisterCallback(this, TResult::k_iCallback);
         m_bRegistered = true;
      }
   }

   virtual void Run(const TResult& in_Result) { (m_pOwner->*m_pMember)(in_Result); }
   virtual INT32 GetCallback() const { return m_iCallback; }
   virtual INT32 GetSize() const { return m_iSize; }
};
#pragma pack(pop)

template<typename T>
struct GTHQSyncValue
{
private:
   GMutex m_Mutex;
   T m_Value;

public:
   explicit GTHQSyncValue(const T& in_Value)
      : m_Value(in_Value)
   {
   }

   T Get()
   {
      m_Mutex.Lock();
      const T l_Value = m_Value;
      m_Mutex.Unlock();
      return l_Value;
   }

   void Set(T in_Value)
   {
      m_Mutex.Lock();
      m_Value = in_Value;
      m_Mutex.Unlock();
   }
};

class THQNOImpl : public GThread
{
   enum EConnectionState
   {
      Disconnected, Connecting, Connected, SigningIn, SignedIn, ConnectFailed, SignInFailed
   };

   CApiCallback<THQNOImpl, cOnlineServicesConnecionResultCD> m_ConnectionResult;
   CApiCallback<THQNOImpl, cOnlineServicesDisconnectedCD> m_Disconnected;
   CApiCallback<THQNOImpl, cRegisterResultCD> m_RegisterResult;
   CApiCallback<THQNOImpl, cSignInResultCD> m_SignInResult;
   CApiCallback<THQNOImpl, cLobbyCreatedCD> m_LobbyCreated;
   CApiCallback<THQNOImpl, cLobbyDataUpdateCD> m_LobbyDataUpdate;
   CApiCallback<THQNOImpl, cLobbyListReceivedCD> m_LobbyListReceived;
   CApiCallback<THQNOImpl, cNewLobbyCD> m_NewLobby;
   CApiCallback<THQNOImpl, cLobbyRemovedCD> m_LobbyRemoved;
   CApiCallback<THQNOImpl, cLobbyEnterCD> m_LobbyEnter;
   CApiCallback<THQNOImpl, cLobbyLeaveCD> m_LobbyLeave;
   CApiCallback<THQNOImpl, cP2PAddressUpdateCD> m_PeerAddressUpdate;
   CApiCallback<THQNOImpl, cP2PSessionConnectFailCD> m_PeerConnectFail;
   CApiCallback<THQNOImpl, cP2PSessionRequestCD> m_PeerSessionRequest;

   GTHQSyncValue<EConnectionState> m_State;
   GTHQSyncValue<bool> m_ThreadRunning;
   SDK::GOnlineLobbyData m_CurrentLobby;
   THQNOImpl*& m_pOwnerSession;
   UINT64 m_iUser;
   GTHQID m_HostedLobby;
   UINT32 m_iLobbyRequest;
   vector<GTHQSessionEvent> m_Events;
   map<GTHQID, SDK::GOnlineLobbyData> m_Lobbies;
   map<GTHQID, GTHQID> m_Peers;
   GMutex m_EventMutex;
   GMutex m_LobbyMutex;
   clock_t m_iLastKeepAlive;
   map<GTHQID, GTHQID> m_PendingRequests;
   INT32 m_iSessionMode;

   void Enqueue(GSString in_sType, GTHQSessionPayload in_Payload = GTHQSessionPayload());
   void Shutdown();
   void RunSession();
   void PublishLobby(const SDK::GOnlineLobbyData& in_Data);
   GSString THQLobbyText(GTHQID in_Lobby, const char* in_sKey);
   bool THQLobbyBool(const char* in_sKey, GTHQID in_Lobby);
   void ReadTHQLobbyMembers(GTHQID in_Lobby);
   void UpdateLobby(GTHQID in_Lobby);
   bool HasLobbyAddress(GTHQID in_Lobby);
   void RequestOwnerAddress(GTHQID in_Lobby);
   void OnConnectionResult(const cOnlineServicesConnecionResultCD& in_Result);
   void OnDisconnected(const cOnlineServicesDisconnectedCD& in_Result);
   void OnRegisterResult(const cRegisterResultCD& in_Result);
   void OnSignInResult(const cSignInResultCD& in_Result);
   void OnLobbyCreated(const cLobbyCreatedCD& in_Result);
   void OnLobbyDataUpdate(const cLobbyDataUpdateCD& in_Result);
   void OnLobbyListReceived(const cLobbyListReceivedCD& in_Result);
   void OnNewLobby(const cNewLobbyCD& in_Result);
   void OnLobbyRemoved(const cLobbyRemovedCD& in_Result);
   void OnLobbyEnter(const cLobbyEnterCD& in_Result);
   void OnLobbyLeave(const cLobbyLeaveCD& in_Result);
   void OnPeerAddressUpdate(const cP2PAddressUpdateCD& in_Result);
   void OnPeerConnectFail(const cP2PSessionConnectFailCD& in_Result);
   void OnPeerSessionRequest(const cP2PSessionRequestCD& in_Result);

public:
   explicit THQNOImpl(THQNOImpl*& io_pSession);
   void Connect();
   void Disconnect();
   void SignIn(const GString& in_sName, const GString& in_sPassword);
   map<GTHQID, SDK::GOnlineLobbyData> Lobbies();
   virtual void Process(void*);
};

static_assert(sizeof(THQNOImpl) == 936, "THQNOImpl Win32 layout");

THQNOImpl::THQNOImpl(THQNOImpl*& io_pSession)
   : m_State(Disconnected), m_ThreadRunning(false), m_pOwnerSession(io_pSession),
     m_iUser(0), m_HostedLobby(0),
     m_iLastKeepAlive(clock())
{
   m_ConnectionResult.Register(this, &THQNOImpl::OnConnectionResult);
   m_Disconnected.Register(this, &THQNOImpl::OnDisconnected);
   m_RegisterResult.Register(this, &THQNOImpl::OnRegisterResult);
   m_SignInResult.Register(this, &THQNOImpl::OnSignInResult);
   m_LobbyCreated.Register(this, &THQNOImpl::OnLobbyCreated);
   m_LobbyDataUpdate.Register(this, &THQNOImpl::OnLobbyDataUpdate);
   m_LobbyListReceived.Register(this, &THQNOImpl::OnLobbyListReceived);
   m_NewLobby.Register(this, &THQNOImpl::OnNewLobby);
   m_LobbyRemoved.Register(this, &THQNOImpl::OnLobbyRemoved);
   m_LobbyEnter.Register(this, &THQNOImpl::OnLobbyEnter);
   m_LobbyLeave.Register(this, &THQNOImpl::OnLobbyLeave);
   m_PeerAddressUpdate.Register(this, &THQNOImpl::OnPeerAddressUpdate);
   m_PeerConnectFail.Register(this, &THQNOImpl::OnPeerConnectFail);
   m_PeerSessionRequest.Register(this, &THQNOImpl::OnPeerSessionRequest);
}

void THQNOImpl::Enqueue(GSString in_sType, GTHQSessionPayload in_Payload)
{
   m_EventMutex.Lock();
   m_Events.push_back(make_pair(in_sType, in_Payload));
   m_EventMutex.Unlock();
}

void THQNOImpl::Connect()
{
   if(m_State.Get() != Disconnected && m_State.Get() != Connecting && m_State.Get() != Connected)
      Shutdown();
   m_PendingRequests.clear();
   m_iSessionMode = 1;
   if(m_State.Get() == Disconnected)
   {
      InitializeTHQClientAPI();
      m_State.Set(Connecting);
      if(!m_ThreadRunning.Get())
         Run(NULL);
   }
}

void THQNOImpl::Shutdown()
{
   THQNO_Shutdown();
   m_State.Set(Disconnected);
   m_iUser = 0;
   m_HostedLobby.m_iValue = 0;
   if(m_ThreadRunning.Get())
      Terminate(false);
}

void THQNOImpl::Disconnect()
{
   if(m_State.Get() == SigningIn || m_State.Get() == SignedIn)
      Shutdown();
}

void THQNOImpl::Process(void*)
{
   RunSession();
}

void THQNOImpl::RunSession()
{
   m_ThreadRunning.Set(true);
   while(m_State.Get() != Disconnected)
   {
      if(Status() == e_Thread_Terminating)
         break;
      THQNO_Process();
      const clock_t l_iNow = clock();
      if(m_HostedLobby.m_iValue && static_cast<REAL64>(l_iNow - m_iLastKeepAlive) / CLOCKS_PER_SEC > 10.0)
      {
         m_iLastKeepAlive = l_iNow;
         SetTHQLobbyNumber(m_HostedLobby, "HackToPreventLobbyTimeout", l_iNow);
      }
      Sleep(10);
   }
   Status(e_Thread_Inactive);
   m_ThreadRunning.Set(false);
}

void THQNOImpl::SignIn(const GString& in_sName, const GString& in_sPassword)
{
   if(m_State.Get() == Connected)
   {
      if(THQNO_User()->SignIn(in_sName.c_str(), GSString(in_sPassword).c_str(), "", 0, 0, 4))
      {
         m_State.Set(SigningIn);
         g_sLastSignInName = in_sName;
         g_sLastSignInPassword = in_sPassword;
         return;
      }
      OnSignInResult(cSignInResultCD(1, 0, false));
   }
   else
   {
      OnSignInResult(cSignInResultCD(7, 0, false));
   }
   m_State.Set(SignInFailed);
}

map<GTHQID, SDK::GOnlineLobbyData> THQNOImpl::Lobbies()
{
   map<GTHQID, SDK::GOnlineLobbyData> l_Lobbies;
   m_LobbyMutex.Lock();
   l_Lobbies = m_Lobbies;
   m_LobbyMutex.Unlock();
   return l_Lobbies;
}

void THQNOImpl::OnConnectionResult(const cOnlineServicesConnecionResultCD& in_Result)
{
   if(!in_Result.m_iResult)
   {
      if(m_State.Get() != Connected)
      {
         m_State.Set(Connected);
         m_State.Get();
         Enqueue("NetworkConnected");
      }
   }
   else if(in_Result.m_iResult != 5)
   {
      m_State.Set(ConnectFailed);
      Enqueue("UnableToConnectToNetwork");
   }
}

void THQNOImpl::OnDisconnected(const cOnlineServicesDisconnectedCD& in_Result)
{
   GSString l_sMessage;
   switch(in_Result.m_iResult)
   {
   case 7:
      l_sMessage = GSString("Disconnected from the authentication server.");
      break;
   default:
      l_sMessage = GSString("Lost connection with the authentication server.");
      break;
   }
   m_State.Set(Disconnected);
   Enqueue("NetworkDisconnected", l_sMessage);
}

void THQNOImpl::OnRegisterResult(const cRegisterResultCD& in_Result)
{
   if(!in_Result.m_iResult)
   {
      m_State.Set(SignedIn);
      Enqueue("RegisterSuccessFull", GTHQSessionPayload(in_Result.m_iUser));
   }
   else if(in_Result.m_iResult == 10)
      Enqueue("RegisterFailed", GSString("Registration failed : username already used."));
   else if(in_Result.m_iResult == 11)
      Enqueue("RegisterFailed", GSString("Registration failed : email already used."));
   else
      Enqueue("RegisterFailed", GSString(""));
}

void THQNOImpl::OnSignInResult(const cSignInResultCD& in_Result)
{
   if(in_Result.m_iResult == 8)
      Enqueue("NetworkSigninFailed", GSString("Invalid login or password."));
   else if(in_Result.m_iResult == 2)
      Enqueue("NetworkSigninFailed", GSString("Authentication service not available."));
   else if(in_Result.m_iResult)
      Enqueue("NetworkSigninFailed", GSString("Unable to login."));
   else
   {
      Enqueue("NetworkSigninSucess", GTHQSessionPayload(in_Result.m_iUser));
      m_iUser = in_Result.m_iUser;
      m_State.Set(SignedIn);
      THQNO_Matchmaking()->SetLobbyListUpdates(true);
   }
}

void THQNOImpl::PublishLobby(const SDK::GOnlineLobbyData& in_Data)
{
   SetTHQLobbyNumber(m_HostedLobby, "Port", in_Data.m_iPort);
   const bool l_bHasPassword = in_Data.m_bHasPassword;
   const char* l_sHasPassword = "true";
   if(!l_bHasPassword)
      l_sHasPassword = "false";
   SetTHQLobbyText(m_HostedLobby, "HasPassword", l_sHasPassword);
   SetTHQLobbyText(m_HostedLobby, "MapIsOfficial", in_Data.m_bOfficial ? "true" : "false");
   SetTHQLobbyNumber(m_HostedLobby, "NumPlayers", in_Data.m_iNumPlayers);
   SetTHQLobbyNumber(m_HostedLobby, "MaxPlayers", in_Data.m_iMaxPlayers);
   {
      const GSString l_sName = in_Data.m_sServerName.operator GSString();
      SetTHQLobbyText(m_HostedLobby, "ServerName", l_sName);
   }
   {
      const GSString l_sName = in_Data.m_sModName.operator GSString();
      SetTHQLobbyText(m_HostedLobby, "ModName", l_sName);
   }
   {
      const GSString l_sVersion = in_Data.m_sModVersion.operator GSString();
      SetTHQLobbyText(m_HostedLobby, "ModVersion", l_sVersion);
   }
   {
      const GSString l_sName = in_Data.m_sScenarioName.operator GSString();
      SetTHQLobbyText(m_HostedLobby, "ScenarioName", l_sName);
   }
}

void THQNOImpl::OnLobbyCreated(const cLobbyCreatedCD& in_Result)
{
   if(in_Result.m_iRequest != m_iLobbyRequest)
      return;
   m_iLobbyRequest = 0;
   if(!in_Result.m_iResult)
   {
      m_HostedLobby = GTHQID(in_Result.m_iLobby);
      THQNO_Matchmaking()->SetLobbyJoinable(m_HostedLobby, true);
      PublishLobby(m_CurrentLobby);
   }
   else
      Shutdown();
}

void THQNOImpl::RequestOwnerAddress(GTHQID in_Lobby)
{
   const GTHQID l_Owner = THQNO_Matchmaking()->GetLobbyOwner(in_Lobby);
   if(l_Owner.m_iValue)
   {
      map<GTHQID, GTHQID>::iterator l_It = m_Peers.find(l_Owner);
      if(l_It == m_Peers.end())
      {
         if(THQNO_Networking()->RequestP2PAddress(l_Owner))
            m_Peers[l_Owner] = in_Lobby;
      }
   }
}

GSString THQNOImpl::THQLobbyText(GTHQID in_Lobby, const char* in_sKey)
{
   GSString l_sText;
   const char* l_sValue = THQNO_Matchmaking()->GetLobbyData(in_Lobby, in_sKey);
   if(l_sValue)
      l_sText = GSString(l_sValue);
   return l_sText;
}

bool THQNOImpl::THQLobbyBool(const char* in_sKey, GTHQID in_Lobby)
{
   const GSString l_sValue = THQLobbyText(in_Lobby, in_sKey);
   return l_sValue == GSString("true");
}

void THQNOImpl::ReadTHQLobbyMembers(GTHQID in_Lobby)
{
   THQNO_Matchmaking()->GetLobbyOwner(in_Lobby);
   THQNO_Matchmaking()->GetLobbyName(in_Lobby);
   for(INT32 i = 0; i < THQNO_Matchmaking()->GetNumLobbyMembers(in_Lobby); ++i)
   {
      THQNO_Matchmaking()->GetLobbyMemberByIndex(in_Lobby, i);
   }
}

void THQNOImpl::UpdateLobby(GTHQID in_Lobby)
{
   SDK::GOnlineLobbyData l_Data;
   const wchar_t* l_pName = THQNO_Matchmaking()->GetLobbyName(in_Lobby);
   GString l_sName;
   if(l_pName)
      l_sName = GString(THQNO_Matchmaking()->GetLobbyName(in_Lobby));

   l_Data.m_iPort = THQNO_Matchmaking()->GetLobbyDataInt(in_Lobby, "Port");
   l_Data.m_bHasPassword = THQLobbyBool("HasPassword", in_Lobby);
   l_Data.m_bOfficial = THQLobbyBool("MapIsOfficial", in_Lobby);
   l_Data.m_iNumPlayers = THQNO_Matchmaking()->GetLobbyDataInt(in_Lobby, "NumPlayers");
   l_Data.m_iMaxPlayers = THQNO_Matchmaking()->GetLobbyDataInt(in_Lobby, "MaxPlayers");
   l_Data.m_sServerName = THQLobbyText(in_Lobby, "ServerName");
   l_Data.m_sModName = THQLobbyText(in_Lobby, "ModName");
   l_Data.m_sModVersion = THQLobbyText(in_Lobby, "ModVersion");
   l_Data.m_sScenarioName = THQLobbyText(in_Lobby, "ScenarioName");

   m_LobbyMutex.Lock();
   l_Data.m_sIP = m_Lobbies[in_Lobby].m_sIP;
   m_Lobbies[in_Lobby] = l_Data;
   m_LobbyMutex.Unlock();
   Enqueue("OnlineGamesUpdate");
}

void THQNOImpl::OnLobbyDataUpdate(const cLobbyDataUpdateCD& in_Result)
{
   if(in_Result.m_iResult)
      return;
   const GTHQID l_Lobby(in_Result.m_iLobby);
   if(!l_Lobby.m_iValue)
   {
      THQNO_Matchmaking()->RequestLobbyList();
      return;
   }

   if(!HasLobbyAddress(l_Lobby))
      RequestOwnerAddress(l_Lobby);
   ReadTHQLobbyMembers(l_Lobby);
   UpdateLobby(l_Lobby);
}

bool THQNOImpl::HasLobbyAddress(GTHQID in_Lobby)
{
   bool l_bHasAddress = false;
   m_LobbyMutex.Lock();
   map<GTHQID, SDK::GOnlineLobbyData>::iterator l_It = m_Lobbies.find(in_Lobby);
   if(l_It != m_Lobbies.end())
      l_bHasAddress = !l_It->second.m_sIP.empty();
   m_LobbyMutex.Unlock();
   return l_bHasAddress;
}

void THQNOImpl::OnLobbyListReceived(const cLobbyListReceivedCD& in_Result)
{
   if(in_Result.m_iResult)
      return;

   vector<GTHQID> l_vPresent;
   for(UINT32 i = 0; i < in_Result.m_iCount; ++i)
   {
      // BUG: Each request uses the lobby count as the index instead of i.
      const GTHQID l_Lobby = THQNO_Matchmaking()->GetLobbyByIndex(in_Result.m_iCount);
      ReadTHQLobbyMembers(l_Lobby);
      l_vPresent.push_back(l_Lobby);
      THQNO_Matchmaking()->RequestLobbyData(l_Lobby);
   }

   vector<GTHQID> l_vRemoved;
   m_LobbyMutex.Lock();
   for(map<GTHQID, SDK::GOnlineLobbyData>::const_iterator i = m_Lobbies.begin(); i != m_Lobbies.end(); ++i)
   {
      if(find(l_vPresent.begin(), l_vPresent.end(), i->first) == l_vPresent.end())
         l_vRemoved.push_back(i->first);
   }
   for(vector<GTHQID>::const_iterator i = l_vRemoved.begin(); i != l_vRemoved.end(); ++i)
      m_Lobbies.erase(*i);
   m_LobbyMutex.Unlock();
   Enqueue("OnlineGamesUpdate");
}

void THQNOImpl::OnNewLobby(const cNewLobbyCD& in_Result)
{
   ReadTHQLobbyMembers(GTHQID(in_Result.m_iLobby));
   RequestOwnerAddress(GTHQID(in_Result.m_iLobby));
}

void THQNOImpl::OnLobbyRemoved(const cLobbyRemovedCD& in_Result)
{
   m_LobbyMutex.Lock();
   const GTHQID l_Lobby(in_Result.m_iLobby);
   m_Lobbies.erase(l_Lobby);
   m_LobbyMutex.Unlock();
   if(m_HostedLobby == GTHQID(in_Result.m_iLobby))
      m_HostedLobby.m_iValue = 0;
   Enqueue("LobbyRemovedCD", GTHQSessionPayload(in_Result.m_iLobby));
   Enqueue("OnlineGamesUpdate");
}

void THQNOImpl::OnLobbyEnter(const cLobbyEnterCD& in_Result)
{
   vector<UINT64> l_vUsers;
   l_vUsers.push_back(in_Result.m_iLobby);
   l_vUsers.push_back(in_Result.m_iMember);
   if(!in_Result.m_iResult)
   {
      Enqueue("LobbyEnterCD", l_vUsers);
      if(in_Result.RequestID() == m_iLobbyRequest)
         m_iLobbyRequest = 0;
      ReadTHQLobbyMembers(GTHQID(in_Result.m_iLobby));
   }
   else
      Enqueue("LobbyEnterFailed", l_vUsers);
}

void THQNOImpl::OnLobbyLeave(const cLobbyLeaveCD& in_Result)
{
   vector<UINT64> l_vUsers;
   l_vUsers.push_back(in_Result.m_iLobby);
   l_vUsers.push_back(in_Result.m_iMember);
   l_vUsers.push_back(in_Result.m_iRelatedMember);
   Enqueue("LobbyLeaveCD", l_vUsers);
   ReadTHQLobbyMembers(GTHQID(in_Result.m_iLobby));
}

void THQNOImpl::OnPeerAddressUpdate(const cP2PAddressUpdateCD& in_Result)
{
   const GTHQID l_Peer = in_Result.m_Peer;
   map<GTHQID, GTHQID>::iterator l_It = m_Peers.find(l_Peer);
   if(l_It == m_Peers.end())
      return;
   if(l_It->second.m_iValue)
   {
      string l_sAddress(in_Result.m_sAddress);
      l_sAddress = l_sAddress.substr(0, l_sAddress.find('|'));
      m_LobbyMutex.Lock();
      {
         const GSString l_sIP(l_sAddress);
         m_Lobbies[l_It->second].m_sIP = l_sIP;
      }
      m_LobbyMutex.Unlock();
      UpdateLobby(l_It->second);
   }
   m_Peers.erase(l_It);
}

void THQNOImpl::OnPeerConnectFail(const cP2PSessionConnectFailCD& in_Result)
{
   const GTHQID l_Peer = in_Result.m_Peer;
   map<GTHQID, GTHQID>::iterator l_It = m_Peers.find(l_Peer);
   if(l_It != m_Peers.end())
      m_Peers.erase(l_It);
}

void THQNOImpl::OnPeerSessionRequest(const cP2PSessionRequestCD& in_Result)
{
   THQNO_Networking()->AcceptP2PSession(in_Result.m_Peer);
}

namespace SDK
{
   GTHQClientSession::~GTHQClientSession()
   {
      SAFE_DELETE(m_pImpl);
   }

   void GTHQClientSession::Connect()
   {
      if(!m_pImpl)
         m_pImpl = new THQNOImpl(m_pImpl);
      m_pImpl->Connect();
   }

   void GTHQClientSession::Disconnect()
   {
      if(m_pImpl)
         m_pImpl->Disconnect();
   }

   void GTHQClientSession::SignIn(const GString& in_sName, const GString& in_sPassword)
   {
      m_pImpl->SignIn(in_sName, in_sPassword);
   }

   void GTHQClientSession::RegisterAccount(const GString& in_sName, const GString& in_sDisplayName,
                                           const GString& in_sPassword, const GString& in_sEmail)
   {
      IUser* l_pUser = THQNO_User();
      l_pUser->RegisterAccount(GSString(in_sName).c_str(), GSString(in_sDisplayName).c_str(),
                               GSString(in_sPassword).c_str(), GSString(in_sEmail).c_str());
   }

   map<GTHQID, GOnlineLobbyData> GTHQClientSession::Lobbies()
   {
      map<GTHQID, GOnlineLobbyData> l_Lobbies;
      l_Lobbies = m_pImpl->Lobbies();
      return l_Lobbies;
   }
}
