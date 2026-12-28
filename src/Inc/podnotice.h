#ifndef _PODNOTICE_H_
#define _PODNOTICE_H_

#include <cmath>
#include <string>

struct PodOffer
{
    unsigned int serial = 0;
    int caller = -1;
    bool rescuer = false;
    bool livePod = false;
    bool friendly = false;
    bool visibleHere = false;
    float seconds = 0;
};

enum class PodReply
{
    Ignore,
    Dismiss,
    Take
};

inline bool ShowPodOffer(const PodOffer& offer)
{
    return offer.serial != 0 && offer.caller >= 0 && offer.rescuer && offer.livePod
        && offer.friendly && offer.visibleHere && std::isfinite(offer.seconds) && offer.seconds > 0;
}

inline PodReply ReplyToPod(const PodOffer& current, unsigned int shownSerial, int shownCaller, bool pointer, bool take, bool legal)
{
    if (!pointer || current.serial != shownSerial || current.caller != shownCaller || !ShowPodOffer(current))
        return PodReply::Ignore;
    if (!take)
        return PodReply::Dismiss;
    return legal ? PodReply::Take : PodReply::Ignore;
}

// While the mouse steers there is no pointer for the buttons, so these lines name the key that brings it. key: empty while the pointer
// is there.
inline std::string PodHintLine(const std::string& key)
{
    return key.empty() ? "Fly home, or call for help and let a friend pick you up."
        : "Fly home, or press " + key + " for the mouse pointer and call for help.";
}

inline std::string PickupHintLine(const std::string& name, const std::string& key)
{
    return key.empty() ? "Fly into the pod, and " + name + " is back in base at once. You get the rescue in your score."
        : "Press " + key + " for the mouse pointer to answer. " + name + " is back in base once you fly into the pod.";
}

inline std::string PodNoticeLine(const std::string& distance, const std::string& travel)
{
    if (distance.empty())
        return "In a pod.";
    std::string line = "In a pod, " + distance + " from you";
    if (!travel.empty())
        line += ", about " + travel + " away";
    return line + ".";
}

#endif
