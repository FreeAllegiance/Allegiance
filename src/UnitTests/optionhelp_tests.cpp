// The lines that say what each setting of the Escape menu does (src/Inc/optionhelp.h)
#include "doctest/doctest.h"
#include "optionhelp.h"

#include <set>

TEST_SUITE_BEGIN("Setting lines");

TEST_CASE("Each line fits in a row, and each setting has one line")
{
    std::set<std::string> names;
    for (const OptionHelp& help : c_optionHelp) {
        const std::string strName = help.szName, strHelp = help.szHelp;
        INFO(strName);
        CHECK(strHelp.size() >= 10);
        CHECK(strHelp.size() <= c_cOptionHelpMax);
        CHECK(strHelp.back() != '.');
        CHECK(strHelp != strName);
        CHECK(names.insert(strName).second);
    }
}

TEST_CASE("A setting gets its line from the list, and keeps its own text if it isn't there")
{
    std::vector<GameOption> options = {
        MakeSwitch("Graphics", "Stars", "", nullptr, nullptr),
        MakeSwitch("Graphics", "Posters", "Old words", nullptr, nullptr),
        MakeSwitch("Graphics", "Not in the list", "Its own words", nullptr, nullptr),
    };
    GameOption heading;
    heading.kind = OptionKind::Heading;
    heading.strName = "Stars";
    options.push_back(heading);
    AddOptionHelp(options);
    CHECK(options[0].strDescription == FindOptionHelp("Stars"));
    CHECK(options[1].strDescription == FindOptionHelp("Posters"));
    CHECK(options[2].strDescription == "Its own words");
    CHECK(options[3].strDescription.empty());
    CHECK(FindOptionHelp("stars") == nullptr);
    CHECK(FindOptionHelp("") == nullptr);
}

TEST_SUITE_END();
