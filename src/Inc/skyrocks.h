#ifndef _SKYROCKS_H_
#define _SKYROCKS_H_

#include <string>

constexpr bool c_bRockRelief = true;
constexpr int c_rockSeed = 3904;

// Only the new rock pictures belong here.
inline std::string ExtraRockFile(const std::string& model, bool modern, bool enabled = c_bRockRelief)
{
    if (!modern || !enabled)
        return {};
    if (model == "bgrnd05")
        return "environmentfirst/plain.png";

    static const struct { const char* model; const char* file; } rocks[] = {
        {"bgrnd55", "environmentrocks/helium.png"},
        {"bgrnd51", "environmentrocks/uranium.png"},
        {"bgrnd52", "environmentrocks/silicon.png"},
        {"bgrnd53", "environmentrocks/carbon.png"}
    };
    const std::string name = model == "bgrnd56" ? "bgrnd55" : model;
    for (const auto& rock : rocks)
        if (name == rock.model)
            return rock.file;
    return {};
}

#endif
