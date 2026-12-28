#ifndef _VIEWHOLD_H_
#define _VIEWHOLD_H_

constexpr bool c_bViewHold = true;

enum class HoldStep { None, Borrow, Restore, Keep };

struct ViewHold
{
    bool borrowed = false;
    bool waitUp = false;
};

inline HoldStep StepViewHold(ViewHold& state, bool allowed, bool steering, bool down, bool chose, bool busy, bool on = c_bViewHold)
{
    if (!on) {
        state = {};
        return HoldStep::None;
    }
    if (!allowed || chose) {
        const bool borrowed = state.borrowed;
        state = { false, down };
        if (!borrowed)
            return HoldStep::None;
        return allowed ? HoldStep::Keep : HoldStep::Restore;
    }
    if (state.borrowed) {
        if (down || busy)
            return HoldStep::None;
        state.borrowed = false;
        return HoldStep::Restore;
    }
    if (!down) {
        state.waitUp = false;
        return HoldStep::None;
    }
    if (state.waitUp || !steering || busy) {
        state.waitUp = true;
        return HoldStep::None;
    }
    state.borrowed = true;
    return HoldStep::Borrow;
}

#endif
