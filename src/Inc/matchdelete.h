#ifndef _MATCHDELETE_H_
#define _MATCHDELETE_H_

#include <string>

constexpr bool c_bRemoveMatch = true;

inline bool CanRemoveMatch(const std::string& askedKey, const std::string& currentKey, bool sameFile, bool editing, bool enabled = c_bRemoveMatch)
{
    return enabled && !editing && sameFile && !askedKey.empty() && askedKey == currentKey;
}

inline int AfterMatchRemoval(int oldIndex, int remaining)
{
    if (remaining <= 0)
        return -1;
    return oldIndex < 0 ? 0 : oldIndex < remaining ? oldIndex : remaining - 1;
}

#endif
