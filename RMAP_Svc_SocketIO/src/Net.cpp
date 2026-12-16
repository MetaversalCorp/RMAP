/*******************************************************************************************************************************
**                                                                                                                            **
**                                               RMAP_Svc_SB  : Net.cpp                                                       **
**                                                                                                                            **
********************************************************************************************************************************
**                              Copyright 2014-2024 Metaversal Corporation. All rights reserved.                              **
*******************************************************************************************************************************/

#include "pch.h"
#include <sio_client.h>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <atomic>

using namespace RMAP::SVC_SOCKETIO;

using namespace sio;
using namespace std;

/*******************************************************************************************************************************
**                                                     CLASS (Impl)                                                           **
*******************************************************************************************************************************/

class THRCONTROL;
class IACTIONEX
{
public:
   IACTIONEX (CLIENT::IACTION* pIAction, sio::client* pClient, THRCONTROL* pThrControl, std::atomic<bool>* pClosing);
   ~IACTIONEX ();

   ordered_json createJson (sio::message::ptr sio);
   bool IsComplete ();
   void Send ();
   void DropResponse ();

private:
   CLIENT::IACTION*           m_pIAction;
   sio::client*               m_pClient;

   std::recursive_mutex       m_CS;
   bool                       m_bComplete;

   THRCONTROL*                m_pThrControl;
   std::atomic<bool>*         m_pClosing;
};

class THRCONTROL
{
public:
   THRCONTROL () :
      m_bShutdown (false)
   {
      m_pThread = new std::thread (&THRCONTROL::ThreadLoop, this);
   }

   ~THRCONTROL ()
   {
      Shutdown ();
      m_pThread->join ();

      delete m_pThread;
   }

   void Shutdown ()
   {
      std::lock_guard<std::recursive_mutex> guard (m_mutex);
      m_bShutdown = true;
      m_condVar.notify_all ();
   }

   void ThreadLoop ()
   {
      std::unique_lock<std::recursive_mutex> mlock (m_mutex);
      m_condVar.wait (mlock, std::bind (&THRCONTROL::Control, this));
   }

   bool Control ()
   {
      bool bContinue;
      int i;

      if (m_bShutdown == false)
      {
         m_CS_Control.lock ();
         {
            do
            {
               for (i = 0; i < m_apIActionEx.size () && m_apIActionEx[i]->IsComplete () == false; i++);

               if (i < m_apIActionEx.size ())
               {
                  bContinue = true;
                  m_apIActionEx.erase (m_apIActionEx.begin () + i);
               }
               else bContinue = false;
            } while (bContinue);
         }
         m_CS_Control.unlock ();
      }

      return m_bShutdown;
   }

   void CtlBreak_Thread ()
   {
      std::lock_guard<std::recursive_mutex> guard (m_mutex);
      m_condVar.notify_all ();
   }

   void DropAll ()
   {
      std::lock_guard<std::recursive_mutex> guard (m_CS_Control);

      for (IACTIONEX* pIActionEx : m_apIActionEx)
      {
         if (pIActionEx)
            pIActionEx->DropResponse ();
      }
   }

   void QueueItem (RMAP::SVC_SOCKETIO::CLIENT::IACTION* pIAction, sio::client* pClient, std::atomic<bool>* pClosing)
   {
      IACTIONEX* pIActionEx = new IACTIONEX (pIAction, pClient, this, pClosing);

      m_CS_Control.lock ();
      {
         m_apIActionEx.push_back (pIActionEx);
      }
      m_CS_Control.unlock ();

      pIActionEx->Send ();

      CtlBreak_Thread ();
   }

private:
   std::thread* m_pThread;
   std::recursive_mutex          m_mutex;
   std::condition_variable_any   m_condVar;
   bool                          m_bShutdown;

   std::recursive_mutex          m_CS_Control;
   std::vector<IACTIONEX*>       m_apIActionEx;
};

IACTIONEX::IACTIONEX (CLIENT::IACTION* pIAction, sio::client* pClient, THRCONTROL* pThrControl, std::atomic<bool>* pClosing) :
   m_pIAction (pIAction),
   m_pClient (pClient),
   m_pThrControl (pThrControl),
   m_bComplete (false),
   m_pClosing (pClosing)
{
}

void IACTIONEX::DropResponse ()
{
   std::lock_guard<std::recursive_mutex> guard (m_CS);

   if (m_pIAction)
      m_pIAction->DropResponse ();
}

IACTIONEX::~IACTIONEX ()
{
}

ordered_json IACTIONEX::createJson (sio::message::ptr sio)
{
   // return json
   ordered_json json;

   try
   {
      // browse flags, we consider it can only be array/vector or object/map
      if (sio->get_flag () == sio::message::flag_array)
      {
         for (int i = 0; i < int (sio->get_vector ().size ()); ++i)
         {
            if (sio->get_vector ()[i]->get_flag () == sio::message::flag_object || sio->get_vector ()[i]->get_flag () == sio::message::flag_array)
            {
               json[i] = createJson (sio->get_vector ()[i]);
            }
            else if (sio->get_vector ()[i]->get_flag () == sio::message::flag_integer)
            {
               json[i] = sio->get_vector ()[i]->get_int ();
            }
            else if (sio->get_vector ()[i]->get_flag () == sio::message::flag_double)
            {
               json[i] = sio->get_vector ()[i]->get_double ();
            }
            else if (sio->get_vector ()[i]->get_flag () == sio::message::flag_string)
            {
               json[i] = sio->get_vector ()[i]->get_string ();
            }
            else if (sio->get_vector ()[i]->get_flag () == sio::message::flag_boolean)
            {
               json[i] = (sio->get_vector ()[i]->get_bool () ? "true" : "false");
            }
            else if (sio->get_vector ()[i]->get_flag () == sio::message::flag_null)
            {
               // json[i] = "null"; // do not set json[i] so that it's set to json-null properly
            }
            else
            {
               //                  std::cout << "Unknown flag in vector: " << sio->get_flag () << ", i is " << i << std::endl;
            }
         }
      }
      else if (sio->get_flag () == sio::message::flag_object)
      {
         for (auto it = sio->get_map ().cbegin (); it != sio->get_map ().cend (); ++it)
         {
            if (it->second->get_flag () == sio::message::flag_object || it->second->get_flag () == sio::message::flag_array)
            {
               json[it->first] = createJson (it->second);
            }
            else if (it->second->get_flag () == sio::message::flag_integer)
            {
               json[it->first] = it->second->get_int ();
            }
            else if (it->second->get_flag () == sio::message::flag_double)
            {
               json[it->first] = it->second->get_double ();
            }
            else if (it->second->get_flag () == sio::message::flag_string)
            {
               json[it->first] = it->second->get_string ();
            }
            else if (it->second->get_flag () == sio::message::flag_boolean)
            {
               json[it->first] = it->second->get_bool ();
            }
            else if (it->second->get_flag () == sio::message::flag_null)
            {
               // json[it->first] = "null"; // do not set json[i] so that it's set to json-null properly
            }
            else
            {
               //                  std::cout << "Unknown flag in object: " << sio->get_flag () << ", it first is " << it->first << std::endl;
            }
         }
      }
      else
      {
         //            std::cout << "Unknown flag in createJson function: " << sio->get_flag () << std::endl;
      }
   }
   catch (nlohmann::json::exception& e)
   {
      (void)e;
      //         std::cout << "JSON exception caught in " << __FUNCTION__ << " (message: " << e.what () << ")" << std::endl;
   }

   // return
   return json;
}

bool IACTIONEX::IsComplete ()
{
   bool bResult;

   m_CS.lock ();
   {
      bResult = m_bComplete;
   }
   m_CS.unlock ();

   return bResult;
}

void IACTIONEX::Send ()
{
   std::string sRequest = m_pIAction->GetRequestEx ();

   m_pClient->socket ()->emit
   (
      m_pIAction->GetAction (),
      sRequest,
      [&](message::list const& msg)
      {
         ordered_json jResponse;

         if (msg.size () > 0)
         {
            jResponse = createJson (msg[0]);
            m_pIAction->SetResponse (jResponse);
         }

         // A reply that arrives after the caller has been destroyed, or that the
         // client does not understand, must not take the program down.
         if (m_pClosing == nullptr  ||  m_pClosing->load () == false)
         {
            try
            {
               m_pIAction->Response ();
            }
            catch (const std::exception& e)
            {
               (void)e;
            }
            catch (...)
            {
            }
         }
         CLIENT::IACTION* pIActionDone;

         // DropResponse reads m_pIAction under m_CS, so it is cleared there
         // before the action is deleted.
         m_CS.lock ();
         {
            pIActionDone = m_pIAction;
            m_pIAction = nullptr;
         }
         m_CS.unlock ();

         delete pIActionDone;

         m_CS.lock ();
         {
            m_bComplete = true;
         }
         m_CS.unlock ();

         if (m_pClosing == nullptr  ||  m_pClosing->load () == false)
            m_pThrControl->CtlBreak_Thread ();
      }
   );
}

class NET::Impl
{
public:
   Impl (INET* pINet) :
      m_pINet (pINet),
      m_pIControl (NULL),
      m_bVoluntary (false),
      m_kState (eSTATE::NOTCONNECTED)
   {
      m_bClosing.store (false);
      m_bClose_Wait = false;
      m_pThrControl = new THRCONTROL ();

      m_pClient   = new sio::client ();

      m_pClient->set_open_listener  (std::bind (&NET::Impl::onConnect, this));
      m_pClient->set_close_listener (std::bind (&NET::Impl::onClose, this, std::placeholders::_1));
      m_pClient->set_fail_listener  (std::bind (&NET::Impl::onFail, this));
   }

   ~Impl ()
   {
      Close_Wait ();

      delete m_pThrControl;
      m_pThrControl = nullptr;

      if (m_pClient)
         m_pClient->clear_con_listeners ();

      delete m_pClient;
      m_pClient = nullptr;
   }

   void Close_Wait ()
   {
      if (m_bClose_Wait)
         return;

      m_bClose_Wait = true;
      m_bClosing.store (true);

      // Null every in-flight reply before the socket thread can deliver it
      // into a listener this close is about to destroy.
      if (m_pThrControl)
         m_pThrControl->DropAll ();

      if (m_pClient)
         m_pClient->sync_close ();
   }

   void onConnect ()
   {
      SetState (eSTATE::CONNECTED);

      m_pIControl->SocketConnect_Complete (true, false);
      m_pINet->onConnected ();

      m_pClient->socket ()->on 
      (
         "*",
         sio::socket::event_listener_aux
         (
            [&](string const& name, message::ptr const& data, bool isAck, message::list& ack_resp)
            {
               try
               {
                  ordered_json jAction = ordered_json::parse (data->get_string ());

                  m_pINet->onRecv_Request (name, jAction);
               }
               catch (const std::exception& e)
               {
                  (void)e;
               }
            }
         )
      );
   }

   void onClose (client::close_reason const& reason)
   {
      if (m_pIControl)
         m_pIControl->SocketDisconnect_Complete (true);

      m_pINet->onDisconnected ();
   }

   void onFail ()
   {
      m_pINet->onDisconnected ();
   }

   NET::eSTATE GetState ()
   {
      NET::eSTATE kState;

      std::lock_guard<std::recursive_mutex> guard (m_CS);
      {
         kState = m_kState;
      }

      return kState;
   }

   eSTATE SetState (eSTATE kState)
   {
      eSTATE kStateOld;

      std::lock_guard<std::recursive_mutex> guard (m_CS);
      {
         kStateOld = m_kState;
         m_kState = kState;
      }

      return kStateOld;
   }

   bool Connect (const std::string& sEndPoint, ICONTROL* pIControl, bool bVoluntary)
   {
      bool bResult = true;

      if (GetState () == eSTATE::NOTCONNECTED)
      {
         m_pIControl  = pIControl;
         m_bVoluntary = bVoluntary;

/*
         const ioOptions =
         {
            autoConnect:   false,
            reconnection : false,
            transports : ['websocket']
         };
*/
         SetState (eSTATE::CONNECTING);
         m_pClient->connect (sEndPoint);
      }
      else bResult = false;

      return bResult;
   }

   void Close (uint32_t dwResult)
   {
      eSTATE kState = GetState ();

      if (kState > eSTATE::NOTCONNECTED && kState < eSTATE::CLOSED)
      {
         SetState (eSTATE::CLOSED);

         //      this.dwResult = dwResult;

         //      if (dwResult != this.eRESULT.DISCONNECT)
         //         console.log ('UNEXPECTED SOCKET CLOSED: (' + dwResult + ')');

         m_pClient->close ();
      }
   }

   bool Send (CLIENT::IACTION* pIAction)
   {
      bool bResult = true;

      if (GetState () == eSTATE::CONNECTED)
      {
         m_pThrControl->QueueItem (pIAction, m_pClient, &m_bClosing);
      }
      else bResult = false;

      return bResult;
   }

private:
   INET*                         m_pINet;
   ICONTROL*                     m_pIControl;
   bool                          m_bVoluntary;

   sio::client*                  m_pClient;

   std::recursive_mutex          m_CS;
   eSTATE                        m_kState;

   THRCONTROL*                   m_pThrControl;
   std::atomic<bool>             m_bClosing;
   bool                          m_bClose_Wait;
};

/*******************************************************************************************************************************
**                                                   CLASS (NET)                                                              **
*******************************************************************************************************************************/

NET::NET (CLIENT* pClient, INET* pINet)
{
   m_pImpl = new NET::Impl (pINet);
}

NET::~NET ()
{
   delete m_pImpl;
}

/******************************************************************************************************************************/

// ===== Public Methods =====================================================================================================

bool NET::Connect (const std::string& sEndPoint, ICONTROL* pIControl, bool bVoluntary)
{
   return m_pImpl->Connect (sEndPoint, pIControl, bVoluntary);
}

bool NET::Disconnect (ICONTROL* pIControl, bool bVoluntary, bool bDisconnected)
{
   bool bResult = true;

   if (m_pImpl->GetState () == eSTATE::CONNECTED)
   {
//      m_pImpl->m_bVoluntary = bVoluntary;
//      m_pImpl->m_bDisconnected = bDisconnected;

      m_pImpl->Close (eRESULT::DISCONNECT);                  // what if this doesn"t take, and no callback is forthcoming?
   }
   else bResult = false;

   return bResult;
}

void NET::Close_Wait ()
{
   m_pImpl->Close_Wait ();
}

bool NET::Send_Request (RMAP::CORE::CLIENT::IACTION* pIAction)
{
   CLIENT::IACTION* pIActionIO = dynamic_cast<CLIENT::IACTION*> (pIAction);

   return m_pImpl->Send (pIActionIO);
}

/******************************************************************************************************************************/
