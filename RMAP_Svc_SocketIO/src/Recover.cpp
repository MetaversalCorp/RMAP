/*******************************************************************************************************************************
**                                                                                                                            **
**                                               RMAP_Svc_SocketIO : Recover.cpp                                              **
**                                                                                                                            **
********************************************************************************************************************************
**                              Copyright 2014-2024 Metaversal Corporation. All rights reserved.                              **
*******************************************************************************************************************************/

#include "pch.h"

using namespace RMAP::SVC_SOCKETIO;

#ifdef DEBUG_FALSEPOSITIVE
// TEMPORARY -- SUBDBG (see Subscription.cpp). Remove once found.
namespace RMAP
{
   namespace SVC_SOCKETIO
   {
      void SubDbg_Recovered (int wClass, uint64_t twObjectIx);
      void SubDbg_Report ();
   }
}

static void RecoverDbg_Log (const std::string& sWhy, ordered_json& jResponse)
{
   std::string sDump = jResponse.dump ();

   if (sDump.size () > 400)
      sDump = sDump.substr (0, 400) + "...";

   RMAP::CORE::APP::GetInstance ()->LoggerWrite (RMAP::CORE::LOGGER::kLOGLEVEL_Warning, "SUBDBG", "recover dropped (" + sWhy + "): " + sDump);
}
#endif

/*******************************************************************************************************************************
**                                                     CLASS (Impl)                                                           **
*******************************************************************************************************************************/

class RECOVER::Impl
{
public:
   Impl (CLIENT* pClient, RECOVER* pRecover) :
      pClient (pClient)
   {
      pClient->Recv_Register ("recover", pRecover);
   }

   ~Impl ()
   {
      pClient->Recv_Unregister ("recover");
   }

   CLIENT* pClient;
};

/*******************************************************************************************************************************
**                                                   CLASS (RECOVER)                                                          **
*******************************************************************************************************************************/

RECOVER::RECOVER (CLIENT* pClient)
{
   m_pImpl = new RECOVER::Impl (pClient, this);
}

RECOVER::~RECOVER ()
{
   delete m_pImpl;
}

void RECOVER::Object_Recover (ordered_json& jResponse)
{
   int nResultSet, nObject;
   ordered_json pRow, pObjectHead;
   RMAP::CORE::MEM::SOURCE* pObject;

   if (jResponse["nResult"] == 0)
   {
      nResultSet = 0;

      if (nResultSet < jResponse["aResultSet"].size ())
      {
         pRow = jResponse["aResultSet"][nResultSet];

         if (pRow.size () == 1)
         {
            nObject = 0;

            try
            {
               ordered_json jTmp = ordered_json::parse (pRow[nObject]["Object"].template get<std::string> ());
               // Delete Object
               pRow[nObject]["ObjectX"] = jTmp;
            }
            catch (const ordered_json::parse_error& e)
            {
               (void)e;
            }

            pObjectHead = pRow[nObject]["ObjectX"]["ObjectHead"]["Self"];

            if (pObjectHead["wClass"].is_number_integer ()  &&  pObjectHead["twObjectIx"].is_number_integer ()  &&  m_pImpl->pClient->pMem ()->ObjectBank (pObjectHead["wClass"].get<int> ()) != NULL  &&  (pObject = (m_pImpl->pClient->pMem ()->ObjectBank (pObjectHead["wClass"].get<int> ()))->Get (NULL, pObjectHead["twObjectIx"].get<uint64_t> ())) != NULL)
            {
               // pObject.Recovering (pObjectHead.wClass_Object);
               m_pImpl->pClient->pMem ()->Object_Expire_Full (pObject);

               m_pImpl->pClient->Object_Recover (pRow[nObject]["ObjectX"]);

               for (nResultSet++; nResultSet < jResponse["aResultSet"].size (); nResultSet++)
               {
                  pRow = jResponse["aResultSet"][nResultSet];

                  if (pRow.size () > 0)
                  {
                     for (nObject = 0; nObject < pRow.size (); nObject++)
                     {
                        try
                        {
                           ordered_json jTmp = ordered_json::parse (pRow[nObject]["Object"].template get<std::string> ());
                           // Delete Object
                           pRow[nObject]["ObjectX"] = jTmp;
                        }
                        catch (const ordered_json::parse_error& e)
                        {
                           (void)e;
                        }
                     }

                     // pObject.Recovering (pRow[0].Object.ObjectHead.wClass_Object);

                     for (nObject = 0; nObject < pRow.size (); nObject++)
                     {
                        m_pImpl->pClient->Object_Recover (pRow[nObject]["ObjectX"]);
                     }

                     // pObject.Recovered (pRow[0].Object.ObjectHead.wClass_Object);
                  }
               }

               m_pImpl->pClient->pMem ()->Object_Purge_Full (pObject);
               // pObject.Recovered (pObjectHead.wClass_Object);

#ifdef DEBUG_FALSEPOSITIVE
               SubDbg_Recovered (pObjectHead["wClass"].get<int> (), pObjectHead["twObjectIx"].get<uint64_t> ());   // TEMPORARY -- SUBDBG
#endif
            }
#ifdef DEBUG_FALSEPOSITIVE
            else RecoverDbg_Log ("object head unreadable or object not open", jResponse);   // TEMPORARY -- SUBDBG
#endif
         }
#ifdef DEBUG_FALSEPOSITIVE
         else RecoverDbg_Log ("first result set has " + std::to_string (pRow.size ()) + " rows", jResponse);   // TEMPORARY -- SUBDBG
#endif
      }
#ifdef DEBUG_FALSEPOSITIVE
      else RecoverDbg_Log ("no result sets", jResponse);   // TEMPORARY -- SUBDBG
#endif
   }
   else
   {
#ifdef DEBUG_FALSEPOSITIVE
      RecoverDbg_Log ("nResult not 0", jResponse);   // TEMPORARY -- SUBDBG
      SubDbg_Report ();                               // TEMPORARY -- SUBDBG
#endif
   }
}

bool RECOVER::onRecv_Request (std::string sAction, ordered_json& jData)
{
   Object_Recover (jData);

   return true;
}

/******************************************************************************************************************************/
