#ifndef _localtest_h_
#define _localtest_h_

//////////////////////////////////////////////////////////////////////////////
//
// Scripted test game (-localtest, -localtestcore <core>, -localtestleaveearly, -localteststay, -localtestjoin,
// -localtestlobbystops, -localtestrestart <seconds>, -localtestautostart, -localtestviews, -localtestlook, -localtestminer,
// -localtestpods, -localtestcash, -localtestloot, -localtestbonus, -localtestkillbonus,
// -localtestbonusleaks, -localtestupgrades, -localtestmagnet, -localtestscreens, -localtestscreensjoin, -localtestmatchend,
// -localtestsetup, -localtestcommand, -localtestteams, -localtestready, -localtestlooks, -localtestrandomize, -localtestbriefing, -localtestpassword, -localtestgamestart, -localtesttour)
//
// Signs in to the private lobby on this PC, creates a game (on the newer home screen as its one-click Create game does,
// unless -localtestcore names another core than that uses), and has to end up flying in the game's waiting room. It goes
// back to base as the main menu's Pick another ship does, shows the ship list for a picture, launches in a ship that only
// end-game technology unlocks, leaves the game, waits a few seconds on the home screen and closes the program.
//
// With the old home screen (Ui.ClassicHome) there is no waiting room. The test joins Team 1 on the team screen, switches
// Team 2 off, forces Team 1 ready, launches, waits in base for a picture and launches into space instead. Only there,
// -localtestleaveearly leaves from the team screen, before joining a team.
//
// Two copies measure launch to flying (run both with -multi, and with the newer home screen). -localteststay creates the
// game, flies in its waiting room, and leaves after another player has come and gone. -localtestjoin, started once the
// first copy is flying, joins that waiting room as the Join button in the list does, and then picks another ship as above.
// A placed player starts in the hangar and the test presses Launch there, so it fails if the team screen opens, or if the ship launches
// without that.
// Both have the same Steam name, so the server adds a number to the second.
//
// With -localtestrestart added to both of those, both have to show the waiting room's countdown, which two players start.
// The first copy waits until the second flies its other ship, then asks the server to kill it. That has to put it straight
// back in base, with no escape pod and no death counted. It launches again, and that many seconds later it opens the main
// menu with Esc and presses M for Start the match. With -localtestautostart as well it doesn't, and the countdown has to
// start the match. The second copy marks itself away before that. Both have to start in the hangar and fly again after Launch, with no screen in between
// except "Match starting", out of the waiting room, with no more technology than their faction starts with and with the game's own
// rules, and on different teams, the first copy still on the first one. When the second leaves, its team has nobody left,
// so the first has to win the match, and leaves from the results screen.
// Only a private test server kills a player when asked.
//
// -localtestviews, added to -localtest with the newer home screen, clicks the middle mouse button once the test flies its
// other ship. Each click has to show the next view, first person, third person, the cockpit and first person again, without firing a
// missile, and each view stays for a few seconds for a picture. The first click comes from the mouse as the game reads it while
// the mouse steers, which is the default. Then V turns that steering off, and the others are the window message used without it.
// The other ship is one that has a cockpit (<ship model>cockpit.mdl in the art).
//
// -localtestlook, added to -localtest with the newer home screen, holds the right mouse button once the test flies its other
// ship, moves the mouse to look around, and lets go. It does that in first person, in third person, and in third person
// and the cockpit with the mouse moving the cursor instead of steering. Each time the view has to turn far from straight ahead while the
// ship keeps its heading, and has to glide back to straight ahead. In first person it also fires and throttles down
// meanwhile, and both have to work. In third person the ship has to be in the picture and keep its
// distance and its place there. For that the other ship is the shortest armed one with a cockpit that only end-game technology unlocks. It logs the headings and
// angles, and each view stays for a few seconds for a picture. The last one moves the Windows cursor, inside our window.
// The way the ship flies may not change either. After the first time in third person it also fires the guns, without a target and
// then at a miner in range that the server makes when asked. The shots have to go where the aim mark is. It saves a
// picture of both as "look aim *.bmp" in the folder it was started in.
//
// -localtestminer, added to -localtest with the newer home screen, asks the server for an empty miner in front of the test's
// other ship, and then to destroy it. The game has to show exactly three new cash boxes worth $500 each.
// Only a private test server does that when asked.
//
// -localtestpods, added to -localteststay with the old home screen and to -localtestjoin with the newer one, tests what podded
// players drop, which a waiting room has nothing of. The first copy starts a real match as -localtest does with the old home
// screen, waits in base as commander, and leaves after the second. The second joins that match and donates to the commander like
// everyone. It asks the server to kill it, has the pod destroyed too, launches again, picks up what it dropped and is podded again.
// Each lost ship has to leave its share of the timed payday and what was aboard as cash, and the message has to say that total. It
// saves pictures of the messages, the radar mark and the target label as "pods *.bmp" in the folder it was started in. The commander's money may never fall, and has to grow by one
// player's share less in exactly two paydays before a full one.
//
// -localtestcash, added to both copies with -localtestrestart and -localtestautostart, tests cash in cargo in the real match.
// The second copy has the server destroy miners and flies through the boxes with the autopilot. Its cash-only slots have to
// fill first, then a box has to stay in space as nothing is free, and then one has to go where a part was. It throws one out,
// and the first copy, brought there by the server, has to pick it up for the other team. Landing on a carrier has to keep the
// cash and docking has to bank it. Podded with new cash, it has to leave each piece and its share in space, pick some of that
// up in its next ship, and fly its next pod through its own cash without taking it. It leaves the game with cash aboard, which
// ends the match, so the first copy loses what it took.
// Only a private test server brings players and makes miners and carriers when asked.
//
// -localtestloot, added to the same two copies as -localtestpods and instead of that, tests the loot setting. The second copy
// docks with cash while the setting is on, and only the commander's money may go up by that. It switches the setting off in the
// main menu and docks with cash again, which has to stay its own and can be invested. Then it switches the setting on again.
// See tools/loot-test.ps1.
//
// -localtestbonus, added to the same two copies in the same way, tests that bonus cash never becomes normal money. The first
// copy keeps Team 2's bases and waits in base as commander. The second asks the server for cash, as nothing else gives any to
// it, and after each thing it does has to have exactly the normal money and bonus cash that the prices make it. It buys a ship with
// bonus cash, swaps it for one paid with both, sells that, buys a part with both, drops it in space, picks it up, docks,
// sells it, has donations of bonus cash refused, gives normal money, loses a ship and a pod, and changes to Team 2.
// See tools/bonus-test.ps1.
//
// -localtestkillbonus, added to the same two copies in the same way, tests the kill bonus on docked cash. The second copy has the
// server give it $300 that a player dropped and a kill count, and docks: with 1, 4, 8 and 16, changing the count after the cash
// is aboard and the loot setting in between. Its bonus cash has to grow by exactly the bonus. Then it docks with
// cash that it threw out and then dropped when podded, with a miner's boxes as well, which add nothing, and after losing its pod,
// which ends the bonus.
// See tools/kill-bonus-test.ps1.
//
// -localtestbonusleaks, added to the same two copies in the same way, tries other ways to turn bonus cash into normal money, and
// checks the money after each like -localtestbonus. The second copy pays a part with normal money, keeps it while it pays
// another with bonus cash, loses the first and sells the other. It pays missiles with bonus cash, uses them up, lands on a
// carrier, docks and sells them. It drops a part paid with bonus cash, which the first copy gets and sells. It throws out loot while
// it has bonus cash, and tries to throw out bonus cash. Then it leaves the game with a ship paid with bonus cash and joins it again.
// See tools/bonus-leak-test.ps1.
//
// -localtestupgrades starts a real match as -localtest does with the old home screen, which it needs. It asks the server for a
// pilot upgrade in base, which normal money can't buy. Twice it has the server give it cash that a player dropped, and docks:
// first with the loot setting on, then off. With what that brings it buys upgrades, in every way that has to work or be refused.
// It launches, is podded, and has the pod destroyed. Back in base it buys again, and has the server restart the match. In the
// new one it is killed back to base, buys once more, and has the server end the match. It leaves from the results screen.
// The server logs what it decided each time. Only a private test server does any of that when asked.
// See tools/upgrade-test.ps1.
//
// -localtestmagnet starts a real match the same way and launches. It lies still and has the server drop cash 200 away, which has
// to stay there. It docks, buys the cash magnet with bonus cash the server gives it, and launches again. Now such cash has to drift
// to the ship and end up aboard, while cash 500 away stays. Cash it throws out has to stay, and so does cash near it once it
// has no room left. Only a private test server drops cash when asked. See tools/magnet-test.ps1.
//
// -localtestscreens, with the old home screen, opens the classic screens for setting up a game and saves a picture of each as
// "screen *.bmp" in the folder it was started in: the game list, its filter and create windows, the team screen, the settings
// screen, the alliance menu with three teams, the team settings window, the briefing and the details list. It creates the game
// with the create window's own OK button. On the settings screen it types in the name and password boxes and logs whether they
// took it. Then it sends the server the message that screen sends, with another name and a password in it. Back at the old home
// screen at the end, it saves a picture of that too.
// -localtestscreensjoin is the second copy (run both with -multi), which joins that game from the old game list, has to be asked
// for the password, types it in that window and leaves from the team screen. The first copy waits for it.
//
// -localtestmatchend, added to both copies with -localtestrestart and -localtestautostart, has the server end the real match
// while both players are still in it. Both log the screen, the teams and the stage on the results screen. The first presses its
// button for the next waiting room, and the second waits until it goes there by itself. Both have to end up flying in a new waiting
// room of the same game, never on the team screen. It saves pictures of both. See tools/start-screens-test.ps1.
//
// -localtestpassword, added to the same two copies, tests a game with a name and a password. The first copy creates it as the newer home
// screen's create window does, and in the waiting room types another name and password in Game setup. Once the second copy has that
// game in its list, with a lock, it joins without a password, then with a wrong one, and has to be refused twice. The right one lets
// it in. With -localtestmatchend the next waiting room has to have both still. See tools/next-waiting-room-test.ps1, which starts
// the second copy after "name and password changed". It saves pictures as "next *.bmp".
//
// -localtestsetup, added to both copies with -localtestrestart, sets up the match while they are in the waiting room. Before the second
// copy joins, the first opens Game setup from the main menu (Esc, E) while flying. On the classic settings screen it chooses another map
// type, four teams and friendly fire, and on the classic team screen another faction and name for its team, Team 4 off, and Teams 2
// and 3 allied. It also asks the server to switch off Team 1, which has to be refused. Back has to lead to the waiting room. The server has
// to say all that, while the waiting room itself stays as it was. The second copy opens Game setup too. It may only have the
// Details button there, and Details has to show what was chosen without letting it change anything. Before the start the first copy
// opens Game setup again and locks the lobby and the teams. Both save pictures as "setup *.bmp" in the folder they were started in.
// The match has to have all of it, with Team 3 closed as nobody is on it, which ends the alliance. The first copy saves a
// picture of its details list. Nothing counts down, as three open teams need three players.
// Added to -localtestscreens, it changes the map type and the faction on the classic team screen, together with the name and password.
// See tools/game-setup-test.ps1 and tools/waiting-room-setup-test.ps1.
//
// -localtestcommand, added to -localteststay and -localtestjoin with -localtestrestart, tests who owns a game and who commands. The first
// copy creates the game but doesn't ask for a team until the second is on one, as if its computer were slower. So the second leads
// Team 1, and the first has to own the game all the same. The first puts the automatic start off, with the smallest team size. It
// passes the game on (Make Owner), and the second passes it back (#owner in the chat). The second hands Team 1 over and gets it back
// (Make Leader). Then it declines (#decline), so the first leads, and volunteers from the main menu (Esc, V). The second volunteers too
// (#command), gets Team 2, and chooses its faction and name in the game setup. The first starts the match, which has to have the first
// copy leading Team 1 and owning the game, and the second leading Team 2 with that faction. It saves pictures as "command *.bmp".
// See tools/owner-commander-test.ps1.
//
// -localtestteams, added to the same three options, tests who picks which team of the match. The first copy, whose player creates the game
// and leads Team 1, picks Team 2 in the main menu (Esc, T, 2), so the second leads Team 1. The second joins them as a friend (#join),
// and follows when the first picks any team and then Team 2 again, which the first volunteers for. Then the second lets go, and the first
// switches auto accept off (Esc, C, O). The second asks for Team 2 (#team 2), waits, and is accepted (Esc, C, A), then rejected (#reject).
// They ask again, which has to fail, and pick Team 1. The first declines, so that only the pick is left, and starts the match, which has
// to have the first copy on Team 2 and the second on Team 1. It saves pictures as "teams *.bmp". See tools/team-choice-test.ps1.
//
// -localtestready tests who is ready. Added to -localteststay or -localtestjoin with -localtestrestart, the second copy never says that it
// is. After the countdown the first says it in the main menu (Esc, Y), but one is too few for the automatic start, so the match waits. Then
// the first presses Start the match, and the match starts with it alone, while the second is on the team screen without a team. After that the
// second joins the match. With -localtest and the old home screen, the player of a classic game is away, and the server has to refuse
// to start it. It saves pictures as "ready *.bmp". See tools/ready-check-test.ps1. In all the other tests each copy says that it is ready.
//
// -localtestlooks, added to -localteststay and -localtestjoin with -localtestrestart and -localtestautostart, looks at other sectors. In the
// match, the second copy first looks at the other team's home while it flies, then docks and looks at its own home. The server puts the
// first copy there, out of the radar of the second's team, then into it and out again. Then the second shows its team a place ("look here").
// Neither copy judges what it gets.
//
// -localtestrandomize, with the old home screen, creates a classic game, joins Team 1 and never launches. On the team screen it saves a
// picture of the help text of the Balance / Flush button with the balance setting on Auto and on 1, and presses it with each. Then it
// switches to the modern buttons, saves pictures of them and their help texts, and presses each while the setting says the other. The
// server logs what it did. It saves pictures as "screen randomize-*.bmp". See tools/randomize-test.ps1.
//
// When the match after a waiting room starts, everyone is in the hangar without a click. With -localtestbriefing every copy then opens its
// briefing there and closes it after 3 seconds as a player does: the one that created the game with Esc, which must not open the menu, and
// the one that joined with a click. It saves a picture of the briefing before that, as "briefing
// creator.bmp" or "briefing joiner.bmp", and with -localtest and the old home screen "briefing classic.bmp" of the team screen's, which
// nobody skips. See tools/briefing-test.ps1.
//
// -localtestgamestart, added to -localteststay and -localtestjoin with -localtestrestart, plays the whole start of one game. The first copy
// creates it with the one-click Create game, sets up the match as with -localtestsetup, and volunteers (Esc, V). The second, started once
// the match is set up, picks Team 2 (Esc, T, 2), volunteers, which gives it that team, and chooses its faction and name. The first presses
// Start, and the second says that it is ready (Esc, Y), which nothing else does here. The match has to have the
// chosen settings and both commanders. The server ends it, and both go to the next waiting room, as with -localtestmatchend, which has to keep
// the settings for the next match. It saves the pictures of those tests and a few as "start *.bmp". See tools/game-start-test.ps1.
//
// -localtesttour, with -localtest and the old home screen (tools/tour.ps1), first waits at that classic home screen without signing
// in, until the file local-test-next appears in the folder the program was started in. It deletes the file, switches to the newer
// home screen and does what -localtest does there, with the classic screens at base. After flying the other ship it switches the
// new screens at base on, goes back to base, has to see the new hangar, and launches from it. Back at the home screen at the end it
// waits for local-test-next again, while the script takes pictures at a few window sizes, then closes.
//
// -localtestlobbystops creates no game. It waits at the newer home screen's game list until the lobby stops, then until the
// file local-test-next appears in the folder the program was started in, deletes it, and does what the button in the
// message does. That has to end at the game list again.
//
// Each step is logged as "Local test: <step> after <n> s", counted from when Windows started the program.
// A step that doesn't happen in time after the one before it (60 seconds for most) ends the
// test, and the program exits with code 1. See tools/local-test.ps1.
//
// Without -localtest none of this runs: IsOn() is false and every caller checks it.
//
//////////////////////////////////////////////////////////////////////////////

namespace LocalTest {
    enum Mode { modeFull, modeLeaveEarly, modeStay, modeJoin, modeLobbyStops, modeUpgrades, modeMagnet, modeScreens, modeScreensJoin };

    // From the command line. secondsRestart is 0 without -localtestrestart.
    void Enable(const ZString& strCore, Mode mode, float secondsRestart, bool bAutoStart, bool bViews, bool bLook, bool bMiner, bool bPods, bool bCash, bool bLoot, bool bBonus, bool bKillBonus, bool bBonusLeaks, bool bMatchEnd, bool bSetup);
    void EnableTour();              // -localtesttour, after Enable
    void EnableCommand();           // -localtestcommand, after Enable
    void EnableTeams();             // -localtestteams, after Enable
    void EnableReady();             // -localtestready, after Enable
    void EnableLooks();             // -localtestlooks, after Enable
    void EnableGameStart();         // -localtestgamestart, after Enable
    void EnableRandomize();         // -localtestrandomize, after Enable
    bool TestsRandomize();
    void EnableBriefing();          // -localtestbriefing, after Enable
    void EnablePassword();          // -localtestpassword, after Enable
    bool TestsPassword();
    void OnClassicBriefing(bool bClosing);  // each frame that the team screen shows its briefing, and when the match ends that
    void UseHomeScreen(bool bOld);  // which home screen is showing decides the steps
    bool IsOn();
    bool IsJoining();   // on, and joining the game another copy created
    bool CreatesGame(); // on, and creating a game of its own
    const ZString& GetCore();   // the one to create a game with

    // True for a literal loopback address (127.x.x.x or ::1) or an IPv4 address of one of this PC's own network
    // adapters, which is how the private lobby names the private server. Names, even "localhost", are refused.
    bool IsThisPC(const char* szAddress);

    // Creates a game with the test's core on a server on this PC. The lobby then makes us join it.
    // Returns false, and the test has failed, if there is no such server or core.
    bool CreateGame(int cCores, const StaticCoreInfo* pcores, int cServers, const ServerCoreInfo* pservers);

    // The game that another copy created, if it is in the game list yet.
    MissionInfo* FindGame();

    // For modeLobbyStops: true once, when another program has created the file local-test-next.
    bool MayGoBackToGames();

    // The step the test is waiting for, such as "joined mission".
    bool IsWaitingFor(const char* szStep);

    // Logs a step the first time it happens, if it is the one being waited for.
    void Step(const char* szStep);

    // Logs why, then closes the program, which exits with code 1.
    void Fail(const ZString& strReason);
    bool HasFailed();

    // The main menu's Start the match was chosen, and the server asked to start it.
    void OnStartAsked();

    // What the server said about the cash aboard our ship.
    void OnCash(CashEvent event, Money amount);

    // For modeScreens and modeScreensJoin.
    bool TakesScreens();
    extern const char* const c_szWindowGameName;    // typed in the create window
    extern const char* const c_szMessageGameName;   // sent to the server after that
    extern const char* const c_szGamePassword;
    float SecondsInStep();

    // For -localtestpassword: what the game is created with, and what Game setup makes of that.
    extern const char* const c_szCreatedGameName;
    extern const char* const c_szCreatedPassword;
    extern const char* const c_szSetupGameName;
    extern const char* const c_szSetupPassword;
    // As PictureStep below, after 3 seconds. These are named "next <name>.bmp".
    bool PasswordPictureStep(const char* szStep, const char* szName);

    // With -localtestsetup, the map type and the faction to choose instead of what they are now.
    bool SetsUp();
    extern const MapMakerID c_mmSetup;
    CivID GetOtherCiv();
    extern const char* const c_szSetupTeam;     // what the first copy names its team

    // For -localtestcommand: the copy that creates the game waits in it without a team until the other copy is on one.
    bool IsSlowToJoin();
    bool MayBePlaced();
    CivID GetCivForTeam2();     // the one to choose, other than Team 1's and what it is now
    extern const char* const c_szCommandTeam;   // and the name
    void SaveCommandPicture(const char* szName);

    // As PictureStep below, for the game setup over a waiting room. These are named "setup <name>.bmp".
    bool SetupPictureStep(const char* szStep, const char* szName);

    // Once this step has waited that long: saves "screen <name>.bmp", and takes the step. Returns whether it did.
    bool PictureStep(const char* szStep, const char* szName, float secondsWait = 2.0f);

    // Types in a box as the keyboard does, in place of what is there, and logs what came of it.
    void Type(const char* szBox, EditPane* pedit, const char* szText);

    // Called once a frame: notices steps, launches from base, leaves the game, closes at the end, checks the time limit.
    void OnFrame();

    // Called as the program ends; exits with code 1 if the test failed or never finished.
    void OnTerminate();
}

#endif
