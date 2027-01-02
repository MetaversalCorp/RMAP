/*******************************************************************************************************************************
**                                                                                                                            **
**                                                    RMAP_cpp : Registry.cpp                                                 **
**                                                                                                                            **
********************************************************************************************************************************
**                              Copyright 2014-2024 Metaversal Corporation. All rights reserved.                              **
*******************************************************************************************************************************/
                  
#include "pch.h"

#include <mutex>

using namespace RMAP::CORE;

/*******************************************************************************************************************************
**                                                     CLASS (Impl)                                                           **
*******************************************************************************************************************************/

class REGISTRY::Impl
{
public:
   Impl ()
   {
   }

   ~Impl ()
   {
   }

   // Every session with one namespace shares its zone, so it lasts until the last
   // of them has closed it.
   struct ZONE_USE
   {
      ZONE* pZone;
      int   nUser;
   };

   std::map<std::string, std::map<std::string, std::string>> apContent;
   std::map<std::string, ZONE_USE>                           aZone;
   std::mutex                                                mxRegistry;
};

/*******************************************************************************************************************************
**                                                     CLASS (REGISTRY)                                                       **
*******************************************************************************************************************************/

REGISTRY::REGISTRY (std::string sZone) :
   m_pImpl (new REGISTRY::Impl ())
{
   std::ifstream file ("RMAP.json");
   std::string sLine;

   if (file.is_open ())
   {
      while (std::getline (file, sLine))
      {
#ifdef TBD_FUTURE
         m_pImpl->apContent.insert ({ szBuffer, {} });
         auto pContent = m_pImpl->apContent[szBuffer];

         while (fgets (szBuffer, sizeof (szBuffer), fp) != NULL && szBuffer[0] != '\n')
         {
            for (i = 0; szBuffer[i] != 0 && szBuffer[i] != ' '; i++);

            if (szBuffer[i] == ' ')
            {
               szBuffer[i] = 0;

               pContent[szBuffer] = (szBuffer + i + 1);
            }
         }
#endif
      }
#ifdef TBD_FUTURE
      if (feof (fp))
#endif
      {
         ZoneOpen ("Origin");
      }

      file.close ();
   }
}

REGISTRY::~REGISTRY ()
{
   delete m_pImpl;
}

void REGISTRY::Save ()
{
#ifdef TBD_FUTURE
   FILE* fp;

   if ((fp = fopen ("RMAP.json", "w")) != NULL)
   {
      for (auto const& ZoneItem : m_pImpl->apContent)
      {
         fprintf (fp, "%s\n", ZoneItem.first.c_str ());

         for (auto const& Item : ZoneItem.second)
         {
            fprintf (fp, "%s %s\n", Item.first.c_str (), Item.second.c_str ());
         }

         fprintf (fp, "\n");
      }

      fclose (fp);
   }
#endif
}

REGISTRY::ZONE* REGISTRY::ZoneOpen (const std::string& sZone)
{
   std::lock_guard<std::mutex> guard (m_pImpl->mxRegistry);

   ZONE* pZone = nullptr;
   std::map<std::string, Impl::ZONE_USE>::iterator it;

   it = m_pImpl->aZone.find (sZone);

   if (it == m_pImpl->aZone.end ())
   {
      pZone = new ZONE (this, sZone);

      m_pImpl->aZone[sZone] = { pZone, 1 };

      auto it = m_pImpl->apContent.find (sZone);

      if (it == m_pImpl->apContent.end ())
      {
         m_pImpl->apContent[sZone] = {};
         Save ();
      }
   }
   else
   {
      pZone = it->second.pZone;

      it->second.nUser++;
   }

   return pZone;
}

void REGISTRY::ZoneClose (const std::string& sZone)
{
   std::lock_guard<std::mutex> guard (m_pImpl->mxRegistry);

   std::map<std::string, Impl::ZONE_USE>::iterator it;

   it = m_pImpl->aZone.find (sZone);

   if (it != m_pImpl->aZone.end ()  &&  --it->second.nUser == 0)
   {
      delete it->second.pZone;

      m_pImpl->aZone.erase (it);
   }
}

bool REGISTRY::Get (const std::string& sZone, const std::string& sName, std::string& sValue)
{
   std::lock_guard<std::mutex> guard (m_pImpl->mxRegistry);

   bool bResult;
   auto it = m_pImpl->apContent[sZone].find (sName);

   if (it != m_pImpl->apContent[sZone].end ())
   {
      bResult = true;
      sValue = it->second;
   }
   else bResult = false;

   return bResult;
}

void REGISTRY::Set (const std::string& sZone, const std::string& sName, const std::string& sValue, bool bPermanent)
{
   std::lock_guard<std::mutex> guard (m_pImpl->mxRegistry);

   m_pImpl->apContent[sZone][sName] = sValue;
   Save ();
}

void REGISTRY::Remove (const std::string& sZone, const std::string& sName)
{
   std::lock_guard<std::mutex> guard (m_pImpl->mxRegistry);

   m_pImpl->apContent[sZone].erase (sName);
   Save ();
}

void REGISTRY::Clear (const std::string& sZone)
{
   std::lock_guard<std::mutex> guard (m_pImpl->mxRegistry);

   m_pImpl->apContent[sZone].clear ();
   Save ();
}

/*******************************************************************************************************************************
**                                                     CLASS (Impl)                                                           **
*******************************************************************************************************************************/

class REGISTRY::ZONE::Impl
{
public:
   Impl (REGISTRY* pRegistry, const std::string& sZone) :
      pRegistry (pRegistry),
      sZone (sZone)
   {
   }

   ~Impl ()
   {
   }

   REGISTRY*      pRegistry;
   std::string    sZone;
};

/*******************************************************************************************************************************
**                                                     CLASS (REGISTRY::ZONE)                                                 **
*******************************************************************************************************************************/

REGISTRY::ZONE::ZONE (REGISTRY* pRegistry, const std::string& sZone)
{
   m_pImpl = new REGISTRY::ZONE::Impl (pRegistry, sZone);
}

REGISTRY::ZONE::~ZONE ()
{
   delete m_pImpl;
}

bool REGISTRY::ZONE::Get (const std::string& sName, std::string& sValue)
{
   return m_pImpl->pRegistry->Get (m_pImpl->sZone, sName, sValue);
}

void REGISTRY::ZONE::Set (const std::string& sName, const std::string& sValue, bool bPermanent)
{
   m_pImpl->pRegistry->Set (m_pImpl->sZone, sName, sValue, bPermanent);
}

void REGISTRY::ZONE::Remove (const std::string& sName)
{
   m_pImpl->pRegistry->Remove (m_pImpl->sZone, sName);
}

void REGISTRY::ZONE::Clear ()
{
   m_pImpl->pRegistry->Clear (m_pImpl->sZone);
}

/******************************************************************************************************************************/
