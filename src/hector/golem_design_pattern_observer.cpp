#include "golem_pch.hpp"

namespace Hector
{
   namespace DesignPattern
   {
      void GSubject::Attach(GObserver* in_observer,
                            const vector<GSubjectNotification>& in_vNotifications)
      {
         for(vector<GSubjectNotification>::const_iterator it = in_vNotifications.begin();
             it != in_vNotifications.end(); ++it)
            Attach(in_observer, *it);
      }

      void GSubject::Attach(GObserver* in_observer, const GSubjectNotification& in_Notification)
      {
         GObserverList::iterator l_It = find(m_Observers[in_Notification].begin(),
                                             m_Observers[in_Notification].end(), in_observer);
         if(l_It == m_Observers[in_Notification].end())
            m_Observers[in_Notification].push_back(in_observer);
      }

      void GSubject::Detach(GObserver* in_observer, const GSubjectNotification& in_Notification)
      {
         GNotificationMap::iterator l_It = m_Observers.find(in_Notification);
         if(l_It != m_Observers.end())
         {
            GObserverList::iterator l_Observer = find(l_It->second.begin(), l_It->second.end(), in_observer);
            if(l_Observer != l_It->second.end())
               l_It->second.erase(l_Observer);
         }
      }

      void GSubject::Detach(GObserver* in_observer)
      {
         for(GNotificationMap::iterator it = m_Observers.begin(); it != m_Observers.end(); ++it)
         {
            GObserverList& l_Observers = it->second;
            GObserverList::iterator l_Observer = find(l_Observers.begin(), l_Observers.end(), in_observer);
            if(l_Observer != l_Observers.end())
               l_Observers.erase(l_Observer);
         }
      }

      void GSubject::NotifyObserver(const GSubjectNotification& in_Notification, void* in_pAdditionalMsg)
      {
         GNotificationMap::iterator l_It = m_Observers.find(in_Notification);
         if(l_It == m_Observers.end())
            return;

         GObserverList& l_Observers = l_It->second;
         for(GObserverList::iterator it = l_Observers.begin(); it != l_Observers.end();)
         {
            GObserver* l_pObserver = *it++;
            l_pObserver->OnSubjectChange(*this, in_Notification, in_pAdditionalMsg);
         }
      }
   }
}
