#ifndef _PLAYERPINGS_H_
#define _PLAYERPINGS_H_

// Player Pings in the main menu, for the look of the new screens. The limits are those of the old window's green, yellow and red
// (TrekWindowImpl::ShowPlayerPings). This takes plain values and needs no other header of the game, so tests can call it.

#include <algorithm>
#include <string>
#include <vector>

enum class PingGrade { Good, Fair, Poor };

struct PlayerPing
{
    std::string strName;
    int ping;       // in ms
    int loss;       // in percent
    bool bOwn;
};

inline PingGrade GradePing(int ping) { return ping < 150 ? PingGrade::Good : ping < 300 ? PingGrade::Fair : PingGrade::Poor; }
inline PingGrade GradeLoss(int loss) { return loss < 5 ? PingGrade::Good : loss < 15 ? PingGrade::Fair : PingGrade::Poor; }

// What the server says is brought into the same range as in the old window
inline PlayerPing MakePlayerPing(const std::string& strName, unsigned int ping, unsigned int loss, bool bOwn)
{
    return { strName, ping > 1000 ? 999 : ping < 10 ? 10 : (int)ping, loss > 100 ? 99 : (int)loss, bOwn };
}

// Us first, as in the old window, so that we needn't look for ourselves in a long list. Then the best connection first
inline void SortPlayerPings(std::vector<PlayerPing>& pings)
{
    std::stable_sort(pings.begin(), pings.end(), [](const PlayerPing& a, const PlayerPing& b) {
        return a.bOwn != b.bOwn ? a.bOwn : a.ping != b.ping ? a.ping < b.ping : a.loss != b.loss ? a.loss < b.loss : a.strName < b.strName;
    });
}

// Of all of them, us too. 0 without any
inline PlayerPing GetAveragePing(const std::vector<PlayerPing>& pings)
{
    PlayerPing average = { "Average", 0, 0, false };
    for (const PlayerPing& ping : pings) {
        average.ping += ping.ping;
        average.loss += ping.loss;
    }
    if (!pings.empty()) {
        average.ping /= (int)pings.size();
        average.loss /= (int)pings.size();
    }
    return average;
}

#endif
