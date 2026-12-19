/*-------------------------------------------------------------------------
  allegdb.cpp
  
  Implementation of OLE DB layer for Allegiance
  
  Owner: 
  
  Copyright 1986-2000 Microsoft Corporation, All Rights Reserved
 *-----------------------------------------------------------------------*/

#include "pch.h"
#include "allegdb.h"

unsigned CALLBACK SQLQueueProc(void * pvSQLQueueThread)
{
  CSQLQueueThread * pSQLQueueThread = (CSQLQueueThread *) pvSQLQueueThread;
  HANDLE rgeventHandles[1];
  rgeventHandles[0] = pSQLQueueThread->GetEventDie();
  DWORD cHandles = sizeof(rgeventHandles) / sizeof(rgeventHandles[0]);
  DWORD dwWait = WAIT_TIMEOUT;

  do
  {
    //Wait until either we get a message or we ran out of time
    dwWait = MsgWaitForMultipleObjects(cHandles, rgeventHandles, FALSE, INFINITE, QS_ALLINPUT);

    // Process the message queue, if any messages were received
    static MSG msg;
    while (WAIT_OBJECT_0 != dwWait && PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
    {
      // dispatch Windows Messages to allow for the admin tool's COM to work
      TranslateMessage(&msg);
      switch (msg.message)
      {
        case wm_sql_addquery:
        {
          pSQLQueueThread->AddQuery((CSQLQuery*) msg.lParam);
          break;
        }
        
        case WM_QUIT:
          dwWait = WAIT_OBJECT_0; // let the thread be shutdown by sending a quit, or signalling pSqlThread->m_hEventExit
          break;

        default:
          ZError("SQLThreadProc: Unexpected thread message.\n");
      }
    }
  } while (WAIT_OBJECT_0 != dwWait); 
  
  return 0;
}


unsigned CALLBACK SQLThreadProc(void * pvsqlThread)
{
  // Uses CSQLCore only while holding the core gate (see CSQLThread::EnterCore), so ~CSQLCore can
  // abandon this thread safely if it is stuck in OLE DB at shutdown.
  CSQLThread * pSqlThread = (CSQLThread *) pvsqlThread;
  CSQLCore * psql = pSqlThread->GetSQLCore();
  HRESULT hr = E_FAIL;

  // These handles stay open while any SQL thread is still running (see ~CSQLCore).
  HANDLE rgeventHandles[2];
  if (!pSqlThread->EnterCore())
    return 0;
  rgeventHandles[0] = pSqlThread->GetEventDie();
  rgeventHandles[1] = pSqlThread->GetNotify() ? psql->GetNotifySemaphore() : psql->GetSilentSemaphore();
  pSqlThread->LeaveCore();
  DWORD cHandles = sizeof(rgeventHandles) / sizeof(rgeventHandles[0]);

  hr = pSqlThread->Open();
  if (FAILED(hr))
    return hr;
  DWORD dwWait = WAIT_TIMEOUT;

  do
  {
    //Wait until either we get a message or we ran out of time
    dwWait = WaitForMultipleObjects(cHandles, rgeventHandles, FALSE, INFINITE);

    switch (dwWait)
    {
      case WAIT_OBJECT_0: // pSqlThread->m_hEventExit
        break;

      case WAIT_OBJECT_0 + 1: // spemaphore for the queue we're servicing
        // We may not actually get the query that we were signaled for, but that doesn't matter
        if (!pSqlThread->EnterCore())
          return 0;
        if (!pSqlThread->ServiceQuery(pSqlThread->GetNotify() ? psql->GetNotifyQuery() : psql->GetSilentQuery()))
          return 0; // shutting down
        break;

      default:
        ZError("Unexpected object signaled in SQLThreadProc.\n");
    }

  } while (WAIT_OBJECT_0 != dwWait);

  return 0;
}


HRESULT CSQLCore::Init(LPCOLESTR strSQLConfig, DWORD nThreadIDNotify, DWORD cSilentThreads, 
                       DWORD cNotifyThreads)

{
  HRESULT hr = E_FAIL;
  if (cSilentThreads + cNotifyThreads < 1 || 
      cSilentThreads + cNotifyThreads > 20) // must have between 1 and 20 threads
    return E_INVALIDARG;

  m_nThreadIDNotify = nThreadIDNotify;
  m_cSilentThreads = cSilentThreads;
  m_cNotifyThreads = cNotifyThreads;

  // create event used to signal that ALL sql threads should exit
  m_hKillSQLEvent = CreateEvent(NULL, TRUE, FALSE, NULL);
  assert(m_hKillSQLEvent);

  hr = m_connection.OpenFromInitializationString(strSQLConfig);
  if (FAILED(hr))
  {
    DumpErrorInfo(m_connection.m_spInit, IID_IDBInitialize, NULL);
    return hr;
  }

  m_hQueryNotify = CreateSemaphore(NULL, 0, MAXLONG, NULL);
  m_hQuerySilent = CreateSemaphore(NULL, 0, MAXLONG, NULL);

  m_pthdQueue = new CSQLQueueThread(m_hKillSQLEvent, this);
  assert (m_pthdQueue);

  m_pargSilentThreads = (CSQLThread **) new char[sizeof(CSQLThread *) * m_cSilentThreads];
  m_pargNotifyThreads = (CSQLThread **) new char[sizeof(CSQLThread *) * m_cNotifyThreads];

  DWORD i = 0;
  for (i = 0; i < m_cNotifyThreads; i++)
  {
    m_pargNotifyThreads[i] = new CSQLThread(m_hKillSQLEvent, true, this);
  }

  for (i = 0; i < m_cSilentThreads; i++)
  {
    m_pargSilentThreads[i] = new CSQLThread(m_hKillSQLEvent, false, this);
  }

  return hr;
}


// Milliseconds left of a timeout that started at dwStart (GetTickCount), or 0.
static DWORD RemainingMs(DWORD dwStart, DWORD msTotal)
{
  DWORD msElapsed = GetTickCount() - dwStart;
  return msElapsed < msTotal ? msTotal - msElapsed : 0;
}


CSQLCore::~CSQLCore()
{
  // R6: signal ALL sql threads (queue + workers) to exit. m_hKillSQLEvent is a
  // manual-reset event, so a single SetEvent wakes every waiter and stays
  // signaled. Each wrapper's destructor then waits for its own thread to exit
  // before it is freed (see StartOwnedSQLThread / JoinOwnedSQLThread), so a
  // worker still in ServiceQuery can't touch a deleted CSQLThread or CSession.
  // ServiceQuery stops retrying once this event is set, so the joins finish.
  //
  // A worker blocked inside OLE DB (the SQL server stopped answering) can't see
  // the event, so the worker joins share one time limit. A worker that doesn't
  // exit in time is abandoned. We wait until it is not using this object (its
  // core gate, see CSQLThread::EnterCore). After that it never touches this
  // object, the app or its query again: when its OLE DB call returns, it sees the
  // kill event and exits. Its wrapper (which holds the gate and its session) is not
  // deleted, and the handles it waits on are not closed. The process is shutting
  // down, so that small leak doesn't matter.
  if (m_hKillSQLEvent)
    SetEvent(m_hKillSQLEvent);

  bool fAllExited = true;

  // The queue thread never calls into OLE DB; it only waits for messages or the
  // kill event, so it always exits and can be waited for without a limit.
  if (m_pthdQueue)
  {
    m_pthdQueue->Join(INFINITE);
    delete m_pthdQueue;
    m_pthdQueue = NULL;
  }

  DWORD dwJoinStart = GetTickCount(); // one shared limit, so many stuck threads don't add up
  DWORD i = 0;
  for (i = 0; i < m_cNotifyThreads + m_cSilentThreads; i++)
  {
    CSQLThread ** ppthd = i < m_cNotifyThreads
      ? (m_pargNotifyThreads ? &m_pargNotifyThreads[i] : NULL)
      : (m_pargSilentThreads ? &m_pargSilentThreads[i - m_cNotifyThreads] : NULL);
    if (!ppthd || !*ppthd)
      continue;

    // TODO: cleanup m_listQuries
    if ((*ppthd)->Join(RemainingMs(dwJoinStart, c_msSQLThreadJoinTimeout)))
      delete *ppthd;
    else
    {
      (*ppthd)->WaitUntilOutOfCore();
      fAllExited = false;
    }
    *ppthd = NULL;
  }
  delete [] m_pargNotifyThreads;
  m_pargNotifyThreads = NULL;
  delete [] m_pargSilentThreads;
  m_pargSilentThreads = NULL;

  if (!fAllExited)
  {
    debugf("~CSQLCore: some SQL threads did not exit; leaving their handles open.\n");
    return;
  }

  CloseHandle(m_hQueryNotify);
  CloseHandle(m_hQuerySilent);

  // All threads that waited on the kill event have now been released; close it.
  if (m_hKillSQLEvent)
  {
    CloseHandle(m_hKillSQLEvent);
    m_hKillSQLEvent = NULL;
  }
}


void CSQLCore::AddQuery(CSQLQuery * pquery)
{
  HANDLE h = NULL;
  if (pquery->GetNotify())
  {
    m_listQueriesNotify.last(pquery);
    h = GetNotifySemaphore();
  }
  else 
  {
    m_listQueriesSilent.last(pquery);
    h = GetSilentSemaphore();
  }
  ReleaseSemaphore(h, 1, NULL); // signal some thread to pick up the query
}


void CSQLCore::PostQuery(CSQLQuery * pquery)
{
  PostThreadMessage(m_pthdQueue->GetThreadID(), wm_sql_addquery, (WPARAM) NULL, (LPARAM) pquery);
}


bool CSQLThread::ServiceQuery(CSQLQuery * pqueryNew)
{
  // Called holding the core gate. It lets go only around OnPrepare and OnExecute,
  // which can block in OLE DB and use only this thread's session and cached copy.
  CSQLQuery * pqueryCache = NULL;
  REFGUID guid = pqueryNew->GetGuid();
  HRESULT hrQuery = E_FAIL; // it is important that ONLY results from calls to pqueryCache be assigned here

  // See if this query is already in the per-thread cache
  for (SLinkQueries * plinkQuery = m_listQueries.first(); plinkQuery && !pqueryCache; plinkQuery = plinkQuery->next())
  {
    CSQLQuery * pqueryT = plinkQuery->data();
    if (pqueryT->GetGuid() == guid)
    {
      // make sure we didn't accidentally use the same guid twice for different queries
      assert(!lstrcmp(pqueryNew->GetStrQuery(), pqueryT->GetStrQuery()));
      pqueryCache = pqueryT;
    }
  }

  if (!pqueryCache) // the first time this thread has seen this query, so let's add it to our reportoire
  {
    //pqueryCache = pqueryNew;
    pqueryCache = pqueryNew->Copy(NULL);
    m_listQueries.first(pqueryCache);
    LeaveCore();
    hrQuery = pqueryCache->OnPrepare(m_session);
    if (!EnterCore())
      return false;
  }
  else
  {
    hrQuery = S_OK;
    pqueryNew->Copy(pqueryCache);
  }

  bool fRetry = SUCCEEDED(hrQuery);
  int cRetries = 0;
  while (fRetry)
  {
    LeaveCore();
    hrQuery = pqueryCache->OnExecute();
    if (!EnterCore())
      return false;
    if (SUCCEEDED(hrQuery))
    {
      fRetry = false;
    }
    else
    {
      m_psql->DumpErrorInfo(pqueryCache->GetIUnknown(), IID_ICommand, &fRetry);
      if (fRetry)
      {
        debugf("Query deadlocked or timed-out. Retry #%d\n", ++cRetries);
        // Back off before retrying, but stop at once if we're shutting down:
        // ~CSQLCore waits for this thread to exit. The query is dropped then.
        // It must not go down the failure path below: DumpErrorInfo
        // deliberately faults on a failure it isn't told to retry.
        if (WaitForSingleObject(m_hEventDie, 50 * cRetries) == WAIT_OBJECT_0)
        {
          LeaveCore();
          return false;
        }
      }
    }
  }

  if (FAILED(hrQuery))
    m_psql->DumpErrorInfo(pqueryCache->GetIUnknown(), IID_ICommand, NULL);

  pqueryCache->Copy(pqueryNew);
  // We post it whether the client requested notification or not, because at least we need to let the query clean up itself
  if (pqueryNew->GetCallbackOnMainThread())
  {
    BOOL bPosted = PostThreadMessage(GetSQLCore()->GetNotifyThreadID(), wm_sql_querydone, (WPARAM) NULL, (LPARAM) pqueryNew);
    if (!bPosted)
    {
      // If the PostThreadMessage failed because the thread id is gone, we still need to clean up
      DWORD dwLastError = ::GetLastError();
      if (ERROR_INVALID_THREAD_ID == dwLastError)
      {
        pqueryNew->DataReady();
      }
    }
  }
  else
  {
    pqueryNew->DataReady();
  }

  LeaveCore();
  return true;
}


