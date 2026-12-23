/*******************************************************************************************************************************
**                                                                                                                            **
**                                      RMAP_Svc_SocketIO  : Refresh.cpp                                                      **
**                                                                                                                            **
********************************************************************************************************************************
**                              Copyright 2014-2024 Metaversal Corporation. All rights reserved.                              **
*******************************************************************************************************************************/

#include "pch.h"

using namespace RMAP::SVC_SOCKETIO;

/*******************************************************************************************************************************
**                                                     CLASS (Impl)                                                           **
*******************************************************************************************************************************/

class REFRESH::Impl
{
public:
   Impl (CLIENT* pClient, REFRESH* pRefresh) :
      pClient (pClient)
   {
      pIOChange = new IOCHANGE;

      pClient->Recv_Register ("refresh", pRefresh);
   }

   ~Impl ()
   {
      pClient->Recv_Unregister ("refresh");

      delete pIOChange;
   }

   CLIENT* pClient;
   IOCHANGE* pIOChange;
};

/*******************************************************************************************************************************
**                                                   CLASS (REFRESH)                                                          **
*******************************************************************************************************************************/

REFRESH::REFRESH (CLIENT* pClient)
{
   m_pImpl = new REFRESH::Impl (pClient, this);
}

REFRESH::~REFRESH ()
{
   delete m_pImpl;
}

bool REFRESH::Event_Refresh (ordered_json& jResponse)
{
   ordered_json& jControl = jResponse["pControl"];

   m_pImpl->pIOChange->jChange = jResponse["pChange"];

   bool bResult = m_pImpl->pClient->pMem ()->Object_Change
   (
      jControl["Self"]["wClass"],
      jControl["Self"]["twObjectIx"],
      jControl["Child"]["wClass"],
      jControl["Child"]["twObjectIx"],
      jControl["wFlags"],
      m_pImpl->pIOChange,
      this,
      &jResponse
   );

   return bResult;
}

bool REFRESH::onUpdate (RMAP::CORE::MEM::SOURCE* pObject, bool bDiscard, void* pParam)
{
   return false;
}

bool REFRESH::onChange (RMAP::CORE::MEM::SOURCE* pParent, RMAP::CORE::MEM::SOURCE* pObject, RMAP::CORE::MEM::SOURCE* pChild, void* pParam)
{
   IO_OBJECT* pObjectIO = dynamic_cast<IO_OBJECT*> (pObject);
   IO_OBJECT* pChildIO = dynamic_cast<IO_OBJECT*> (pChild);
   ordered_json& jResponse = *(ordered_json*)pParam;

   // pObject and pChild carry only the fields an event changed (an opened child's are all of them).
   if (pObjectIO != NULL)
      pObjectIO->MergeData (jResponse["pObject"]);

   if (pChildIO != NULL)
      pChildIO->MergeData (jResponse["pChild"]);

   return true;
}

bool REFRESH::onRecv_Request (std::string sAction, ordered_json& jData)
{
   return Event_Refresh (jData);
}

/******************************************************************************************************************************/
