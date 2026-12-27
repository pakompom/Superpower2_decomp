#ifndef GOLEM_THQ_CLIENT_SESSION_H
#define GOLEM_THQ_CLIENT_SESSION_H

// THQ's Win32 interfaces copy IDs as eight-byte objects.
struct GTHQID
{
   UINT64 m_iValue;

   explicit GTHQID(UINT64 in_iValue = 0)
      : m_iValue(in_iValue)
   {
   }

   GTHQID(const GTHQID& in_ID)
      : m_iValue(in_ID.m_iValue)
   {
   }

   bool operator < (const GTHQID& in_ID) const
   {
      return m_iValue < in_ID.m_iValue;
   }

   bool operator == (const GTHQID& in_ID) const
   {
      return m_iValue == in_ID.m_iValue;
   }
};

static_assert(sizeof(GTHQID) == 8, "THQ ID Win32 layout");

class THQNOEventWrapper
{
public:
   virtual void OnNetworkConnected() = 0;
   virtual void OnNetworkConnectFailed() = 0;
   virtual void OnNetworkDisconnected(GString in_sError) = 0;
   virtual void OnRegisterSucceeded(UINT64 in_iUserID) = 0;
   virtual void OnRegisterFailed(GString in_sError) = 0;
   virtual void OnSignInSucceeded(UINT64 in_iUserID) = 0;
   virtual void OnSignInFailed(GString in_sError) = 0;
   virtual void OnGamesUpdated() = 0;
   virtual void OnLobbyRemoved(UINT64) {}
   virtual void OnLobbyEnterFailed(UINT64, UINT64) {}
   virtual void OnLobbyEnter(UINT64, UINT64) {}
   virtual void OnLobbyLeave(UINT64, UINT64, UINT64) {}
};

class THQNOImpl;

namespace SDK
{
   struct GOnlineLobbyData
   {
      INT32 m_iPort;
      bool m_bHasPassword;
      bool m_bOfficial;
      INT32 m_iNumPlayers;
      INT32 m_iMaxPlayers;
      GString m_sServerName;
      GString m_sModName;
      GString m_sModVersion;
      GString m_sScenarioName;
      GSString m_sIP;

      GOnlineLobbyData()
         : m_bHasPassword(false), m_bOfficial(true), m_iNumPlayers(0), m_iMaxPlayers(16)
      {
      }
   };

   class GTHQClientSession
   {
   public:
      GTHQClientSession()
         : m_pImpl(NULL)
      {
      }
      ~GTHQClientSession();

      void Connect();
      void Disconnect();
      void SignIn(const GString& in_sName, const GString& in_sPassword);
      void RegisterAccount(const GString& in_sName, const GString& in_sDisplayName,
                           const GString& in_sPassword, const GString& in_sEmail);
      map<GTHQID, GOnlineLobbyData> Lobbies();

   private:
      GTHQClientSession(const GTHQClientSession&);
      GTHQClientSession& operator=(const GTHQClientSession&);

      THQNOImpl* m_pImpl;
   };
}

#endif
