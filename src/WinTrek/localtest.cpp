#include "pch.h"
#include "localtest.h"
#include "screen.h"

#include <controls.h>
#include <FrameCapture.h>

#include <iphlpapi.h>
#pragma comment(lib, "iphlpapi.lib")

//////////////////////////////////////////////////////////////////////////////
//
// Scripted test game (-localtest). See localtest.h.
//
//////////////////////////////////////////////////////////////////////////////

extern bool g_bAFKToggled; // WinTrek.cpp: the player chose to be away, so moving the mouse doesn't end it

namespace {
    const int full = 1 << LocalTest::modeFull;
    const int stay = 1 << LocalTest::modeStay;
    const int join = 1 << LocalTest::modeJoin;
    const int upgrades = 1 << LocalTest::modeUpgrades;
    const int magnet = 1 << LocalTest::modeMagnet;
    const int alone = upgrades | magnet;
    const int screens = 1 << LocalTest::modeScreens;
    const int screensJoin = 1 << LocalTest::modeScreensJoin;
    const int plays = full | stay | join | alone | screens | screensJoin | 1 << LocalTest::modeLeaveEarly;
    const int lobbyStops = 1 << LocalTest::modeLobbyStops;

    enum HomeScreen { anyHome, newHome, oldHome };

    // In order. Each one must happen within this many seconds of the one before.
    struct TestStep {
        const char* szName;
        int         modes = plays;
        float       secondsAllowed = 60.0f;
        bool        bRestartOnly = false;   // skipped without -localtestrestart
        HomeScreen  home = anyHome;         // skipped with the other home screen
        bool        bViewsOnly = false;     // skipped without -localtestviews
        bool        bLookOnly = false;      // skipped without -localtestlook
        bool        bMinerOnly = false;     // skipped without -localtestminer
        enum Pods { anyPods, podsOnly, notPods } pods = anyPods;    // only with, or only without -localtestpods
        bool        bCashOnly = false;      // skipped without -localtestcash
        bool        bLootOnly = false;      // skipped without -localtestloot
        bool        bMatchEndOnly = false;  // skipped without -localtestmatchend
        bool        bPasswordOnly = false;  // skipped without -localtestpassword
        bool        bSetupOnly = false;     // skipped without -localtestsetup
        bool        bTourOnly = false;      // skipped without -localtesttour
        bool        bReadyOnly = false;     // skipped without -localtestready
    };
    // At the old home screen, where one player sets up a classic game.
    TestStep ReadyStep(const char* szName)
    {
        TestStep step;
        step.szName = szName;
        step.modes = full;
        step.home = oldHome;
        step.bReadyOnly = true;
        return step;
    }
    TestStep TourStep(const char* szName)
    {
        TestStep step;
        step.szName = szName;
        step.modes = full;
        step.home = newHome;
        step.pods = TestStep::notPods;
        step.bTourOnly = true;
        return step;
    }
    TestStep MatchEndStep(const char* szName)
    {
        TestStep step;
        step.szName = szName;
        step.modes = stay | join;
        step.bRestartOnly = true;
        step.bMatchEndOnly = true;
        return step;
    }
    TestStep PasswordStep(const char* szName, int modes)
    {
        TestStep step;
        step.szName = szName;
        step.modes = modes;
        step.bPasswordOnly = true;
        return step;
    }
    TestStep SetupStep(const char* szName, int modes = stay, float secondsAllowed = 60.0f)
    {
        TestStep step;
        step.szName = szName;
        step.modes = modes;
        step.secondsAllowed = secondsAllowed;
        step.bRestartOnly = true;
        step.bSetupOnly = true;
        return step;
    }
    TestStep CashStep(const char* szName, int modes, float secondsAllowed)
    {
        TestStep step;
        step.szName = szName;
        step.modes = modes;
        step.secondsAllowed = secondsAllowed;
        step.bCashOnly = true;
        return step;
    }
    TestStep LootStep(const char* szName, float secondsAllowed)
    {
        TestStep step;
        step.szName = szName;
        step.modes = join;
        step.secondsAllowed = secondsAllowed;
        step.bLootOnly = true;
        return step;
    }
    const TestStep c_allSteps[] = {
        { "home screen shown", plays | lobbyStops }, // one frame of it has been drawn
        { "games listed", plays | lobbyStops },     // the home screen has the server list (introscreen.cpp), or the old game list is signed in (gamescreen.cpp)
        PasswordStep("create window pictured", stay),   // the newer home screen's, which the test then uses (introscreen.cpp)
        PasswordStep("locked game listed", join),      // and pictured
        PasswordStep("asked for the password", join),
        PasswordStep("wrong password refused", join),
        { "game list pictured", screens },          // the game screen does these four (gamescreen.cpp)
        { "filter window pictured", screens },
        { "create window pictured", screens },
        { "game to join pictured", screensJoin, 180.0f },
        { "password asked", screensJoin },
        { "password window pictured", screensJoin },
        { "joined mission" },   // FM_S_JOINED_MISSION (clintlib/appmsg.cpp)
        { "player info" },      // our own FM_S_PLAYERINFO, after the core has loaded (clintlib/appmsg.cpp)
        { "placed on a team", plays, 60.0f, false, newHome },   // by the server, which the home screen asked (introscreen.cpp)
        { "team screen", plays, 60.0f, false, oldHome },
        { "team lobby pictured", screens },         // nobody is on a team yet
        { "details screen pictured", screens },     // the settings screen as someone who doesn't own the game sees it (newgamescreen.cpp)
        { "on team 1", full | stay | alone | screens, 60.0f, false, oldHome },   // the team screen does these four (teamscreen.cpp); leading Team 1 makes us mission owner
        { "team screen pictured", screens },
        { "settings screen pictured", screens },
        { "name and password typed", screens },
        { "three teams", screens },                 // set on the settings screen, with its Accept button
        { "three teams pictured", screens },
        { "alliance menu pictured", screens },
        { "team settings pictured", screens },
        { "name and password sent", screens },      // and the server has told us that they are the game's now
        { "new name pictured", screens },
        { "other player joined", screens, 180.0f }, // with the password
        { "other player left", screens, 180.0f },
        ReadyStep("away on the team screen"),       // with Team 2 still open, so two things are in the way (TestReadyClassic)
        ReadyStep("blockers pictured"),
        ReadyStep("start refused"),                 // by the server, as the button is gray
        { "team 2 off", full | stay | alone | screens, 60.0f, false, oldHome },
        { "team 3 off", screens },
        ReadyStep("start refused for a team not ready"),    // which is all that is in the way by now
        ReadyStep("back from away"),
        { "team 1 ready", full | stay | alone | screens, 60.0f, false, oldHome },
        { "launched", full | stay | alone | screens, 60.0f, false, oldHome },    // the game, not the ship
        { "briefing pictured", screens },
        { "in base", full | stay | alone | screens, 60.0f, false, oldHome },
        { "details list pictured", screens },       // Game Details in the main menu
        { "refused without loot", upgrades },    // still in base. These ask the server in the chat (TestUpgrades)
        { "flying", full | join | alone },   // launched from base into space, by pressing Launch in the hangar (HaveLaunched)
        { "flying", stay, 60.0f, false, anyHome, false, false, false, TestStep::notPods },  // with -localtestpods the commander waits in base, as an idle ship flies on until it is out of bounds
        { "docked with loot for the team", upgrades },
        { "asked after that", upgrades },
        { "flying to keep loot", upgrades },
        { "docked with loot to keep", upgrades },
        { "upgrades bought", upgrades },
        { "flying with upgrades", upgrades },
        { "podded with upgrades", upgrades },
        { "killed in the pod", upgrades },      // back in base
        { "upgrades bought again", upgrades },
        { "restarted", upgrades },      // as the server was asked
        { "flying again", upgrades },
        { "asked in the new match", upgrades },
        { "back in base again", upgrades },     // killed there, pod and all
        { "upgrades bought in the new match", upgrades },
        { "match over", upgrades },     // on the results screen
        { "asked after the match", upgrades },
        { "cash stayed without the magnet", magnet },   // the server drops it when asked (TestMagnet)
        { "docked to buy the magnet", magnet },
        { "magnet bought", magnet },
        { "flying with the magnet", magnet },
        { "cash came with the magnet", magnet },        // all the way aboard, while some farther away stayed
        { "thrown out cash stayed", magnet },
        { "cash stayed with the hold full", magnet },
        { "back in base", full | join, 60.0f, false, newHome, false, false, false, TestStep::notPods }, // from the waiting room (TrekWindow::ReturnToHangar)
        { "flying another ship", full | join, 60.0f, false, newHome, false, false, false, TestStep::notPods },
        TourStep("new hangar shown"),           // back in base with the new screens at base switched on (TrekWindow::SetNewBaseUiForTest)
        TourStep("flying from the new hangar"), // launched from there
        { "podded", join, 60.0f, false, newHome, false, false, false, TestStep::podsOnly },        // in the real match, with the cash in space
        { "pod destroyed", join, 60.0f, false, newHome, false, false, false, TestStep::podsOnly }, // back in base
        { "flying after the pod", join, 60.0f, false, newHome, false, false, false, TestStep::podsOnly },
        { "picked up our drop", join, 150.0f, false, newHome, false, false, false, TestStep::podsOnly },     // or a miner's box, if that ran out first
        { "podded again", join, 60.0f, false, newHome, false, false, false, TestStep::podsOnly },
        { "full payday", join, 240.0f, false, newHome, false, false, false, TestStep::podsOnly },  // after two with our share held back
        { "first person view", full, 30.0f, false, newHome, true }, // once the launch is over
        { "third person view", full, 30.0f, false, newHome, true }, // after a middle click
        { "cockpit view", full, 30.0f, false, newHome, true },      // after another
        { "first person again", full, 30.0f, false, newHome, true },    // and after a third
        { "ahead in first person", full, 30.0f, false, newHome, false, true },     // once the launch is over
        { "looking around in first person", full, 30.0f, false, newHome, false, true },    // holding the right button
        { "ahead again in first person", full, 30.0f, false, newHome, false, true },       // after letting go
        { "ahead in third person", full, 30.0f, false, newHome, false, true },
        { "looking around in third person", full, 30.0f, false, newHome, false, true },
        { "ahead again in third person", full, 30.0f, false, newHome, false, true },
        { "aim mark without a target", full, 30.0f, false, newHome, false, true },     // the guns' shots end up at it
        { "aim mark with a target", full, 30.0f, false, newHome, false, true },        // and pass through it as far away as the target
        { "looking around with the cursor", full, 30.0f, false, newHome, false, true },    // while the mouse doesn't steer
        { "ahead again with the cursor", full, 30.0f, false, newHome, false, true },
        { "ahead in the cockpit", full, 30.0f, false, newHome, false, true },      // still with the cursor
        { "looking around in the cockpit", full, 30.0f, false, newHome, false, true },
        { "ahead again in the cockpit", full, 30.0f, false, newHome, false, true },
        { "miner in space", full, 30.0f, false, newHome, false, false, true },     // the one the server made when asked
        { "miner boxes in space", full, 30.0f, false, newHome, false, false, true },   // after the server destroyed it
        SetupStep("setup opened", stay | join),     // the main menu's Game setup, while flying in the waiting room (TestSetup)
        SetupStep("setup team screen pictured", stay | join),   // the team screen does these (teamscreen.cpp), except the next one
        SetupStep("setup settings pictured", stay | join),      // or Details, for the second copy (newgamescreen.cpp)
        SetupStep("setup settings accepted"),
        SetupStep("setup team settings pictured"),
        SetupStep("setup team 4 off"),
        SetupStep("match set up"),                  // with the alliance, and the server has told us so
        SetupStep("setup result pictured"),
        SetupStep("setup closed", stay | join),     // with the Back buttons, and we are in the waiting room as before
        PasswordStep("setup opened for the name", stay),   // the settings screen, while flying in the waiting room
        PasswordStep("name and password typed in the setup", stay),    // there (newgamescreen.cpp)
        PasswordStep("typed name and password pictured", stay),
        PasswordStep("name and password changed", stay),       // the server has told us so, and the game setup is closed
        { "other player joined", stay, 180.0f },    // tools/local-test.ps1 starts the second copy in this time
        { "countdown shown", stay | join, 60.0f, true },    // on the flying screen, as two players are enough (indicator.cpp)
        { "other player flying", stay, 60.0f, true },   // in another ship than ours, which is the one everyone starts with
        { "killed", stay, 60.0f, true },    // in the waiting room, back in base at once without an escape pod
        { "flying after dying", stay, 60.0f, true },
        SetupStep("teams locked", stay, 150.0f),    // in the game setup again, once the other player is away
        SetupStep("setup closed again"),
        { "marked away", join, 60.0f, true },   // by itself, and has to get a team all the same
        { "restarted", stay | join, 180.0f, true },     // FM_S_GAME_RESTART (WinTrek.cpp), after Start or the countdown
        { "flying again", stay | join, 60.0f, true },
        SetupStep("match details pictured"),
        MatchEndStep("match over"),                 // on the results screen, after the server was asked to end it
        MatchEndStep("results pictured"),
        MatchEndStep("in the next waiting room"),   // flying after Launch, which comes after the button of the results screen or when its time is up (gameoverscreen.cpp)
        MatchEndStep("both in the next waiting room"),
        MatchEndStep("next waiting room pictured"),
        CashStep("cash-only slots full", join, 240.0f),
        CashStep("no room for more cash", join, 300.0f),        // a box we flew through stays in space
        CashStep("cash where a part was", join, 180.0f),
        CashStep("threw out cash", join, 90.0f),                // with the drop key, next to the other player
        CashStep("other team took it", join, 50.0f),            // before its 60 seconds are over
        CashStep("landed on a carrier", join, 120.0f),          // with the cash still aboard
        CashStep("docked with cash", join, 180.0f),
        CashStep("flying after docking", join, 60.0f),
        CashStep("cash aboard again", join, 240.0f),
        CashStep("podded with cash", join, 60.0f),
        CashStep("pod destroyed", join, 30.0f),
        CashStep("flying after the pod", join, 30.0f),
        CashStep("picked up our own drop", join, 50.0f),
        CashStep("podded with it", join, 60.0f),
        CashStep("pod left our cash alone", join, 60.0f),
        CashStep("second pod destroyed", join, 30.0f),
        CashStep("flying after the second pod", join, 30.0f),
        CashStep("cash aboard to leave with", join, 180.0f),
        CashStep("took the other team's cash", stay, 1000.0f),
        LootStep("cash aboard with the setting on", 240.0f),
        LootStep("commander got our cash", 180.0f),
        LootStep("flying with the setting on", 60.0f),
        LootStep("setting switched off", 30.0f),                // in the main menu
        LootStep("cash aboard with the setting off", 240.0f),
        LootStep("kept our cash", 180.0f),
        LootStep("invested some of it", 30.0f),
        LootStep("flying with the setting off", 60.0f),
        LootStep("setting switched on again", 30.0f),
        { "other player left", stay, 180.0f, false, anyHome, false, false, false, TestStep::notPods },
        { "other player left", stay, 420.0f, false, anyHome, false, false, false, TestStep::podsOnly },
        { "leaving game" },     // like Esc, Q, then OK
        { "home screen" },
        { "home ready" },       // signed in again, or the old home screen is up (introscreen.cpp)
        { "lobby lost", lobbyStops, 180.0f },       // the home screen says so (introscreen.cpp)
        { "home ready again", lobbyStops, 120.0f }, // signed in again, with the message gone (introscreen.cpp)
    };

    // With -localtestbonus the copy that joins does these after "flying" (TestBonus).
    const char* const c_bonusSteps[] = {
        "docked to shop", "given cash", "bought with bonus cash", "swapped for a mixed one", "sold the mixed one", "bought a part with both",
        "launched with the part", "dropped the part", "picked up the part", "docked with the part", "sold the part",
        "given only bonus cash", "gift refused", "research refused", "constructor refused", "automatic donation refused",
        "given some normal money", "normal gift went through", "given cash to lose", "bought a ship to lose", "launched to lose it",
        "ship lost", "pod lost", "given cash before changing teams", "bought a ship to leave", "other team opened", "left the team",
        "on the other team", "given bonus cash on the other team",
    };

    // With -localtestbonusleaks the copy that joins does these instead, leaves the game and joins it again after the one that says so
    // (TestLeaks).
    const char* const c_leakSteps[] = {
        "docked to start", "shop open", "paid a part with normal money", "kept it and paid another with bonus cash", "launched with both",
        "dropped the normal part", "docked without it", "sold the other part",
        "paid missiles with bonus cash", "launched with missiles", "used up the missiles", "landed on a carrier", "docked after the carrier",
        "sold what the carrier left",
        "paid a part for a teammate", "launched with it", "dropped a part for a teammate", "teammate took the part",
        "loot aboard with bonus cash", "loot thrown out", "bonus cash not thrown out", "docked with bonus cash",
        "bought a ship to leave in",
        "back in the match", "docked after rejoining", "given bonus cash after rejoining", "gift refused after rejoining",
    };
    const char* const c_szLeaksLeave = "bought a ship to leave in";
    const char* const c_rejoinSteps[] = { "leaving game", "home screen", "home ready", "joined mission", "player info", "placed on a team" };

    // With -localtestkillbonus the copy that joins does these instead (TestKillBonus).
    struct KillStep {
        const char* szName;
        enum Action { launch, pickUp, makeMiner, destroyMiner, sweep, throwOut, die, dock } action;
        int     kills = -1;         // the count to have from then on, -1 to leave it
        Money   bonus = 0;          // for dock: what it adds, or -1 if only the server's log can tell
    };
    const KillStep c_killSteps[] = {
        { "cash aboard with 16 kills", KillStep::pickUp, 16 },      // only the count while docking matters
        { "docked with 1 kill", KillStep::dock, 1, 30 },
        { "flying for 4 kills", KillStep::launch },
        { "cash aboard for 4 kills", KillStep::pickUp },
        { "docked with 4 kills", KillStep::dock, 4, 75 },
        { "flying for 8 kills", KillStep::launch },
        { "cash aboard for 8 kills", KillStep::pickUp },
        { "docked with 8 kills", KillStep::dock, 8, 100 },
        { "flying for 16 kills", KillStep::launch },
        { "cash aboard for 16 kills", KillStep::pickUp },
        { "docked with 16 kills", KillStep::dock, 16, 120 },
        { "flying to be podded", KillStep::launch },
        { "cash aboard to throw out", KillStep::pickUp },
        { "cash thrown out", KillStep::throwOut },
        { "thrown cash aboard", KillStep::sweep },
        { "podded with it", KillStep::die },
        { "pod docked", KillStep::dock },
        { "flying after the pod docked", KillStep::launch },
        { "our drop aboard", KillStep::sweep },
        { "docked with our drop", KillStep::dock, -1, -1 },         // still with 16 kills, and our share of the payday too
        { "flying for the boxes", KillStep::launch },
        { "cash aboard before the boxes", KillStep::pickUp },
        { "miner to destroy", KillStep::makeMiner },
        { "miner destroyed", KillStep::destroyMiner },
        { "boxes aboard too", KillStep::sweep },
        { "docked with boxes", KillStep::dock, 16, 120 },
        { "flying to lose the pod", KillStep::launch },
        { "podded once more", KillStep::die },
        { "pod lost", KillStep::die },
        { "flying without a bonus", KillStep::launch },
        { "cash aboard without a bonus", KillStep::pickUp },
        { "docked without a bonus", KillStep::dock },               // losing the pod took all the kills
    };

    // With -localtestcommand, all the steps of both copies (TestCommand).
    const TestStep c_commandSteps[] = {
        { "home screen shown", stay | join },
        { "games listed", stay | join },
        { "joined mission", stay | join },
        { "player info", stay | join },
        { "other player on a team", stay, 180.0f },     // while we have none
        { "placed on a team", stay | join },
        { "flying", stay | join },
        { "owns without leading", stay },
        { "leads without owning", join },
        { "automatic start put off", stay },            // or the countdown would start the match
        { "other player owns it", stay },               // after Make Owner
        { "got the game", join },
        { "gave it back", join },                       // with #owner
        { "owns it again", stay },
        { "handed Team 1 over", join },                 // with Make Leader
        { "leads as it was handed over", stay },
        { "handed it back", stay },
        { "leads again", join },
        { "declined", join },                           // with #decline, so the first copy leads
        { "leads as the other declined", stay },
        { "volunteered", stay },                        // in the main menu
        { "other player volunteered", join },
        { "volunteered for Team 2", join },             // with #command
        { "team 2 chosen", join },                      // its faction and name, on the team screen of the game setup (teamscreen.cpp)
        { "back from choosing", join },
        { "team 2 has its commander", stay, 120.0f },
        { "restarted", stay | join },
        { "flying again", stay | join },
        { "commands in the match", stay | join },
        { "other player left", stay, 180.0f },
        { "leaving game", stay | join },
        { "home screen", stay | join },
        { "home ready", stay | join },
    };

    // With -localtestteams, the same (TestTeams).
    const TestStep c_teamsSteps[] = {
        { "home screen shown", stay | join },
        { "games listed", stay | join },
        { "joined mission", stay | join },
        { "player info", stay | join },
        { "placed on a team", stay | join },
        { "flying", stay | join },
        { "automatic start put off", stay },            // or the countdown would start the match
        { "other player on a team", stay, 180.0f },
        { "picked Team 2", stay },                      // in the main menu, so the second copy leads Team 1
        { "other player picked Team 2", join, 180.0f },
        { "joined a friend", join },                    // with #join
        { "friend joined", stay },
        { "picked any team", stay },                    // with #team any
        { "followed to any team", join },
        { "commands Team 2", stay },                    // with #team 2 and #command
        { "followed to Team 2", join },
        { "let the friend go", join },                  // with #team any
        { "other player let us go", stay },
        { "auto accept off", stay },                    // in the main menu
        { "asked for Team 2", join },                   // with #team 2
        { "other player asks", stay },
        { "accepted them", stay },                      // in the main menu
        { "accepted on Team 2", join },
        { "rejected them", stay },                      // with #reject
        { "rejected from Team 2", join },
        { "kept off Team 2", join },                    // asks again
        { "picked Team 1", join },
        { "other player picked Team 1", stay },
        { "only picked Team 2", stay },                 // with #decline, so the pick itself has to count at the start
        { "restarted", stay | join, 120.0f },
        { "flying again", stay | join },
        { "picks kept in the match", stay | join },
        { "other player left", stay, 180.0f },
        { "leaving game", stay | join },
        { "home screen", stay | join },
        { "home ready", stay | join },
    };

    // With -localtestlooks, the same (TestLooks). The second copy looks at other sectors, and the first is the ship to see there.
    const TestStep c_looksSteps[] = {
        { "home screen shown", stay | join },
        { "games listed", stay | join },
        { "joined mission", stay | join },
        { "player info", stay | join },
        { "placed on a team", stay | join },
        { "flying", stay | join },
        { "other player joined", stay, 180.0f },
        { "restarted", stay | join, 180.0f },           // by the automatic start
        { "flying again", stay | join },
        { "looked in flight", join },                   // at the other team's home, where we have no radar and the first copy is
        { "docked to look", join },
        { "looked in a base", join },                   // at our own home. From here on the server puts the first copy there
        { "other player out of sight", join },
        { "other player in sight", join },
        { "other player out of sight again", join },
        { "look here shown", join },
        { "other player left", stay, 300.0f },
        { "leaving game", stay | join },
        { "home screen", stay | join },
        { "home ready", stay | join },
    };

    // With -localtestready at the newer home screen, the same (TestReady).
    const TestStep c_readySteps[] = {
        { "home screen shown", stay | join },
        { "games listed", stay | join },
        { "joined mission", stay | join },
        { "player info", stay | join },
        { "placed on a team", stay | join },
        { "flying", stay | join },
        { "other player on a team", stay, 180.0f },
        { "asked if ready", stay | join, 120.0f },      // after the countdown
        { "said ready", stay },                         // in the main menu. The second copy never does
        { "match waits", stay | join },                 // as one is too few for the automatic start
        { "asked again", join, 120.0f },                // after the creator pressed Start
        { "restarted", stay, 120.0f },
        { "flying again", stay },
        { "match without the other player", stay },
        { "sent back to waiting", join },               // on the team screen, without a team
        { "match started without us", join },
        { "joined the match late", join },
        { "other player joined late", stay },
        { "other player left", stay, 180.0f },
        { "leaving game", stay | join },
        { "home screen", stay | join },
        { "home ready", stay | join },
    };

    // With -localtestgamestart, the same: the whole start of a game, from Create game to the waiting room after its match. Most of these
    // are the other tests' steps, done as they do them (TestSetup, TestCommand, TestReady, TestMatchEnd), and TestGameStart does the rest.
    const TestStep c_gameStartSteps[] = {
        { "home screen shown", stay | join },
        { "games listed", stay | join },
        { "joined mission", stay | join },              // the first copy with the one-click Create game
        { "player info", stay | join },
        { "placed on a team", stay | join },
        { "flying", stay | join },
        { "setup opened", stay },                       // Game setup in the main menu
        { "setup team screen pictured", stay },
        { "setup settings pictured", stay },
        { "setup settings accepted", stay },
        { "setup team settings pictured", stay },
        { "setup team 4 off", stay },
        { "match set up", stay },
        { "setup result pictured", stay },
        { "setup closed", stay },
        { "other player joined", stay, 180.0f },        // the script starts the second copy after "match set up"
        { "volunteered", stay },                        // in the main menu, for Team 1, which the creator leads
        { "other player volunteered", join, 120.0f },
        { "picked Team 2", join },                      // in the main menu
        { "volunteered for Team 2", join },             // with #command, which gives them the team they picked
        { "team 2 chosen", join },                      // its faction and name, on the team screen of the game setup
        { "back from choosing", join },
        { "team 2 has its commander", stay, 120.0f },
        { "asked if ready", join, 120.0f },             // after the creator pressed Start, which says that they are ready
        { "said ready", join },                         // in the main menu
        { "restarted", stay | join, 120.0f },
        { "flying again", stay | join },                // after the briefing
        { "commands in the match", stay | join },
        { "match over", stay | join },
        { "results pictured", stay | join },
        { "in the next waiting room", stay | join },
        { "both in the next waiting room", stay | join },
        { "next waiting room pictured", stay | join },
        { "other player left", stay, 180.0f },
        { "leaving game", stay | join },
        { "home screen", stay | join },
        { "home ready", stay | join },
    };

    // With -localtestrandomize at the old home screen, the same. The team screen does the ones after "on team 1" (teamscreen.cpp).
    const char* const c_randomizeSteps[] = {
        "home screen shown", "games listed", "joined mission", "player info", "team screen", "on team 1",
        "balance help pictured", "balanced with the classic button", "balance setting is 1",
        "flush help pictured", "flushed with the classic button",
        "modern buttons pictured", "modern balance help pictured", "balanced with the modern button",
        "balance setting is auto", "modern lobby help pictured", "sent to the lobby with the modern button",
        "classic button again", "leaving game", "home screen", "home ready",
    };

    const float c_secondsInBase = 3.0f;         // only in modeFull, for the picture in base
    const float c_secondsBeforeHangar = 3.0f;   // flying in the waiting room, for a picture
    const float c_secondsBeforeLeaving = 5.0f;
    const float c_secondsBeforeKill = 3.0f;     // for a picture of the countdown
    const float c_secondsInHangar = 2.0f;       // after dying, for another one there
    const float c_secondsMenuOpen = 3.0f;       // for a picture of Start the match in the main menu
    const float c_secondsFlyingAgain = 10.0f;   // instead of that after a restart, for two pictures
    const float c_secondsPerView = 7.0f;        // for a picture of each, once the camera has moved there
    const float c_secondsBeforeMiner = 5.0f;    // the launch has to be over
    const float c_secondsBeforePod = 5.0f;      // the same, or for a picture of the pod
    const float c_secondsBetweenAsking = 0.7f;
    const float c_secondsBoxesSettle = 2.0f;   // for any box too many to arrive as well
    const int   c_cMinerBoxes = 3;              // the same as the server's (FedSrv.CPP)
    const int   c_moneyCashBox = 500;
    const char* c_szGameName = "Local test";
    const float c_secondsAtHome = 8.0f; // long enough for tools/local-test.ps1 to take a picture
    const float c_secondsTourWait = 300.0f; // for tools/tour.ps1 at the classic home screen, and again at the end

    // -localtesttour (tools/tour.ps1): the classic home screen first, held until the script says, and the window pictures at the end
    bool    g_bTour = false;
    bool    g_bTourHolding = false;     // at the classic home screen, before any step
    int     g_cTourFrames = 0;
    bool    g_bTourClassicShown = false;
    bool    g_bTourHangarAsked = false;
    bool    g_bTourLaunched = false;
    bool    g_bTourAtEnd = false;       // waiting for the window pictures
    bool    g_bTourEndDone = false;

    bool    g_bOn = false;
    ZString g_strCore;
    LocalTest::Mode g_mode = LocalTest::modeFull;
    std::vector<TestStep> g_steps;
    bool    g_bOldHome = false;
    int     g_cHomeFrames = 0;
    bool    g_bLaunchPressed = false;
    bool    g_bHangarAsked = false;
    bool    g_bShipListShown = false;
    IhullTypeIGC* g_phtChosen = nullptr;
    float   g_secondsRestart = 0.0f;    // 0 means no restart
    bool    g_bKillAsked = false;
    bool    g_bAutoStart = false;       // the countdown starts the match, so nobody presses Start
    bool    g_bViews = false;           // step through the views with the mouse
    float   g_secondsMouseDown = 0.0f;  // of the middle button, 0 before it is pressed for this step
    bool    g_bMouseUp = false;
    bool    g_bLook = false;            // look around with the right mouse button held
    float   g_secondsLook = 0.0f;       // when what the next step of that needs began, 0 before
    bool    g_bCursorAsked = false;
    int     g_xLook = 0;                // how far the mouse has been moved
    int     g_yLook = 0;
    Orientation g_orientationLook;      // of the ship, when the button went down
    float   g_degreesShipTurned = 0.0f; // the most since then
    Vector  g_velocityLook;             // and the way it flew
    float   g_degreesCourseTurned = 0.0f;
    float   g_throttleLook = 0.0f;
    float   g_degreesToShip = 0.0f;     // when the button went down, and how far away the ship was
    float   g_distanceToShip = 0.0f;
    bool    g_bLookFiring = false;
    bool    g_bLookFired = false;
    bool    g_bLookThrottled = false;
    float   g_degreesReleased = 0.0f;
    bool    g_bLookGlided = false;      // seen on its way back
    struct AimedShot {
        IprojectileIGC* pprojectile;    // only to tell them apart
        float   secondsOff;             // how long before or after reaching the mark's distance it was seen
        Vector  direction;              // from the camera then, in the camera's own axes, less the mark's
    };
    std::vector<AimedShot> g_aimedShots;
    bool    g_bAimFiring = false;
    bool    g_bAimPictured = false;
    bool    g_bAimAsked = false;        // for a miner to aim at
    bool    g_bMiner = false;           // have a miner destroyed
    bool    g_bMinerAsked = false;
    ShipID  g_shipidMiner = NA;
    std::vector<ObjectID> g_before;     // ships, and then treasures, that were there already
    bool    g_bMinerKillAsked = false;
    float   g_secondsBoxes = 0.0f;      // when all the boxes were there
    bool    g_bCash = false;            // cash in cargo, two copies on different teams
    bool    g_bCashAsked = false;       // what this step needs from the server
    float   g_secondsCash = 0.0f;       // when the last thing of this step happened, 0 before
    float   g_secondsMinerAsked = 0.0f;
    bool    g_bMinerHit = false;
    float   g_secondsSteered = 0.0f;
    int     g_cCashEvents[c_ceDocked + 1] = {};     // since this step began
    ZString g_strPicture;               // of the step that happened last, when it is time
    float   g_secondsPicture = 0.0f;
    Money   g_amountCash = 0;           // what the last of those was about
    Money   g_cashBefore = 0;           // aboard, when it mattered
    int     g_cNormalCash = 0;          // pieces that were in normal cargo slots
    ObjectID g_oidCash = NA;            // the piece this step is about
    float   g_distanceCash = 0.0f;
    Vector  g_positionCash;
    std::vector<ObjectID> g_dropped;    // what we left in space when podded
    std::vector<short> g_aboard;        // each piece, before that
    bool    g_bLoot = false;            // the same two copies as g_bPods, but the second docks with cash twice instead
    struct Rise { float seconds; bool bOurs; Money amount; };
    std::vector<Rise> g_rises;          // each time our money or our commander's went up
    Money   g_moneyOurs = -1;           // in the frame before, and -1 until we know it
    Money   g_moneyTheirs = -1;
    int     g_cMenuKeys = 0;            // pressed for this step
    bool    g_bPods = false;            // two copies in a real match, and the second is podded twice
    bool    g_bBonus = false;           // the same two copies, and the second shops with bonus cash
    bool    g_bKillBonus = false;       // the same, but it docks with cash and kills instead
    bool    g_bBonusLeaks = false;      // the same, but it tries other ways to turn bonus cash into normal money instead
    IpartTypeIGC* g_pptOther = nullptr; // a part of another type than g_pptPaid
    Money   g_moneyPaid = 0;            // what a full one of each costs
    Money   g_moneyOther = 0;
    int     g_cCashInSpace = 0;
    bool    g_bRoomMade = false;        // what the commander did
    bool    g_bPartSold = false;
    Money   g_moneyBonusBefore = 0;
    float   g_secondsBonus = 0.0f;      // when the step was done, 0 before
    bool    g_bContribute = true;       // the loot setting we sent, which is on at first
    Money   g_moneyWanted = 0;          // after it
    Money   g_moneyBonusWanted = 0;
    Money   g_moneyCommanderBefore = 0;
    bool    g_bBasesKept = false;
    IhullTypeIGC* g_phtFree = nullptr;  // the ships to shop for, from cheap to expensive
    IhullTypeIGC* g_phtCheap = nullptr;
    IhullTypeIGC* g_phtDear = nullptr;
    IpartTypeIGC* g_pptPaid = nullptr;  // fits the free one
    EquipmentType g_etPaid = NA;
    int     g_cPodded = 0;
    bool    g_bLabelPicture = false;    // of the cash we fly to
    int     g_cSharesHeld = 0;
    float   g_secondsInPod = 0.0f;      // when we got into it
    Money   g_moneyCommander = -1;      // after the payday before, and -1 until we know it
    Money   g_moneySeen = -1;
    float   g_secondsMoneySeen = 0.0f;
    int     g_cAsked = 0;               // of the questions for this step
    float   g_secondsAsked = 0.0f;
    int     g_iMagnetPhase = 0;         // of this step
    float   g_secondsMagnet = 0.0f;     // since when the cash is watched
    ObjectID g_oidWatched = NA;         // the cash near us
    ObjectID g_oidFar = NA;
    Vector  g_posWatched, g_posWatchedNow, g_posFar, g_posShip;
    float   g_secondsInHangar = 0.0f;   // after dying
    bool    g_bLaunchedAgain = false;
    float   g_secondsMenuOpened = 0.0f;
    bool    g_bStartPressed = false;
    float   g_secondsStartPressed = 0.0f;
    bool    g_bStartAsked = false;      // the main menu's Start the match did ask the server
    int     g_cStartTries = 0;
    const int c_cStartTriesMax = 3;
    bool    g_bMatchEnd = false;        // both stay until the server ends the real match
    bool    g_bPassword = false;        // a named game with a password
    bool    g_bSetup = false;           // change the match's settings in its waiting room
    GameSetup g_setup;                  // what the server said last about that match
    bool    g_bSetupKnown = false;
    MissionParams g_mpWaiting;          // the waiting room's own settings and team, before the first change
    CivID   g_civWaiting = NA;
    CivID   g_civWanted = NA;
    bool    g_bCommand = false;         // who owns the game and who commands
    CivID   g_civTeam2 = NA;            // chosen for it
    CivID   g_civTeam2Before = NA;      // what the creator saw before that
    bool    g_bTeams = false;           // who picks which team, and who is accepted
    bool    g_bLooks = false;           // what the server sends of a sector that we look at
    bool    g_bGameStart = false;       // the whole start of a game, with the steps of several other tests
    bool    g_bMatchPictured = false;
    bool    g_bClassicHomePictured = false;
    bool    g_bReady = false;           // who is ready for the match, so nobody says it by themselves
    bool    g_bRandomize = false;       // the team screen's balance buttons
    bool    g_bBriefing = false;        // save pictures of the briefing
    float   g_secondsBriefing = 0.0f;   // when it opened, 0 while it isn't
    bool    g_bBriefingPictured = false;
    bool    g_bBriefingSkipped = false;
    bool    g_bBriefingOpened = false;  // with the hangar's button, once
    float   g_secondsReadyAsked = 0.0f; // when the ready check began, 0 without one
    bool    g_bDetailsOpen = false;
    float   g_secondsRestarted = 0.0f;
    int     g_iNextStep = 0;
    float   g_secondsLastStep = 0.0f;
    bool    g_bFailed = false;
    bool    g_bFinished = false;
    bool    g_bClosing = false;

    // Counted from when Windows started this program, like "Home: games listed after".
    float SecondsSinceStart()
    {
        FILETIME ftCreated, ftExit, ftKernel, ftUser, ftNow;
        GetProcessTimes(GetCurrentProcess(), &ftCreated, &ftExit, &ftKernel, &ftUser);
        GetSystemTimeAsFileTime(&ftNow);

        ULARGE_INTEGER created = { ftCreated.dwLowDateTime, ftCreated.dwHighDateTime };
        ULARGE_INTEGER now = { ftNow.dwLowDateTime, ftNow.dwHighDateTime };
        return (float)((double)(now.QuadPart - created.QuadPart) / 1e7);
    }

    // Players in our game, on any team or none. Not drones.
    int CountPlayers()
    {
        int cPlayers = 0;
        for (ShipLinkIGC* psl = trekClient.m_pCoreIGC->GetShips()->first(); psl; psl = psl->next()) {
            if (psl->data()->GetPilotType() == c_ptPlayer)
                ++cPlayers;
        }
        return cPlayers;
    }

    // Every other player in our game is flying another ship than ours, as far as the server has told us.
    bool AreOthersFlying()
    {
        for (PlayerLink* ppl = trekClient.GetPlayerList()->first(); ppl; ppl = ppl->next()) {
            PlayerInfo& player = ppl->data();
            if (player.IsHuman() && player.ShipID() != trekClient.GetShipID() && (player.LastSeenState() != c_ssFlying
                || player.LastSeenShipType() == trekClient.GetShip()->GetBaseHullType()->GetObjectID()))
                return false;
        }
        return CountPlayers() > 1;
    }

    bool AreOthersAway()
    {
        for (PlayerLink* ppl = trekClient.GetPlayerList()->first(); ppl; ppl = ppl->next()) {
            PlayerInfo& player = ppl->data();
            if (player.IsHuman() && player.ShipID() != trekClient.GetShipID() && player.IsReady())
                return false;
        }
        return CountPlayers() > 1;
    }

    // What our faction starts a match with, worked out as CmissionIGC::GenerateMission does.
    TechTreeBitMask GetNormalTechnology()
    {
        const MissionParams& mp = trekClient.MyMission()->GetMissionParams();
        TechTreeBitMask ttbm = trekClient.GetSide()->GetCivilization()->GetBaseTechs();
        if (mp.bAllowShipyardPath)
            ttbm.SetBit(c_ttbShipyardAllowed);
        if (mp.bAllowExpansionPath)
            ttbm.SetBit(c_ttbExpansionAllowed);
        if (mp.bAllowTacticalPath)
            ttbm.SetBit(c_ttbTacticalAllowed);
        if (mp.bAllowSupremacyPath)
            ttbm.SetBit(c_ttbSupremacyAllowed);
        return ttbm;
    }

    bool IsOnOffer(IstationIGC* pstation, IhullTypeIGC* pht)
    {
        // the same test as the hangar's ship list (load.cpp)
        return pht->GetGroupID() >= 0 && pstation->CanBuy(pht) && !pstation->IsObsolete(pht);
    }

    // Logs which game we are flying in and what it unlocks. Returns false, and the test has failed, if that is wrong.
    bool CheckTechnology(bool bWaitingRoom)
    {
        const TechTreeBitMask& ttbm = trekClient.GetSide()->GetDevelopmentTechs();
        int cUnlockedTechs = 0;
        int cNormalTechs = 0;
        const TechTreeBitMask ttbmNormal = GetNormalTechnology();
        for (int i = 0; i < c_ttbMax; ++i) {
            cUnlockedTechs += ttbm.GetBit(i) ? 1 : 0;
            cNormalTechs += ttbmNormal.GetBit(i) ? 1 : 0;
        }

        int cShips = 0;
        if (StationLinkIGC* psl = trekClient.GetSide()->GetStations()->first()) {
            for (HullTypeLinkIGC* phl = trekClient.m_pCoreIGC->GetHullTypes()->first(); phl; phl = phl->next())
                cShips += IsOnOffer(psl->data(), phl->data()) ? 1 : 0;
        }

        debugf("Local test: %s with %d players, technology %d of %d (a normal start has %d), %d ships on offer, flying a %s\n",
            trekClient.MyMission()->IsWaitingRoom() ? "in the waiting room" : "in the real match", CountPlayers(), cUnlockedTechs,
            (int)c_ttbMax, cNormalTechs, cShips, trekClient.GetShip()->GetBaseHullType()->GetName());

        if (trekClient.MyMission()->IsWaitingRoom() != bWaitingRoom) {
            LocalTest::Fail(bWaitingRoom ? "the new game isn't a waiting room" : "this is still the waiting room");
            return false;
        }
        if (bWaitingRoom ? cUnlockedTechs != c_ttbMax : !(ttbm == ttbmNormal)) {
            LocalTest::Fail(bWaitingRoom ? "the waiting room doesn't have all technology" : "technology isn't back to normal");
            return false;
        }
        return true;
    }

    // Logs the rules our game goes by, which have to be the waiting room's there and the ones chosen for the game after it.
    // Returns false, and the test has failed, if they aren't.
    bool CheckRules(bool bWaitingRoom)
    {
        const MissionParams& mp = *trekClient.m_pCoreIGC->GetMissionParams();    // the copy that ships and bases go by
        const MissionParams& mpChosen = trekClient.MyMission()->GetMissionParams();
        debugf("Local test: rules %s: friendly fire %s, escape pods %s, unbreakable bases %s, winning by bases %s, stats %s\n",
            bWaitingRoom ? "in the waiting room" : "in the real match", mp.IsFriendlyFireOn() ? "on" : "off", mp.AreEjectPodsOn() ? "on" : "off",
            mp.AreStationsInvulnerable() ? "on" : "off", mp.CanWinByStations() ? "on" : "off", mp.DoStatsCount() ? "on" : "off");

        const bool bRight = bWaitingRoom
            ? mp.IsFriendlyFireOn() && !mp.AreEjectPodsOn() && mp.AreStationsInvulnerable() && !mp.CanWinByStations() && !mp.DoStatsCount()
            : mp.IsFriendlyFireOn() == mpChosen.bAllowFriendlyFire && mp.AreEjectPodsOn() == mpChosen.bEjectPods
                && mp.AreStationsInvulnerable() == mpChosen.bInvulnerableStations
                && mp.CanWinByStations() == (mpChosen.IsConquestGame() || mpChosen.IsTerritoryGame()) && mp.DoStatsCount();
        if (!bRight)
            LocalTest::Fail(bWaitingRoom ? "the waiting room has the wrong rules" : "the rules aren't back to the game's own");
        return bRight;
    }

    // Logs everyone's team in the real match, where two players have to be on different ones. Returns false, and the test
    // has failed, if they aren't.
    bool CheckTeams()
    {
        bool bRight = true;
        for (PlayerLink* ppl = trekClient.GetPlayerList()->first(); ppl; ppl = ppl->next()) {
            PlayerInfo& player = ppl->data();
            if (!player.IsHuman())
                continue;
            const bool bMe = player.ShipID() == trekClient.GetShipID();
            debugf("Local test: in the real match %s%s is on %s (side %d)%s%s\n", player.CharacterName(), bMe ? " (us)" : "",
                trekClient.MyMission()->SideName(player.SideID()), player.SideID(), player.IsTeamLeader() ? ", leading it" : "",
                player.IsReady() ? "" : ", away");
            if (player.SideID() < 0 || (!bMe && player.SideID() == trekClient.GetSideID()))
                bRight = false;
        }
        // the creator led the waiting room, and commanders stay where they are. With -localtestteams they picked Team 2
        if (g_mode == LocalTest::modeStay && trekClient.GetSideID() != (g_bTeams ? 1 : 0))
            bRight = false;
        if (!bRight)
            LocalTest::Fail("the players aren't on the right teams");
        return bRight;
    }

    // The most expensive ship that a normal start doesn't offer. To step through the views or look around, one with a cockpit. To look around, the shortest armed one, as the third person
    // view has a capital ship below the picture when it stands still.
    IhullTypeIGC* ChooseShip(IstationIGC* pstation, Money budget)
    {
        const TechTreeBitMask ttbmNormal = GetNormalTechnology() | pstation->GetStationType()->GetLocalTechs();
        IhullTypeIGC* phtBest = nullptr;
        for (HullTypeLinkIGC* phl = trekClient.m_pCoreIGC->GetHullTypes()->first(); phl; phl = phl->next()) {
            IhullTypeIGC* pht = phl->data();
            if (IsOnOffer(pstation, pht) && !(pht->GetRequiredTechs() <= ttbmNormal) && pht->GetPrice() <= budget
                && (!g_bLook || pht->GetMaxFixedWeapons() > 0) && (!(g_bViews || g_bLook) || GetWindow()->HasCockpitFrame(pht))
                && (!phtBest || (g_bLook ? pht->GetLength() < phtBest->GetLength() : pht->GetPrice() > phtBest->GetPrice())))
                phtBest = pht;
        }
        return phtBest;
    }

    // What picking a ship in the hangar's list and pressing Launch does.
    void LaunchAnotherShip(IstationIGC* pstation)
    {
        Money budget = trekClient.GetMoney() + trekClient.GetShip()->GetValue();
        g_phtChosen = ChooseShip(pstation, budget);
        if (!g_phtChosen) {
            LocalTest::Fail(g_bViews || g_bLook ? "the waiting room offers no end-game ship with a cockpit" : "the waiting room offers no end-game ship");
            return;
        }
        debugf("Local test: pressing Launch in a %s for $%d, instead of a %s\n", g_phtChosen->GetName(),
            (int)g_phtChosen->GetPrice(), trekClient.GetShip()->GetBaseHullType()->GetName());

        budget -= g_phtChosen->GetPrice();
        IshipIGC* pship = trekClient.CreateEmptyShip(-3);
        trekClient.BuyDefaultLoadout(pship, pstation, g_phtChosen, &budget);
        trekClient.BuyLoadout(pship, true);
        pship->Terminate();
        pship->Release();
    }

    void BuildSteps()
    {
        g_steps.clear();
        if (g_bCommand) {
            for (const TestStep& step : c_commandSteps) {
                if (step.modes & (1 << g_mode))
                    g_steps.push_back(step);
            }
            return;
        }
        if (g_bGameStart) {
            for (const TestStep& step : c_gameStartSteps) {
                if (step.modes & (1 << g_mode))
                    g_steps.push_back(step);
            }
            return;
        }
        if (g_bTeams) {
            for (const TestStep& step : c_teamsSteps) {
                if (step.modes & (1 << g_mode))
                    g_steps.push_back(step);
            }
            return;
        }
        if (g_bLooks) {
            for (const TestStep& step : c_looksSteps) {
                if (step.modes & (1 << g_mode))
                    g_steps.push_back(step);
            }
            return;
        }
        if (g_bRandomize) {
            for (const char* szName : c_randomizeSteps)
                g_steps.push_back({ szName });
            return;
        }
        if (g_bReady && g_mode != LocalTest::modeFull) {
            for (const TestStep& step : c_readySteps) {
                if (step.modes & (1 << g_mode))
                    g_steps.push_back(step);
            }
            return;
        }
        for (const TestStep& step : c_allSteps) {
            if ((!step.bReadyOnly || g_bReady) && (step.modes & (1 << g_mode)) && (!step.bRestartOnly || g_secondsRestart > 0.0f) && (!step.bViewsOnly || g_bViews) && (!step.bLookOnly || g_bLook) && (!step.bMinerOnly || g_bMiner) && (!step.bCashOnly || g_bCash) && (!step.bLootOnly || g_bLoot) && (!step.bMatchEndOnly || g_bMatchEnd) && (!step.bPasswordOnly || g_bPassword) && (!step.bSetupOnly || g_bSetup) && (!step.bTourOnly || g_bTour)
                && !(g_bSetup && strcmp(step.szName, "countdown shown") == 0)   // three open teams need more players than two
                && !(g_bMatchEnd && strcmp(step.szName, "marked away") == 0)    // would show on the team screen after the match
                && (step.pods == TestStep::anyPods || step.pods == (g_bPods ? TestStep::podsOnly : TestStep::notPods))
                && !((g_bLoot || g_bBonus) && g_mode == LocalTest::modeJoin && step.pods == TestStep::podsOnly)
                && (step.home == anyHome || step.home == (g_bOldHome ? oldHome : newHome))) {
                if (g_bBonusLeaks && g_mode == LocalTest::modeStay && strcmp(step.szName, "other player left") == 0) {
                    g_steps.push_back(step);    // and comes back
                    g_steps.push_back({ "other player joined", stay, 180.0f });
                }
                g_steps.push_back(step);
                if (g_bBonus && g_mode == LocalTest::modeJoin && strcmp(step.szName, "flying") == 0) {
                    if (g_bKillBonus) {
                        for (const KillStep& killStep : c_killSteps)
                            g_steps.push_back({ killStep.szName, join });
                    }
                    else if (g_bBonusLeaks) {
                        for (const char* szName : c_leakSteps) {
                            g_steps.push_back({ szName, join, strcmp(szName, "landed on a carrier") == 0 ? 120.0f : 60.0f });
                            if (strcmp(szName, c_szLeaksLeave) == 0) {
                                for (const char* szRejoin : c_rejoinSteps)
                                    g_steps.push_back({ szRejoin, join });
                            }
                        }
                    }
                    else {
                        for (const char* szName : c_bonusSteps)
                            g_steps.push_back({ szName, join });
                    }
                }
            }
        }
    }

    // As if the key was pressed in our window, whichever window has the keyboard.
    void PressKey(WPARAM vk)
    {
        PostMessage(GetWindow()->GetHWND(), WM_KEYDOWN, vk, 1);
        PostMessage(GetWindow()->GetHWND(), WM_KEYUP, vk, 0xC0000001);
    }

    // What could keep our keys from the main menu: somebody who uses this PC. Our own keys don't count as input here.
    void LogInput(const char* szWhen)
    {
        LASTINPUTINFO info = { sizeof(info) };
        const float secondsSince = GetLastInputInfo(&info) ? (GetTickCount() - info.dwTime) / 1000.0f : -1.0f;
        debugf("Local test: %s, %s is open, our window is %s, and the last real key or mouse input on this PC was %.1f s ago\n", szWhen,
            GetWindow()->GetPopupContainer()->IsEmpty() ? "no menu" : "a menu",
            GetForegroundWindow() == GetWindow()->GetHWND() ? "in front" : "not in front", secondsSince);
    }

    // As if a mouse button went down or up, 0 for left, 1 for right, 2 for middle. The game takes that from the mouse itself while the mouse steers and
    // ignores the window message, and the other way round when it doesn't.
    void SendButton(int button, bool bDown)
    {
        MouseInputStream* pmouse = GetWindow()->GetInputEngine()->GetMouse();
        debugf("Local test: button %d %s, from %s\n", button, bDown ? "down" : "up", pmouse->IsEnabled() ? "the mouse itself" : "the window message");
        if (pmouse->IsEnabled()) {
            GetWindow()->EngineWindow::OnEvent(pmouse->GetEventSource(), ButtonEventData(button, bDown));
            return;
        }
        // in the middle of our window, wherever the mouse is
        RECT rect;
        GetClientRect(GetWindow()->GetHWND(), &rect);
        const UINT messages[3][2] = { { WM_LBUTTONUP, WM_LBUTTONDOWN }, { WM_RBUTTONUP, WM_RBUTTONDOWN }, { WM_MBUTTONUP, WM_MBUTTONDOWN } };
        const WPARAM keys[3] = { MK_LBUTTON, MK_RBUTTON, MK_MBUTTON };
        PostMessage(GetWindow()->GetHWND(), messages[button][bDown ? 1 : 0], bDown ? keys[button] : 0,
            MAKELPARAM(rect.right / 2, rect.bottom / 2));
    }

    // Clicks the middle button after a while, and notices when that shows the camera this step is about.
    void StepToView(const char* szStep, TrekWindow::CameraMode cm, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep))
            return;
        if (trekClient.GetShip()->GetStateM() & missileFireIGC) {
            LocalTest::Fail("the view button fired a missile");
            return;
        }
        if (g_secondsMouseDown == 0.0f) {
            if (seconds - g_secondsLastStep >= c_secondsPerView) {
                g_secondsMouseDown = seconds;
                g_bMouseUp = false;
                debugf("Local test: middle click after %.1f s\n", seconds);
                SendButton(2, true);
            }
        }
        else if (!g_bMouseUp) {
            // held for a few frames, as a hand does, so a weapon on this button would have fired
            if (seconds - g_secondsMouseDown >= 0.2f) {
                g_bMouseUp = true;
                SendButton(2, false);
            }
        }
        else if (seconds - g_secondsMouseDown >= 0.5f && GetWindow()->GetCameraMode() == cm) {
            g_secondsMouseDown = 0.0f;
            LocalTest::Step(szStep);
            if (GetWindow()->GetInputEngine()->GetMouse()->IsEnabled())
                PressKey('V');  // "Toggle Mouse Control", so the next click goes the other way
        }
    }

    // As if the mouse was moved. y goes up.
    void MoveMouse(int x, int y)
    {
        MouseInputStream* pmouse = GetWindow()->GetInputEngine()->GetMouse();
        if (pmouse->IsEnabled()) {
            pmouse->SetPosition(pmouse->GetPosition() + Point((float)x, (float)y));
            return;
        }
        POINT point;
        if (GetCursorPos(&point))
            SetCursorPos(point.x + x, point.y - y);
    }

    float DegreesBetween(const Vector& a, const Vector& b)
    {
        const float cosine = (a * b) / (a.Length() * b.Length());
        return DegreesFromRadians((float)acos(std::max(-1.0f, std::min(1.0f, cosine))));
    }

    // How far the view is turned from straight ahead, or rolled if that is more.
    float GetDegreesLooking()
    {
        const Orientation orientation = GetWindow()->GetCameraOrientation();
        const Orientation& orientationShip = trekClient.GetShip()->GetOrientation();
        return std::max(DegreesBetween(orientation.GetForward(), orientationShip.GetForward()),
            DegreesBetween(orientation.GetUp(), orientationShip.GetUp()));
    }

    void LogLook(const char* szWhen)
    {
        const Vector heading = trekClient.GetShip()->GetOrientation().GetForward();
        const Vector view = GetWindow()->GetCameraOrientation().GetForward();
        debugf("Local test: %s, the ship's heading is (%.4f, %.4f, %.4f), the view's is (%.4f, %.4f, %.4f), %.2f degrees from straight ahead\n",
            szWhen, heading.X(), heading.Y(), heading.Z(), view.X(), view.Y(), view.Z(), GetDegreesLooking());
    }

    // The ship as the camera drawn last sees it, from its middle.
    float GetDegreesToShip()
    {
        Camera* pcamera = GetWindow()->GetCamera();
        return DegreesBetween(trekClient.GetShip()->GetPosition() - pcamera->GetPosition(), pcamera->GetOrientation().GetForward());
    }

    float GetDistanceToShip()
    {
        return (trekClient.GetShip()->GetPosition() - GetWindow()->GetCamera()->GetPosition()).Length();
    }

    // Straight ahead in a view, after stepping to the next one as a middle click does if it isn't that view yet.
    void StepToAhead(const char* szStep, TrekWindow::CameraMode cm, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep) || GetWindow()->GetViewMode() != TrekWindow::vmCombat)
            return;
        if (GetWindow()->GetCameraMode() == cm) {
            if (GetDegreesLooking() > 0.5f)
                return;     // the camera is still on its way
            g_secondsLook = 0.0f;
            LocalTest::Step(szStep);
            LogLook(szStep);
        } else if (g_secondsLook == 0.0f && seconds - g_secondsLastStep >= c_secondsPerView) {
            g_secondsLook = seconds;
            debugf("Local test: next look after %.1f s\n", seconds);
            GetWindow()->GetInput()->GetInputSite()->OnTrekKey(TK_ViewNext);
        }
    }

    const float c_throttleLooking = -0.8f;      // a tenth of full speed

    // Holds the right button after a while, and moves the mouse right and up. With bCursor, the mouse doesn't steer then.
    void StepToLooking(const char* szStep, bool bCursor, bool bFire, float seconds)
    {
        const int xMove = 500, yMove = 150;     // about 88 and 26 degrees
        const float secondsMove = 2.0f;

        if (!LocalTest::IsWaitingFor(szStep))
            return;
        IshipIGC* pship = trekClient.GetShip();
        MouseInputStream* pmouse = GetWindow()->GetInputEngine()->GetMouse();
        if (g_secondsLook == 0.0f) {
            // the first look around stops the ship, and only one that flies has a course to keep
            if (!bFire && seconds - g_secondsLastStep >= c_secondsPerView - 4.0f && trekClient.trekThrottle != c_throttleLooking)
                trekClient.OverrideThrottle(c_throttleLooking);
            if (seconds - g_secondsLastStep < c_secondsPerView)
                return;
            if (bCursor && pmouse->IsEnabled()) {
                if (!g_bCursorAsked) {
                    g_bCursorAsked = true;
                    debugf("Local test: next look after %.1f s\n", seconds);
                    PressKey('V');  // "Toggle Mouse Control"
                }
                return;
            }
            if (!bCursor && !pmouse->IsEnabled()) {
                LocalTest::Fail("the mouse doesn't steer");
                return;
            }
            if (!g_bCursorAsked)    // or it was logged when the key was pressed
                debugf("Local test: next look after %.1f s\n", seconds);
            g_bCursorAsked = false;
            if (bCursor) {
                RECT rect;
                GetClientRect(GetWindow()->GetHWND(), &rect);
                POINT point = { rect.right / 2, rect.bottom / 2 };
                ClientToScreen(GetWindow()->GetHWND(), &point);
                SetCursorPos(point.x, point.y);
            }
            g_secondsLook = seconds;
            g_xLook = g_yLook = 0;
            g_orientationLook = pship->GetOrientation();
            g_degreesShipTurned = 0.0f;
            g_velocityLook = pship->GetVelocity();
            g_degreesCourseTurned = 0.0f;
            debugf("Local test: the ship flies at %.1f mps\n", g_velocityLook.Length());
            if (g_velocityLook.Length() < 1.0f) {
                LocalTest::Fail("the ship doesn't fly, so it has no course to keep");
                return;
            }
            g_throttleLook = trekClient.trekThrottle;
            g_degreesToShip = GetDegreesToShip();
            g_distanceToShip = GetDistanceToShip();
            g_bLookFiring = g_bLookFired = g_bLookThrottled = false;
            LogLook("before holding the right button");
            SendButton(1, true);
            return;
        }

        if (!GetWindow()->IsFreeLooking() && seconds - g_secondsLook > 1.0f) {
            LocalTest::Fail("holding the right button doesn't look around");
            return;
        }
        // a little each frame, once the button has been noticed
        const float share = std::max(0.0f, std::min(1.0f, (seconds - g_secondsLook - 0.3f) / secondsMove));
        const int x = (int)(xMove * share), y = (int)(yMove * share);
        if (x != g_xLook || y != g_yLook)
            MoveMouse(x - g_xLook, y - g_yLook);
        g_xLook = x;
        g_yLook = y;

        if (bFire) {
            g_bLookFired = g_bLookFired || (pship->GetStateM() & (oneWeaponIGC | allWeaponsIGC)) != 0;
            if (!g_bLookFiring && share >= 0.3f) {
                g_bLookFiring = true;
                SendButton(0, true);
                PostMessage(GetWindow()->GetHWND(), WM_KEYDOWN, VK_OEM_MINUS, 1);   // "Throttle Down", which has to be held
            }
            else if (g_bLookFiring && share >= 0.8f && !g_bLookThrottled) {
                SendButton(0, false);
                PostMessage(GetWindow()->GetHWND(), WM_KEYUP, VK_OEM_MINUS, 0xC0000001);
                g_bLookThrottled = true;
                debugf("Local test: while looking around, firing %s and the throttle went from %.1f to %.1f\n",
                    g_bLookFired ? "worked" : "didn't work", g_throttleLook, trekClient.trekThrottle);
                if (!g_bLookFired || trekClient.trekThrottle >= g_throttleLook) {
                    LocalTest::Fail("firing or the throttle didn't work while looking around");
                    return;
                }
            }
        }

        if (share >= 1.0f && seconds - g_secondsLook >= secondsMove + 0.6f) {
            LogLook(szStep);
            if (GetDegreesLooking() < 60.0f)
                LocalTest::Fail("the view didn't turn");
            else {
                if (GetWindow()->GetCameraMode() == TrekWindow::cmExternalChase) {
                    const float degrees = GetDegreesToShip();
                    const float distance = GetDistanceToShip();
                    debugf("Local test: the ship is %.1f degrees from the middle of the picture and %.1f away, and was %.1f and %.1f before\n",
                        degrees, distance, g_degreesToShip, g_distanceToShip);
                    if (degrees > 20.0f || fabs(degrees - g_degreesToShip) > 3.0f || fabs(distance - g_distanceToShip) > g_distanceToShip * 0.1f) {
                        LocalTest::Fail("the camera didn't circle the ship");
                        return;
                    }
                }
                g_secondsLook = 0.0f;
                LocalTest::Step(szStep);
            }
        }
    }

    // Lets go after a while, and waits until the view is straight ahead again.
    void StepToAheadAgain(const char* szStep, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep))
            return;
        const float degrees = GetDegreesLooking();
        if (g_secondsLook == 0.0f) {
            if (seconds - g_secondsLastStep >= c_secondsPerView) {
                g_secondsLook = seconds;
                g_degreesReleased = degrees;
                g_bLookGlided = false;
                debugf("Local test: next look after %.1f s\n", seconds);
                SendButton(1, false);
            }
            return;
        }
        g_bLookGlided = g_bLookGlided || (degrees > 2.0f && degrees < g_degreesReleased - 2.0f);
        if (seconds - g_secondsLook < 1.5f)
            return;
        LogLook(szStep);
        debugf("Local test: the ship turned %.3f degrees and its course %.3f degrees while looking around and back, and the view %s\n",
            g_degreesShipTurned, g_degreesCourseTurned, g_bLookGlided ? "glided back" : "jumped back");
        g_secondsLook = 0.0f;
        trekClient.OverrideThrottle(-1.0f);
        if (degrees > 0.5f || GetWindow()->IsFreeLooking())
            LocalTest::Fail("the view isn't straight ahead again");
        else if (!g_bLookGlided)
            LocalTest::Fail("the view didn't glide back");
        else if (GetWindow()->GetConsoleImage()->IsComposing())
            LocalTest::Fail("looking around started an order");
        else {
            g_orientationLook = trekClient.GetShip()->GetOrientation();
            LocalTest::Step(szStep);
        }
    }

    void SavePicture(const char* szFile);

    bool WasThereBefore(ObjectID oid);
    void AskServer(const char* szCommand, float seconds);

    // Has the server put a miner in front of us, flies up to it, and makes it the target. True once we are there.
    bool GetTargetInRange(IshipIGC* pship, float seconds)
    {
        const float c_distance = 400.0f;    // the guns reach farther

        if (!g_bAimAsked) {
            g_bAimAsked = true;
            g_shipidMiner = NA;
            g_before.clear();
            for (ShipLinkIGC* psl = trekClient.m_pCoreIGC->GetShips()->first(); psl; psl = psl->next())
                g_before.push_back(psl->data()->GetObjectID());
            AskServer("local test: create a miner", seconds);
            return false;
        }
        if (g_shipidMiner == NA) {
            for (ShipLinkIGC* psl = pship->GetCluster()->GetShips()->first(); psl; psl = psl->next()) {
                if (psl->data()->GetPilotType() == c_ptMiner && !WasThereBefore(psl->data()->GetObjectID()))
                    g_shipidMiner = psl->data()->GetObjectID();
            }
            return false;
        }
        IshipIGC* pminer = trekClient.m_pCoreIGC->GetShip(g_shipidMiner);
        if (!pminer || !pship->CanSee(pminer))
            return false;
        const bool bFar = (pminer->GetPosition() - pship->GetPosition()).Length() > c_distance;
        trekClient.OverrideThrottle(bFar ? 0.5f : -1.0f);
        if (bFar || pship->GetVelocity().Length() > 5.0f)
            return false;
        pship->SetCommand(c_cmdCurrent, pminer, c_cidNone);
        return true;
    }

    // Fires the guns in third person for a second, and compares where each shot is seen with the aim mark, when the shot is
    // as far away as the mark is for. The guns are side by side, and some scatter, so the middle of the shots counts.
    void StepToAim(const char* szStep, bool bTarget, float seconds)
    {
        const float c_secondsFiring = 1.0f;
        const float c_secondsOffMost = 0.05f;
        const float c_degreesMost = 0.5f;

        IshipIGC* pship = trekClient.GetShip();
        if (!LocalTest::IsWaitingFor(szStep) || !pship->GetCluster())
            return;
        if (g_secondsLook == 0.0f) {
            if (seconds - g_secondsLastStep < (bTarget ? 1.0f : c_secondsPerView))
                return;     // the picture of the step before
            if (!bTarget)
                pship->SetCommand(c_cmdCurrent, NULL, c_cidNone);
            else if (!GetTargetInRange(pship, seconds))
                return;
            g_secondsLook = seconds;
            g_aimedShots.clear();
            g_bAimFiring = true;
            g_bAimPictured = false;
            SendButton(0, true);
            return;
        }

        ImodelIGC* pmodelTarget = pship->GetCommandTarget(c_cmdCurrent);
        Vector mark;
        float secondsMark;
        if ((pmodelTarget != nullptr) != bTarget || !GetAimMark(pmodelTarget, &mark, &secondsMark)) {
            LocalTest::Fail("there is no aim mark, or the target changed");
            return;
        }
        Camera* pcamera = GetWindow()->GetCamera();
        const Orientation& orientation = pcamera->GetOrientation();
        const Vector directionMark = (mark - pcamera->GetPosition()).Normalize();
        const Vector forward = pship->GetOrientation().GetForward();
        for (ModelLinkIGC* pml = pship->GetCluster()->GetModels()->first(); pml; pml = pml->next()) {
            if (pml->data()->GetObjectType() != OT_projectile)
                continue;
            IprojectileIGC* pprojectile = (IprojectileIGC*)pml->data();
            if (pprojectile->GetLauncher() != pship)
                continue;
            // how far it still has to go, at the speed we see it fly away from us
            const float speed = (pprojectile->GetVelocity() - pship->GetVelocity()) * forward;
            const float secondsOff = (float)fabs(((mark - pprojectile->GetPosition()) * forward) / std::max(1.0f, speed));
            const Vector direction = orientation.TimesInverse((pprojectile->GetPosition() - pcamera->GetPosition()).Normalize() - directionMark);
            auto it = std::find_if(g_aimedShots.begin(), g_aimedShots.end(), [=](const AimedShot& shot) { return shot.pprojectile == pprojectile; });
            if (it == g_aimedShots.end())
                g_aimedShots.push_back({ pprojectile, secondsOff, direction });
            else if (secondsOff < it->secondsOff)
                *it = { pprojectile, secondsOff, direction };
        }

        const float secondsFired = seconds - g_secondsLook;
        if (!g_bAimPictured && secondsFired >= c_secondsFiring * 0.8f) {
            g_bAimPictured = true;
            SavePicture(bTarget ? "look aim with a target.bmp" : "look aim without a target.bmp");
        }
        if (g_bAimFiring && secondsFired >= c_secondsFiring) {
            g_bAimFiring = false;
            SendButton(0, false);
        }
        if (secondsFired < c_secondsFiring + secondsMark + 0.5f)
            return;

        // shots that hit the target end at its surface, not at its middle
        const float secondsOffMost = c_secondsOffMost + (pmodelTarget && secondsMark > 0.0f
            ? pmodelTarget->GetRadius() * secondsMark / std::max(1.0f, (mark - pship->GetPosition()).Length()) : 0.0f);
        int cShots = 0;
        float lengthWorst = 0.0f;
        Vector middle(0, 0, 0);
        for (const AimedShot& shot : g_aimedShots) {
            if (shot.secondsOff > secondsOffMost)
                continue;
            cShots++;
            middle += shot.direction;
            lengthWorst = std::max(lengthWorst, shot.direction.Length());
        }
        const float degrees = cShots > 0 ? DegreesFromRadians(middle.Length() / cShots) : 0.0f;
        debugf("Local test: %d of %d shots reached the aim mark's distance, %.0f away after %.2f s, aimed at %s; their middle was %.3f degrees from the mark, and the farthest %.3f\n",
            cShots, (int)g_aimedShots.size(), (mark - pship->GetPosition()).Length(), secondsMark,
            pmodelTarget ? (const char*)GetModelName(pmodelTarget) : "nothing", degrees, DegreesFromRadians(lengthWorst));
        pship->SetCommand(c_cmdCurrent, NULL, c_cidNone);
        if (bTarget)
            AskServer("local test: destroy the miner", seconds);
        g_secondsLook = 0.0f;
        if (cShots < 3)
            LocalTest::Fail("too few shots reached the aim mark's distance");
        else if (degrees > c_degreesMost)
            LocalTest::Fail("the shots didn't go to the aim mark");
        else
            LocalTest::Step(szStep);
    }

    void TestLook(float seconds)
    {
        // from the button going down until the view is back
        const bool bAfter = LocalTest::IsWaitingFor("ahead again in first person") || LocalTest::IsWaitingFor("ahead again in third person")
            || LocalTest::IsWaitingFor("ahead again with the cursor") || LocalTest::IsWaitingFor("ahead again in the cockpit");
        const bool bDuring = g_secondsLook != 0.0f && (LocalTest::IsWaitingFor("looking around in first person")
            || LocalTest::IsWaitingFor("looking around in third person") || LocalTest::IsWaitingFor("looking around with the cursor")
            || LocalTest::IsWaitingFor("looking around in the cockpit"));
        if (bAfter || bDuring) {
            const Orientation& orientation = trekClient.GetShip()->GetOrientation();
            g_degreesShipTurned = std::max(g_degreesShipTurned, std::max(DegreesBetween(orientation.GetForward(), g_orientationLook.GetForward()),
                DegreesBetween(orientation.GetUp(), g_orientationLook.GetUp())));
            if (g_degreesShipTurned > 0.5f) {
                LogLook("after the ship turned");
                LocalTest::Fail("the ship turned while looking around");
                return;
            }
            const Vector& velocity = trekClient.GetShip()->GetVelocity();
            if (velocity.Length() > 1.0f)   // the one that throttles down stops
                g_degreesCourseTurned = std::max(g_degreesCourseTurned, DegreesBetween(velocity, g_velocityLook));
            if (g_degreesCourseTurned > 1.0f) {
                LogLook("after the course turned");
                LocalTest::Fail("the ship's course changed while looking around");
                return;
            }
        }
        StepToAhead("ahead in first person", TrekWindow::cmCockpit, seconds);
        StepToLooking("looking around in first person", false, true, seconds);
        StepToAheadAgain("ahead again in first person", seconds);
        StepToAhead("ahead in third person", TrekWindow::cmExternalChase, seconds);
        StepToLooking("looking around in third person", false, false, seconds);
        StepToAheadAgain("ahead again in third person", seconds);
        StepToAim("aim mark without a target", false, seconds);
        StepToAim("aim mark with a target", true, seconds);
        StepToLooking("looking around with the cursor", true, false, seconds);
        StepToAheadAgain("ahead again with the cursor", seconds);
        StepToAhead("ahead in the cockpit", TrekWindow::cmCockpitFrame, seconds);
        StepToLooking("looking around in the cockpit", true, false, seconds);
        StepToAheadAgain("ahead again in the cockpit", seconds);
    }

    bool WasThereBefore(ObjectID oid)
    {
        return std::find(g_before.begin(), g_before.end(), oid) != g_before.end();
    }

    void AskServer(const char* szCommand, float seconds)
    {
        debugf("Local test: asking \"%s\" after %.1f s\n", szCommand, seconds);
        trekClient.SendChat(trekClient.GetShip(), CHAT_TEAM, NA, NA, szCommand);
    }

    void TestMiner(IclusterIGC* pcluster, float seconds)
    {
        if (LocalTest::IsWaitingFor("miner in space")) {
            if (!g_bMinerAsked) {
                if (seconds - g_secondsLastStep < c_secondsBeforeMiner || GetWindow()->GetViewMode() != TrekWindow::vmCombat)
                    return;
                g_bMinerAsked = true;
                g_before.clear();
                for (ShipLinkIGC* psl = trekClient.m_pCoreIGC->GetShips()->first(); psl; psl = psl->next())
                    g_before.push_back(psl->data()->GetObjectID());
                AskServer("local test: create a miner", seconds);
                return;
            }
            for (ShipLinkIGC* psl = pcluster->GetShips()->first(); psl; psl = psl->next()) {
                IshipIGC* pship = psl->data();
                if (pship->GetPilotType() == c_ptMiner && !WasThereBefore(pship->GetObjectID())) {
                    g_shipidMiner = pship->GetObjectID();
                    debugf("Local test: %s is in space with %.0f He3 aboard\n", pship->GetName(), pship->GetOre());
                    LocalTest::Step("miner in space");
                    return;
                }
            }
        }
        else if (LocalTest::IsWaitingFor("miner boxes in space")) {
            if (!g_bMinerKillAsked) {
                if (seconds - g_secondsLastStep < c_secondsBeforeMiner)     // for a picture
                    return;
                g_bMinerKillAsked = true;
                g_before.clear();
                for (TreasureLinkIGC* ptl = pcluster->GetTreasures()->first(); ptl; ptl = ptl->next())
                    g_before.push_back(ptl->data()->GetObjectID());
                AskServer("local test: destroy the miner", seconds);
                return;
            }
            if (trekClient.m_pCoreIGC->GetShip(g_shipidMiner))
                return;     // still there
            std::vector<ItreasureIGC*> boxes;
            for (TreasureLinkIGC* ptl = pcluster->GetTreasures()->first(); ptl; ptl = ptl->next()) {
                if (ptl->data()->GetTreasureCode() == c_tcCash && !WasThereBefore(ptl->data()->GetObjectID()))
                    boxes.push_back(ptl->data());
            }
            if (g_secondsBoxes == 0.0f) {
                if ((int)boxes.size() >= c_cMinerBoxes)
                    g_secondsBoxes = seconds;
                return;
            }
            if (seconds - g_secondsBoxes < c_secondsBoxesSettle)
                return;
            bool bRight = (int)boxes.size() == c_cMinerBoxes;
            debugf("Local test: the destroyed miner left %d cash boxes\n", (int)boxes.size());
            for (ItreasureIGC* pbox : boxes) {
                debugf("Local test: cash box %d is worth $%d, %.0f away\n", pbox->GetObjectID(), pbox->GetAmount(),
                    (pbox->GetPosition() - trekClient.GetShip()->GetPosition()).Length());
                bRight = bRight && pbox->GetAmount() == c_moneyCashBox;
            }
            if (bRight)
                LocalTest::Step("miner boxes in space");
            else
                LocalTest::Fail("the miner didn't leave 3 boxes worth $500 each");
        }
    }

    void SavePicture(const char* szFile);
    void FlyTo(ImodelIGC* pmodel, CommandID cid, float seconds);
    void Stop();
    void CollectCash(IshipIGC* pship, float seconds);
    void CashStepDone(const char* szStep);
    ItreasureIGC* FindNearestCash(IshipIGC* pship, const std::vector<ObjectID>* ponly = nullptr, const std::vector<ObjectID>* pnot = nullptr);

    void AskToBeKilled(float seconds)
    {
        g_bKillAsked = true;
        debugf("Local test: asking to be killed after %.1f s\n", seconds);
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmSuicide, C, SUICIDE)
        END_PFM_CREATE
    }

    // Our share of the timed payday, worked out here from the rules and not taken from the server.
    Money GetTimedShare()
    {
        IsideIGC* pside = trekClient.GetSide();
        Money income = (Money)(trekClient.m_pCoreIGC->GetFloatConstant(c_fcidIncome) * (1.0f + pside->GetCivilization()->GetIncomeMoney()));
        for (StationLinkIGC* psl = pside->GetStations()->first(); psl; psl = psl->next())
            income += psl->data()->GetStationType()->GetIncome();
        int cPlayers = 0;
        for (ShipLinkIGC* psl = pside->GetShips()->first(); psl; psl = psl->next())
            cPlayers += psl->data()->GetPilotType() == c_ptPlayer ? 1 : 0;
        return income / std::max(1, cPlayers);
    }

    // The commander, whom we and everyone else donate to.
    PlayerInfo* GetCommander()
    {
        IshipIGC* pship = trekClient.GetShip()->GetAutoDonate();
        return pship ? (PlayerInfo*)pship->GetPrivateData() : nullptr;
    }

    // With one other player, each payday brings the commander two shares, or one while ours is held back. Their money may never fall.
    void WatchPaydays(PlayerInfo* pcommander, float seconds)
    {
        const Money money = pcommander->GetMoney();
        if (g_moneyCommander < 0)
            g_moneyCommander = g_moneySeen = money;
        if (money != g_moneySeen) {
            g_moneySeen = money;
            g_secondsMoneySeen = seconds;
        }
        if (money == g_moneyCommander || seconds - g_secondsMoneySeen < 0.5f)   // all of a payday has to be in
            return;

        const Money rise = money - g_moneyCommander;
        g_moneyCommander = money;
        if (rise < 0) {
            LocalTest::Fail("the commander lost $" + ZString(-rise));
            return;
        }
        const Money share = GetTimedShare();
        if (rise > 2 * share + 1) {
            debugf("Local test: the commander got $%d, which is more than a timed payday, so a miner unloaded\n", rise);
            return;
        }
        // a dollar can be left over from the payday before
        const bool bHeld = abs(rise - share) <= 1;
        if (!bHeld && abs(rise - 2 * share) > 1) {
            LocalTest::Fail("the commander got $" + ZString(rise) + ", which isn't one or two shares of $" + ZString(share));
            return;
        }
        debugf("Local test: payday after %.1f s brought the commander $%d, %s, so they have $%d\n", seconds, rise,
            bHeld ? "with our share held back" : "with our share", money);
        if (bHeld)
            ++g_cSharesHeld;
        if (g_cSharesHeld > g_cPodded)
            LocalTest::Fail("more shares were held back than we dropped");
        else if (!bHeld && g_cSharesHeld < g_cPodded)
            LocalTest::Fail("our share was paid, but we still owed one");
        else if (!bHeld && g_cPodded == 2)
            LocalTest::Step("full payday");
    }

    // Loses our ship after a while, and checks what that leaves in space.
    void StepToPodded(const char* szStep, IshipIGC* pship, PlayerInfo* pcommander, float seconds)
    {
        IclusterIGC* pcluster = pship->GetCluster();
        if (!LocalTest::IsWaitingFor(szStep) || !pcluster || !pship->GetBaseHullType())
            return;
        const bool bPod = pship->GetBaseHullType()->HasCapability(c_habmLifepod);
        if (!g_bKillAsked) {
            if (seconds - g_secondsLastStep < c_secondsBeforePod || GetWindow()->GetViewMode() != TrekWindow::vmCombat)
                return;
            if (bPod) {
                LocalTest::Fail("we are in a pod before losing a ship");
                return;
            }
            g_before.clear();
            for (TreasureLinkIGC* ptl = pcluster->GetTreasures()->first(); ptl; ptl = ptl->next())
                g_before.push_back(ptl->data()->GetObjectID());
            debugf("Local test: flying a %s, and the commander %s has $%d\n", pship->GetBaseHullType()->GetName(),
                pcommander->CharacterName(), pcommander->GetMoney());
            g_secondsInPod = 0.0f;
            ++g_cPodded;
            g_cCashEvents[c_ceDropped] = 0;
            g_aboard.clear();
            for (int i = 0; i < c_cCashSlots; ++i) {
                if (pship->GetCash(i) > 0)
                    g_aboard.push_back(pship->GetCash(i));
            }
            AskToBeKilled(seconds);
            return;
        }
        if (!bPod)
            return;
        if (g_secondsInPod == 0.0f)
            g_secondsInPod = seconds;
        if (seconds - g_secondsInPod < c_secondsBoxesSettle)
            return;

        const Money share = GetTimedShare();
        std::vector<short> wanted = g_aboard;
        wanted.push_back((short)share);
        std::vector<short> found;
        Money total = 0;
        g_dropped.clear();
        for (TreasureLinkIGC* ptl = pcluster->GetTreasures()->first(); ptl; ptl = ptl->next()) {
            ItreasureIGC* p = ptl->data();
            if (p->GetTreasureCode() != c_tcCash || WasThereBefore(p->GetObjectID()))
                continue;
            found.push_back(p->GetAmount());
            total += p->GetAmount();
            g_dropped.push_back(p->GetObjectID());
            debugf("Local test: in a pod, with dropped cash %d worth $%d in space, %.0f away. Our share is $%d, and the commander has $%d\n",
                p->GetObjectID(), p->GetAmount(), (p->GetPosition() - pship->GetPosition()).Length(), share, pcommander->GetMoney());
        }
        g_bKillAsked = false;
        std::sort(wanted.begin(), wanted.end());
        std::sort(found.begin(), found.end());
        if (wanted != found)
            LocalTest::Fail("losing a ship left " + ZString((int)found.size()) + " pieces of cash, not our share of $" + ZString(share) + " and the " + ZString((int)g_aboard.size()) + " aboard");
        else if (g_cCashEvents[c_ceDropped] != 1 || g_amountCash != total)
            LocalTest::Fail("we weren't told once that we dropped $" + ZString(total));
        else {
            LocalTest::Step(szStep);
            g_strPicture = szStep;      // of the message
            g_secondsPicture = seconds;
        }
    }

    // Flies through what we dropped, with a picture of its mark and label as our target.
    // If it ran out first, the server makes a miner and destroys it, and one of those boxes has to do.
    void StepToPickedUp(const char* szStep, IshipIGC* pship, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep) || !pship->GetCluster() || GetWindow()->GetViewMode() != TrekWindow::vmCombat)
            return;
        if (g_cCashEvents[c_cePickedUp] > 0) {
            debugf("Local test: picked up $%d, and $%d is aboard\n", g_amountCash, pship->GetCashAboard());
            Stop();
            CashStepDone(szStep);
            return;
        }
        ItreasureIGC* p = FindNearestCash(pship, &g_dropped);
        if (!p)
            p = FindNearestCash(pship);
        if (!p) {
            CollectCash(pship, seconds);
            return;
        }
        FlyTo(p, c_cidPickup, seconds);
        const float distance = (p->GetPosition() - pship->GetPosition()).Length();
        if (!g_bLabelPicture && pship->GetCommandTarget(c_cmdCurrent) == p && distance < 300.0f
            && p->GetThingSite()->GetRadarState() != c_ucRadarOffScreen) {
            g_bLabelPicture = true;
            debugf("Local test: the label of our target says \"%s\", %.0f away\n", GetModelName(p), distance);
            SavePicture("pods cash label.bmp");
        }
    }

    void TestPods(IshipIGC* pship, float seconds)
    {
        PlayerInfo* pcommander = GetCommander();
        if (!pcommander) {
            LocalTest::Fail("we don't donate to a commander");
            return;
        }
        WatchPaydays(pcommander, seconds);
        StepToPodded("podded", pship, pcommander, seconds);
        StepToPickedUp("picked up our drop", pship, seconds);
        StepToPodded("podded again", pship, pcommander, seconds);
        if (LocalTest::IsWaitingFor("pod destroyed")) {
            if (!g_bKillAsked) {
                if (seconds - g_secondsLastStep >= c_secondsBeforePod)      // for a picture
                    AskToBeKilled(seconds);
            }
            else if (pship->GetStation()) {
                g_bKillAsked = false;
                LocalTest::Step("pod destroyed");
            }
        }
    }

    // The ship we have with nothing in it, and the two cheapest that cost anything, and a part that costs something and fits the first.
    bool ChooseShopping(IstationIGC* pstation)
    {
        g_phtFree = g_phtCheap = g_phtDear = nullptr;
        g_pptPaid = nullptr;
        for (HullTypeLinkIGC* phl = trekClient.m_pCoreIGC->GetHullTypes()->first(); phl; phl = phl->next()) {
            IhullTypeIGC* pht = phl->data();
            if (!IsOnOffer(pstation, pht) || pht->HasCapability(c_habmLifepod))
                continue;
            if (pht->GetPrice() > 0) {
                if (!g_phtCheap || pht->GetPrice() < g_phtCheap->GetPrice())
                    g_phtCheap = pht;
                continue;
            }
            for (PartTypeLinkIGC* ppl = trekClient.m_pCoreIGC->GetPartTypes()->first(); ppl && !g_pptPaid; ppl = ppl->next()) {
                IpartTypeIGC* ppt = ppl->data();
                const EquipmentType et = ppt->GetEquipmentType();
                if ((et == ET_Magazine || et == ET_Dispenser) && ppt->GetGroupID() >= 0 && ppt->GetPrice() > 0 && pstation->CanBuy(ppt)
                    && !pstation->IsObsolete(ppt) && pht->CanMount(ppt, 0)) {
                    g_phtFree = pht;
                    g_pptPaid = ppt;
                    g_etPaid = et;
                }
            }
        }
        for (HullTypeLinkIGC* phl = trekClient.m_pCoreIGC->GetHullTypes()->first(); phl && g_phtCheap; phl = phl->next()) {
            IhullTypeIGC* pht = phl->data();
            if (IsOnOffer(pstation, pht) && pht->GetPrice() > g_phtCheap->GetPrice() && (!g_phtDear || pht->GetPrice() < g_phtDear->GetPrice()))
                g_phtDear = pht;
        }
        return g_phtFree && g_phtDear;
    }

    // What the hangar's loadout screen does. Nothing else in the ship costs anything. Returns what it all costs.
    Money BuyShip(IhullTypeIGC* pht, IpartTypeIGC* ppt, bool bLaunch)
    {
        IshipIGC* pship = trekClient.CreateEmptyShip(-3);
        Money budget = 0;
        trekClient.BuyDefaultLoadout(pship, trekClient.GetShip()->GetStation(), pht, &budget);
        if (ppt) {
            if (IpartIGC* ppart = pship->GetMountedPart(ppt->GetEquipmentType(), 0))
                ppart->Terminate();
            pship->CreateAndAddPart(ppt, 0, SHRT_MAX);
        }
        const Money price = pship->GetValue();
        debugf("Local test: asking for a %s%s%s for $%d, with $%d and $%d in bonus cash\n", pht->GetName(), ppt ? " with " : "",
            ppt ? ppt->GetName() : "", price, trekClient.GetMoney(), trekClient.GetBonusMoney());
        trekClient.BuyLoadout(pship, bLaunch);
        pship->Terminate();
        pship->Release();
        return price;
    }

    void AskForCash(Money money, Money moneyBonus, float seconds)
    {
        char szCommand[100];
        sprintf_s(szCommand, "local test: have $%d and $%d in bonus cash", money, moneyBonus);
        AskServer(szCommand, seconds);
        g_moneyWanted = money;
        g_moneyBonusWanted = moneyBonus;
    }

    // One we could pay for, or any other that isn't finished.
    IbucketIGC* FindBucket(ObjectType type)
    {
        IbucketIGC* pother = nullptr;
        for (BucketLinkIGC* pbl = trekClient.GetSide()->GetBuckets()->first(); pbl; pbl = pbl->next()) {
            IbucketIGC* pbucket = pbl->data();
            if (pbucket->GetBucketType() == type && pbucket->GetGroupID() >= 0 && !pbucket->GetCompleteF()
                && pbucket->GetPrice() - pbucket->GetMoney() >= 50) {
                if (trekClient.GetSide()->CanBuy(pbucket->GetBuyable()))
                    return pbucket;
                pother = pbucket;
            }
        }
        return pother;
    }

    // A changed program could send these, so this doesn't care what we have.
    bool SendToBucket(ObjectType type, Money money)
    {
        IbucketIGC* pbucket = FindBucket(type);
        if (!pbucket) {
            LocalTest::Fail("there is nothing to give to");
            return false;
        }
        debugf("Local test: giving $%d to %s\n", money, pbucket->GetName());
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmDonate, C, BUCKET_DONATE)
        END_PFM_CREATE
        pfmDonate->iBucket = pbucket->GetObjectID();
        pfmDonate->moneyGiven = money;
        return true;
    }

    bool CanLaunch(IshipIGC* pship);

    // Does what the current step is about once, then waits until it has happened and the money is exactly right.
    void TestBonus(IshipIGC* pship, float seconds)
    {
        const float secondsSettle = 1.5f;   // for everything the server sends about it
        const bool bMine = std::any_of(std::begin(c_bonusSteps), std::end(c_bonusSteps), [](const char* szName) { return LocalTest::IsWaitingFor(szName); });
        if (!bMine || seconds - g_secondsLastStep < secondsSettle)
            return;
        const char* szStep = g_steps[g_iNextStep].szName;
        auto is = [szStep](const char* szName) { return strcmp(szStep, szName) == 0; };
        IstationIGC* pstation = pship->GetStation();
        IhullTypeIGC* pht = pship->GetBaseHullType();
        IpartIGC* ppart = g_pptPaid ? pship->GetMountedPart(g_etPaid, 0) : nullptr;
        const bool bHasPart = ppart && ppart->GetPartType() == g_pptPaid;
        const bool bInSpace = !pstation && pship->GetCluster() && pht;
        const bool bInBase = pstation && pht && !trekClient.IsLockedDown();
        const bool bOnTeam = trekClient.GetSideID() >= 0;
        PlayerInfo* pcommander = bOnTeam ? GetCommander() : nullptr;
        if (bInSpace)
            Stop();     // an idle ship flies on until it is out of bounds

        if (g_secondsBonus == 0.0f) {
            const bool bFromSpace = is("docked to shop") || is("dropped the part") || is("picked up the part") || is("docked with the part")
                || is("ship lost") || is("pod lost");
            const bool bLaunches = is("launched with the part") || is("launched to lose it");
            if (is("on the other team") ? bOnTeam : bFromSpace ? !bInSpace : bLaunches ? !CanLaunch(pship) : !bInBase)
                return;
            bool bAsked = true;

            if (is("docked to shop") || is("docked with the part"))
                AskServer("local test: dock", seconds);
            else if (is("given cash")) {
                // the server unlocks everything with this, so what we can buy is only known afterwards
                AskForCash(0, 0, seconds);
            }
            else if (is("bought with bonus cash")) {
                if (!ChooseShopping(pstation)) {
                    LocalTest::Fail("the base doesn't offer the ships and the part to test with");
                    return;
                }
                if (g_phtDear->GetPrice() - g_phtCheap->GetPrice() <= 10) {
                    LocalTest::Fail("the two ships cost nearly the same");
                    return;
                }
                // too little bonus cash for the next ship, so normal money has to pay the rest of that
                AskForCash(g_phtDear->GetPrice() - g_phtCheap->GetPrice() + 90, g_phtCheap->GetPrice() + 10, seconds);
                BuyShip(g_phtCheap, nullptr, false);
                g_moneyBonusWanted = 10;
            }
            else if (is("swapped for a mixed one")) {
                BuyShip(g_phtDear, nullptr, false);
                g_moneyWanted = 100;
                g_moneyBonusWanted = 0;
            }
            else if (is("sold the mixed one")) {
                BuyShip(g_phtFree, nullptr, false);
                g_moneyWanted = g_phtDear->GetPrice() - g_phtCheap->GetPrice() + 90;
                g_moneyBonusWanted = g_phtCheap->GetPrice() + 10;
            }
            else if (is("bought a part with both")) {
                // the price depends on how many the ship holds
                IshipIGC* pshipPrice = trekClient.CreateEmptyShip(-3);
                pshipPrice->SetBaseHullType(g_phtFree);
                IpartIGC* ppartPrice = pshipPrice->CreateAndAddPart(g_pptPaid, 0, SHRT_MAX);
                const Money price = ppartPrice ? ppartPrice->GetPrice() : 0;
                pshipPrice->Terminate();
                pshipPrice->Release();
                if (price <= 30) {
                    LocalTest::Fail("the part costs only $" + ZString(price));
                    return;
                }
                AskForCash(130, price - 30, seconds);
                if (BuyShip(g_phtFree, g_pptPaid, false) != price) {
                    LocalTest::Fail("something else in the ship costs money");
                    return;
                }
                g_moneyWanted = 100;
                g_moneyBonusWanted = 0;
            }
            else if (is("launched with the part"))
                LaunchFromHangar();
            else if (is("dropped the part")) {
                if (!bHasPart) {
                    LocalTest::Fail("the part isn't in the ship");
                    return;
                }
                trekClient.DropPart(ppart);
            }
            else if (is("picked up the part"))
                AskServer("local test: pick up the part", seconds);
            else if (is("sold the part")) {
                const Money price = bHasPart ? ppart->GetPrice() : 0;
                BuyShip(g_phtFree, nullptr, false);
                g_moneyWanted = 130;
                g_moneyBonusWanted = price - 30;
            }
            else if (is("given only bonus cash"))
                AskForCash(0, 50, seconds);
            else if (is("gift refused") || is("normal gift went through")) {
                if (!pcommander) {
                    LocalTest::Fail("we don't donate to a commander");
                    return;
                }
                const Money money = is("gift refused") ? 50 : 10;
                g_moneyCommanderBefore = pcommander->GetMoney();
                debugf("Local test: giving $%d to %s, who has $%d\n", money, pcommander->CharacterName(), g_moneyCommanderBefore);
                if (is("gift refused")) {
                    trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                    BEGIN_PFM_CREATE(trekClient.m_fm, pfmDonate, C, PLAYER_DONATE)
                    END_PFM_CREATE
                    pfmDonate->moneyGiven = money;
                    pfmDonate->shipID = pcommander->ShipID();
                }
                else {
                    trekClient.DonateMoney(pcommander, money);
                    g_moneyWanted -= money;
                }
            }
            else if (is("research refused"))
                bAsked = SendToBucket(OT_development, 50);
            else if (is("constructor refused"))
                bAsked = SendToBucket(OT_stationType, 50);
            else if (is("automatic donation refused")) {
                g_moneyCommanderBefore = pcommander ? pcommander->GetMoney() : 0;
                trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                BEGIN_PFM_CREATE(trekClient.m_fm, pfmAutoDonate, C, AUTODONATE)
                END_PFM_CREATE
                pfmAutoDonate->sidDonateTo = pcommander ? pcommander->ShipID() : NA;
                pfmAutoDonate->amount = 50;
            }
            else if (is("given some normal money"))
                AskForCash(10, 50, seconds);
            else if (is("given cash to lose"))
                AskForCash(0, g_phtCheap->GetPrice() + 50, seconds);
            else if (is("given cash before changing teams"))
                AskForCash(25, g_phtCheap->GetPrice() + 50, seconds);
            else if (is("bought a ship to lose") || is("bought a ship to leave")) {
                BuyShip(g_phtCheap, nullptr, false);
                g_moneyBonusWanted = 50;
            }
            else if (is("launched to lose it"))
                LaunchFromHangar();
            else if (is("ship lost") || is("pod lost"))
                AskToBeKilled(seconds);
            else if (is("other team opened"))
                AskServer("local test: open team 2", seconds);
            else if (is("left the team")) {
                // as the teams pane does
                trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                BEGIN_PFM_CREATE(trekClient.m_fm, pfmQuitSide, CS, QUIT_SIDE)
                END_PFM_CREATE
                pfmQuitSide->shipID = trekClient.GetShipID();
                pfmQuitSide->reason = QSR_Quit;
                g_moneyWanted = g_moneyBonusWanted = 0;
            }
            else if (is("on the other team")) {
                trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                BEGIN_PFM_CREATE(trekClient.m_fm, pfmPositionReq, C, POSITIONREQ)
                END_PFM_CREATE
                pfmPositionReq->iSide = 1;
            }
            else if (is("given bonus cash on the other team"))
                AskForCash(0, 75, seconds);
            if (bAsked)
                g_secondsBonus = seconds;
            return;
        }

        if (seconds - g_secondsBonus < secondsSettle)
            return;
        if ((is("docked to shop") || is("docked with the part")) && bInSpace) {
            // the server lets nobody dock in the first seconds after a launch
            if (seconds - g_secondsBonus >= 3.0f) {
                g_secondsBonus = seconds;
                AskServer("local test: dock", seconds);
            }
            return;
        }
        bool bDone;
        if (is("docked to shop") || is("docked with the part"))
            bDone = bInBase && (is("docked to shop") || bHasPart);
        else if (is("bought with bonus cash") || is("bought a ship to lose") || is("bought a ship to leave"))
            bDone = bInBase && pht == g_phtCheap;
        else if (is("swapped for a mixed one"))
            bDone = bInBase && pht == g_phtDear;
        else if (is("sold the mixed one") || is("sold the part"))
            bDone = bInBase && pht == g_phtFree && !bHasPart;
        else if (is("bought a part with both"))
            bDone = bInBase && bHasPart;
        else if (is("launched with the part") || is("picked up the part"))
            bDone = bInSpace && bHasPart;
        else if (is("dropped the part"))
            bDone = bInSpace && !bHasPart;
        else if (is("launched to lose it"))
            bDone = bInSpace && pht == g_phtCheap;
        else if (is("ship lost"))
            bDone = bInSpace && pht->HasCapability(c_habmLifepod);
        else if (is("other team opened"))
            bDone = trekClient.MyMission()->SideActive(1);
        else if (is("left the team"))
            bDone = trekClient.GetSideID() == SIDE_TEAMLOBBY;
        else if (is("on the other team"))
            bDone = trekClient.GetSideID() == 1 && bInBase;
        else
            bDone = bInBase;
        if (!bDone)
            return;     // until the step runs out of time

        const Money money = trekClient.GetMoney(), moneyBonus = trekClient.GetBonusMoney();
        debugf("Local test: after \"%s\" we have $%d and $%d in bonus cash, and should have $%d and $%d, flying a %s\n", szStep, money, moneyBonus,
            g_moneyWanted, g_moneyBonusWanted, pht ? pht->GetName() : "nothing");
        if ((is("gift refused") || is("automatic donation refused")) && pcommander) {
            debugf("Local test: the commander had $%d and has $%d\n", g_moneyCommanderBefore, pcommander->GetMoney());
            if (pcommander->GetMoney() - g_moneyCommanderBefore == 50) {    // a payday brings another amount
                LocalTest::Fail("the commander got our bonus cash");
                return;
            }
        }
        if (money != g_moneyWanted || moneyBonus != g_moneyBonusWanted) {
            LocalTest::Fail("the money is wrong after \"" + ZString(szStep) + "\"");
            return;
        }
        g_secondsBonus = 0.0f;
        LocalTest::Step(szStep);
    }

    // The same for c_killSteps: does what the current one is about once, then waits until it has happened.
    void TestKillBonus(IshipIGC* pship, float seconds)
    {
        const Money c_moneyPicked = 300;
        const float secondsSettle = 1.5f;
        const KillStep* pstep = std::find_if(std::begin(c_killSteps), std::end(c_killSteps), [](const KillStep& step) { return LocalTest::IsWaitingFor(step.szName); });
        if (pstep == std::end(c_killSteps) || seconds - g_secondsLastStep < secondsSettle)
            return;
        IhullTypeIGC* pht = pship->GetBaseHullType();
        const bool bInSpace = !pship->GetStation() && pship->GetCluster() && pht;
        const bool bInPod = bInSpace && pht->HasCapability(c_habmLifepod);
        const bool bInBase = pship->GetStation() && pht && !trekClient.IsLockedDown();
        if (bInSpace)
            Stop();     // an idle ship flies on until it is out of bounds

        if (g_secondsBonus == 0.0f) {
            if (pstep->action == KillStep::launch ? !CanLaunch(pship) : !bInSpace)
                return;
            g_secondsBonus = seconds;
            g_cashBefore = pship->GetCashAboard();
            g_moneyBonusBefore = trekClient.GetBonusMoney();
            g_bCashAsked = bInPod;      // what we were in
            if (pstep->kills >= 0)
                AskServer("local test: have a kill count of " + ZString(pstep->kills), seconds);
            switch (pstep->action) {
                case KillStep::launch:
                    // off every second time, so each kind of docking happens both ways
                    g_bContribute = !g_bContribute;
                    trekClient.SendLootSetting(g_bContribute);
                    LaunchFromHangar();
                break;
                case KillStep::pickUp:
                    AskServer("local test: pick up $" + ZString(c_moneyPicked) + " that a player dropped", seconds);
                break;
                case KillStep::makeMiner:
                    AskServer("local test: create a miner", seconds);
                break;
                case KillStep::destroyMiner:
                    AskServer("local test: destroy the miner", seconds);
                break;
                case KillStep::sweep:
                    AskServer("local test: pick up all cash", seconds);
                break;
                case KillStep::throwOut:
                    for (int i = 0; i < c_cCashSlots; ++i) {
                        if (pship->GetCash(i) > 0)
                            trekClient.DropCash(i);
                    }
                break;
                case KillStep::die:
                    AskToBeKilled(seconds);
                break;
                case KillStep::dock:
                    AskServer("local test: dock", seconds);
                break;
            }
            return;
        }

        if (seconds - g_secondsBonus < secondsSettle)
            return;
        const Money aboard = pship->GetCashAboard();
        bool bDone = bInSpace;
        switch (pstep->action) {
            case KillStep::launch:      bDone = bInSpace && !bInPod; break;
            case KillStep::pickUp:      bDone = aboard == g_cashBefore + c_moneyPicked; break;
            case KillStep::sweep:       bDone = aboard > g_cashBefore; break;
            case KillStep::throwOut:    bDone = aboard == 0; break;
            case KillStep::die:         bDone = g_bCashAsked ? bInBase : bInPod; break;
            case KillStep::dock:
                bDone = bInBase;
                if (bInSpace && seconds - g_secondsBonus >= 3.0f) {
                    // the server lets nobody dock in the first seconds after a launch
                    g_secondsBonus = seconds;
                    AskServer("local test: dock", seconds);
                }
            break;
            default: break;
        }
        if (!bDone)
            return;     // until the step runs out of time

        const Money bonus = trekClient.GetBonusMoney() - g_moneyBonusBefore;
        debugf("Local test: after \"%s\" we have $%d aboard, had $%d, and got $%d in bonus cash, with the loot setting %s\n", pstep->szName, aboard,
            g_cashBefore, bonus, g_bContribute ? "on" : "off");
        if (pstep->action == KillStep::dock && aboard != 0)
            LocalTest::Fail("there is still cash aboard");
        else if (pstep->bonus >= 0 ? bonus != pstep->bonus : (bonus <= 0 || bonus * 2 >= g_cashBefore))
            LocalTest::Fail("the bonus cash is wrong after \"" + ZString(pstep->szName) + "\"");
        else {
            g_secondsBonus = 0.0f;
            LocalTest::Step(pstep->szName);
        }
    }

    // What launching from base needs, besides having been there for a while.
    bool CanLaunch(IshipIGC* pship)
    {
        return pship->GetStation() && pship->GetBaseHullType() && !trekClient.IsLockedDown()
            && GetWindow()->GetViewMode() == TrekWindow::vmHangar && !GetWindow()->IsStartCovered();
    }

    // Everyone starts in the hangar. Presses Launch there once it is ready, once in each step, and returns whether that got us into
    // space. The test fails if we get there without it.
    bool HaveLaunched(IshipIGC* pship, float seconds, float secondsInBase = 0.0f)
    {
        if (!pship->GetStation() && pship->GetCluster()) {
            if (!g_bLaunchPressed)
                LocalTest::Fail("the ship launched, but nobody pressed Launch");
            return g_bLaunchPressed;
        }
        if (!g_bLaunchPressed && seconds - g_secondsLastStep >= secondsInBase && CanLaunch(pship)) {
            g_bLaunchPressed = true;
            debugf("Local test: pressing Launch after %.1f s\n", seconds);
            LaunchFromHangar();
        }
        return false;
    }

    void FlyTo(ImodelIGC* pmodel, CommandID cid, float seconds);

    // A hull with nothing in it but these two, the second as cargo. Returns what it costs, after asking for it if bBuy.
    Money PriceParts(IhullTypeIGC* pht, IpartTypeIGC* pptMounted, IpartTypeIGC* pptCargo, bool bBuy)
    {
        IshipIGC* pship = trekClient.CreateEmptyShip(-3);
        pship->SetBaseHullType(pht);
        if (pptMounted)
            pship->CreateAndAddPart(pptMounted, 0, SHRT_MAX);
        if (pptCargo)
            pship->CreateAndAddPart(pptCargo, -1, SHRT_MAX);
        const Money price = pship->GetValue();
        if (bBuy) {
            debugf("Local test: asking for a %s with %s and %s for $%d, with $%d and $%d in bonus cash\n", pht->GetName(),
                pptMounted ? pptMounted->GetName() : "nothing", pptCargo ? pptCargo->GetName() : "nothing", price, trekClient.GetMoney(), trekClient.GetBonusMoney());
            trekClient.BuyLoadout(pship, false);
        }
        pship->Terminate();
        pship->Release();
        return price;
    }

    // A free ship that can land on a carrier, missiles or the like that cost money and fit it, any other part that does, and the
    // cheapest ship that does.
    bool ChooseForLeaks(IstationIGC* pstation)
    {
        g_phtFree = g_phtCheap = nullptr;
        g_pptPaid = g_pptOther = nullptr;
        for (HullTypeLinkIGC* phl = trekClient.m_pCoreIGC->GetHullTypes()->first(); phl; phl = phl->next()) {
            IhullTypeIGC* pht = phl->data();
            if (!IsOnOffer(pstation, pht) || pht->HasCapability(c_habmLifepod))
                continue;
            if (pht->GetPrice() > 0) {
                if (!g_phtCheap || pht->GetPrice() < g_phtCheap->GetPrice())
                    g_phtCheap = pht;
                continue;
            }
            if (g_pptPaid || !pht->HasCapability(c_habmLandOnCarrier))
                continue;
            for (PartTypeLinkIGC* ppl = trekClient.m_pCoreIGC->GetPartTypes()->first(); ppl; ppl = ppl->next()) {
                IpartTypeIGC* ppt = ppl->data();
                if (ppt->GetGroupID() < 0 || ppt->GetPrice() <= 0 || !pstation->CanBuy(ppt) || pstation->IsObsolete(ppt))
                    continue;
                const EquipmentType et = ppt->GetEquipmentType();
                if (!g_pptPaid && (et == ET_Magazine || et == ET_Dispenser) && pht->CanMount(ppt, 0)) {
                    g_phtFree = pht;
                    g_pptPaid = ppt;
                    g_etPaid = et;
                }
                else if (!g_pptOther && PriceParts(pht, nullptr, ppt, false) > 0)
                    g_pptOther = ppt;
            }
            if (!g_pptPaid)
                g_pptOther = nullptr;
        }
        return g_pptPaid && g_pptOther && g_phtCheap;
    }

    int CountCashInSpace(IshipIGC* pship)
    {
        int c = 0;
        for (TreasureLinkIGC* ptl = pship->GetCluster()->GetTreasures()->first(); ptl; ptl = ptl->next())
            c += ptl->data()->GetTreasureCode() == c_tcCash ? 1 : 0;
        return c;
    }

    // The same as TestBonus, for c_leakSteps.
    void TestLeaks(IshipIGC* pship, float seconds)
    {
        const Money c_moneyLoot = 300;
        const float secondsSettle = 1.5f;
        const bool bMine = std::any_of(std::begin(c_leakSteps), std::end(c_leakSteps), [](const char* szName) { return LocalTest::IsWaitingFor(szName); });
        if (!bMine || seconds - g_secondsLastStep < secondsSettle || trekClient.GetSideID() < 0)
            return;
        const char* szStep = g_steps[g_iNextStep].szName;
        auto is = [szStep](const char* szName) { return strcmp(szStep, szName) == 0; };
        IstationIGC* pstation = pship->GetStation();
        IhullTypeIGC* pht = pship->GetBaseHullType();
        IpartIGC* ppartMounted = g_pptPaid ? pship->GetMountedPart(g_etPaid, 0) : nullptr;
        IpartIGC* ppartCargo = pship->GetMountedPart(NA, -1);
        const bool bMounted = ppartMounted && ppartMounted->GetPartType() == g_pptPaid;
        const bool bCargo = ppartCargo && ppartCargo->GetPartType() == g_pptOther;
        const bool bInSpace = !pstation && pship->GetCluster() && pht;
        const bool bInBase = pstation && pht && !trekClient.IsLockedDown();
        const bool bDocks = strncmp(szStep, "docked", 6) == 0;
        const bool bLaunches = strncmp(szStep, "launched", 8) == 0;
        const bool bLands = is("landed on a carrier");
        if (bInSpace && !bLands)
            Stop();     // an idle ship flies on until it is out of bounds

        if (is("back in the match") && !HaveLaunched(pship, seconds))
            return;

        if (g_secondsBonus == 0.0f) {
            const bool bFromSpace = bDocks || bLands || is("dropped the normal part") || is("used up the missiles") || is("dropped a part for a teammate")
                || is("teammate took the part") || is("loot aboard with bonus cash") || is("loot thrown out") || is("bonus cash not thrown out");
            if (is("back in the match") ? !pht : bLaunches ? !CanLaunch(pship) : bFromSpace ? !bInSpace && !is("docked after rejoining") : !bInBase)
                return;

            if (bDocks) {
                if (bInSpace)
                    AskServer("local test: dock", seconds);
            }
            else if (bLaunches)
                LaunchFromHangar();
            else if (is("shop open"))
                AskForCash(0, 0, seconds);  // the server unlocks everything with this
            else if (is("paid a part with normal money")) {
                if (!ChooseForLeaks(pstation)) {
                    LocalTest::Fail("the base doesn't offer the ships and the parts to test with");
                    return;
                }
                g_moneyPaid = PriceParts(g_phtFree, g_pptPaid, nullptr, false);
                g_moneyOther = PriceParts(g_phtFree, nullptr, g_pptOther, false);
                AskForCash(g_moneyPaid, 0, seconds);
                PriceParts(g_phtFree, g_pptPaid, nullptr, true);
                g_moneyWanted = 0;
            }
            else if (is("kept it and paid another with bonus cash")) {
                AskForCash(0, g_moneyOther, seconds);
                PriceParts(g_phtFree, g_pptPaid, g_pptOther, true);
                g_moneyBonusWanted = 0;
            }
            else if (is("dropped the normal part") || is("dropped a part for a teammate")) {
                IpartIGC* ppart = is("dropped the normal part") ? ppartMounted : ppartCargo;
                if (!ppart) {
                    LocalTest::Fail("the part isn't in the ship");
                    return;
                }
                trekClient.DropPart(ppart);
            }
            else if (is("sold the other part")) {
                PriceParts(g_phtFree, nullptr, nullptr, true);
                g_moneyBonusWanted = g_moneyOther;
            }
            else if (is("paid missiles with bonus cash")) {
                AskForCash(0, g_moneyPaid + 10, seconds);
                PriceParts(g_phtFree, g_pptPaid, nullptr, true);
                g_moneyBonusWanted = 10;
            }
            else if (is("used up the missiles"))
                AskServer("local test: use up the part", seconds);
            else if (bLands) {
                g_positionCash = pship->GetPosition();
                g_secondsCash = 0.0f;
                AskServer("local test: create a carrier", seconds);
            }
            else if (is("sold what the carrier left"))
                PriceParts(g_phtFree, nullptr, nullptr, true);
            else if (is("paid a part for a teammate")) {
                AskForCash(0, g_moneyOther, seconds);
                PriceParts(g_phtFree, nullptr, g_pptOther, true);
                g_moneyBonusWanted = 0;
            }
            else if (is("teammate took the part"))
                AskServer("local test: give the part to the commander", seconds);
            else if (is("loot aboard with bonus cash")) {
                AskForCash(0, 50, seconds);
                AskServer("local test: pick up $" + ZString(c_moneyLoot) + " that a player dropped", seconds);
            }
            else if (is("loot thrown out")) {
                g_cCashInSpace = CountCashInSpace(pship);
                for (int i = 0; i < c_cCashSlots; ++i) {
                    if (pship->GetCash(i) > 0)
                        trekClient.DropCash(i);
                }
            }
            else if (is("bonus cash not thrown out")) {
                // a changed program could ask for this
                g_cCashInSpace = CountCashInSpace(pship);
                for (int i = 0; i < c_cCashSlots; ++i) {
                    trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                    BEGIN_PFM_CREATE(trekClient.m_fm, pfmDrop, C, DROP_CASH)
                    END_PFM_CREATE
                    pfmDrop->slot = i;
                    pfmDrop->amount = 50;
                }
            }
            else if (is("bought a ship to leave in")) {
                AskForCash(25, g_phtCheap->GetPrice() + 50, seconds);
                PriceParts(g_phtCheap, nullptr, nullptr, true);
                AskServer("local test: lock the technology again", seconds);
                g_moneyBonusWanted = 50;
            }
            else if (is("back in the match"))
                g_moneyWanted = g_moneyBonusWanted = 0;
            else if (is("given bonus cash after rejoining"))
                AskForCash(0, 50, seconds);
            else if (is("gift refused after rejoining")) {
                PlayerInfo* pcommander = GetCommander();
                if (!pcommander) {
                    LocalTest::Fail("we don't donate to a commander");
                    return;
                }
                trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                BEGIN_PFM_CREATE(trekClient.m_fm, pfmDonate, C, PLAYER_DONATE)
                END_PFM_CREATE
                pfmDonate->moneyGiven = 50;
                pfmDonate->shipID = pcommander->ShipID();
            }
            g_secondsBonus = seconds;
            return;
        }

        if (seconds - g_secondsBonus < secondsSettle && !bLands)
            return;
        if (bDocks && bInSpace) {
            // the server lets nobody dock in the first seconds after a launch
            if (seconds - g_secondsBonus >= 3.0f) {
                g_secondsBonus = seconds;
                AskServer("local test: dock", seconds);
            }
            return;
        }
        if (bLands) {
            if (!bInSpace)
                return;
            // landing puts us in front of it at once
            IshipIGC* pcarrier = nullptr;
            for (ShipLinkIGC* psl = pship->GetCluster()->GetShips()->first(); psl; psl = psl->next()) {
                if (psl->data()->GetPilotType() == c_ptCarrier && psl->data()->GetSide() == pship->GetSide())
                    pcarrier = psl->data();
            }
            if (!pcarrier)
                return;
            const float moved = (pship->GetPosition() - g_positionCash).Length();
            g_positionCash = pship->GetPosition();
            if (g_secondsCash == 0.0f && moved > 50.0f && (pship->GetPosition() - pcarrier->GetPosition()).Length() < 2.0f * pcarrier->GetRadius() + 300.0f) {
                g_secondsCash = seconds;
                debugf("Local test: %s launched us again, %.0f away, after %.1f s\n", pcarrier->GetName(), moved, seconds);
            }
            if (g_secondsCash == 0.0f) {
                FlyTo(pcarrier, c_cidGoto, seconds);
                return;
            }
            Stop();
            if (seconds - g_secondsCash < secondsSettle)
                return;
        }
        bool bDone = true;
        if (bDocks)
            bDone = bInBase;
        else if (bLaunches)
            bDone = bInSpace;
        else if (is("paid a part with normal money") || is("paid missiles with bonus cash"))
            bDone = bInBase && bMounted && !bCargo;
        else if (is("kept it and paid another with bonus cash"))
            bDone = bInBase && bMounted && bCargo;
        else if (is("dropped the normal part"))
            bDone = !bMounted && bCargo;
        else if (is("sold the other part") || is("sold what the carrier left"))
            bDone = bInBase && !bMounted && !bCargo;
        else if (is("paid a part for a teammate"))
            bDone = bInBase && bCargo;
        else if (is("dropped a part for a teammate"))
            bDone = !bCargo;
        else if (is("loot aboard with bonus cash"))
            bDone = pship->GetCashAboard() == c_moneyLoot;
        else if (is("loot thrown out"))
            bDone = pship->GetCashAboard() == 0 && CountCashInSpace(pship) == g_cCashInSpace + 1;
        else if (is("bought a ship to leave in"))
            bDone = bInBase && pht == g_phtCheap;
        if (!bDone)
            return;     // until the step runs out of time

        const Money money = trekClient.GetMoney(), moneyBonus = trekClient.GetBonusMoney();
        debugf("Local test: after \"%s\" we have $%d and $%d in bonus cash, and should have $%d and $%d, flying a %s\n", szStep, money, moneyBonus,
            g_moneyWanted, g_moneyBonusWanted, pht->GetName());
        if (money != g_moneyWanted || moneyBonus != g_moneyBonusWanted)
            LocalTest::Fail("the money is wrong after \"" + ZString(szStep) + "\"");
        else if (is("bonus cash not thrown out") && CountCashInSpace(pship) > g_cCashInSpace)
            LocalTest::Fail("bonus cash was thrown out");
        else {
            g_secondsBonus = 0.0f;
            LocalTest::Step(szStep);
        }
    }

    // The commander makes room for the part once the other player is there, and sells it when it is aboard.
    void TestLeaksCommander(IshipIGC* pship, float seconds)
    {
        if (!LocalTest::IsWaitingFor("other player left") || !pship->GetStation() || !pship->GetBaseHullType() || trekClient.IsLockedDown())
            return;
        Money moneyParts = 0;
        for (PartLinkIGC* ppl = pship->GetParts()->first(); ppl; ppl = ppl->next())
            moneyParts += ppl->data()->GetPrice();
        if (g_bRoomMade && (moneyParts == 0 || g_bPartSold))
            return;
        if (g_secondsBonus == 0.0f)
            g_secondsBonus = seconds;
        if (seconds - g_secondsBonus < 1.5f)    // the server has to have put it there too
            return;
        g_secondsBonus = 0.0f;
        if (g_bRoomMade) {
            g_bPartSold = true;
            debugf("Local test: the commander sells a part for $%d\n", moneyParts);
        }
        g_bRoomMade = true;
        PriceParts(pship->GetBaseHullType(), nullptr, nullptr, true);
    }

    // Pieces of cash aboard, in cash-only slots or in normal ones.
    int CountCash(IshipIGC* pship, bool bCashOnlySlots)
    {
        int c = 0;
        for (int i = bCashOnlySlots ? 0 : c_cCashOnlyMax; i < (bCashOnlySlots ? c_cCashOnlyMax : c_cCashSlots); ++i)
            c += pship->GetCash(i) > 0 ? 1 : 0;
        return c;
    }

    void LogCash(IshipIGC* pship, const char* szWhen)
    {
        ZString str;
        for (int i = 0; i < c_cCashSlots; ++i) {
            const Mount mount = MountFromCashSlot(i);
            if (i < GetCashOnlySlots(pship->GetBaseHullType()))
                str += pship->GetCash(i) > 0 ? " [cash-only: $" + ZString((int)pship->GetCash(i)) + "]" : ZString(" [cash-only: empty]");
            else if (i >= c_cCashOnlyMax) {
                IpartIGC* ppart = pship->GetMountedPart(NA, mount);
                str += pship->GetCash(i) > 0 ? " [$" + ZString((int)pship->GetCash(i)) + "]" : ppart ? " [" + ZString(ppart->GetPartType()->GetName()) + "]" : ZString(" [empty]");
            }
        }
        debugf("Local test: %s, our %s has%s\n", szWhen, pship->GetBaseHullType()->GetName(), (PCC)str);
    }

    ItreasureIGC* FindCash(IclusterIGC* pcluster, ObjectID oid)
    {
        ItreasureIGC* p = pcluster->GetTreasure(oid);
        return p && p->GetTreasureCode() == c_tcCash ? p : nullptr;
    }

    // The nearest cash in space, or the nearest of these if there are any.
    ItreasureIGC* FindNearestCash(IshipIGC* pship, const std::vector<ObjectID>* ponly, const std::vector<ObjectID>* pnot)
    {
        ItreasureIGC* pbest = nullptr;
        for (TreasureLinkIGC* ptl = pship->GetCluster()->GetTreasures()->first(); ptl; ptl = ptl->next()) {
            ItreasureIGC* p = ptl->data();
            const ObjectID oid = p->GetObjectID();
            if (p->GetTreasureCode() == c_tcCash && (!ponly || std::find(ponly->begin(), ponly->end(), oid) != ponly->end())
                && (!pnot || std::find(pnot->begin(), pnot->end(), oid) == pnot->end())
                && (!pbest || (p->GetPosition() - pship->GetPosition()).LengthSquared() < (pbest->GetPosition() - pship->GetPosition()).LengthSquared()))
                pbest = p;
        }
        return pbest;
    }

    void RememberTreasures(IclusterIGC* pcluster)
    {
        g_before.clear();
        for (TreasureLinkIGC* ptl = pcluster->GetTreasures()->first(); ptl; ptl = ptl->next())
            g_before.push_back(ptl->data()->GetObjectID());
    }

    // The autopilot, to a target. Moving the mouse ends it, so this turns it on again.
    void FlyTo(ImodelIGC* pmodel, CommandID cid, float seconds)
    {
        IshipIGC* pship = trekClient.GetShip();
        if (trekClient.autoPilot() && pship->GetCommandTarget(c_cmdPlan) == pmodel)
            return;
        if (seconds - g_secondsSteered < 0.3f)
            return;
        g_secondsSteered = seconds;
        pship->SetCommand(c_cmdCurrent, pmodel, cid);
        trekClient.SetAutoPilot(true);
        trekClient.bInitTrekJoyStick = true;
    }

    void Stop()
    {
        if (trekClient.autoPilot())
            trekClient.SetAutoPilot(false);
        trekClient.OverrideThrottle(-1.0f);
    }

    // Flies through the nearest cash. When there is none, has the server make a miner and destroy it.
    void CollectCash(IshipIGC* pship, float seconds)
    {
        if (ItreasureIGC* p = FindNearestCash(pship)) {
            g_secondsMinerAsked = 0.0f;
            FlyTo(p, c_cidPickup, seconds);
            return;
        }
        Stop();
        if (g_secondsMinerAsked == 0.0f || seconds - g_secondsMinerAsked > 15.0f) {
            g_secondsMinerAsked = seconds;
            g_bMinerHit = false;
            AskServer("local test: create a miner", seconds);
        }
        else if (!g_bMinerHit && seconds - g_secondsMinerAsked > 2.0f) {
            g_bMinerHit = true;
            AskServer("local test: destroy the miner", seconds);
        }
    }

    void SavePicture(const char* szFile);

    // One picture, once the briefing has been drawn.
    void PictureBriefing(const char* szName, bool bClosing = false)
    {
        const float seconds = SecondsSinceStart();
        if (g_secondsBriefing == 0.0f)
            g_secondsBriefing = seconds;
        if (g_bBriefing && !g_bBriefingPictured && (bClosing || seconds - g_secondsBriefing >= 1.0f)) {
            g_bBriefingPictured = true;
            SavePicture("briefing " + ZString(szName) + ".bmp");
        }
    }

    // From the hangar of the match after a waiting room, before the ship launches
    void SkipBriefing()
    {
        if (g_bBriefing && !g_bBriefingOpened && GetWindow()->CanShowBriefing() && CanLaunch(trekClient.GetShip()))
            g_bBriefingOpened = GetWindow()->ShowBriefing();
        if (!GetWindow()->IsBriefingOpen()) {
            if (g_bBriefingSkipped) {
                if (!GetWindow()->GetPopupContainer()->IsEmpty())
                    LocalTest::Fail("closing the briefing opened a menu");
                else
                    debugf("Local test: the briefing closed, and no menu opened\n");
            }
            g_secondsBriefing = 0.0f;
            g_bBriefingSkipped = false;
            return;
        }
        PictureBriefing(g_mode == LocalTest::modeJoin ? "joiner" : "creator");
        if (g_bBriefingSkipped && SecondsSinceStart() - g_secondsBriefing >= 5.0f) {
            LocalTest::Fail(GetWindow()->GetPopupContainer()->IsEmpty() ? "the briefing didn't close with a key or a click"
                : "the briefing didn't close with a key or a click, as a message or menu is over it");
            return;
        }
        if (g_bBriefingSkipped || SecondsSinceStart() - g_secondsBriefing < 3.0f)
            return;
        g_bBriefingSkipped = true;
        debugf("Local test: closing the briefing with %s\n", g_mode == LocalTest::modeJoin ? "a click" : "Esc");
        debugf("Local test: at the skip, the ship is %s and %s is over the briefing\n", trekClient.IsLockedDown() ? "still being loaded out" : "loaded out",
            GetWindow()->GetPopupContainer()->IsEmpty() ? "nothing" : "a message or menu");
        if (g_mode == LocalTest::modeJoin) {
            SendButton(0, true);
            SendButton(0, false);
        }
        else
            PressKey(VK_ESCAPE);  // which opens the main menu anywhere else
    }

    // What the game drew last, as a .bmp in the folder the program was started in. tools/local-test.ps1 can't copy the window
    // from the screen while Windows has the displays off.
    void SavePicture(const char* szFile)
    {
        FrameCaptureResult result;
        if (CD3DDevice9::Get()->SavePicture(szFile, result))
            debugf("Local test: picture %s saved\n", szFile);
        else
            debugf("Local test: picture %s not saved, as %s failed (0x%08x), format %d, antialiasing %d\n", szFile, result.szCall, result.hr, result.desc.Format, result.desc.MultiSampleType);
    }

    void CashStepDone(const char* szStep)
    {
        LocalTest::Step(szStep);
        g_strPicture = szStep;
        g_secondsPicture = SecondsSinceStart() + 0.7f;      // once it shows what happened
        g_bCashAsked = false;
        g_bKillAsked = false;
        g_secondsCash = 0.0f;
        g_secondsInPod = 0.0f;
        g_secondsInHangar = 0.0f;
        g_bLaunchedAgain = false;
        g_oidCash = NA;
        g_distanceCash = 0.0f;
        std::fill(std::begin(g_cCashEvents), std::end(g_cCashEvents), 0);
    }

    void StepToFlying(const char* szStep, IshipIGC* pship, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep))
            return;
        if (!pship->GetStation() && pship->GetCluster() && g_bLaunchedAgain)
            CashStepDone(szStep);
        else if (!g_bLaunchedAgain && CanLaunch(pship)) {
            if (g_secondsInHangar == 0.0f)
                g_secondsInHangar = seconds;
            else if (seconds - g_secondsInHangar >= c_secondsInHangar) {
                g_bLaunchedAgain = true;
                LaunchFromHangar();
            }
        }
    }

    void StepToPodDestroyed(const char* szStep, IshipIGC* pship, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep))
            return;
        if (pship->GetStation())
            CashStepDone(szStep);
        else if (!g_bKillAsked && seconds - g_secondsLastStep >= 2.0f)  // for a picture
            AskToBeKilled(seconds);
    }

    // Loses the ship with cash aboard. Each piece has to be in space after that, and our share of the payday.
    void StepToPoddedWithCash(const char* szStep, IshipIGC* pship, float seconds)
    {
        IclusterIGC* pcluster = pship->GetCluster();
        if (!LocalTest::IsWaitingFor(szStep) || !pcluster)
            return;
        if (!g_bKillAsked) {
            Stop();
            if (seconds - g_secondsLastStep < 2.0f)
                return;
            LogCash(pship, "about to be podded");
            g_aboard.clear();
            for (int i = 0; i < c_cCashSlots; ++i) {
                if (pship->GetCash(i) > 0)
                    g_aboard.push_back(pship->GetCash(i));
            }
            RememberTreasures(pcluster);
            AskToBeKilled(seconds);
            return;
        }
        if (!pship->GetBaseHullType()->HasCapability(c_habmLifepod))
            return;
        Stop();     // a new pod heads for the base
        if (g_secondsInPod == 0.0f)
            g_secondsInPod = seconds;
        if (seconds - g_secondsInPod < 1.0f)
            return;

        std::vector<short> wanted = g_aboard;
        wanted.push_back((short)GetTimedShare());
        std::vector<short> found;
        g_dropped.clear();
        for (TreasureLinkIGC* ptl = pcluster->GetTreasures()->first(); ptl; ptl = ptl->next()) {
            ItreasureIGC* p = ptl->data();
            if (p->GetTreasureCode() != c_tcCash || WasThereBefore(p->GetObjectID()))
                continue;
            found.push_back(p->GetAmount());
            g_dropped.push_back(p->GetObjectID());
            debugf("Local test: in a pod, dropped cash %d worth $%d is %.0f away\n", p->GetObjectID(), p->GetAmount(), (p->GetPosition() - pship->GetPosition()).Length());
        }
        std::sort(wanted.begin(), wanted.end());
        std::sort(found.begin(), found.end());
        debugf("Local test: we had %d pieces of cash aboard, and they and our share of $%d are %d pieces in space\n", (int)g_aboard.size(), GetTimedShare(), (int)found.size());
        if (g_aboard.empty() || wanted != found)
            LocalTest::Fail("losing the ship didn't leave each piece of cash and our share");
        else if (pship->GetCashAboard() != 0)
            LocalTest::Fail("the pod still has cash");
        else
            CashStepDone(szStep);
    }

    // The copy that joined: every rule for cash, one after the other.
    void TestCash(IshipIGC* pship, float seconds)
    {
        StepToPodDestroyed("pod destroyed", pship, seconds);
        StepToPodDestroyed("second pod destroyed", pship, seconds);
        StepToFlying("flying after docking", pship, seconds);
        StepToFlying("flying after the pod", pship, seconds);
        StepToFlying("flying after the second pod", pship, seconds);

        if (LocalTest::IsWaitingFor("docked with cash")) {
            if (g_cCashEvents[c_ceDocked] > 0) {
                debugf("Local test: docked with $%d, banked $%d, $%d left aboard\n", g_cashBefore, g_amountCash, pship->GetCashAboard());
                if (g_amountCash != g_cashBefore || pship->GetCashAboard() != 0)
                    LocalTest::Fail("docking didn't bank all the cash");
                else
                    CashStepDone("docked with cash");
                return;
            }
        }

        IclusterIGC* pcluster = pship->GetCluster();
        if (!pcluster || !pship->GetBaseHullType() || GetWindow()->GetViewMode() != TrekWindow::vmCombat)
            return;

        StepToPoddedWithCash("podded with cash", pship, seconds);
        StepToPoddedWithCash("podded with it", pship, seconds);

        if (LocalTest::IsWaitingFor("cash-only slots full")) {
            if (seconds - g_secondsLastStep < c_secondsBeforeMiner)
                return;
            if (!g_bCashAsked) {
                g_bCashAsked = true;
                AskServer("local test: list cash-only slots", seconds);
                LogCash(pship, "before any cash");
            }
            const int cWanted = GetCashOnlySlots(pship->GetBaseHullType());
            if (CountCash(pship, false) > 0 && CountCash(pship, true) < cWanted)
                LocalTest::Fail("cash went into a normal slot with a cash-only slot free");
            else if (CountCash(pship, true) == cWanted) {
                LogCash(pship, "after that many boxes");
                CashStepDone("cash-only slots full");
            }
            else
                CollectCash(pship, seconds);
        }
        else if (LocalTest::IsWaitingFor("no room for more cash")) {
            if (g_cCashEvents[c_ceNoRoom] == 0) {
                if (ItreasureIGC* p = FindNearestCash(pship))
                    g_oidCash = p->GetObjectID();
                g_cashBefore = pship->GetCashAboard();
                CollectCash(pship, seconds);
                return;
            }
            Stop();
            if (g_secondsCash == 0.0f)
                g_secondsCash = seconds;
            if (seconds - g_secondsCash < 1.5f)
                return;
            LogCash(pship, "with a box refused");
            const bool bThere = FindCash(pcluster, g_oidCash) != nullptr;
            debugf("Local test: box %d %s\n", g_oidCash, bThere ? "is still in space" : "is gone");
            if (!bThere || pship->GetCashAboard() != g_cashBefore || pship->FindCashSlot() != NA)
                LocalTest::Fail("cash that has no room has to stay in space");
            else {
                g_cNormalCash = CountCash(pship, false);
                CashStepDone("no room for more cash");
            }
        }
        else if (LocalTest::IsWaitingFor("cash where a part was")) {
            if (CountCash(pship, false) > g_cNormalCash) {
                LogCash(pship, "with a box where a part was");
                CashStepDone("cash where a part was");
                return;
            }
            // the part can come back aboard when we fly through it
            if (pship->FindCashSlot() == NA && (g_secondsCash == 0.0f || seconds - g_secondsCash > 3.0f)) {
                for (Mount mount = -c_maxCargo; mount < 0; ++mount) {
                    if (IpartIGC* ppart = pship->GetMountedPart(NA, mount)) {
                        debugf("Local test: dropping %s after %.1f s\n", ppart->GetPartType()->GetName(), seconds);
                        g_secondsCash = seconds;
                        trekClient.DropPart(ppart);
                        return;
                    }
                }
                LocalTest::Fail("there is no part in cargo to drop");
                return;
            }
            CollectCash(pship, seconds);
        }
        else if (LocalTest::IsWaitingFor("threw out cash")) {
            Stop();
            if (g_cCashEvents[c_ceThrownOut] > 0) {
                ItreasureIGC* p = FindNearestCash(pship, nullptr, &g_before);
                if (!p)
                    return;     // not here yet
                const ObjectID oid = p->GetObjectID();
                debugf("Local test: threw out $%d, which is cash %d now, and $%d is still aboard\n", g_amountCash, oid, pship->GetCashAboard());
                if (p->GetAmount() != g_amountCash || pship->GetCashAboard() + g_amountCash != g_cashBefore) {
                    LocalTest::Fail("the wrong cash was thrown out");
                    return;
                }
                CashStepDone("threw out cash");
                g_oidCash = oid;
                return;
            }
            if (!g_bCashAsked) {
                if (pship->GetVelocity().Length() > 5.0f)
                    return;
                g_bCashAsked = true;
                AskServer("local test: bring the other player", seconds);
                return;
            }
            bool bOther = false;
            for (ShipLinkIGC* psl = pcluster->GetShips()->first(); psl; psl = psl->next())
                bOther = bOther || (psl->data() != pship && psl->data()->GetPilotType() == c_ptPlayer);
            if (!bOther || g_cashBefore < 0)
                return;
            if (g_secondsCash == 0.0f)
                g_secondsCash = seconds;
            if (seconds - g_secondsCash < 4.0f)     // the other copy has to know what was there before
                return;
            // as the keys for the next cargo slot and for dropping do it
            for (int i = 0; i < c_cCashSlots && trekClient.GetSelectedCash() == NA; ++i)
                trekClient.NextCargoPart();
            RememberTreasures(pcluster);
            g_cashBefore = pship->GetCashAboard();
            debugf("Local test: pressing the drop key after %.1f s with cash selected\n", seconds);
            GetWindow()->GetInput()->GetInputSite()->OnTrekKey(TK_DropCargo);
            g_secondsCash = seconds + 1000.0f;      // only once
        }
        else if (LocalTest::IsWaitingFor("other team took it")) {
            Stop();
            if (!FindCash(pcluster, g_oidCash))
                CashStepDone("other team took it");
        }
        else if (LocalTest::IsWaitingFor("landed on a carrier")) {
            IshipIGC* pcarrier = nullptr;
            for (ShipLinkIGC* psl = pcluster->GetShips()->first(); psl; psl = psl->next()) {
                if (psl->data()->GetPilotType() == c_ptCarrier && psl->data()->GetSide() == pship->GetSide())
                    pcarrier = psl->data();
            }
            if (!g_bCashAsked) {
                g_bCashAsked = true;
                g_cashBefore = pship->GetCashAboard();
                g_positionCash = pship->GetPosition();
                AskServer("local test: create a carrier", seconds);
                return;
            }
            if (!pcarrier)
                return;
            // landing puts us in front of it at once
            const float moved = (pship->GetPosition() - g_positionCash).Length();
            g_positionCash = pship->GetPosition();
            if (g_secondsCash == 0.0f && moved > 50.0f && (pship->GetPosition() - pcarrier->GetPosition()).Length() < 2.0f * pcarrier->GetRadius() + 300.0f) {
                g_secondsCash = seconds;
                debugf("Local test: %s launched us again, %.0f away, after %.1f s\n", pcarrier->GetName(), moved, seconds);
            }
            if (g_secondsCash == 0.0f) {
                FlyTo(pcarrier, c_cidGoto, seconds);
                return;
            }
            Stop();
            if (seconds - g_secondsCash < 1.0f)
                return;
            LogCash(pship, "after landing on the carrier");
            if (pship->GetCashAboard() != g_cashBefore || g_cCashEvents[c_ceDocked] > 0)
                LocalTest::Fail("landing on a carrier changed the cash aboard");
            else
                CashStepDone("landed on a carrier");
        }
        else if (LocalTest::IsWaitingFor("docked with cash")) {
            IstationIGC* pbest = nullptr;
            for (StationLinkIGC* psl = pship->GetSide()->GetStations()->first(); psl; psl = psl->next()) {
                if (psl->data()->GetStationType()->HasCapability(c_sabmLand) && (!pbest || psl->data()->GetCluster() == pcluster))
                    pbest = psl->data();
            }
            g_cashBefore = pship->GetCashAboard();
            if (pbest)
                FlyTo(pbest, c_cidGoto, seconds);
        }
        else if (LocalTest::IsWaitingFor("cash aboard again")) {
            if (seconds - g_secondsLastStep < c_secondsBeforeMiner)
                return;
            if (CountCash(pship, true) >= 2)
                CashStepDone("cash aboard again");
            else
                CollectCash(pship, seconds);
        }
        else if (LocalTest::IsWaitingFor("picked up our own drop")) {
            if (g_cCashEvents[c_cePickedUp] > 0) {
                debugf("Local test: picked up $%d of what we dropped\n", g_amountCash);
                CashStepDone("picked up our own drop");
            }
            else if (ItreasureIGC* p = FindNearestCash(pship, &g_dropped))
                FlyTo(p, c_cidPickup, seconds);
            else if (seconds - g_secondsLastStep > 3.0f)
                LocalTest::Fail("our own drop is gone");
        }
        else if (LocalTest::IsWaitingFor("pod left our cash alone")) {
            if (g_secondsCash == 0.0f) {
                ItreasureIGC* p = FindNearestCash(pship, &g_dropped);
                if (!p) {
                    LocalTest::Fail("the pod didn't reach our cash in time");
                    return;
                }
                FlyTo(p, c_cidPickup, seconds);
                g_oidCash = p->GetObjectID();
                g_distanceCash = (p->GetPosition() - pship->GetPosition()).Length();
                if (g_distanceCash <= p->GetRadius() + pship->GetRadius())
                    g_secondsCash = seconds;
                return;
            }
            Stop();
            if (seconds - g_secondsCash < 1.5f)
                return;
            const bool bThere = FindCash(pcluster, g_oidCash) != nullptr;
            debugf("Local test: the pod flew through our own cash %d, %.1f from its middle, and it %s\n", g_oidCash, g_distanceCash, bThere ? "is still in space" : "is gone");
            if (!bThere || pship->GetCashAboard() != 0)
                LocalTest::Fail("a pod can't pick up cash");
            else
                CashStepDone("pod left our cash alone");
        }
        else if (LocalTest::IsWaitingFor("cash aboard to leave with")) {
            if (seconds - g_secondsLastStep < c_secondsBeforeMiner)
                return;
            if (pship->GetCashAboard() > 0) {
                LogCash(pship, "about to leave the game");
                CashStepDone("cash aboard to leave with");
            }
            else
                CollectCash(pship, seconds);
        }
        else if (LocalTest::IsWaitingFor("leaving game"))
            Stop();
    }

    void WatchMoney(Money money, Money& moneyBefore, bool bOurs, float seconds)
    {
        if (moneyBefore >= 0 && money > moneyBefore)
            g_rises.push_back({ seconds, bOurs, money - moneyBefore });
        moneyBefore = money;
    }

    // Docks with the cash aboard, which has to become the money of just one of us.
    void StepToBanked(const char* szStep, bool bOurs, IshipIGC* pship, PlayerInfo* pcommander, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep))
            return;
        if (g_cCashEvents[c_ceDocked] == 0) {
            IclusterIGC* pcluster = pship->GetCluster();
            if (!pcluster)
                return;
            IstationIGC* pbest = nullptr;
            for (StationLinkIGC* psl = pship->GetSide()->GetStations()->first(); psl; psl = psl->next()) {
                if (psl->data()->GetStationType()->HasCapability(c_sabmLand) && (!pbest || psl->data()->GetCluster() == pcluster))
                    pbest = psl->data();
            }
            g_cashBefore = pship->GetCashAboard();
            if (pbest)
                FlyTo(pbest, c_cidGoto, seconds);
            return;
        }
        if (g_secondsCash == 0.0f)
            g_secondsCash = seconds;
        if (seconds - g_secondsCash < 1.0f)     // all of it has to be in
            return;

        int cOurs = 0, cTheirs = 0;
        for (const Rise& rise : g_rises) {
            if (rise.seconds >= g_secondsCash - 1.0f && rise.amount == g_amountCash)
                ++(rise.bOurs ? cOurs : cTheirs);
        }
        debugf("Local test: docked with $%d and banked $%d. We got it %d times and have $%d, and the commander %s got it %d times and has $%d\n",
            g_cashBefore, g_amountCash, cOurs, trekClient.GetMoney(), pcommander->CharacterName(), cTheirs, pcommander->GetMoney());
        if (g_amountCash <= 0 || g_amountCash != g_cashBefore || pship->GetCashAboard() != 0)
            LocalTest::Fail("docking didn't bank all the cash");
        else if (cOurs != (bOurs ? 1 : 0) || cTheirs != (bOurs ? 0 : 1))
            LocalTest::Fail(bOurs ? "the cash didn't stay ours" : "the cash didn't go to the commander");
        else
            CashStepDone(szStep);
    }

    // Esc, G for Game and T for the setting, as a player would, then Esc twice to close that again.
    void StepToSetting(const char* szStep, bool bOn, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep) || GetWindow()->GetViewMode() != TrekWindow::vmCombat)
            return;
        if (seconds - g_secondsLastStep < 3.0f || seconds - g_secondsCash < 1.0f)   // the launch has to be over, and each menu drawn
            return;
        const WPARAM keys[] = { VK_ESCAPE, 'G', 'T', VK_ESCAPE, VK_ESCAPE };
        const int cKeys = sizeof(keys) / sizeof(keys[0]);
        if (g_cMenuKeys == 3)
            SavePicture(bOn ? "loot menu on.bmp" : "loot menu off.bmp");
        if (g_cMenuKeys < cKeys) {
            g_secondsCash = seconds;
            PressKey(keys[g_cMenuKeys++]);
            return;
        }
        g_cMenuKeys = 0;
        const bool bIsOn = GetConfiguration()->GetBoolValue("Game.ContributeLoot", true);
        debugf("Local test: the loot setting is %s\n", bIsOn ? "on" : "off");
        if (bIsOn != bOn)
            LocalTest::Fail("the menu didn't change the loot setting");
        else if (!GetWindow()->GetPopupContainer()->IsEmpty())
            LocalTest::Fail("the menu is still open");
        else
            CashStepDone(szStep);
    }

    void StepToCashAboard(const char* szStep, bool bOn, IshipIGC* pship, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep) || !pship->GetCluster() || GetWindow()->GetViewMode() != TrekWindow::vmCombat
            || seconds - g_secondsLastStep < c_secondsBeforeMiner)
            return;
        if (GetConfiguration()->GetBoolValue("Game.ContributeLoot", true) != bOn)
            LocalTest::Fail("the loot setting is wrong");
        else if (pship->GetCashAboard() > 0)
            CashStepDone(szStep);
        else
            CollectCash(pship, seconds);
    }

    // What the research screen does with our money. It has to leave us with that much less, and the commander out of it.
    void StepToInvested(const char* szStep, IshipIGC* pship, float seconds)
    {
        const Money c_moneyInvested = 100;
        if (!LocalTest::IsWaitingFor(szStep))
            return;
        if (!g_bCashAsked) {
            for (BucketLinkIGC* pbl = pship->GetSide()->GetBuckets()->first(); pbl; pbl = pbl->next()) {
                IbucketIGC* pbucket = pbl->data();
                if (pbucket->GetBucketType() != OT_development || pbucket->GetGroupID() < 0 || !pship->GetSide()->CanBuy(pbucket)
                    || pbucket->GetPrice() - pbucket->GetMoney() < c_moneyInvested)
                    continue;
                g_bCashAsked = true;
                g_secondsCash = seconds;
                g_cashBefore = trekClient.GetMoney();
                trekClient.AddMoneyToBucket(pbucket, c_moneyInvested);
                debugf("Local test: invested $%d of our $%d in %s\n", c_moneyInvested, g_cashBefore, pbucket->GetName());
                return;
            }
            LocalTest::Fail("there is nothing to invest in");
            return;
        }
        if (seconds - g_secondsCash < 1.5f)     // the server would have given it back by then
            return;
        debugf("Local test: after investing we have $%d\n", trekClient.GetMoney());
        if (trekClient.GetMoney() != g_cashBefore - c_moneyInvested)
            LocalTest::Fail("the server didn't take our investment");
        else
            CashStepDone(szStep);
    }

    // The copy that joined: docks with cash with the loot setting on and then off. Its commander waits in base.
    void TestLoot(IshipIGC* pship, float seconds)
    {
        PlayerInfo* pcommander = GetCommander();
        if (!pcommander) {
            LocalTest::Fail("we don't donate to a commander");
            return;
        }
        WatchMoney(trekClient.GetMoney(), g_moneyOurs, true, seconds);
        WatchMoney(pcommander->GetMoney(), g_moneyTheirs, false, seconds);

        StepToCashAboard("cash aboard with the setting on", true, pship, seconds);
        StepToBanked("commander got our cash", false, pship, pcommander, seconds);
        StepToFlying("flying with the setting on", pship, seconds);
        StepToSetting("setting switched off", false, seconds);
        StepToCashAboard("cash aboard with the setting off", false, pship, seconds);
        StepToBanked("kept our cash", true, pship, pcommander, seconds);
        StepToInvested("invested some of it", pship, seconds);
        StepToFlying("flying with the setting off", pship, seconds);
        StepToSetting("setting switched on again", true, seconds);
    }

    // The copy that created the game: waits until the server brings it to the other player, and takes what they throw out.
    void TestTakingCash(IshipIGC* pship, float seconds)
    {
        IclusterIGC* pcluster = pship->GetCluster();
        if (!pcluster)
            return;
        if (!LocalTest::IsWaitingFor("took the other team's cash")) {
            Stop();     // with the cash aboard until the match ends
            return;
        }
        if (g_cCashEvents[c_cePickedUp] > 0) {
            debugf("Local test: picked up $%d that the other team threw out\n", g_amountCash);
            CashStepDone("took the other team's cash");
            return;
        }
        bool bOther = false;
        for (ShipLinkIGC* psl = pcluster->GetShips()->first(); psl; psl = psl->next())
            bOther = bOther || (psl->data() != pship && psl->data()->GetPilotType() == c_ptPlayer);
        if (bOther && g_secondsCash == 0.0f)
            g_secondsCash = seconds;
        if (g_secondsCash != 0.0f && !g_bCashAsked && seconds - g_secondsCash >= 1.5f) {
            g_bCashAsked = true;
            RememberTreasures(pcluster);
            debugf("Local test: next to the other player after %.1f s\n", seconds);
        }
        ItreasureIGC* p = g_bCashAsked ? FindNearestCash(pship, nullptr, &g_before) : nullptr;
        if (p)
            FlyTo(p, c_cidPickup, seconds);
        else
            Stop();
    }

    const char* const c_szMyUpgrades = "local test: my upgrades";

    // Asks the server these things one at a time. Returns true once, a moment after the last one.
    bool HaveAskedAll(const std::vector<const char*>& commands, float seconds)
    {
        if (g_cAsked > 0 && seconds - g_secondsAsked < c_secondsBetweenAsking)
            return false;
        // what the server logs when asked that, as the game has it
        if (g_cAsked > 0 && strcmp(commands[g_cAsked - 1], c_szMyUpgrades) == 0)
            debugf("Local test: the game shows $%d of normal money and $%d of bonus cash\n", trekClient.GetMoney(), trekClient.GetBonusMoney());
        if (g_cAsked < (int)commands.size()) {
            g_secondsAsked = seconds;
            AskServer(commands[g_cAsked++], seconds);
            return false;
        }
        g_cAsked = 0;
        return true;
    }

    // Gets this much cash that a player dropped and docks with it. With the setting off it stays our own.
    void StepToLooted(const char* szStep, IshipIGC* pship, bool bContribute, const char* szPickUp, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep))
            return;

        if (pship->GetCluster() && !pship->GetStation()) {
            Stop();     // an idle ship flies on until it is out of bounds
            if (g_cAsked == 0) {
                if (seconds - g_secondsLastStep < c_secondsBeforePod)
                    return;
                trekClient.SendLootSetting(bContribute);
                AskServer(szPickUp, seconds);
            }
            else if (seconds - g_secondsAsked >= 3.0f)
                AskServer("local test: dock", seconds);     // again if it was too soon after the launch
            else
                return;
            g_secondsAsked = seconds;
            ++g_cAsked;
        }
        else if (g_cAsked > 1 && CanLaunch(pship))
            LocalTest::Step(szStep);
    }

    void StepToLaunched(const char* szStep, IshipIGC* pship, float seconds)
    {
        if (!LocalTest::IsWaitingFor(szStep))
            return;

        if (pship->GetCluster() && !pship->GetStation())
            LocalTest::Step(szStep);
        else if (g_cAsked == 0 && seconds - g_secondsLastStep >= c_secondsInBase && CanLaunch(pship)) {
            ++g_cAsked;
            debugf("Local test: pressing Launch after %.1f s\n", seconds);
            LaunchFromHangar();
        }
    }

    // Each step asks for something. What the server has to answer is in tools/upgrade-test.ps1, in the same order.
    void TestUpgrades(IshipIGC* pship, ScreenID screen, float seconds)
    {
        const float secondsWaited = seconds - g_secondsLastStep;

        if (screen == ScreenIDGameOverScreen) {
            LocalTest::Step("match over");
            if (LocalTest::IsWaitingFor("asked after the match") && HaveAskedAll({ c_szMyUpgrades }, seconds))
                LocalTest::Step("asked after the match");
            return;
        }
        if (screen != ScreenIDCombat || !pship)
            return;

        const bool bInBase = CanLaunch(pship);
        const bool bInSpace = !pship->GetStation() && pship->GetCluster() && pship->GetBaseHullType();
        const bool bPod = bInSpace && pship->GetBaseHullType()->HasCapability(c_habmLifepod);

        StepToLooted("docked with loot for the team", pship, true, "local test: pick up $300 that a player dropped", seconds);
        StepToLaunched("flying to keep loot", pship, seconds);
        StepToLooted("docked with loot to keep", pship, false, "local test: pick up $400 that a player dropped", seconds);
        StepToLaunched("flying with upgrades", pship, seconds);

        if (LocalTest::IsWaitingFor("refused without loot")) {
            if (bInBase && HaveAskedAll({
                c_szMyUpgrades,
                "local test: buy upgrade Cash magnet" }, seconds))      // normal money doesn't count
                LocalTest::Step("refused without loot");
        }
        else if (LocalTest::IsWaitingFor("asked after that")) {
            if (HaveAskedAll({ c_szMyUpgrades }, seconds))
                LocalTest::Step("asked after that");
        }
        else if (LocalTest::IsWaitingFor("upgrades bought")) {
            if (bInBase && HaveAskedAll({
                c_szMyUpgrades,
                "local test: buy upgrade Test B",           // needs Test A
                "local test: buy upgrade Cash magnet",      // with both kinds of money
                "local test: buy upgrade Cash magnet",      // has it
                "local test: buy upgrade Test A",
                "local test: buy upgrade Warp drive",       // doesn't exist
                "local test: buy upgrade Test B",
                "local test: buy upgrade Test C",           // would be the fourth
                c_szMyUpgrades }, seconds))
                LocalTest::Step("upgrades bought");
        }
        else if (LocalTest::IsWaitingFor("podded with upgrades")) {
            if (!g_bKillAsked) {
                if (bInSpace && !bPod && secondsWaited >= c_secondsBeforePod && GetWindow()->GetViewMode() == TrekWindow::vmCombat
                    && HaveAskedAll({ "local test: buy upgrade Test C" }, seconds))     // not in space
                    AskToBeKilled(seconds);
            }
            else if (bPod && HaveAskedAll({ c_szMyUpgrades }, seconds)) {
                g_bKillAsked = false;
                LocalTest::Step("podded with upgrades");
            }
        }
        else if (LocalTest::IsWaitingFor("killed in the pod")) {
            if (!g_bKillAsked) {
                if (bPod && secondsWaited >= c_secondsBeforePod)    // for a picture
                    AskToBeKilled(seconds);
            }
            else if (pship->GetStation() && HaveAskedAll({ c_szMyUpgrades }, seconds)) {
                g_bKillAsked = false;
                LocalTest::Step("killed in the pod");
            }
        }
        else if (LocalTest::IsWaitingFor("upgrades bought again")) {
            if (bInBase && secondsWaited >= c_secondsInBase && HaveAskedAll({
                "local test: buy upgrade Test B",           // Test A is gone
                "local test: have $40 and $500 in bonus cash",  // less normal money than the loot we kept
                "local test: buy upgrade Cash magnet",
                c_szMyUpgrades }, seconds))
                LocalTest::Step("upgrades bought again");
        }
        else if (LocalTest::IsWaitingFor("restarted")) {
            if (g_cAsked == 0 && secondsWaited >= c_secondsInBase) {
                ++g_cAsked;
                AskServer("local test: restart the match", seconds);
            }
        }
        else if (LocalTest::IsWaitingFor("asked in the new match")) {
            if (HaveAskedAll({ c_szMyUpgrades }, seconds))
                LocalTest::Step("asked in the new match");
        }
        else if (LocalTest::IsWaitingFor("back in base again")) {
            if (bInBase) {
                g_bKillAsked = false;
                LocalTest::Step("back in base again");
            }
            else if (bInSpace && secondsWaited >= c_secondsBeforePod && g_bKillAsked == bPod) {  // the ship, and then the pod
                AskToBeKilled(seconds);
                g_bKillAsked = !bPod;
            }
        }
        else if (LocalTest::IsWaitingFor("upgrades bought in the new match")) {
            if (bInBase && HaveAskedAll({
                "local test: have $1000 and $170 in bonus cash",
                "local test: buy upgrade Test A",
                c_szMyUpgrades }, seconds))
                LocalTest::Step("upgrades bought in the new match");
        }
        else if (LocalTest::IsWaitingFor("match over")) {
            if (g_cAsked == 0 && secondsWaited >= c_secondsInBase) {
                ++g_cAsked;
                AskServer("local test: end the match", seconds);
            }
        }
    }

    ItreasureIGC* FindNewCash(IshipIGC* pship, float distanceMin, float distanceMax)
    {
        for (TreasureLinkIGC* ptl = pship->GetCluster()->GetTreasures()->first(); ptl; ptl = ptl->next()) {
            ItreasureIGC* p = ptl->data();
            const float distance = (p->GetPosition() - pship->GetPosition()).Length();
            if (p->GetTreasureCode() == c_tcCash && !WasThereBefore(p->GetObjectID()) && distance >= distanceMin && distance < distanceMax)
                return p;
        }
        return nullptr;
    }

    // Watches new cash near us for a while once it lies still. Returns true when it hasn't moved. The test fails if it has.
    bool HasStayed(IshipIGC* pship, const char* szWhat, float seconds)
    {
        const float secondsSettle = 4.0f, secondsWatch = 8.0f;

        if (g_iMagnetPhase == 1) {
            if (seconds - g_secondsMagnet < secondsSettle)
                return false;
            ItreasureIGC* p = FindNewCash(pship, 0.0f, 290.0f);     // within the magnet's range (pilotupgrades.cpp)
            if (!p)
                return false;
            g_oidWatched = p->GetObjectID();
            g_posWatched = p->GetPosition();
            g_secondsMagnet = seconds;
            ++g_iMagnetPhase;
            return false;
        }
        if (seconds - g_secondsMagnet < secondsWatch)
            return false;
        ItreasureIGC* p = FindCash(pship->GetCluster(), g_oidWatched);
        if (!p) {
            LocalTest::Fail(ZString(szWhat) + " is gone");
            return false;
        }
        const float moved = (p->GetPosition() - g_posWatched).Length();
        debugf("Local test: %s moved %.1f in %.0f s, %.0f away from us, treasure=%d\n", szWhat, moved, seconds - g_secondsMagnet,
            (p->GetPosition() - pship->GetPosition()).Length(), g_oidWatched);
        if (moved > 1.0f) {
            LocalTest::Fail(ZString(szWhat) + " moved");
            return false;
        }
        return true;
    }

    // See -localtestmagnet in localtest.h
    void TestMagnet(IshipIGC* pship, ScreenID screen, float seconds)
    {
        if (screen != ScreenIDCombat || !pship)
            return;

        const bool bInSpace = !pship->GetStation() && pship->GetCluster() && pship->GetBaseHullType();
        if (bInSpace)
            Stop();     // an idle ship flies on until it is out of bounds
        // the launch has to be over, and the ship has to lie still
        const bool bReady = bInSpace && seconds - g_secondsLastStep >= c_secondsBeforePod && pship->GetVelocity().Length() < 0.5f
            && GetWindow()->GetViewMode() == TrekWindow::vmCombat;

        StepToLaunched("flying with the magnet", pship, seconds);

        if (LocalTest::IsWaitingFor("cash stayed without the magnet")) {
            if (g_iMagnetPhase == 0) {
                if (!bReady)
                    return;
                RememberTreasures(pship->GetCluster());
                AskServer("local test: drop $250 of cash 200 ahead", seconds);
                g_secondsMagnet = seconds;
                ++g_iMagnetPhase;
            }
            else if (bInSpace && HasStayed(pship, "cash without the magnet", seconds))
                LocalTest::Step("cash stayed without the magnet");
        }
        else if (LocalTest::IsWaitingFor("docked to buy the magnet")) {
            if (g_iMagnetPhase == 0) {
                if (HaveAskedAll({ "local test: pick up all cash", "local test: dock" }, seconds))  // none may be left for later
                    ++g_iMagnetPhase;
            }
            else if (CanLaunch(pship))
                LocalTest::Step("docked to buy the magnet");
        }
        else if (LocalTest::IsWaitingFor("magnet bought")) {
            if (CanLaunch(pship) && HaveAskedAll({
                "local test: have $1000 and $500 in bonus cash",
                "local test: buy upgrade Cash magnet",
                c_szMyUpgrades }, seconds))
                LocalTest::Step("magnet bought");
        }
        else if (LocalTest::IsWaitingFor("cash came with the magnet")) {
            if (!bInSpace)
                return;
            IclusterIGC* pcluster = pship->GetCluster();
            if (g_iMagnetPhase == 0) {
                if (!bReady)
                    return;
                RememberTreasures(pcluster);
                AskServer("local test: drop $350 of cash 500 ahead", seconds);
                AskServer("local test: drop $250 of cash 200 ahead", seconds);
                g_posShip = pship->GetPosition();
                ++g_iMagnetPhase;
            }
            else if (g_iMagnetPhase == 1) {
                ItreasureIGC* pnear = FindNewCash(pship, 0.0f, 290.0f);
                ItreasureIGC* pfar = FindNewCash(pship, 310.0f, 1000.0f);
                if (!pnear || !pfar)
                    return;
                g_oidWatched = pnear->GetObjectID();
                g_posWatched = g_posWatchedNow = pnear->GetPosition();
                g_oidFar = pfar->GetObjectID();
                g_posFar = pfar->GetPosition();
                g_secondsMagnet = g_secondsAsked = seconds;
                debugf("Local test: cash with the magnet is %.0f away, treasure=%d, and more is %.0f away, treasure=%d\n",
                    (g_posWatched - pship->GetPosition()).Length(), g_oidWatched, (g_posFar - pship->GetPosition()).Length(), g_oidFar);
                ++g_iMagnetPhase;
            }
            else if (g_iMagnetPhase == 2) {
                if (ItreasureIGC* p = FindCash(pcluster, g_oidWatched)) {
                    g_posWatchedNow = p->GetPosition();
                    if (seconds - g_secondsAsked >= 1.0f) {
                        g_secondsAsked = seconds;
                        debugf("Local test: after %.0f s that cash is %.0f away\n", seconds - g_secondsMagnet,
                            (g_posWatchedNow - pship->GetPosition()).Length());
                    }
                    return;
                }
                if (pship->GetCashAboard() == 0) {
                    if (seconds - g_secondsAsked > 5.0f)
                        LocalTest::Fail("the cash is gone but not aboard");
                    return;
                }
                const float moved = (g_posWatchedNow - g_posWatched).Length();
                const float movedShip = (pship->GetPosition() - g_posShip).Length();
                debugf("Local test: cash with the magnet moved %.1f in %.0f s, and $%d is aboard. We moved %.1f, treasure=%d\n",
                    moved, seconds - g_secondsMagnet, (int)pship->GetCashAboard(), movedShip, g_oidWatched);
                if (moved < 100.0f || movedShip > 5.0f || pship->GetCashAboard() != 250) {
                    LocalTest::Fail("the cash didn't come to us by itself");
                    return;
                }
                g_secondsMagnet = seconds;
                ++g_iMagnetPhase;
            }
            else if (seconds - g_secondsMagnet >= 3.0f) {
                ItreasureIGC* p = FindCash(pcluster, g_oidFar);
                const float moved = p ? (p->GetPosition() - g_posFar).Length() : -1.0f;
                debugf("Local test: cash out of the magnet's range moved %.1f, treasure=%d\n", moved, g_oidFar);
                if (!p || moved > 1.0f)
                    LocalTest::Fail("the cash out of range didn't stay");
                else
                    LocalTest::Step("cash came with the magnet");
            }
        }
        else if (LocalTest::IsWaitingFor("thrown out cash stayed")) {
            if (!bInSpace)
                return;
            if (g_iMagnetPhase == 0) {
                RememberTreasures(pship->GetCluster());
                for (int i = 0; i < c_cCashSlots; ++i) {
                    if (pship->GetCash(i) > 0)
                        trekClient.DropCash(i);
                }
                g_secondsMagnet = seconds;
                ++g_iMagnetPhase;
            }
            else if (HasStayed(pship, "cash we threw out", seconds)) {
                if (pship->GetCashAboard() != 0)
                    LocalTest::Fail("we still have cash");
                else
                    LocalTest::Step("thrown out cash stayed");
            }
        }
        else if (LocalTest::IsWaitingFor("cash stayed with the hold full")) {
            if (!bInSpace)
                return;
            if (g_iMagnetPhase == 0) {
                if (seconds - g_secondsAsked < c_secondsBetweenAsking)
                    return;
                g_secondsAsked = seconds;
                if (pship->FindCashSlot() != NA) {
                    AskServer("local test: pick up $10 that a player dropped", seconds);
                    return;
                }
                LogCash(pship, "with the hold full");
                RememberTreasures(pship->GetCluster());
                AskServer("local test: drop $250 of cash 200 ahead", seconds);
                g_secondsMagnet = seconds;
                ++g_iMagnetPhase;
            }
            else if (HasStayed(pship, "cash with the hold full", seconds))
                LocalTest::Step("cash stayed with the hold full");
        }
    }

    // Who is on which team, and what the game is doing, for -localtestmatchend.
    void LogTeams(const char* szWhen)
    {
        MissionInfo* pmission = trekClient.MyMission();
        debugf("Local test: %s: screen %d, stage %d (0 is not started), waiting room %s, in progress %s\n", szWhen, (int)GetWindow()->screen(),
            (int)pmission->GetStage(), pmission->IsWaitingRoom() ? "yes" : "no", pmission->InProgress() ? "yes" : "no");
        for (PlayerLink* ppl = trekClient.GetPlayerList()->first(); ppl; ppl = ppl->next()) {
            PlayerInfo& player = ppl->data();
            if (player.IsHuman())
                debugf("Local test: %s: %s%s is on %s (side %d)%s%s%s\n", szWhen, player.CharacterName(), player.ShipID() == trekClient.GetShipID() ? " (us)" : "",
                    pmission->SideName(player.SideID()), player.SideID(), player.IsTeamLeader() ? ", leading it" : "",
                    player.IsMissionOwner() ? ", owns the game" : "", player.IsReady() ? "" : ", away");
        }
    }

    int CountOnSide(SideID sideID)
    {
        int cPlayers = 0;
        for (PlayerLink* ppl = trekClient.GetPlayerList()->first(); ppl; ppl = ppl->next())
            cPlayers += ppl->data().IsHuman() && ppl->data().SideID() == sideID ? 1 : 0;
        return cPlayers;
    }

    // A new waiting room in the same game: it has the rules of one, and the game its name and password. Returns false, and the test has failed, if not.
    bool CheckNextWaitingRoom()
    {
        MissionInfo* pmission = trekClient.MyMission();
        if (!CheckTechnology(true) || !CheckRules(true))
            return false;
        const GameSetup* psetup = pmission->GetSetup();
        const MissionParams& mp = psetup ? psetup->misparms : pmission->GetMissionParams();
        debugf("Local test: in the next waiting room the game is named \"%s\", with %s password\n", mp.strGameName,
            mp.strGamePassword[0] == '\0' ? "no" : strcmp(mp.strGamePassword, LocalTest::c_szSetupPassword) == 0 ? "the same" : "another");
        if (!psetup || (g_bPassword && (strcmp(mp.strGameName, LocalTest::c_szSetupGameName) != 0 || strcmp(mp.strGamePassword, LocalTest::c_szSetupPassword) != 0))) {
            LocalTest::Fail("the next waiting room lost the game's setup");
            return false;
        }
        if (g_bGameStart) {
            debugf("Local test: the match after the next waiting room will have map type %d and %d teams\n", mp.mmMapType, mp.nTeams);
            if (mp.mmMapType != LocalTest::c_mmSetup || mp.nTeams != 4) {
                LocalTest::Fail("the next waiting room lost the settings chosen for the match");
                return false;
            }
        }
        return true;
    }

    // The match ends with both players in it. They go from the results to a new waiting room.
    void TestMatchEnd(ScreenID screen, float seconds)
    {
        const char* szFile = g_mode == LocalTest::modeJoin ? "joiner" : "creator";
        if (LocalTest::IsWaitingFor("match over")) {
            if (screen == ScreenIDGameOverScreen) {
                LocalTest::Step("match over");
                LogTeams("on the results screen");
            }
            // both are flying and have had time to see it
            else if (g_mode == LocalTest::modeStay && g_cAsked == 0 && seconds - g_secondsLastStep >= 12.0f) {
                ++g_cAsked;
                AskServer("local test: end the match", seconds);
            }
        }
        else if (screen == ScreenIDGameOverScreen)
            LocalTest::PictureStep("results pictured", "after-match-results-" + ZString(szFile), 4.0f);
        else if (screen == ScreenIDTeamScreen && (LocalTest::IsWaitingFor("in the next waiting room") || LocalTest::IsWaitingFor("both in the next waiting room")))
            LocalTest::Fail("the team screen opened, but a new waiting room should come after the match");
        else if (LocalTest::IsWaitingFor("in the next waiting room")) {
            IshipIGC* pship = trekClient.GetShip();
            if (screen == ScreenIDCombat && trekClient.IsInGame() && trekClient.MyMission()->IsWaitingRoom() && trekClient.GetSideID() == 0
                && pship && HaveLaunched(pship, seconds) && CheckNextWaitingRoom())
                LocalTest::Step("in the next waiting room");
        }
        else if (LocalTest::IsWaitingFor("both in the next waiting room")) {
            if (screen == ScreenIDCombat && trekClient.MyMission()->IsWaitingRoom() && CountOnSide(0) == 2) {
                LocalTest::Step("both in the next waiting room");
                LogTeams("in the next waiting room");
            }
        }
        else if (screen == ScreenIDCombat)
            LocalTest::PictureStep("next waiting room pictured", "next-waiting-room-" + ZString(szFile), 4.0f);
    }

    // -localtestpassword: the owner gives the game another name and password in its waiting room. The settings screen types them.
    void TestPassword(float seconds)
    {
        if (LocalTest::IsWaitingFor("setup opened for the name")) {
            if (g_cAsked == 0) {
                if (GetWindow()->GetViewMode() != TrekWindow::vmCombat || LocalTest::SecondsInStep() < c_secondsMenuOpen)
                    return;
                const MissionParams& mp = trekClient.MyMission()->GetMissionParams();
                debugf("Local test: the new game is named \"%s\", with %s password\n", mp.strGameName, mp.strGamePassword[0] == '\0' ? "no"
                    : strcmp(mp.strGamePassword, LocalTest::c_szCreatedPassword) == 0 ? "the chosen" : "another");
                if (strcmp(mp.strGameName, LocalTest::c_szCreatedGameName) != 0 || strcmp(mp.strGamePassword, LocalTest::c_szCreatedPassword) != 0) {
                    LocalTest::Fail("the new game doesn't have the name and password it was created with");
                    return;
                }
                ++g_cAsked;
                debugf("Local test: opening Game setup after %.1f s\n", seconds);
                GetWindow()->OpenGameSetup();
            }
            else if (g_cAsked == 1) {
                if (GetWindow()->GetGameSetupScreen() == ScreenIDTeamScreen) {
                    ++g_cAsked;
                    GetWindow()->ShowGameSetup(ScreenIDCreateMission);
                }
            }
            else if (GetWindow()->GetGameSetupScreen() == ScreenIDCreateMission)
                LocalTest::Step("setup opened for the name");
        }
        else if (LocalTest::IsWaitingFor("name and password changed")) {
            const GameSetup* psetup = trekClient.MyMission()->GetSetup();
            if (!psetup || strcmp(psetup->misparms.strGameName, LocalTest::c_szSetupGameName) != 0
                || strcmp(psetup->misparms.strGamePassword, LocalTest::c_szSetupPassword) != 0)
                return;
            if (GetWindow()->GetGameSetupScreen() == ScreenIDCombat)
                LocalTest::Step("name and password changed");
            else if (GetWindow()->GetGameSetupScreen() == ScreenIDTeamScreen)
                GetWindow()->CloseGameSetup();
        }
    }

    void LogSetupTeam(const char* szWhen, SideID sideID, const char* szName, CivID civID, bool bOpen, int allies)
    {
        IcivilizationIGC* pciv = trekClient.GetCore()->GetCivilization(civID);
        debugf("Local test: %s side %d is \"%s\", %s, %s, alliance %d\n", szWhen, sideID, szName, pciv ? pciv->GetName() : "no faction",
            bOpen ? "open" : "closed", allies);
    }

    // What the server says the match will be.
    void LogSetup(const char* szWhen)
    {
        debugf("Local test: %s the match will have map type %d, %d teams, friendly fire %s, locked lobby %s, locked teams %s\n", szWhen, g_setup.misparms.mmMapType,
            g_setup.misparms.nTeams, g_setup.misparms.bAllowFriendlyFire ? "on" : "off", g_setup.misparms.bLockLobby ? "yes" : "no", g_setup.misparms.bLockSides ? "yes" : "no");
        for (SideID sideID = 0; sideID < g_setup.misparms.nTeams; ++sideID)
            LogSetupTeam(szWhen, sideID, g_setup.rgszName[sideID], g_setup.misparms.rgCivID[sideID], g_setup.rgfActive[sideID] != 0, g_setup.rgfAllies[sideID]);
    }

    bool IsSetupAsWanted()
    {
        return g_bSetupKnown && g_setup.misparms.mmMapType == LocalTest::c_mmSetup && g_setup.misparms.nTeams == 4 && g_setup.misparms.bAllowFriendlyFire
            && !g_setup.misparms.bWaitingRoom && strcmp(g_setup.rgszName[0], LocalTest::c_szSetupTeam) == 0 && g_setup.rgfActive[0] && g_setup.rgfActive[1]
            && g_setup.rgfActive[2] && !g_setup.rgfActive[3] && g_setup.rgfAllies[0] == NA && g_setup.rgfAllies[1] != NA
            && g_setup.rgfAllies[1] == g_setup.rgfAllies[2] && (g_civWanted == NA || g_setup.misparms.rgCivID[0] == g_civWanted);
    }

    // The game setup screens don't let the owner do this, so it is sent as they would. The server has to refuse, as everyone is on that team.
    void SendTeam1Off()
    {
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmSideInactive, CS, SIDE_INACTIVE)
        END_PFM_CREATE
        pfmSideInactive->sideID = 0;
        pfmSideInactive->bActive = false;
        pfmSideInactive->bChangeAET = false;
    }

    // The waiting room plays on as it was. Fails the test if it doesn't.
    bool IsWaitingRoomUnchanged()
    {
        const MissionParams& mp = *trekClient.m_pCoreIGC->GetMissionParams();
        const bool bSame = trekClient.MyMission()->IsWaitingRoom() && mp.bWaitingRoom && mp.mmMapType == g_mpWaiting.mmMapType && mp.nTeams == g_mpWaiting.nTeams
            && mp.bAllowFriendlyFire == g_mpWaiting.bAllowFriendlyFire && trekClient.GetCore()->GetSides()->n() == g_mpWaiting.nTeams
            && trekClient.GetSide()->GetCivilization()->GetObjectID() == g_civWaiting && strcmp(trekClient.MyMission()->SideName(0), LocalTest::c_szSetupTeam) != 0;
        debugf("Local test: the waiting room itself has map type %d, %d teams and is flown by %s as %s\n", mp.mmMapType, mp.nTeams,
            trekClient.MyMission()->SideName(0), trekClient.GetSide()->GetCivilization()->GetName());
        if (!bSame)
            LocalTest::Fail("setting up the match changed the waiting room");
        return bSame;
    }

    void TestSetup(float seconds)
    {
        MissionInfo* pmission = trekClient.MyMission();
        if (const GameSetup* psetup = pmission->GetSetup()) {
            g_setup = *psetup;
            g_bSetupKnown = true;
        }
        if (LocalTest::IsWaitingFor("setup opened")) {
            // from the main menu while flying, once the launch is over, as Esc doesn't open the menu during it
            if (g_cAsked == 0) {
                if (GetWindow()->GetViewMode() != TrekWindow::vmCombat || LocalTest::SecondsInStep() < c_secondsMenuOpen)
                    return;
                if (!g_bSetupKnown) {
                    LocalTest::Fail("the server didn't say what the match will be");
                    return;
                }
                ++g_cAsked;
                if (g_mode == LocalTest::modeStay) {
                    g_mpWaiting = pmission->GetMissionParams();
                    g_civWaiting = trekClient.GetSide()->GetCivilization()->GetObjectID();
                    g_civWanted = LocalTest::GetOtherCiv();
                    LogSetup("before the changes");
                    SendTeam1Off();
                }
                g_secondsAsked = seconds;
                debugf("Local test: pressing Esc for the game setup after %.1f s\n", seconds);
                PressKey(VK_ESCAPE);
            }
            else if (g_cAsked == 1) {
                if (seconds - g_secondsAsked < c_secondsMenuOpen)
                    return;
                ++g_cAsked;
                SavePicture(g_mode == LocalTest::modeStay ? "setup main-menu.bmp" : "setup main-menu-not-owner.bmp");
                debugf("Local test: pressing E for Game setup after %.1f s\n", seconds);
                PressKey('E');
            }
            else if (GetWindow()->GetGameSetupScreen() == ScreenIDTeamScreen)
                LocalTest::Step("setup opened");
        }
        else if (LocalTest::IsWaitingFor("setup settings accepted")) {
            if (g_setup.misparms.mmMapType == LocalTest::c_mmSetup && g_setup.misparms.nTeams == 4 && g_setup.misparms.bAllowFriendlyFire
                && GetWindow()->GetGameSetupScreen() == ScreenIDTeamScreen)
                LocalTest::Step("setup settings accepted");     // and that took the screen back to the teams
        }
        else if (LocalTest::IsWaitingFor("setup team 4 off")) {
            if (g_setup.misparms.nTeams == 4 && !g_setup.rgfActive[3])
                LocalTest::Step("setup team 4 off");
        }
        else if (LocalTest::IsWaitingFor("match set up")) {
            if (IsSetupAsWanted()) {
                LogSetup("after the changes");
                if (IsWaitingRoomUnchanged())
                    LocalTest::Step("match set up");
            }
        }
        else if (LocalTest::IsWaitingFor("setup closed") || LocalTest::IsWaitingFor("setup closed again")) {
            if (GetWindow()->GetGameSetupScreen() == ScreenIDCombat && GetWindow()->screen() == ScreenIDCombat) {
                debugf("Local test: the game setup is closed, and we are %s in the waiting room\n",
                    trekClient.GetShip()->GetStation() ? "in base" : "flying");
                if (!pmission->IsWaitingRoom() || !trekClient.IsInGame())
                    LocalTest::Fail("closing the game setup didn't lead back to the waiting room");
                else
                    LocalTest::Step(LocalTest::IsWaitingFor("setup closed") ? "setup closed" : "setup closed again");
            }
        }
        else if (LocalTest::IsWaitingFor("teams locked")) {
            // once the other player has looked at the game setup and is away. The team screen presses the buttons.
            if (g_cAsked == 0) {
                if (AreOthersAway()) {
                    ++g_cAsked;
                    GetWindow()->OpenGameSetup();
                }
            }
            else if (IsSetupAsWanted() && g_setup.misparms.bLockLobby && g_setup.misparms.bLockSides && pmission->GetLockLobby() && pmission->GetLockSides()) {
                LogSetup("after locking");
                LocalTest::Step("teams locked");
            }
        }
        else if (LocalTest::IsWaitingFor("match details pictured")) {
            if (!g_bDetailsOpen && LocalTest::SecondsInStep() >= 1.0f) {
                g_bDetailsOpen = true;
                GetWindow()->GetPopupContainer()->OpenPopup(CreateMissionParametersPopup(GetModeler()));  // as TrekWindow::OnGameState
            }
            else if (g_bDetailsOpen && LocalTest::PictureStep("match details pictured", "match-details", 3.0f))
                GetWindow()->GetPopupContainer()->ClosePopup(nullptr);
        }
    }

    // The real match has everything that was chosen in the waiting room. Returns false, and the test has failed, if it hasn't.
    bool CheckMatchSetup()
    {
        MissionInfo* pmission = trekClient.MyMission();
        const MissionParams& mp = *trekClient.m_pCoreIGC->GetMissionParams();
        debugf("Local test: the real match has map type %d, %d teams, friendly fire %s, locked lobby %s, locked teams %s\n", mp.mmMapType, mp.nTeams,
            mp.bAllowFriendlyFire ? "on" : "off", pmission->GetLockLobby() ? "yes" : "no", pmission->GetLockSides() ? "yes" : "no");
        const bool bLocks = !g_bGameStart;  // -localtestsetup locks the lobby and the teams before the start
        bool bRight = IsSetupAsWanted() && g_setup.misparms.bLockLobby == bLocks && g_setup.misparms.bLockSides == bLocks && mp.mmMapType == g_setup.misparms.mmMapType
            && mp.nTeams == g_setup.misparms.nTeams && pmission->NumSides() == mp.nTeams && mp.bAllowFriendlyFire && pmission->GetLockLobby() == bLocks
            && pmission->GetLockSides() == bLocks;
        for (SideLinkIGC* psl = trekClient.GetCore()->GetSides()->first(); psl; psl = psl->next()) {
            IsideIGC* pside = psl->data();
            const SideID sideID = pside->GetObjectID();
            if (sideID < 0)
                continue;
            LogSetupTeam("in the real match", sideID, pside->GetName(), pside->GetCivilization()->GetObjectID(), pmission->SideActive(sideID) != 0, pside->GetAllies());
            if (pside->GetCivilization()->GetObjectID() != g_setup.misparms.rgCivID[sideID] || strcmp(pside->GetName(), g_setup.rgszName[sideID]) != 0
                || strcmp(pmission->SideName(sideID), g_setup.rgszName[sideID]) != 0 || (pmission->SideActive(sideID) != 0) != (sideID < 2) || pside->GetAllies() != NA)
                bRight = false;
        }
        if (!bRight)
            LocalTest::Fail("the real match isn't what was chosen in the waiting room");
        return bRight;
    }

    PlayerInfo* GetOtherPlayer()
    {
        for (PlayerLink* ppl = trekClient.GetPlayerList()->first(); ppl; ppl = ppl->next()) {
            if (ppl->data().IsHuman() && ppl->data().ShipID() != trekClient.GetShipID())
                return &ppl->data();
        }
        return nullptr;
    }

    // Once for each step, when it has waited that long.
    bool ActOnce(float secondsWait)
    {
        if (g_cAsked != 0 || LocalTest::SecondsInStep() < secondsWait)
            return false;
        ++g_cAsked;
        return true;
    }

    // Takes the step once this is so, and logs it.
    void StepWhen(const char* szStep, bool bDone)
    {
        if (!bDone)
            return;
        LogTeams(szStep);
        LocalTest::Step(szStep);
    }

    // Takes the step if this is so after a while, when the server has had time to say so, and otherwise the test has failed.
    void StepIf(const char* szStep, bool bRight, const char* szWrong)
    {
        if (LocalTest::SecondsInStep() < 2.0f)
            return;
        LogTeams(szStep);
        if (bRight)
            LocalTest::Step(szStep);
        else
            LocalTest::Fail(szWrong);
    }

    // The first copy is the creator (us in modeStay), and the second the other player.
    void TestCommand(float seconds)
    {
        MissionInfo* pmission = trekClient.MyMission();
        PlayerInfo* pus = trekClient.MyPlayerInfo();
        PlayerInfo* pother = GetOtherPlayer();
        if (LocalTest::IsWaitingFor("other player left") || LocalTest::IsWaitingFor("leaving game") || !pother)
            return;

        const GameSetup* psetup = pmission->GetSetup();
        const bool bWeOwn = pus->IsMissionOwner() && !pother->IsMissionOwner();
        const bool bTheyOwn = !pus->IsMissionOwner() && pother->IsMissionOwner();
        const bool bWeLead = pus->IsTeamLeader() && !pother->IsTeamLeader();
        const bool bTheyLead = !pus->IsTeamLeader() && pother->IsTeamLeader();

        // both copies
        if (LocalTest::IsWaitingFor("commands in the match")) {
            PlayerInfo* pcreator = g_mode == LocalTest::modeStay ? pus : pother;
            PlayerInfo* pvolunteer = g_mode == LocalTest::modeStay ? pother : pus;
            IsideIGC* pside2 = trekClient.GetCore()->GetSide(1);
            IcivilizationIGC* pciv = trekClient.GetCore()->GetCivilization(g_civTeam2);
            if (LocalTest::SecondsInStep() >= 2.0f) {
                debugf("Local test: Team 2 is \"%s\" and plays %s, and %s was chosen\n", pside2->GetName(), pside2->GetCivilization()->GetName(),
                    pciv ? pciv->GetName() : "nothing");
                debugf("Local test: the creator %s the game and %s Team 1, and the volunteer %s Team 2\n", pcreator->IsMissionOwner() ? "owns" : "doesn't own",
                    pcreator->IsTeamLeader() && pcreator->SideID() == 0 ? "commands" : "doesn't command",
                    pvolunteer->IsTeamLeader() && pvolunteer->SideID() == 1 ? "commands" : "doesn't command");
            }
            StepIf("commands in the match", !pmission->IsWaitingRoom() && pcreator->IsMissionOwner() && !pvolunteer->IsMissionOwner()
                && pcreator->IsTeamLeader() && pcreator->SideID() == 0 && pvolunteer->IsTeamLeader() && pvolunteer->SideID() == 1
                && pside2->GetCivilization()->GetObjectID() == g_civTeam2 && strcmp(pside2->GetName(), LocalTest::c_szCommandTeam) == 0,
                "the match has the wrong owner, commanders or Team 2");
        }

        // the creator
        else if (LocalTest::IsWaitingFor("other player on a team"))
            StepWhen("other player on a team", pus->SideID() == SIDE_TEAMLOBBY && pother->SideID() == 0 && bWeOwn && bTheyLead);
        else if (LocalTest::IsWaitingFor("owns without leading")) {
            Stop();     // a ship left alone would fly out of bounds
            StepIf("owns without leading", bWeOwn && bTheyLead && pus->SideID() == 0 && pother->SideID() == 0 && GetWindow()->CanStartMatch(),
                "the creator doesn't own the game, or leads a team they joined second");
        }
        else if (LocalTest::IsWaitingFor("automatic start put off")) {
            if (psetup && ActOnce(0.0f)) {
                BEGIN_PFM_CREATE_ALLOC(trekClient.m_fm, pfmMissionParams, CS, MISSIONPARAMS)
                END_PFM_CREATE
                pfmMissionParams->missionparams = psetup->misparms;
                pfmMissionParams->missionparams.nMinPlayersPerTeam = 2;
                trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                trekClient.m_fm.QueueExistingMsg((FEDMESSAGE *)pfmMissionParams);
                PFM_DEALLOC(pfmMissionParams);
            }
            StepWhen("automatic start put off", psetup && psetup->misparms.nMinPlayersPerTeam == 2 && pmission->GetAutoStartSeconds() == 0);
        }
        else if (LocalTest::IsWaitingFor("other player owns it")) {
            if (ActOnce(5.0f))
                GetWindow()->MakeOwner(pother);
            StepWhen("other player owns it", bTheyOwn && !GetWindow()->CanStartMatch());
        }
        else if (LocalTest::IsWaitingFor("owns it again"))
            StepWhen("owns it again", bWeOwn && GetWindow()->CanStartMatch());
        else if (LocalTest::IsWaitingFor("leads as it was handed over"))
            StepWhen("leads as it was handed over", bWeLead);
        else if (LocalTest::IsWaitingFor("handed it back")) {
            if (ActOnce(4.0f) && GetWindow()->CanHandOverCommand(pother))
                GetWindow()->MakeLeader(pother);
            StepWhen("handed it back", bTheyLead);
        }
        else if (LocalTest::IsWaitingFor("leads as the other declined"))
            StepWhen("leads as the other declined", bWeLead);
        else if (LocalTest::IsWaitingFor("volunteered")) {
            // the launch has to be over, as Esc doesn't open the menu during it
            if (GetWindow()->GetViewMode() == TrekWindow::vmCombat && ActOnce(c_secondsMenuOpen)) {
                g_secondsAsked = seconds;
                debugf("Local test: pressing Esc to volunteer after %.1f s\n", seconds);
                PressKey(VK_ESCAPE);
            }
            else if (g_cAsked == 1 && seconds - g_secondsAsked >= c_secondsMenuOpen) {
                ++g_cAsked;
                LocalTest::SaveCommandPicture("main-menu");
                debugf("Local test: pressing V for I'll command after %.1f s\n", seconds);
                PressKey('V');
            }
            // the other player chooses only after we volunteered
            if (psetup)
                g_civTeam2Before = psetup->misparms.rgCivID[1];
            StepWhen("volunteered", psetup && pmission->GetVolunteer(0) == pus->ShipID() && !GetWindow()->CanVolunteer());
        }
        else if (LocalTest::IsWaitingFor("team 2 has its commander")) {
            // the name and the faction arrive one after the other
            if (psetup && pmission->GetVolunteer(1) == pother->ShipID() && strcmp(psetup->rgszName[1], LocalTest::c_szCommandTeam) == 0
                && psetup->misparms.rgCivID[1] != g_civTeam2Before && LocalTest::SecondsInStep() >= 2.0f) {
                g_civTeam2 = psetup->misparms.rgCivID[1];
                LocalTest::SaveCommandPicture("waiting-room");
                StepWhen("team 2 has its commander", true);
            }
        }

        // the other player
        else if (LocalTest::IsWaitingFor("leads without owning")) {
            Stop();
            StepIf("leads without owning", bWeLead && bTheyOwn && !GetWindow()->CanStartMatch(), "the first player on a team doesn't lead it, or owns the game");
        }
        else if (LocalTest::IsWaitingFor("got the game"))
            StepWhen("got the game", bWeOwn && GetWindow()->CanStartMatch());
        else if (LocalTest::IsWaitingFor("gave it back")) {
            if (ActOnce(4.0f))
                AskServer("#owner " + ZString(pother->CharacterName()), seconds);
            StepWhen("gave it back", bTheyOwn);
        }
        else if (LocalTest::IsWaitingFor("handed Team 1 over")) {
            if (ActOnce(4.0f) && GetWindow()->CanHandOverCommand(pother))
                GetWindow()->MakeLeader(pother);
            StepWhen("handed Team 1 over", bTheyLead);
        }
        else if (LocalTest::IsWaitingFor("leads again"))
            StepWhen("leads again", bWeLead);
        else if (LocalTest::IsWaitingFor("declined")) {
            if (ActOnce(4.0f))
                AskServer("#decline", seconds);
            StepWhen("declined", bTheyLead);
        }
        else if (LocalTest::IsWaitingFor("other player volunteered"))
            StepWhen("other player volunteered", pmission->GetVolunteer(0) == pother->ShipID());
        else if (LocalTest::IsWaitingFor("volunteered for Team 2")) {
            if (ActOnce(2.0f))
                AskServer("#command", seconds);
            StepWhen("volunteered for Team 2", pmission->GetVolunteer(1) == pus->ShipID() && bTheyLead);
        }
        else if (LocalTest::IsWaitingFor("team 2 chosen")) {
            if (GetWindow()->CanOpenGameSetup() && ActOnce(0.0f))
                GetWindow()->OpenGameSetup();
            StepWhen("team 2 chosen", psetup && g_civTeam2 != NA && psetup->misparms.rgCivID[1] == g_civTeam2
                && strcmp(psetup->rgszName[1], LocalTest::c_szCommandTeam) == 0);
        }
        else if (LocalTest::IsWaitingFor("back from choosing"))
            StepWhen("back from choosing", GetWindow()->GetGameSetupScreen() == ScreenIDCombat && GetWindow()->screen() == ScreenIDCombat);
    }

    // Opens the main menu and presses these keys, for its item and one in the submenu of that. Saves a picture of the submenu.
    void PressInMenu(const char* szKeys, const char* szPicture, float seconds)
    {
        // the launch has to be over, as Esc doesn't open the menu during it
        if (g_cAsked == 0) {
            if (GetWindow()->GetViewMode() != TrekWindow::vmCombat || LocalTest::SecondsInStep() < 4.0f)
                return;
            debugf("Local test: pressing Esc after %.1f s, then %s\n", seconds, szKeys);
            PressKey(VK_ESCAPE);
        }
        else if (g_cAsked > 2 || seconds - g_secondsAsked < c_secondsMenuOpen)
            return;
        else {
            if (g_cAsked == 2)
                SavePicture("teams " + ZString(szPicture) + ".bmp");
            PressKey(szKeys[g_cAsked - 1]);
        }
        ++g_cAsked;
        g_secondsAsked = seconds;
    }

    // Who picked which team in the waiting room. The first copy is the creator (us in modeStay), and the second the other player.
    void TestTeams(float seconds)
    {
        MissionInfo* pmission = trekClient.MyMission();
        PlayerInfo* pus = trekClient.MyPlayerInfo();
        PlayerInfo* pother = GetOtherPlayer();

        if (LocalTest::IsWaitingFor("automatic start put off")) {
            Stop();     // a ship left alone would fly out of bounds
            const GameSetup* psetup = pmission->GetSetup();
            if (psetup && ActOnce(0.0f)) {
                BEGIN_PFM_CREATE_ALLOC(trekClient.m_fm, pfmMissionParams, CS, MISSIONPARAMS)
                END_PFM_CREATE
                pfmMissionParams->missionparams = psetup->misparms;
                pfmMissionParams->missionparams.nMinPlayersPerTeam = 2;
                trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                trekClient.m_fm.QueueExistingMsg((FEDMESSAGE *)pfmMissionParams);
                PFM_DEALLOC(pfmMissionParams);
            }
            StepWhen("automatic start put off", psetup && psetup->misparms.nMinPlayersPerTeam == 2 && pmission->GetAutoStartSeconds() == 0);
            return;
        }
        if (!pother)
            return;

        if (LocalTest::IsWaitingFor("picks kept in the match")) {
            PlayerInfo* pcreator = g_mode == LocalTest::modeStay ? pus : pother;
            PlayerInfo* pfriend = g_mode == LocalTest::modeStay ? pother : pus;
            StepIf("picks kept in the match", !pmission->IsWaitingRoom() && pcreator->SideID() == 1 && pfriend->SideID() == 0,
                "the match has the players on other teams than they picked");
            return;
        }
        if (!pmission->IsWaitingRoom())
            return;

        const MissionInfo::TeamPick ours = pmission->GetTeamPick(pus->ShipID());
        const MissionInfo::TeamPick theirs = pmission->GetTeamPick(pother->ShipID());
        const bool bWeFollow = ours.shipidFriend == pother->ShipID();
        const bool bTheyFollow = theirs.shipidFriend == pus->ShipID();
        const bool bWeLead = pus->IsTeamLeader() && !pother->IsTeamLeader();
        const bool bTheyLead = !pus->IsTeamLeader() && pother->IsTeamLeader();

        // the creator
        if (LocalTest::IsWaitingFor("other player on a team"))
            StepWhen("other player on a team", pus->SideID() == 0 && pother->SideID() == 0 && bWeLead);
        else if (LocalTest::IsWaitingFor("picked Team 2")) {
            PressInMenu("T2", "pick-team", seconds);
            StepWhen("picked Team 2", ours.sideID == 1 && ours.bAccepted && bTheyLead);
        }
        else if (LocalTest::IsWaitingFor("friend joined"))
            StepWhen("friend joined", theirs.sideID == 1 && bTheyFollow);
        else if (LocalTest::IsWaitingFor("picked any team")) {
            if (ActOnce(4.0f))
                AskServer("#team any", seconds);
            StepWhen("picked any team", ours.sideID == NA && theirs.sideID == NA && bTheyFollow);
        }
        else if (LocalTest::IsWaitingFor("commands Team 2")) {
            if (ActOnce(4.0f)) {
                AskServer("#team 2", seconds);
            }
            else if (g_cAsked == 1 && ours.sideID == 1 && LocalTest::SecondsInStep() >= 8.0f) {
                ++g_cAsked;
                AskServer("#command", seconds);
            }
            StepWhen("commands Team 2", pmission->GetVolunteer(1) == pus->ShipID() && theirs.sideID == 1 && bTheyFollow);
        }
        else if (LocalTest::IsWaitingFor("other player let us go"))
            StepWhen("other player let us go", theirs.sideID == NA && theirs.shipidFriend == NA);
        else if (LocalTest::IsWaitingFor("auto accept off")) {
            PressInMenu("CO", "auto-accept", seconds);
            StepWhen("auto accept off", !pmission->IsPickAutoAccept(1));
        }
        else if (LocalTest::IsWaitingFor("other player asks"))
            StepWhen("other player asks", theirs.sideID == 1 && !theirs.bAccepted && pmission->CountPickRequests(1) == 1);
        else if (LocalTest::IsWaitingFor("accepted them")) {
            PressInMenu("CA", "accept-or-reject", seconds);
            StepWhen("accepted them", theirs.sideID == 1 && theirs.bAccepted);
        }
        else if (LocalTest::IsWaitingFor("rejected them")) {
            if (ActOnce(6.0f))
                AskServer("#reject " + ZString(pother->CharacterName()), seconds);
            StepWhen("rejected them", theirs.sideID == NA && theirs.IsRefused(1));
        }
        else if (LocalTest::IsWaitingFor("other player picked Team 1"))
            StepWhen("other player picked Team 1", theirs.sideID == 0 && theirs.IsRefused(1));
        else if (LocalTest::IsWaitingFor("only picked Team 2")) {
            if (ActOnce(4.0f))
                AskServer("#decline", seconds);
            StepWhen("only picked Team 2", pmission->GetVolunteer(1) == NA && ours.sideID == 1 && theirs.sideID == 0 && theirs.IsRefused(1) && bTheyLead);
        }

        // the other player
        else if (LocalTest::IsWaitingFor("other player picked Team 2")) {
            Stop();
            StepWhen("other player picked Team 2", theirs.sideID == 1 && bWeLead);
        }
        else if (LocalTest::IsWaitingFor("joined a friend")) {
            if (ActOnce(4.0f))
                AskServer("#join " + ZString(pother->CharacterName()), seconds);
            StepWhen("joined a friend", ours.sideID == 1 && ours.bAccepted && bWeFollow);
        }
        else if (LocalTest::IsWaitingFor("followed to any team"))
            StepWhen("followed to any team", ours.sideID == NA && theirs.sideID == NA && bWeFollow);
        else if (LocalTest::IsWaitingFor("followed to Team 2"))
            StepWhen("followed to Team 2", ours.sideID == 1 && bWeFollow && pmission->GetVolunteer(1) == pother->ShipID());
        else if (LocalTest::IsWaitingFor("let the friend go")) {
            if (ActOnce(4.0f))
                AskServer("#team any", seconds);
            StepWhen("let the friend go", ours.sideID == NA && ours.shipidFriend == NA);
        }
        else if (LocalTest::IsWaitingFor("asked for Team 2")) {
            if (!pmission->IsPickAutoAccept(1) && ActOnce(2.0f))
                AskServer("#team 2", seconds);
            StepWhen("asked for Team 2", ours.sideID == 1 && !ours.bAccepted);
        }
        else if (LocalTest::IsWaitingFor("accepted on Team 2")) {
            if (ActOnce(3.0f))
                SavePicture("teams waiting-for-commander.bmp");
            StepWhen("accepted on Team 2", ours.sideID == 1 && ours.bAccepted);
        }
        else if (LocalTest::IsWaitingFor("rejected from Team 2"))
            StepWhen("rejected from Team 2", ours.sideID == NA && ours.IsRefused(1));
        else if (LocalTest::IsWaitingFor("kept off Team 2")) {
            if (ActOnce(3.0f))
                AskServer("#team 2", seconds);
            if (LocalTest::SecondsInStep() >= 7.0f)     // the server has answered by then
                StepIf("kept off Team 2", ours.sideID == NA && ours.IsRefused(1), "a rejected player got the team after all");
        }
        else if (LocalTest::IsWaitingFor("picked Team 1")) {
            if (ActOnce(2.0f))
                AskServer("#team 1", seconds);
            StepWhen("picked Team 1", ours.sideID == 0 && ours.bAccepted && ours.IsRefused(1));
        }
    }

    // What the team screen's away button does.
    void SetAway(bool bAway)
    {
        g_bAFKToggled = bAway;
        trekClient.MyPlayerInfo()->SetReady(!bAway);
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmReady, CS, PLAYER_READY)
        END_PFM_CREATE
        pfmReady->fReady = !bAway;
        pfmReady->shipID = trekClient.GetShipID();
    }

    // The Start button is gray for a game that can't start, so this is what a game that didn't know it yet would send.
    void SendStart()
    {
        debugf("Local test: asking the server to start the game all the same\n");
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmStartGame, C, START_GAME)
        END_PFM_CREATE
    }

    // Alone on Team 1 of a classic game, as its owner.
    void TestReadyClassic()
    {
        MissionInfo* pmission = trekClient.MyMission();
        if (LocalTest::IsWaitingFor("away on the team screen")) {
            if (ActOnce(1.0f))
                SetAway(true);
            StepWhen("away on the team screen", g_cAsked != 0 && LocalTest::SecondsInStep() >= 2.0f && !pmission->SideReady(0));
        }
        else if (LocalTest::IsWaitingFor("blockers pictured")) {
            if (LocalTest::SecondsInStep() >= 1.0f) {
                SavePicture("ready team-screen-blockers.bmp");
                LocalTest::Step("blockers pictured");
            }
        }
        else if (LocalTest::IsWaitingFor("start refused") || LocalTest::IsWaitingFor("start refused for a team not ready")) {
            if (ActOnce(1.0f))
                SendStart();
            if (LocalTest::SecondsInStep() >= 4.0f) {   // the server has answered by then
                if (!LocalTest::IsWaitingFor("start refused"))
                    SavePicture("ready team-screen-refused.bmp");
                StepIf(g_steps[g_iNextStep].szName, pmission->GetStage() == STAGE_NOTSTARTED, "the server started a game that wasn't ready");
            }
        }
        else if (LocalTest::IsWaitingFor("back from away")) {
            if (ActOnce(0.0f))
                SetAway(false);
            StepWhen("back from away", pmission->SideReady(0));
        }
    }

    // Who is ready when the match of a waiting room starts. The first copy is the creator (us in modeStay), who is ready both times, and
    // the second never is.
    void TestReady(float seconds)
    {
        MissionInfo* pmission = trekClient.MyMission();
        PlayerInfo* pother = GetOtherPlayer();

        if (LocalTest::IsWaitingFor("other player on a team")) {
            Stop();     // a ship left alone would fly out of bounds
            StepWhen("other player on a team", pother && pother->SideID() == 0);
        }
        else if (LocalTest::IsWaitingFor("asked if ready")) {
            Stop();
            StepWhen("asked if ready", pmission->IsReadyCheckRunning() && GetWindow()->CanConfirmReady());
        }
        else if (LocalTest::IsWaitingFor("said ready")) {
            if (g_cAsked == 0) {
                if (GetWindow()->GetViewMode() != TrekWindow::vmCombat || LocalTest::SecondsInStep() < 2.0f)
                    return;
                debugf("Local test: pressing Esc after %.1f s, then Y for I'm ready\n", seconds);
                PressKey(VK_ESCAPE);
                ++g_cAsked;
                g_secondsAsked = seconds;
            }
            else if (g_cAsked == 1 && seconds - g_secondsAsked >= c_secondsMenuOpen) {
                SavePicture("ready menu.bmp");
                PressKey('Y');
                ++g_cAsked;
            }
            // with everyone ready the match may start before we see the answer, so then the key is enough. The server logs the rest
            StepWhen("said ready", g_bGameStart ? g_cAsked == 2 : pmission->IsReadyForMatch(trekClient.GetShipID()));
        }
        else if (LocalTest::IsWaitingFor("match waits")) {
            if (g_mode == LocalTest::modeJoin && pmission->IsReadyCheckRunning() && ActOnce(3.0f))
                SavePicture("ready asked.bmp");
            if (g_mode == LocalTest::modeStay && pmission->IsReadyCheckRunning() && ActOnce(2.0f))
                SavePicture("ready waiting-for-others.bmp");
            StepWhen("match waits", pmission->IsWaitingRoom() && !pmission->IsReadyCheckRunning()
                && pmission->HasMissedReadyCheck() == (g_mode == LocalTest::modeJoin));
        }
        else if (LocalTest::IsWaitingFor("asked again")) {
            if (ActOnce(2.0f))
                SavePicture("ready missed.bmp");
            StepWhen("asked again", pmission->IsReadyCheckRunning() && GetWindow()->CanConfirmReady());
        }
        else if (LocalTest::IsWaitingFor("match without the other player"))
            StepIf("match without the other player", !pmission->IsWaitingRoom() && trekClient.GetSideID() == 0 && pother && pother->SideID() == SIDE_TEAMLOBBY,
                "the match doesn't have just the player who was ready");
        else if (LocalTest::IsWaitingFor("sent back to waiting"))
            StepWhen("sent back to waiting", trekClient.GetSideID() == SIDE_TEAMLOBBY && GetWindow()->screen() == ScreenIDTeamScreen);
        else if (LocalTest::IsWaitingFor("match started without us")) {
            if (LocalTest::SecondsInStep() >= 6.0f && !pmission->IsWaitingRoom() && pmission->GetStage() == STAGE_STARTED
                && trekClient.GetSideID() == SIDE_TEAMLOBBY && pother && pother->SideID() == 0) {
                SavePicture("ready back-in-waiting.bmp");
                StepWhen("match started without us", true);
            }
        }
        else if (LocalTest::IsWaitingFor("joined the match late")) {
            if (ActOnce(6.0f)) {    // the other copy has seen us without a team
                trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
                BEGIN_PFM_CREATE(trekClient.m_fm, pfmPositionReq, C, POSITIONREQ)
                END_PFM_CREATE
                pfmPositionReq->iSide = 0;
            }
            StepWhen("joined the match late", trekClient.GetSideID() == 0 && trekClient.IsInGame() && GetWindow()->screen() == ScreenIDCombat);
        }
        else if (LocalTest::IsWaitingFor("other player joined late"))
            StepWhen("other player joined late", pother && pother->SideID() == 0);
    }

    // Every look lasts long enough for a few dozen messages. What came is in the log (Debug.ShipMessages) and in the server's, and
    // A script compares the two. So nothing here fails because of a ship that shows.
    void TestLooks(IshipIGC* pship, float seconds)
    {
        const float c_secondsLook = 10.0f;
        Stop();     // a ship left alone would fly out of bounds
        if (g_mode != LocalTest::modeJoin || trekClient.MyMission()->IsWaitingRoom())
            return;

        if (LocalTest::IsWaitingFor("looked in flight")) {
            IclusterIGC* ptheirs = nullptr;
            for (ClusterLinkIGC* pcl = trekClient.m_pCoreIGC->GetClusters()->first(); pcl; pcl = pcl->next()) {
                if (pcl->data()->GetHomeSector() && pcl->data() != pship->GetCluster())
                    ptheirs = pcl->data();
            }
            if (!ptheirs) {
                LocalTest::Fail("the other team has no home sector");
                return;
            }
            if (ActOnce(2.0f)) {
                debugf("Local test: looking at %s after %.1f s\n", ptheirs->GetName(), seconds);
                trekClient.LookAtSector(ptheirs);
            }
            StepWhen("looked in flight", trekClient.GetLookCluster() == ptheirs && LocalTest::SecondsInStep() >= c_secondsLook);
        }
        else if (LocalTest::IsWaitingFor("docked to look")) {
            if (g_cAsked == 0 || seconds - g_secondsAsked >= 3.0f) {    // again if it was too soon after the launch
                ++g_cAsked;
                g_secondsAsked = seconds;
                AskServer("local test: dock", seconds);
            }
            StepWhen("docked to look", pship->GetStation() != nullptr);
        }
        else if (LocalTest::IsWaitingFor("looked in a base")) {
            IclusterIGC* pours = pship->GetStation() ? pship->GetStation()->GetCluster() : nullptr;
            if (pours && ActOnce(3.0f)) {
                debugf("Local test: looking at %s after %.1f s\n", pours->GetName(), seconds);
                trekClient.LookAtSector(pours);
            }
            StepWhen("looked in a base", pours && trekClient.GetLookCluster() == pours && LocalTest::SecondsInStep() >= 6.0f);
        }
        else if (LocalTest::IsWaitingFor("other player out of sight") || LocalTest::IsWaitingFor("other player out of sight again")) {
            if (ActOnce(0.0f))
                AskServer("local test: put the other player out of our sight", seconds);
            if (LocalTest::SecondsInStep() >= c_secondsLook)
                LocalTest::Step(LocalTest::IsWaitingFor("other player out of sight") ? "other player out of sight" : "other player out of sight again");
        }
        else if (LocalTest::IsWaitingFor("other player in sight")) {
            if (ActOnce(0.0f))
                AskServer("local test: put the other player in our sight", seconds);
            StepWhen("other player in sight", LocalTest::SecondsInStep() >= c_secondsLook);
        }
        else if (LocalTest::IsWaitingFor("look here shown")) {
            if (ActOnce(1.0f))
                trekClient.LookHere(trekClient.GetLookCluster(), Vector(1000.0f, 500.0f, 0.0f));
            std::vector<LookHereMark> marks;
            trekClient.GetLookHereMarks(trekClient.GetLookCluster(), Time::Now(), marks);
            StepWhen("look here shown", !marks.empty() && LocalTest::SecondsInStep() >= 4.0f);
        }
    }

    // -localtestgamestart: what the other tests don't do, and pictures of it.
    void TestGameStart(ScreenID screen, float seconds)
    {
        MissionInfo* pmission = trekClient.MyMission();
        const bool bCreator = g_mode == LocalTest::modeStay;

        if (LocalTest::IsWaitingFor("setup opened") || LocalTest::IsWaitingFor("other player joined") || LocalTest::IsWaitingFor("volunteered")
            || LocalTest::IsWaitingFor("other player volunteered"))
            Stop();     // a ship left alone would fly out of bounds

        if (LocalTest::IsWaitingFor("picked Team 2")) {
            const MissionInfo::TeamPick ours = pmission->GetTeamPick(trekClient.GetShipID());
            PressInMenu("T2", "pick-team", seconds);
            StepWhen("picked Team 2", ours.sideID == 1 && ours.bAccepted);
        }
        else if (bCreator && LocalTest::IsWaitingFor("restarted") && pmission->IsReadyCheckRunning()) {
            if (g_cAsked == 0) {
                ++g_cAsked;
                g_secondsAsked = seconds;
            }
            else if (g_cAsked == 1 && seconds - g_secondsAsked >= 2.0f) {
                ++g_cAsked;
                SavePicture("ready waiting-for-others.bmp");
            }
        }
        else if (LocalTest::IsWaitingFor("match over") && !g_bMatchPictured && screen == ScreenIDCombat && LocalTest::SecondsInStep() >= 4.0f) {
            g_bMatchPictured = true;
            SavePicture(bCreator ? "start match-creator.bmp" : "start match-joiner.bmp");
        }
    }

    void Close()
    {
        if (!g_bClosing) {
            g_bClosing = true;
            GetWindow()->StartClose();
        }
    }
}

namespace LocalTest {

void Enable(const ZString& strCore, Mode mode, float secondsRestart, bool bAutoStart, bool bViews, bool bLook, bool bMiner, bool bPods, bool bCash, bool bLoot, bool bBonus, bool bKillBonus, bool bBonusLeaks, bool bMatchEnd, bool bSetup)
{
    g_bOn = true;
    g_strCore = strCore;
    g_mode = mode;
    g_secondsRestart = secondsRestart;
    g_bAutoStart = bAutoStart;
    g_bViews = bViews;
    g_bLook = bLook;
    g_bMiner = bMiner;
    g_bPods = bPods || bLoot || bBonus || bKillBonus || bBonusLeaks;  // the same two copies and the same real match
    g_bCash = bCash;
    g_bLoot = bLoot;
    g_bBonus = bBonus || bKillBonus || bBonusLeaks;
    g_bKillBonus = bKillBonus;
    g_bBonusLeaks = bBonusLeaks;
    g_bMatchEnd = bMatchEnd;
    g_bSetup = bSetup;
    BuildSteps();
    g_pfnLocalTestStep = &Step;
    debugf("Local test: started with core %s\n", (PCC)g_strCore);
}

void EnableTour()
{
    g_bTour = g_bTourHolding = true;
    BuildSteps();
    debugf("Local test: the tour waits at the classic home screen until tools/tour.ps1 creates local-test-next\n");
}

void EnableCommand()
{
    g_bCommand = true;
    BuildSteps();
}

void EnableTeams()
{
    g_bTeams = true;
    BuildSteps();
}

void EnableLooks()
{
    g_bLooks = true;
    BuildSteps();
}

void EnableReady()
{
    g_bReady = true;
    BuildSteps();
}

void EnableGameStart()
{
    g_bGameStart = g_bSetup = g_bMatchEnd = g_bBriefing = true;
    BuildSteps();
}

void EnableBriefing()
{
    g_bBriefing = true;
}

void OnClassicBriefing(bool bClosing)
{
    if (g_bOn && !g_bFailed)
        PictureBriefing("classic", bClosing);
}

void EnableRandomize()
{
    g_bRandomize = true;
    BuildSteps();
}

bool TestsRandomize()
{
    return g_bOn && g_bRandomize && !g_bFailed;
}

bool IsSlowToJoin()
{
    return g_bOn && g_bCommand && g_mode == modeStay;
}

bool MayBePlaced()
{
    return IsWaitingFor("placed on a team");
}

const char* const c_szCommandTeam = "Test Volunteers";

CivID GetCivForTeam2()
{
    const GameSetup* psetup = trekClient.MyMission()->GetSetup();
    for (CivilizationLinkIGC* pcl = trekClient.GetCore()->GetCivilizations()->first(); psetup && g_civTeam2 == NA && pcl; pcl = pcl->next()) {
        const CivID civID = pcl->data()->GetObjectID();
        if (civID < 300 && civID != psetup->misparms.rgCivID[0] && civID != psetup->misparms.rgCivID[1])
            g_civTeam2 = civID;     // the team screen offers these
    }
    return g_civTeam2;
}

void SaveCommandPicture(const char* szName)
{
    SavePicture("command " + ZString(szName) + ".bmp");
}

void UseHomeScreen(bool bOld)
{
    // the home screen opens again after the game, and must not change the steps then
    if (g_bOn && g_iNextStep == 0) {
        g_bOldHome = bOld;
        BuildSteps();
    }
}

bool IsOn()
{
    return g_bOn;
}

const char* const c_szCreatedGameName = "Named when created";
const char* const c_szCreatedPassword = "gs09";
const char* const c_szSetupGameName = "Renamed in Game setup";
const char* const c_szSetupPassword = "gs09 again";

void EnablePassword()
{
    g_bPassword = true;
    BuildSteps();
}

bool TestsPassword()
{
    return g_bOn && g_bPassword && !g_bFailed;
}

bool PasswordPictureStep(const char* szStep, const char* szName)
{
    if (!IsWaitingFor(szStep) || SecondsInStep() < 3.0f)
        return false;
    SavePicture("next " + ZString(szName) + ".bmp");
    Step(szStep);
    return true;
}

bool IsJoining()
{
    return g_bOn && g_mode == modeJoin;
}

const char* const c_szWindowGameName = "Named in the create window";
const char* const c_szMessageGameName = "Renamed by a message";
const char* const c_szGamePassword = "gs01";

const MapMakerID c_mmSetup = c_mmStar;
const char* const c_szSetupTeam = "Test Pilots";

bool SetsUp()
{
    return g_bOn && g_bSetup;
}

// The first one, in the order of the core, that the team screen offers and our team doesn't have
CivID GetOtherCiv()
{
    for (CivilizationLinkIGC* pcl = trekClient.GetCore()->GetCivilizations()->first(); pcl; pcl = pcl->next()) {
        if (pcl->data()->GetObjectID() < 300 && pcl->data() != trekClient.GetSide()->GetCivilization())
            return pcl->data()->GetObjectID();
    }
    return NA;
}

bool TakesScreens()
{
    return g_bOn && (g_mode == modeScreens || g_mode == modeScreensJoin);
}

float SecondsInStep()
{
    return SecondsSinceStart() - g_secondsLastStep;
}

bool PictureStep(const char* szStep, const char* szName, float secondsWait)
{
    if (!IsWaitingFor(szStep) || SecondsInStep() < secondsWait)
        return false;
    SavePicture("screen " + ZString(szName) + ".bmp");
    Step(szStep);
    return true;
}

bool SetupPictureStep(const char* szStep, const char* szName)
{
    if (!IsWaitingFor(szStep) || SecondsInStep() < 2.0f)
        return false;
    SavePicture("setup " + ZString(szName) + ".bmp");
    Step(szStep);
    return true;
}

void Type(const char* szBox, EditPane* pedit, const char* szText)
{
    const ZString strBefore = pedit->GetString();
    KeyState ks = {};
    ks.vk = 8;
    for (int i = strBefore.GetLength(); i > 0; --i)
        ((IKeyboardInput*)pedit)->OnChar(nullptr, ks);
    for (const char* pch = szText; *pch; ++pch) {
        ks.vk = *pch;
        ((IKeyboardInput*)pedit)->OnChar(nullptr, ks);
    }
    debugf("Local test: typed \"%s\" in the %s box, which is %s: it had \"%s\" and has \"%s\" now\n", szText, szBox,
        pedit->IsReadOnly() ? "read-only" : "open for typing", (PCC)strBefore, (PCC)pedit->GetString());
}

bool CreatesGame()
{
    return g_bOn && g_mode != modeJoin && g_mode != modeLobbyStops;
}

bool MayGoBackToGames()
{
    // deleting fails while the file isn't there
    return g_bOn && g_mode == modeLobbyStops && DeleteFileA("local-test-next");
}

const ZString& GetCore()
{
    return g_strCore;
}

bool IsThisPC(const char* szAddress)
{
    if (!szAddress)
        return false;

    if (strcmp(szAddress, "::1") == 0 || strcmp(szAddress, "[::1]") == 0)
        return true;

    // exactly four decimal numbers
    unsigned a, b, c, d;
    char chExtra;
    if (sscanf_s(szAddress, "%u.%u.%u.%u%c", &a, &b, &c, &d, &chExtra, 1) != 4)
        return false;
    for (const char* pch = szAddress; *pch; ++pch) {
        if (!(*pch == '.' || (*pch >= '0' && *pch <= '9')))
            return false;
    }
    if (a == 0 || a > 255 || b > 255 || c > 255 || d > 255)
        return false;
    if (a == 127)
        return true;

    // or an address of one of this PC's own network adapters
    DWORD dwAddress = htonl((a << 24) | (b << 16) | (c << 8) | d);
    ULONG cb = 0;
    std::vector<BYTE> buffer;
    DWORD result;
    do {
        buffer.resize(cb + sizeof(MIB_IPADDRTABLE));
        cb = (ULONG)buffer.size();
        result = GetIpAddrTable((MIB_IPADDRTABLE*)buffer.data(), &cb, FALSE);
    } while (result == ERROR_INSUFFICIENT_BUFFER);
    if (result != NO_ERROR)
        return false;

    const MIB_IPADDRTABLE* ptable = (const MIB_IPADDRTABLE*)buffer.data();
    for (DWORD i = 0; i < ptable->dwNumEntries; ++i) {
        if (ptable->table[i].dwAddr == dwAddress)
            return true;
    }
    return false;
}

bool CreateGame(int cCores, const StaticCoreInfo* pcores, int cServers, const ServerCoreInfo* pservers)
{
    int iCore = NA;
    for (int i = 0; i < cCores && i < 32; ++i) {
        if (_stricmp(trekClient.CfgGetCoreName(pcores[i].cbIGCFile), g_strCore) == 0
            || _stricmp(pcores[i].cbIGCFile, g_strCore) == 0) {
            iCore = i;
            break;
        }
    }
    if (iCore == NA) {
        Fail("the lobby has no core named " + g_strCore);
        return false;
    }

    for (int i = 0; i < cServers; ++i) {
        const ServerCoreInfo& server = pservers[i];
        if ((server.dwCoreMask & (1u << iCore)) && IsThisPC(server.szRemoteAddress)) {
            debugf("Local test: creating a game with core %s on %s (%s)\n", pcores[iCore].cbIGCFile, server.szName, server.szRemoteAddress);
            trekClient.CreateMissionReq(server.szName, server.szRemoteAddress, pcores[iCore].cbIGCFile, c_szGameName);
            return true;
        }
    }

    for (int i = 0; i < cServers; ++i) {
        debugf("Local test: not using server %s (%s)\n", pservers[i].szName, pservers[i].szRemoteAddress);
    }
    Fail("no server on this PC has core " + g_strCore);
    return false;
}

MissionInfo* FindGame()
{
    List* plist = trekClient.GetMissionList();
    for (ItemID pitem = plist->GetItem(0); pitem; pitem = plist->GetNext(pitem)) {
        MissionInfo* game = (MissionInfo*)pitem;
        if (g_mode == modeScreensJoin) {
            if (strcmp(game->Name(), c_szMessageGameName) == 0)
                return game;
            continue;
        }
        if (g_bPassword) {
            if (strcmp(game->Name(), c_szSetupGameName) == 0 && game->NumPlayers() > 0)
                return game;
            continue;
        }
        // both copies sign in with the same name, so the other one's game has the name ours would get
        if ((strcmp(game->Name(), c_szGameName) == 0 || strcmp(game->Name(), trekClient.GetDefaultGameName()) == 0) && game->NumPlayers() > 0) {
            debugf("Local test: joining game %s\n", game->Name());
            return game;
        }
    }
    return nullptr;
}

bool IsWaitingFor(const char* szStep)
{
    return g_bOn && !g_bFailed && !g_bTourHolding && g_iNextStep < (int)g_steps.size() && strcmp(g_steps[g_iNextStep].szName, szStep) == 0;
}

void Step(const char* szStep)
{
    if (!IsWaitingFor(szStep))
        return;

    g_secondsLastStep = SecondsSinceStart();
    debugf("Local test: %s after %.1f s\n", szStep, g_secondsLastStep);
    ++g_iNextStep;
    g_cAsked = 0;
    g_bLaunchPressed = false;
    g_iMagnetPhase = 0;

    if (g_bGameStart && strcmp(szStep, "games listed") == 0)    // before the home screen creates or joins a game
        SavePicture(g_mode == modeJoin ? "start home-screen-joiner.bmp" : "start home-screen-creator.bmp");

    if (strcmp(szStep, "restarted") == 0)
        g_secondsRestarted = g_secondsLastStep;
    else if (strcmp(szStep, "flying again") == 0)
        debugf("Local test: the handover took %.2f s\n", g_secondsLastStep - g_secondsRestarted);
}

void Fail(const ZString& strReason)
{
    if (!g_bOn || g_bFailed || g_bFinished)
        return;

    g_bFailed = true;
    debugf("Local test: failed after %.1f s: %s\n", SecondsSinceStart(), (PCC)strReason);
    Close();
}

void OnCash(CashEvent event, Money amount)
{
    if (!g_bOn || event < 0 || event > c_ceDocked)
        return;
    ++g_cCashEvents[event];
    g_amountCash = amount;
}

bool HasFailed()
{
    return g_bFailed;
}

void OnFrame()
{
    if (!g_bOn || g_bFailed || g_bFinished)
        return;

    float seconds = SecondsSinceStart();

    // tools/tour.ps1 asks for the game's own picture by writing its name in local-test-picture. It shows whether the game drew
    // when a copy of the screen comes out blank, as it does while Windows has the display off.
    if (g_bTour && GetFileAttributesA("local-test-picture") != INVALID_FILE_ATTRIBUTES) {
        char szName[64] = {};
        if (FILE* pfile = fopen("local-test-picture", "r")) {
            fgets(szName, sizeof(szName), pfile);
            fclose(pfile);
        }
        DeleteFileA("local-test-picture");
        ZString strName;
        for (const char* pch = szName; *pch; ++pch) {
            if (isalnum((unsigned char)*pch) || *pch == '-' || *pch == '_')
                strName += ZString(*pch, 1);
        }
        if (!strName.IsEmpty()) {
            SavePicture("tour " + strName + ".bmp");
            debugf("Local test: saved tour %s.bmp after %.1f s\n", (PCC)strName, seconds);
        }
    }

    if (g_bTourHolding) {
        // tools/tour.ps1 watches this screen and takes its picture, then creates the file
        if (!g_bTourClassicShown) {
            if (GetWindow()->screen() == ScreenIDIntroScreen && ++g_cTourFrames == 2) {
                if (!g_bOldHome) {
                    Fail("the tour starts at the classic home screen, but Ui.ClassicHome is false");
                    return;
                }
                g_bTourClassicShown = true;
                debugf("Local test: classic home shown after %.1f s\n", seconds);
            }
        }
        else if (DeleteFileA("local-test-next")) {
            g_bTourHolding = false;
            g_secondsLastStep = seconds;
            debugf("Local test: switching to the newer home screen after %.1f s\n", seconds);
            GetWindow()->ShowNewerHomeForTest();
            return;
        }
        if (seconds > c_secondsTourWait)
            Fail("tools/tour.ps1 never asked for the newer home screen");
        return;
    }

    if (g_iNextStep == (int)g_steps.size()) {
        if (g_bTour && !g_bTourEndDone) {
            // tools/tour.ps1 takes pictures at a few window sizes, then creates the file again
            if (!g_bTourAtEnd) {
                g_bTourAtEnd = true;
                debugf("Local test: waiting for the window pictures after %.1f s\n", seconds);
            }
            else if (DeleteFileA("local-test-next")) {
                g_bTourEndDone = true;
                g_secondsLastStep = seconds - c_secondsAtHome;
                debugf("Local test: window pictures done after %.1f s\n", seconds);
            }
            else if (seconds - g_secondsLastStep > c_secondsTourWait)
                Fail("tools/tour.ps1 never finished the window pictures");
            return;
        }
        if (g_mode == modeScreens && !g_bClassicHomePictured && GetWindow()->screen() == ScreenIDIntroScreen && seconds - g_secondsLastStep >= 0.5f * c_secondsAtHome) {
            g_bClassicHomePictured = true;
            SavePicture("screen classic-home.bmp");
        }
        if (seconds - g_secondsLastStep < c_secondsAtHome)
            return;
        if (GetWindow()->screen() != ScreenIDIntroScreen) {
            Fail("the home screen went away");
            return;
        }
        g_bFinished = true;
        debugf("Local test: finished after %.1f s\n", seconds);
        Close();
        return;
    }

    ScreenID screen = GetWindow()->screen();
    MissionInfo* pmission = trekClient.MyMission();
    PlayerInfo* pplayer = trekClient.MyPlayerInfo();

    // the screen is drawn after this, so the second frame means one has been shown
    if (IsWaitingFor("home screen shown") && screen == ScreenIDIntroScreen && ++g_cHomeFrames == 2)
        Step("home screen shown");

    if (IsWaitingFor("team screen") && screen == ScreenIDTeamScreen)
        Step("team screen");

    // only on the way in: leaving a game passes through the team screen
    if (!g_bOldHome && screen == ScreenIDTeamScreen && (IsWaitingFor("placed on a team") || IsWaitingFor("flying"))) {
        Fail("the team screen opened, but the server should have chosen a team");
        return;
    }

    if (screen == ScreenIDCombat)
        SkipBriefing();

    if ((IsWaitingFor("restarted") && screen != ScreenIDCombat)
        || (IsWaitingFor("flying again") && screen != ScreenIDCombat && screen != ScreenIDGameStarting)) {
        Fail("screen " + ZString((int)screen) + " opened during the restart");
        return;
    }

    if (pmission && pplayer) {
        if (IsWaitingFor("placed on a team") && trekClient.GetSideID() >= 0) {
            debugf("Local test: the server chose %s (side %d)\n", pmission->SideName(trekClient.GetSideID()), trekClient.GetSideID());
            if (g_mode != modeJoin)
                debugf("Local test: %s is in game \"%s\" with core %s\n", pplayer->CharacterName(), pmission->Name(), pmission->GetIGCStaticFile());
            Step("placed on a team");
        }
        if (IsWaitingFor("team 2 off") && !pmission->SideActive(1))
            Step("team 2 off");
        if (IsWaitingFor("on team 1") && trekClient.GetSideID() == 0) {
            debugf("Local test: %s is in game \"%s\" with core %s\n", pplayer->CharacterName(), pmission->Name(), pmission->GetIGCStaticFile());
            Step("on team 1");
        }
        if (g_bBonus && !g_bKillBonus && !g_bBonusLeaks && g_mode == modeStay && !g_bBasesKept && IsWaitingFor("team 1 ready")) {
            g_bBasesKept = true;
            AskServer("local test: keep the bases of team 2", seconds);
        }
        if (IsWaitingFor("three teams") && pmission->NumSides() == 3)
            Step("three teams");
        if (IsWaitingFor("name and password sent") && strcmp(pmission->Name(), c_szMessageGameName) == 0) {
            debugf("Local test: the server's game is named \"%s\" now, with password \"%s\"\n", pmission->Name(), pmission->GetMissionParams().strGamePassword);
            Step("name and password sent");
        }
        if (IsWaitingFor("team 3 off") && !pmission->SideActive(2))
            Step("team 3 off");
        if (IsWaitingFor("details list pictured") && screen == ScreenIDCombat && seconds - g_secondsLastStep >= c_secondsInBase) {
            if (!g_bDetailsOpen) {
                g_bDetailsOpen = true;
                GetWindow()->GetPopupContainer()->OpenPopup(CreateMissionParametersPopup(GetModeler()));  // as TrekWindow::OnGameState
            }
            else if (PictureStep("details list pictured", "details-list", c_secondsInBase + 2.0f))
                GetWindow()->GetPopupContainer()->ClosePopup(nullptr);
        }
        if (IsWaitingFor("team 1 ready") && pmission->SideForceReady(0))
            Step("team 1 ready");
        if (IsWaitingFor("launched") && pmission->GetStage() != STAGE_NOTSTARTED)
            Step("launched");
        if (IsWaitingFor("in base") && screen == ScreenIDCombat
            && trekClient.GetShip() && trekClient.GetShip()->GetStation())
            Step("in base");

        IshipIGC* pship = trekClient.GetShip();
        if (IsWaitingFor("flying") && screen == ScreenIDCombat && pship) {
            if (HaveLaunched(pship, seconds, g_mode == modeFull || g_mode == modeUpgrades || g_mode == modeMagnet ? c_secondsInBase : 0.0f)) {
                const bool bWaitingRoom = !g_bOldHome && !g_bPods;
                if (!CheckTechnology(bWaitingRoom) || !CheckRules(bWaitingRoom))
                    return;
                Step("flying");
            }
        }

        if (IsWaitingFor("back in base") && screen == ScreenIDCombat && pship) {
            if (!g_bHangarAsked && seconds - g_secondsLastStep >= c_secondsBeforeHangar) {
                g_bHangarAsked = true;
                debugf("Local test: going back to base after %.1f s\n", seconds);
                GetWindow()->ReturnToHangar();
            }
            if (g_bHangarAsked && CanLaunch(pship))
                Step("back in base");
        }
        if (IsWaitingFor("new hangar shown") && screen == ScreenIDCombat && pship) {
            if (!g_bTourHangarAsked && seconds - g_secondsLastStep >= c_secondsBeforeHangar) {
                g_bTourHangarAsked = true;
                debugf("Local test: switching the new screens at base on and going back to base after %.1f s\n", seconds);
                GetWindow()->SetNewBaseUiForTest(true);
                GetWindow()->ReturnToHangar();
            }
            if (g_bTourHangarAsked && CanLaunch(pship) && GetWindow()->IsShowingNewHangar())
                Step("new hangar shown");
        }
        if (IsWaitingFor("flying from the new hangar") && screen == ScreenIDCombat && pship) {
            if (!g_bTourLaunched) {
                if (seconds - g_secondsLastStep >= c_secondsInBase && CanLaunch(pship)) {   // for the picture
                    g_bTourLaunched = true;
                    debugf("Local test: launching from the new hangar after %.1f s\n", seconds);
                    LaunchFromHangar();
                }
            }
            else if (!pship->GetStation() && pship->GetCluster())
                Step("flying from the new hangar");
        }
        if (IsWaitingFor("flying another ship") && screen == ScreenIDCombat && pship) {
            float secondsInBase = seconds - g_secondsLastStep;
            if (g_phtChosen) {
                if (!pship->GetStation() && pship->GetCluster() && pship->GetBaseHullType() == g_phtChosen) {
                    if (!CheckTechnology(true))
                        return;
                    Step("flying another ship");
                }
            }
            else if (g_mode == modeFull && g_bTour && secondsInBase < c_secondsInBase) {
                // the tour pictures the classic hangar first
            }
            else if (g_mode == modeFull && secondsInBase < (g_bTour ? 2.0f : 1.0f) * c_secondsInBase) {
                if (!g_bShipListShown) {    // for the picture
                    g_bShipListShown = true;
                    debugf("Local test: showing the ship list after %.1f s\n", seconds);
                    GetWindow()->SetViewMode(TrekWindow::vmLoadout);
                }
            }
            else if (GetWindow()->GetViewMode() != TrekWindow::vmHangar)
                GetWindow()->SetViewMode(TrekWindow::vmHangar);
            else if (pship->GetStation() && pship->GetBaseHullType() && !trekClient.IsLockedDown())
                LaunchAnotherShip(pship->GetStation());
        }

        if (screen == ScreenIDCombat && pship) {
            if (IsWaitingFor("first person view") && GetWindow()->GetViewMode() == TrekWindow::vmCombat
                && GetWindow()->GetCameraMode() == TrekWindow::cmCockpit)
                Step("first person view");
            StepToView("third person view", TrekWindow::cmExternalChase, seconds);
            StepToView("cockpit view", TrekWindow::cmCockpitFrame, seconds);
            StepToView("first person again", TrekWindow::cmCockpit, seconds);
            if (g_bLook && !g_bFailed)
                TestLook(seconds);
            if (g_bMiner && !g_bFailed && pship->GetCluster())
                TestMiner(pship->GetCluster(), seconds);
            if (g_bPods && !g_bBonus && g_mode == modeJoin && !g_bFailed
                && (g_cPodded > 0 || IsWaitingFor("podded")) && !IsWaitingFor("leaving game"))
                TestPods(pship, seconds);
            if ((g_bCash || g_bPods) && g_secondsPicture != 0.0f && seconds >= g_secondsPicture) {
                g_secondsPicture = 0.0f;
                // both copies run in the same folder
                SavePicture((g_bLoot ? "loot " : g_bPods ? "pods " : "cash ") + ZString(g_mode == modeJoin ? "" : "creator ") + g_strPicture + ".bmp");
            }
            if (g_bLoot && g_mode == modeJoin && !g_bFailed && trekClient.IsInGame() && g_steps[g_iNextStep].bLootOnly)
                TestLoot(pship, seconds);
            if (g_bCash && !g_bFailed && trekClient.IsInGame() && !pmission->IsWaitingRoom()) {
                if (g_mode == modeJoin && (LocalTest::IsWaitingFor("leaving game") || g_steps[g_iNextStep].bCashOnly))
                    TestCash(pship, seconds);
                else if (g_mode == modeStay && (IsWaitingFor("took the other team's cash") || IsWaitingFor("other player left")))
                    TestTakingCash(pship, seconds);
            }
            if (g_bFailed)
                return;
        }

        if (g_bBonus && g_mode == modeJoin && pship)     // also on the team screen, between teams
            g_bBonusLeaks ? TestLeaks(pship, seconds) : g_bKillBonus ? TestKillBonus(pship, seconds) : TestBonus(pship, seconds);
        if (g_bBonusLeaks && g_mode == modeStay && pship)
            TestLeaksCommander(pship, seconds);
        if (g_bFailed)
            return;
        if (g_mode == modeUpgrades)
            TestUpgrades(pship, screen, seconds);
        if (g_mode == modeMagnet)
            TestMagnet(pship, screen, seconds);
        if (g_bFailed)
            return;

        if (g_bMatchEnd)
            TestMatchEnd(screen, seconds);
        if (g_bPassword && g_mode == modeStay)
            TestPassword(seconds);
        if (g_bFailed)
            return;
        if (g_bGameStart)
            TestGameStart(screen, seconds);
        if (g_bCommand || g_bGameStart) {
            TestCommand(seconds);
            if (g_bFailed)
                return;
        }
        if (g_bTeams) {
            TestTeams(seconds);
            if (g_bFailed)
                return;
        }
        if (g_bLooks && pship)
            TestLooks(pship, seconds);
        if (g_bFailed)
            return;
        if (g_bReady || (g_bGameStart && (IsWaitingFor("asked if ready") || IsWaitingFor("said ready")))) {
            if (g_mode == modeFull)
                TestReadyClassic();
            else
                TestReady(seconds);
            if (g_bFailed)
                return;
        }
        else if (pmission->IsReadyCheckRunning() && !g_bGameStart) {   // where only the menu may say it
            // in every other test each copy says that it is ready, as the main menu does
            if (g_secondsReadyAsked == 0.0f)
                g_secondsReadyAsked = seconds;
            if (seconds - g_secondsReadyAsked >= 1.0f && GetWindow()->CanConfirmReady()) {
                debugf("Local test: saying that we are ready after %.1f s\n", seconds);
                g_secondsReadyAsked = seconds;  // again in a second, unless the server has it by then
                GetWindow()->ConfirmReady();
            }
        }
        else
            g_secondsReadyAsked = 0.0f;
        if (g_bSetup && !TakesScreens()) {
            TestSetup(seconds);
            if (g_bFailed)
                return;
        }

        if (IsWaitingFor("other player joined") && CountPlayers() > 1)
            Step("other player joined");
        if (IsWaitingFor("other player flying") && AreOthersFlying())
            Step("other player flying");
        if (IsWaitingFor("killed") && pship && (g_bKillAsked || seconds - g_secondsLastStep >= c_secondsBeforeKill)) {
            if (!g_bKillAsked)
                AskToBeKilled(seconds);
            else if (pship->GetCluster() && pship->GetBaseHullType() && pship->GetBaseHullType()->HasCapability(c_habmLifepod)) {
                Fail("dying in the waiting room left us in an escape pod");
                return;
            }
            else if (pship->GetStation()) {
                debugf("Local test: back in base after dying, with %d deaths and %d ejections counted\n", pplayer->MissionDeaths(), pplayer->MissionEjections());
                if (pplayer->MissionDeaths() != 0 || pplayer->MissionEjections() != 0) {
                    Fail("dying in the waiting room was counted");
                    return;
                }
                Step("killed");
            }
        }
        if ((IsWaitingFor("flying after dying") || (IsWaitingFor("flying after the pod") && g_bPods)) && screen == ScreenIDCombat && pship) {
            if (g_bLaunchedAgain) {
                if (!pship->GetStation() && pship->GetCluster())
                    Step(g_bPods ? "flying after the pod" : "flying after dying");
            }
            else if (g_secondsInHangar == 0.0f) {
                if (CanLaunch(pship)) { // after a few seconds of looking at the base from outside
                    g_secondsInHangar = seconds;
                    debugf("Local test: in the hangar after %.1f s\n", seconds);
                }
            }
            else if (seconds - g_secondsInHangar >= c_secondsInHangar && CanLaunch(pship)) {
                g_bLaunchedAgain = true;
                debugf("Local test: pressing Launch after %.1f s\n", seconds);
                LaunchFromHangar();
            }
        }
        if (IsWaitingFor("marked away")) {
            SetAway(true);
            Step("marked away");
        }
        if (g_mode == modeStay && !g_bAutoStart && IsWaitingFor("restarted")) {
            // the launch has to be over, as Esc doesn't open the menu during it
            if (g_secondsMenuOpened == 0.0f) {
                if (seconds - g_secondsLastStep >= g_secondsRestart && GetWindow()->GetViewMode() == TrekWindow::vmCombat) {
                    g_secondsMenuOpened = seconds;
                    debugf("Local test: pressing Esc after %.1f s, while flying\n", seconds);
                    PressKey(VK_ESCAPE);
                }
            }
            else if (!g_bStartPressed && seconds - g_secondsMenuOpened >= c_secondsMenuOpen) {
                g_bStartPressed = true;
                if (g_bGameStart)
                    SavePicture("start start-the-match-menu.bmp");
                debugf("Local test: pressing M for Start the match after %.1f s\n", seconds);
                LogInput("before M");
                PressKey('M');
                g_secondsStartPressed = seconds;
            }
            else if (g_bStartPressed && !g_bStartAsked && seconds - g_secondsStartPressed >= 2.0f) {
                // The key never got to Start the match, as when somebody clicks or moves the mouse over the menu. Only then is it
                // pressed again: once the server was asked, whatever it does with that counts.
                LogInput("M didn't ask for the start");
                if (++g_cStartTries >= c_cStartTriesMax) {
                    Fail("Start the match in the main menu never asked the server");
                    return;
                }
                if (!GetWindow()->GetPopupContainer()->IsEmpty())
                    GetWindow()->GetPopupContainer()->ClosePopup(nullptr);
                g_secondsMenuOpened = 0.0f;
                g_bStartPressed = false;
            }
        }
        if (IsWaitingFor("flying again") && screen == ScreenIDCombat && trekClient.IsInGame()
            && pship && HaveLaunched(pship, seconds)) {
            if (!CheckTechnology(false) || !CheckRules(false) || (!g_bReady && !CheckTeams()) || (g_bSetup && !CheckMatchSetup()))
                return;
            Step("flying again");
        }
        if (IsWaitingFor("other player left") && CountPlayers() == 1)
            Step("other player left");
    }

    if (IsWaitingFor("leaving game") && seconds - g_secondsLastStep >= (g_mode == modeJoin && g_secondsRestart > 0.0f ? c_secondsFlyingAgain : g_bViews || g_bLook ? c_secondsPerView : c_secondsBeforeLeaving)) {
        const bool bFromTeamScreen = g_mode == modeLeaveEarly || g_mode == modeScreensJoin || g_bRandomize;
        if (g_mode == modeUpgrades || (g_mode == modeStay && g_secondsRestart > 0.0f && !g_bMatchEnd && !g_bReady)) {
            // the server was asked to end it, or the other player was alone on the other team, so that has lost
            if (screen != ScreenIDGameOverScreen) {
                Fail(g_mode == modeUpgrades ? "the results went away" : "the match didn't end when the other team left");
                return;
            }
        }
        else if (g_bBonus && g_mode == modeStay && screen == ScreenIDGameOverScreen) {
            // the other player was alone on the other team by then, so that has lost
        }
        else if (screen != (bFromTeamScreen ? ScreenIDTeamScreen : ScreenIDCombat)) {
            Fail(bFromTeamScreen ? "the team screen went away" : "the game ended before the test left it");
            return;
        }
        // what OK does after Esc, Q ("Quit the Current Game?")
        Step("leaving game");
        GetWindow()->DoQuitMission();
    }

    if (IsWaitingFor("home screen") && screen == ScreenIDIntroScreen)
        Step("home screen");

    if (g_iNextStep < (int)g_steps.size() && seconds - g_secondsLastStep > ((g_bCash || g_bLoot || g_bBonus) && IsWaitingFor("other player left") ? 900.0f : g_steps[g_iNextStep].secondsAllowed)) {
        const TestStep& step = g_steps[g_iNextStep];
        Fail(ZString("no ") + step.szName + " within " + ZString((int)step.secondsAllowed) + " s");
    }
}

void OnStartAsked()
{
    g_bStartAsked = true;
}

void OnTerminate()
{
    if (!g_bOn)
        return;

    if (!g_bFinished && !g_bFailed) {
        g_bFailed = true;
        debugf("Local test: failed after %.1f s: the program closed before the test finished\n", SecondsSinceStart());
    }

    if (g_bFailed) {
        Win32App::Exit(1);
    }
}

}
