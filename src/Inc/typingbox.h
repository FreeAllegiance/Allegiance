#ifndef _TYPINGBOX_H_
#define _TYPINGBOX_H_

#include "flightorders.h"
#include <string>

constexpr bool c_bTypingBox = true;
constexpr int c_typingRows = 5;

enum class TalkTo { other, team, everyone, wing, leaders };

inline FlightBox GetTypingBox(int width, int height, bool flight, bool text, bool on = c_bTypingBox)
{
    return on && flight && text ? FitFlightBox({620, 82, 680, 232}, width, height) : FlightBox{};
}

inline int FirstTypingLine(int count)
{
    return count > c_typingRows ? count - c_typingRows : 0;
}

inline TalkTo TypingChoice(int button, bool text, bool hasWing, bool on = c_bTypingBox)
{
    if (!on || !text)
        return TalkTo::other;

    switch (button)
    {
        case 1: return TalkTo::team;
        case 2: return TalkTo::everyone;
        case 3: return hasWing ? TalkTo::wing : TalkTo::other;
        case 4: return TalkTo::leaders;
        default: return TalkTo::other;
    }
}

inline bool AllowsLeaderText(bool leaders, bool text, bool hasWords, bool sonic, bool order, bool on = c_bTypingBox)
{
    return on && leaders && text && hasWords && !sonic && !order;
}

constexpr bool c_bTypingHints = true;

enum class TypingKind { shell, quick, command, target, chat };

struct TypingLine { std::string to, text; };

inline TypingLine ReadTypingLine(TypingKind kind, const std::string& recipient, const std::string& verb,
                                 const std::string& typed, bool on = c_bTypingHints)
{
    if (kind == TypingKind::shell)
        return {"", typed};
    if (kind == TypingKind::quick && recipient.empty())
        return {"Quick chat", ""};

    const std::string to = "To " + recipient + ":";
    if (kind == TypingKind::quick)
        return {to, on ? "Pick a line" : ""};
    if (kind == TypingKind::target)
        return {to, on ? "Right-click a target" : ""};
    if (kind == TypingKind::command && !verb.empty())
        return {to, verb + " " + typed};
    return {to, typed};
}

#endif
