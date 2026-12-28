#ifndef _serverpings_h_
#define _serverpings_h_

#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <iphlpapi.h>
#include <icmpapi.h>
#pragma comment(lib, "iphlpapi.lib")

// Measures how far away game servers are, for the home screen's one-click Create game.
// Every server is asked at the same time, each on its own thread. The threads share only this object, so the game never
// waits for them. All have finished after about a second.
class ServerPings {
private:
    static const DWORD c_msTimeout = 500;
    static const int c_cTries = 2; // the first can be slow while the route is being found

    std::atomic<int> m_cLeft{ 0 };
    std::mutex m_mutex;
    std::map<std::string, int> m_times;

    // Returns the shortest time in milliseconds, or -1 if there is no answer. Takes only numeric addresses.
    static int Measure(const std::string& strAddress) {
        unsigned long address = inet_addr(strAddress.c_str());
        HANDLE hIcmp = address == INADDR_NONE ? INVALID_HANDLE_VALUE : IcmpCreateFile();
        if (hIcmp == INVALID_HANDLE_VALUE) {
            return -1;
        }

        int msBest = -1;
        for (int i = 0; i < c_cTries; ++i) {
            char data[] = "ping";
            BYTE reply[sizeof(ICMP_ECHO_REPLY) + sizeof(data) + 64];
            if (IcmpSendEcho(hIcmp, address, data, sizeof(data), NULL, reply, sizeof(reply), c_msTimeout) > 0) {
                const ICMP_ECHO_REPLY* preply = (const ICMP_ECHO_REPLY*)reply;
                int ms = (int)preply->RoundTripTime;
                if (preply->Status == IP_SUCCESS && (msBest == -1 || ms < msBest)) {
                    msBest = ms;
                }
            }
        }
        IcmpCloseHandle(hIcmp);
        return msBest;
    }

public:
    static std::shared_ptr<ServerPings> Start(const std::vector<std::string>& addresses) {
        auto pPings = std::make_shared<ServerPings>();
        for (const std::string& strAddress : addresses) {
            ++pPings->m_cLeft;
            try {
                std::thread([pPings, strAddress]() {
                    int ms = Measure(strAddress);
                    {
                        std::lock_guard<std::mutex> lock(pPings->m_mutex);
                        pPings->m_times[strAddress] = ms;
                    }
                    --pPings->m_cLeft;
                }).detach();
            }
            catch (const std::exception&) {
                --pPings->m_cLeft; // no thread, so this one has no time
            }
        }
        return pPings;
    }

    bool IsDone() const {
        return m_cLeft == 0;
    }

    // In milliseconds, or -1 if the server didn't answer.
    int GetTime(const std::string& strAddress) {
        std::lock_guard<std::mutex> lock(m_mutex);
        auto found = m_times.find(strAddress);
        return found == m_times.end() ? -1 : found->second;
    }
};

#endif
