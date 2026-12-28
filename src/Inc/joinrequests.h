#ifndef _JOINREQUESTS_H_
#define _JOINREQUESTS_H_

#include <deque>

// What this player asked the lobby for, and hasn't heard back about. The lobby can't be told that the player changed their mind: its answer
// comes all the same, maybe after they asked for another game. This says which answers still count.
// The lobby answers in order, except that the game it creates is ready a while after it said it would be. Plain values only, so
// src/UnitTests can try it.
class JoinRequests
{
public:
    void AskToJoin(unsigned long cookie)
    {
        m_requests.push_back({ false, true, cookie });
    }

    void AskToCreate()
    {
        m_requests.push_back({ true, true, 0 });
    }

    // The player doesn't want any of it any more.
    void CancelAll()
    {
        for (Request& request : m_requests)
            request.bWanted = false;
    }

    // The lobby is gone, and its answers with it.
    void Clear()
    {
        m_requests.clear();
    }

    // Each of these returns whether the answer counts.

    // the lobby has a server for the new game, which gets this cookie
    bool OnCreateAck(unsigned long cookie)
    {
        for (Request& request : m_requests) {
            if (request.bCreate && request.cookie == 0) {
                request.cookie = cookie;
                return request.bWanted;
            }
        }
        return false;
    }

    bool OnCreateRefused()
    {
        return Take([](const Request& request) { return request.bCreate && request.cookie == 0; });
    }

    // the server of a game this player asked to join, or of the one that was created for them
    bool OnJoin(unsigned long cookie)
    {
        return Take([cookie](const Request& request) { return request.cookie == cookie && cookie != 0; });
    }

    // this answer doesn't say which game it is about
    bool OnJoinRefused()
    {
        return Take([](const Request& request) { return !request.bCreate; });
    }

    // the game is gone from the lobby's list; only one that was still being created has nothing else coming
    void OnGameGone(unsigned long cookie)
    {
        Take([cookie](const Request& request) { return request.bCreate && request.cookie == cookie && cookie != 0; });
    }

private:
    struct Request
    {
        bool bCreate;
        bool bWanted;
        unsigned long cookie;   // 0 until the lobby has given the new game one
    };
    std::deque<Request> m_requests; // the oldest first

    template<class Is>
    bool Take(Is is)
    {
        for (auto it = m_requests.begin(); it != m_requests.end(); ++it) {
            if (is(*it)) {
                const bool bWanted = it->bWanted;
                m_requests.erase(it);
                return bWanted;
            }
        }
        return false;
    }
};

#endif
