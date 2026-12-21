/*******************************************************************************************************************************
**                                                                                                                            **
**                                                    RMAP_SVC_SB : Time.cpp                                                  **
**                                                                                                                            **
********************************************************************************************************************************
**                              Copyright 2014-2024 Metaversal Corporation. All rights reserved.                              **
*******************************************************************************************************************************/

#include "pch.h"

#include <Eclips3/Chrono.h>

using namespace RMAP::SVC_SB;

/*******************************************************************************************************************************
**                                                     CLASS (Impl)                                                           **
*******************************************************************************************************************************/

class TIME::Impl
{
public:
   Impl (ITIME* pITime) :
      pITime (pITime),
      wtSystem_Current (0)
   {
   }

   ~Impl ()
   {
   }

   ITIME*       pITime;
   std::int64_t wtSystem_Current;
};

/*******************************************************************************************************************************
**                                                     CLASS (TIME)                                                           **
*******************************************************************************************************************************/

TIME::TIME (ITIME* pITime)
{
   m_pImpl = new Impl (pITime);

   // this.fTimeout = this.onTimeout.bind (this);
   // this.pTimeout = new Promise (function (fResolve) { fResolve (true); });
   // this.iTimeout = setInterval (this.fTimeout, 4); // 250 x per sec
}

TIME::~TIME ()
{
   //clearInterval (this.iTimeout);
   //this.iTimeout = null;
}

// ===== Private Methods ====================================================================================================

bool TIME::onTimeout (bool bInterrupt)
{
   bool bResult = false;
   std::int64_t wtCurrent = ECLIPS3::Wt_From_Ut (ECLIPS3::Ut_Now ());

   if (m_pImpl->wtSystem_Current < wtCurrent)
   {
      if (!bInterrupt)
      {
         m_pImpl->wtSystem_Current = wtCurrent;

         m_pImpl->pITime->Tick (m_pImpl->wtSystem_Current);
      }
      else bResult = true;
   }

   return bResult;
}

// ===== Public Methods =====================================================================================================

std::int64_t TIME::Current ()
{
   return m_pImpl->wtSystem_Current;
}

bool TIME::Currentx (std::int64_t wtBase, std::int32_t& wtx)
{
   bool bResult = ECLIPS3::Wtx_From_Wt (wtBase, Current (), wtx);

   return bResult;
}

/******************************************************************************************************************************/
