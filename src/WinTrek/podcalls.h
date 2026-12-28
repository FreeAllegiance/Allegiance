#ifndef _PODCALLS_H_
#define _PODCALLS_H_

// Calls for help from pods, as the flying screen asks for them. BaseClient keeps them (clintlib\podcalls.cpp), and the server decides
// who may call and who hears it (FedSrv\podcalls.cpp).

struct PodCall
{
    unsigned int serial = 0;
    int          caller = -1;       // the ship
    float        secondsLeft = 0;   // until their pod is out of air
};

// True if the call went out. It doesn't say whether anybody hears it.
inline bool SendPodCall()
{
    return trekClient.CallPodHelp();
}

// The first call that still counts, one for each caller: the oldest, unless it was put last
inline bool ReadPodCall(PodCall& call)
{
    ShipID shipID = NA;
    if (!trekClient.GetPodCall(call.serial, shipID, call.secondsLeft))
        return false;
    call.caller = shipID;
    return true;
}

// For us only. The others who heard it keep it.
inline void ClosePodCall(unsigned int serial)
{
    trekClient.EndPodCall(serial);
}

// This caller is out of sight, so the next one has the notice.
inline void PutPodCallLast(unsigned int serial)
{
    trekClient.PutPodCallLast(serial);
}

#endif
