#include "pch.h"
#include "regkey.h"
#include "training.h"
#include "valuetransform.h"

#include "CreateGameDialog.h"

#include "ui.h"
#include "downloader.h"
#include "localtest.h"
#include "lobbyfile.h"
#include "serverpings.h"
#include "basescreen.h"
#include "loadoutscreen.h"
#include "homewindows.h"
#include <newscreens.h>
#include <serverversion.h>

#include <atomic>
#include <regex>
#include <map>
#include <sstream>
#include <thread>
#include <future>

extern bool CheckNetworkDevices(ZString& strDriverURL);

//KGJV test
#define ENABLE3DINTROSCREEN

class ErrorState : public UiState {
    using UiState::UiState;
};
class NoErrorState : public ErrorState {
public:
    NoErrorState() :
        ErrorState("No")
    {}
};
class YesErrorState : public ErrorState {
public:
    YesErrorState(std::string message) :
        ErrorState("Yes", {
            { "Message", TypeExposer<TRef<StringValue>>::Create(new ModifiableString(message.c_str())) }
        })
    {}
};

class LoggedOutState : public UiState {
private:
    TRef<UiStateValue> m_stateError;

public:
    LoggedOutState(UiStateValue* stateError, IEventSink* sinkLogin) :
        m_stateError(stateError),
        UiState("Logged out", {
            { "Has error", TypeExposer<TRef<UiStateValue>>::Create(stateError) },
            { "Login", TypeExposer<TRef<IEventSink>>::Create(sinkLogin) }
        })
    {
    }

    TRef<UiStateValue> GetHasError() {
        return Get<TRef<UiStateValue>>("Has error");
    }
};

class LoggingInState : public UiState {
public:
    LoggingInState() :
        UiState("Logging in", {
            { "Step number", TypeExposer<TRef<Number>>::Create(new ModifiableNumber(0.0f)) },
            { "Step message", TypeExposer<TRef<StringValue>>::Create(new ModifiableString("")) },
            //{ "Step number", (TRef<Number>)new ModifiableNumber(0.0f) },
            //{ "Step message", (TRef<StringValue>)new ModifiableString("") }
        })
    {
    }

    void SetStep(int step, std::string message) {
        debugf("Introscreen login step: %s\n", message.c_str());

        ((ModifiableNumber*)(Number*)Get<TRef<Number>>("Step number"))->SetValue((float)step);
        ((ModifiableString*)(StringValue*)Get<TRef<StringValue>>("Step message"))->SetValue(message.c_str());
    }
};

// What to tell a player who can't join or create a game.
struct JoinProblem {
    ZString strTitle;
    ZString strMessage;
    bool    bWrongPassword = false;

    static JoinProblem Joining(const ZString& strMessage) {
        return { "Couldn't join this game", strMessage };
    }

    static JoinProblem Creating(const ZString& strMessage) {
        return { "Couldn't create your game", strMessage };
    }

    // The player chose a locked game, or the list wasn't up to date.
    static JoinProblem PasswordNeeded() {
        JoinProblem problem = { "This game has a password", "Type it below, then choose Retry." };
        problem.bWrongPassword = true;
        return problem;
    }

    static JoinProblem GameGone() {
        return Joining("This game has ended. Choose another game, or create your own.");
    }

    static JoinProblem LobbyLost() {
        return { "Connection lost", "The connection to the lobby was lost. Go back to the games to connect again." };
    }

    // The game server was reached, but then its connection dropped.
    static JoinProblem ServerLost(bool bCreating) {
        return bCreating
            ? Creating("The connection to the server was lost. Try again, or choose another server.")
            : Joining("The connection to this game's server was lost. Try again, or choose another game.");
    }

    // The server went away after the lobby asked it to create the game.
    static JoinProblem ServerStopped() {
        return Creating("The server stopped before your game was ready. Choose another server and try again.");
    }

    // The game server answered, but won't let the player into the game. JoinMission in FedSrv.CPP sends these.
    static JoinProblem FromRefusal(DelPositionReqReason reason) {
        switch (reason) {
        case DPR_BadPassword: {
            JoinProblem problem = Joining("That password isn't right. Check it and try again.");
            problem.bWrongPassword = true;
            return problem;
        }
        case DPR_NoMission:
        case DPR_ServerPaused: // sent while the game is over
            return GameGone();
        case DPR_GameFull:
            return Joining("This game is full. Try again when someone has left, or choose another game.");
        case DPR_LobbyLocked:
            return Joining("This game is locked, so nobody else can join. Please choose another game.");
        case DPR_NoJoiners:
            return Joining("This game has started and isn't taking new players. Please choose another game.");
        case DPR_InvalidRank:
            return Joining("This game is for players of a different rank. Please choose another game.");
        case DPR_OutOfLives:
            return Joining("You have no lives left in this game. Please choose another game.");
        case DPR_Banned:
            return Joining("You were removed from this game, so you can't join it again. Please choose another game.");
        case DPR_PrivateGame:
            return Joining("This game is private, and you aren't on its list of players. Please choose another game.");
        case DPR_DuplicateLogin:
            return Joining("Someone in this game is already using your name. Please choose another game.");
        default:
            return Joining("This game didn't let you in. Please choose another game.");
        }
    }

    // One-click Create game found no server to use. Those of another version don't count.
    static JoinProblem NoServer() {
        return Creating(GetNoServerText());
    }

    static JoinProblem NoServerWithDefaultCore() {
        return Creating("No server has the usual rule set right now. Go back to the games, then choose Options under Create game to pick another.");
    }

    static JoinProblem ServersFull() {
        return Creating("Every server is full right now. Join a game, or try again in a moment.");
    }

    // Takes the text that OnLogonGameServerFailed gives. The lobby has one answer for a full server and for a game that is
    // gone, but it also tells us when a game goes, so bGameListed says which it is.
    static JoinProblem FromReason(const char* szReason, bool bCreating, bool bGameListed) {
        ZString strReason(szReason ? szReason : "");

        if (strReason == c_szNoServerToCreateGame) {
            return Creating("The server you chose isn't available any more. Choose another server and try again.");
        }
        if (strReason == c_szNoRoomOnServer) {
            return bGameListed
                ? Joining("The server for this game is full. Try again when someone has left, or choose another game.")
                : GameGone();
        }
        if (strReason == c_szCantConnectToServer) {
            return bCreating
                ? Creating("The server can't be reached. Check your internet connection, or choose another server.")
                : Joining("The server for this game can't be reached. Check your internet connection, or choose another game.");
        }

        // Anything else is from the game server. These are parts of texts in src/FedSrv: FedSrv.CPP and CSteamValidation.cpp.
        static const char* const c_szSteam = "The server couldn't check your Steam account. Restart Steam, then try again.";
        static const char* const c_szOther = "The server didn't let you in. Try again, or choose another server.";
        static const struct { const char* szPart; const char* szMessage; } c_serverReasons[] = {
            { "failed a DRM check", "The server couldn't check your game files. In Steam, verify the files of the game, then try again." },
            { "begin authorization", c_szSteam },
            { "waiting for Authorization", c_szSteam },
            { "ticket", c_szSteam },
            { "connected to steam", c_szSteam },
            { "logged in elsewhere", c_szSteam },
            { "VAC has been unable", c_szSteam },
            { "banned for this game", "Your Steam account is banned from this game." },
            { "Sorry Charlie", c_szOther },
            { "Unknown response code", c_szOther },
            { "<bug>", c_szOther }, // src/clintlib/appmsg.cpp
        };
        ZString strMessage = strReason.IsEmpty() ? ZString(c_szOther) : strReason;
        for (const auto& known : c_serverReasons) {
            if (strReason.Find(known.szPart) != -1) {
                strMessage = known.szMessage;
                break;
            }
        }
        return bCreating ? Creating(strMessage) : Joining(strMessage);
    }
};

// Why the last join failed, with an action that tries again and one that goes back to the game list.
class JoinErrorState : public UiState {
public:
    JoinErrorState(const JoinProblem& problem, std::function<void(ZString)> fnRetry, std::function<bool()> fnBack) :
        UiState("Yes", {
            { "Title", TypeExposer<std::string>::Create(std::string(problem.strTitle)) },
            { "Reason", TypeExposer<std::string>::Create(std::string(problem.strMessage)) },
            { "Reason is incorrect password", BooleanExposer::CreateStatic(problem.bWrongPassword) },
            { "Back to games", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink(fnBack)) },
            { "Retry", TypeExposer<TRef<TEvent<ZString>::Sink>>::Create(new CallbackValueSink<ZString>([fnRetry](ZString strPassword) {
                fnRetry(strPassword);
                return true;
            })) }
        })
    {}
};

// What the layout shows over the game list. It only knows "Joining" and "Idle"; a failed join is "Idle" with an error.
class JoinIdleState : public UiState {
public:
    JoinIdleState(const std::shared_ptr<UiState>& error) :
        UiState("Idle", {
            { "Has error", TypeExposer<TRef<UiStateValue>>::Create(new UiStateValue(error)) }
        })
    {}
};

// Games are named by cookie because the lobby can remove a MissionInfo at any time.
// With bPlaceMe the server chooses the team. Otherwise the player does, on the team screen.
typedef std::function<void(DWORD dwCookie, const ZString& strPassword, bool bPlaceMe)> JoinFunction;

typedef std::function<void(const ServerCoreInfo& server, const StaticCoreInfo& core, const ZString& strGameName, const ZString& strPassword)> CreateGameFunction;

// The rules a new game uses unless the player chooses others
static const char* const c_szDefaultCore = "PCore016";

static bool IsDefaultCore(const StaticCoreInfo& core) {
    return _stricmp(core.cbIGCFile, c_szDefaultCore) == 0;
}

class LoginHelper;
class LoggedInState : public UiState {
private:
    JoinFunction m_fnJoin;
    CreateGameFunction m_fnCreate;
    std::map<DWORD, ZString> m_locked; // the names of the listed games that have a password
    // the message about the last failed join, while it shows
    ZString m_strJoinError;
    std::function<void(ZString)> m_fnRetry;
    Time m_timeJoinFailed;

    void SetJoinState(const std::shared_ptr<UiState>& state) {
        ((UiStateModifiableValue*)(UiStateValue*)Get<TRef<UiStateValue>>("Join mission state"))->SetValue(state);
    }

public:
    // sinkCreateNow is the one-click Create game, which chooses everything itself.
    // For previews: bListAtEnd shows the end of the game list at first, bCreateGameOpen starts with that window open, and
    // szButtonLook "hover" or "pressed" starts the Create game and Training buttons and the Options link with that look,
    // and szLinkLook the Choose team links
    LoggedInState(IEventSink* sinkLogout, IEventSink* sinkCreateGame, IEventSink* sinkCreateNow, JoinFunction fnJoin, CreateGameFunction fnCreate,
        bool bListAtEnd = false, bool bCreateGameOpen = false, const char* szButtonLook = "",
        const char* szLinkLook = "") :
        m_fnJoin(fnJoin),
        m_fnCreate(fnCreate),
        UiState("Logged in", {
            { "Default game name", TypeExposer<std::string>::Create(std::string(trekClient.GetDefaultGameName())) },
            { "Game list starts at end", TypeExposer<bool>::Create(bListAtEnd) },
            { "Create game starts open", TypeExposer<bool>::Create(bCreateGameOpen) },
            { "Buttons start look", TypeExposer<std::string>::Create(szButtonLook) },
            { "Choose team start look", TypeExposer<std::string>::Create(szLinkLook) },
            { "Join mission state", TypeExposer<TRef<UiStateValue>>::Create(new UiStateModifiableValue(
                std::make_shared<JoinIdleState>(std::make_shared<NoErrorState>()))) },
            { "Mission list", TypeExposer<TRef<ContainerList>>::Create(new ContainerList({})) },
            { "Server list", TypeExposer<TRef<ContainerList>>::Create(new ContainerList({})) },
            { "Core list", TypeExposer<TRef<ContainerList>>::Create(new ContainerList({})) },
            { "Logout", TypeExposer<TRef<IEventSink>>::Create(sinkLogout) },
            { "Create mission dialog", TypeExposer<TRef<IEventSink>>::Create(sinkCreateGame) },
            { "Create mission now", TypeExposer<TRef<IEventSink>>::Create(sinkCreateNow) },
            // An event can only carry three texts (src/ui/ns_event.hpp), so a password comes after the name, on a line of its own.
            { "Create mission", TypeExposer<TRef<TEvent<ZString, ZString, ZString>::Sink>>::Create(new CallbackValueSink<ZString, ZString, ZString>([this](ZString serverName, ZString coreName, ZString nameAndPassword) {
                const int iLine = nameAndPassword.Find('\n');
                const ZString missionName = iLine == -1 ? nameAndPassword : nameAndPassword.Left(iLine);
                const ZString password = iLine == -1 ? ZString() : nameAndPassword.RightOf(iLine + 1);
                auto server = this->FindServer(serverName);
                auto core = this->FindCore(coreName);

                // The layout only enables its button when this is all right. A game server can't handle a longer name.
                if (!server || !core || !ServerHasCore(server, core) || missionName.IsEmpty() || missionName.GetLength() >= c_cbGameName
                    || password.GetLength() >= c_cbGamePassword) {
                    debugf("Home: not creating a game, because the choices aren't complete\n");
                    return true;
                }

                m_fnCreate(server->Get<ServerCoreInfo>("ServerCoreInfo"), core->Get<StaticCoreInfo>("StaticCoreInfo"), missionName, password);
                return true;
            })) },
            { "Server has core", TypeExposer<std::function<TRef<Boolean>(const TRef<StringValue>&, const TRef<StringValue>&)>>::Create([this](const TRef<StringValue>& server_name, const TRef<StringValue>& core_name) {

                return new TransformedValue2<bool, ZString, ZString>([this](ZString server_name, ZString core_name) {
                    auto server = this->FindServer(server_name);
                    auto core = this->FindCore(core_name);

                    return server && core && ServerHasCore(server, core);
                }, server_name, core_name);
            }) },
            // The server to use: the one the player clicked, or else the only one there is. Empty if there is neither.
            { "Chosen server", TypeExposer<std::function<TRef<StringValue>(const TRef<StringValue>&)>>::Create([this](const TRef<StringValue>& clicked_server) {
                return new TransformedValue<ZString, ZString>([this](ZString clicked_server) {
                    const auto& servers = Get<TRef<ContainerList>>("Server list")->GetList();
                    if (clicked_server.IsEmpty() && servers.size() == 1) {
                        return servers.front()->GetString("Name")->GetValue();
                    }
                    return clicked_server;
                }, clicked_server);
            }) },
            // The core to use: the one the player clicked, or else the default if the server has it. Empty if there is neither.
            { "Chosen core", TypeExposer<std::function<TRef<StringValue>(const TRef<StringValue>&, const TRef<StringValue>&)>>::Create([this](const TRef<StringValue>& server_name, const TRef<StringValue>& clicked_core) {
                return new TransformedValue2<ZString, ZString, ZString>([this](ZString server_name, ZString clicked_core) {
                    auto server = this->FindServer(server_name);
                    if (clicked_core.IsEmpty() && server) {
                        for (const auto& core : Get<TRef<ContainerList>>("Core list")->GetList()) {
                            if (IsDefaultCore(core->Get<StaticCoreInfo>("StaticCoreInfo")) && ServerHasCore(server, core)) {
                                return core->GetString("Name")->GetValue();
                            }
                        }
                    }
                    return clicked_core;
                }, server_name, clicked_core);
            }) }
        })
    {}

    void SetJoining(std::function<bool()> fnCancel = []() { return true; }) {
        m_strJoinError = "";
        SetJoinState(std::make_shared<UiState>("Joining", std::map<std::string, std::shared_ptr<Exposer>>{
            { "Cancel", TypeExposer<TRef<IEventSink>>::Create(new CallbackSink(fnCancel)) },
        }));
    }

    void SetJoinFailed(const JoinProblem& problem, std::function<void(ZString)> fnRetry, std::function<bool()> fnBack) {
        m_strJoinError = problem.strTitle + ": " + problem.strMessage;
        m_fnRetry = fnRetry;
        m_timeJoinFailed = Time::Now();
        SetJoinState(std::make_shared<JoinIdleState>(std::make_shared<JoinErrorState>(problem, fnRetry, fnBack)));
    }

    void SetJoinIdle() {
        m_strJoinError = "";
        SetJoinState(std::make_shared<JoinIdleState>(std::make_shared<NoErrorState>()));
    }

    bool IsJoining() {
        return Get<TRef<UiStateValue>>("Join mission state")->GetValue()->GetName() == "Joining";
    }

    static bool ServerHasCore(const TRef<UiObjectContainer>& server, const TRef<UiObjectContainer>& core) {
        return (server->Get<ServerCoreInfo>("ServerCoreInfo").dwCoreMask & core->Get<uint32>("Bitmask")) != 0;
    }

    TRef<UiObjectContainer> FindCore(ZString coreName) {
        auto listCores = Get<TRef<UiList<TRef<UiObjectContainer>>>>("Core list")->GetList();

        auto current_iterator = listCores.begin();

        while (current_iterator != listCores.end()) {
            ZString current_core_name = (*current_iterator)->Get<TRef<StringValue>>("Name")->GetValue();

            if (coreName == current_core_name) {
                return *current_iterator;
            }

            ++current_iterator;
        }

        return nullptr;
    }

    TRef<UiObjectContainer> FindServer(ZString name) {
        auto listCores = Get<TRef<UiList<TRef<UiObjectContainer>>>>("Server list")->GetList();

        auto current_iterator = listCores.begin();

        while (current_iterator != listCores.end()) {
            ZString current_name = (*current_iterator)->Get<TRef<StringValue>>("Name")->GetValue();

            if (name == current_name) {
                return *current_iterator;
            }

            ++current_iterator;
        }

        return nullptr;
    }

    // What the create window's Create button does, with the server that it chooses by itself.
    void PressCreate(const ZString& strGameName, const ZString& strPassword) {
        const auto& servers = Get<TRef<ContainerList>>("Server list")->GetList();
        if (servers.empty()) {
            LocalTest::Fail("there is no server to create a game on");
            return;
        }
        Get<TRef<TEvent<ZString, ZString, ZString>::Sink>>("Create mission")->OnEvent(nullptr, servers.front()->GetString("Name")->GetValue(),
            trekClient.CfgGetCoreName(c_szDefaultCore), strGameName + "\n" + strPassword);
    }

    // Does what the layout's Join button does for a game in the list.
    void PressJoin(DWORD dwCookie, const ZString& strPassword = "") {
        for (const auto& mission : Get<TRef<ContainerList>>("Mission list")->GetList()) {
            if (mission->Get<DWORD>("Cookie") == dwCookie) {
                TRef<TEvent<ZString>::Sink> psink = mission->Get<TRef<TEvent<ZString>::Sink>>("Join");
                psink->OnEvent(nullptr, strPassword);
                return;
            }
        }
    }

    // For -localtest: the message about a failed join once it has shown for a second, or nothing.
    ZString GetJoinError() const {
        return Time::Now() - m_timeJoinFailed >= 1.0f ? m_strJoinError : ZString();
    }

    // Does what the layout's Retry button does.
    void PressRetry(const ZString& strPassword) {
        auto fnRetry = m_fnRetry; // it takes this message away
        fnRetry(strPassword);
    }

    // Does what the layout's Create game button does.
    void PressCreateGame() {
        Get<TRef<IEventSink>>("Create mission now")->OnEvent(nullptr);
    }

    void SetMissionList(List* plist) {
        std::list<TRef<UiObjectContainer>> result;
        auto current_modifiablelist = Get<TRef<UiList<TRef<UiObjectContainer>>>>("Mission list");
        auto current_list = current_modifiablelist->GetList();

        ItemID pitem = plist->GetItem(0);
        auto current_iterator = current_list.begin();
        int i = 0;
        /* For now, disable compare and just delete/add everything
        while (pitem && current_iterator != current_list.end()) {
            MissionInfo* game = (MissionInfo*)pitem;
            TRef<UiObjectContainer> current_entry = *current_iterator;
            {
                //compare
            }

            pitem = plist->GetNext(pitem);
            ++current_iterator;

        }
        */

        //remove entries
        while (current_iterator != current_list.end()) {
            current_modifiablelist->Remove(i);
            ++current_iterator;
        }
         
        //add entries
        std::map<DWORD, ZString> locked;
        while (pitem) {
            MissionInfo* game = (MissionInfo*)pitem;
            if (game->HasPassword()) {
                locked[game->GetCookie()] = game->Name();
                auto known = m_locked.find(game->GetCookie());
                if (known == m_locked.end() || strcmp(known->second, game->Name()) != 0) // new here, or renamed
                    debugf("Home: game \"%s\" is listed with a lock\n", game->Name());
            }

            Time timeApplicationStart = GetWindow()->GetTimeStart();
            TRef<Number> pTimeSinceApplicationStart = GetWindow()->GetTime();

            TRef<Number> pTimeMisisonInProgress;
            if (game->InProgress()) {
                float secondsOffset = game->StartTime() - timeApplicationStart;

                pTimeMisisonInProgress = NumberTransform::Subtract(
                    pTimeSinceApplicationStart,
                    new Number(secondsOffset)
                );
            }
            else {
                pTimeMisisonInProgress = new Number(0.0f);
            }

            JoinFunction fnJoin = m_fnJoin;
            DWORD dwCookie = game->GetCookie();

            current_modifiablelist->Insert(i, new UiObjectContainer({
                { "Join", TypeExposer<TRef<TEvent<ZString>::Sink>>::Create(new CallbackValueSink<ZString>([fnJoin, dwCookie](ZString strPassword) {
                    fnJoin(dwCookie, strPassword, true);
                    return true;
                })) },
                { "Join and choose team", TypeExposer<TRef<TEvent<ZString>::Sink>>::Create(new CallbackValueSink<ZString>([fnJoin, dwCookie](ZString strPassword) {
                    fnJoin(dwCookie, strPassword, false);
                    return true;
                })) },
                { "Cookie", TypeExposer<DWORD>::Create(dwCookie) },
                { "Name", StringExposer::CreateStatic(game->Name()) },
                { "Player count", NumberExposer::CreateStatic((float)game->NumPlayers()) },
                { "Player noat count", NumberExposer::CreateStatic((float)game->NumNoatPlayers()) },
                { "Max player count", NumberExposer::CreateStatic((float)game->MaxPlayers()) },
                { "Is in progress", BooleanExposer::CreateStatic(game->InProgress()) },
                { "Has password", BooleanExposer::CreateStatic(game->HasPassword()) },
                { "Time in progress", NumberExposer::Create(pTimeMisisonInProgress) },
                { "Server name", StringExposer::CreateStatic(game->GetMissionDef().szServerName) },
                { "Core name", StringExposer::CreateStatic(trekClient.CfgGetCoreName(game->GetIGCStaticFile())) },

                { "Has goal conquest", BooleanExposer::CreateStatic(game->GoalConquest()) },
                { "Has goal territory", BooleanExposer::CreateStatic(game->GoalTerritory()) },
                { "Has goal prosperity", BooleanExposer::CreateStatic(game->GoalProsperity()) },
                { "Has goal artifacts", BooleanExposer::CreateStatic(game->GoalArtifacts()) },
                { "Has goal flags", BooleanExposer::CreateStatic(game->GoalFlags()) },
                { "Has goal deathmatch", BooleanExposer::CreateStatic(game->GoalDeathMatch()) },
                { "Has goal countdown", BooleanExposer::CreateStatic(game->GoalCountdown()) },
            }));
            pitem = plist->GetNext(pitem);
            ++i;
        }
        m_locked = locked;
    }

    void SetCoreList(int count, StaticCoreInfo* plist) {
        std::list<TRef<UiObjectContainer>> result;
        auto current_modifiablelist = Get<TRef<UiList<TRef<UiObjectContainer>>>>("Core list");
        auto current_list = current_modifiablelist->GetList();

        auto current_iterator = current_list.begin();
        int i = 0;

        //remove entries
        while (current_iterator != current_list.end()) {
            current_modifiablelist->Remove(i);
            ++current_iterator;
        }

        //add entries
        for (i = 0; i < count; ++i) {
            StaticCoreInfo pitem = plist[i];

            // the default goes first, so it is in view when it is already chosen
            current_modifiablelist->Insert(IsDefaultCore(pitem) ? 0 : i, new UiObjectContainer({
                { "Name", StringExposer::CreateStatic(trekClient.CfgGetCoreName(pitem.cbIGCFile)) },
                { "Bitmask", TypeExposer<uint32>::Create(1 << i) },
                { "StaticCoreInfo", TypeExposer<StaticCoreInfo>::Create(pitem) }
            }));
        }
    }

    void SetServerList(int count, ServerCoreInfo* plist) {
        std::list<TRef<UiObjectContainer>> result;
        auto current_modifiablelist = Get<TRef<UiList<TRef<UiObjectContainer>>>>("Server list");
        auto current_list = current_modifiablelist->GetList();

        auto current_iterator = current_list.begin();
        int i = 0;

        //remove entries
        while (current_iterator != current_list.end()) {
            current_modifiablelist->Remove(i);
            ++current_iterator;
        }

        //add entries
        for (i = 0; i < count; ++i) {
            ServerCoreInfo pitem = plist[i];

            uint32 bitmaskServer = (uint32)pitem.dwCoreMask;

            current_modifiablelist->Insert(i, new UiObjectContainer({
                { "Name", StringExposer::CreateStatic(pitem.szName) },
                { "ServerCoreInfo", TypeExposer<ServerCoreInfo>::Create(pitem) }
            }));
        }
    }
};

// Signs in to the lobby and keeps the home screen's state. Everything here runs on the main thread, except ConnectToLobby:
// it can block for 30 seconds, so it runs on its own thread and OnFrame picks up the result.
class LoginHelper : public IClientEventSink {
private:
    TRef<UiStateModifiableValue> m_state;
    TRef<IClientEventSink>      m_pClientEventSink;
    TRef<IEventSink>            m_pServerlistChangedSink;

    TRef<CreateGameDialogPopup> m_pcreateDialog;

    ZString m_strCharacterName;
    std::shared_ptr<DownloadHandle> m_pConfigDownload;
    std::future<void> m_connecting;

    bool m_bWaitingForLobby = false; // connected, but not signed in yet
    Time m_timeWaitingForLobby;

    bool m_bAutoLoginTried = false;
    bool m_bLocalTestWentBack = false;

    // Set by a failed sign-in and by Back. It outlives this screen, so coming back home doesn't sign in either.
    static bool s_bWaitForPlayer;

    // A player who joins a game stays signed in to the lobby, so the home screen is ready as soon as they come back.
    bool m_bKeepLobby = false;
    static bool s_bLobbyKept;
    // What the lobby sent last, to show until it answers again.
    static std::vector<StaticCoreInfo> s_cores;
    static std::vector<ServerCoreInfo> s_servers; // only those that let this version in

    DWORD m_dwCookieJoining = 0;
    bool m_bCreating = false; // the game being joined is one the player is creating
    bool m_bPasswordSent = false;

    // For the one-click Create game. Null unless there is more than one server to choose from.
    std::shared_ptr<ServerPings> m_pServerPings;
    bool m_bChoosingServer = false; // Create game was pressed, and OnFrame goes on once the pings are in

    // The server chooses the team, so the player goes from this screen straight into a running game.
    bool m_bPlaceMe = false;        // asked for with this join
    bool m_bPlacing = false;        // in the game, and waiting for a team or for the world
    bool m_bHoldingPlacement = false;   // -localtestcommand: in the game, and not asking for a team yet
    Time m_timePlacing;

public:
    static constexpr float c_secondsPlacingTimeout = 20.0f;

    static const int STEP_CONFIG_DOWNLOAD = 1;
    static const int STEP_CONFIG_READ = 2;
    static const int STEP_LOBBY_LOGIN = 3;
    static const int STEP_LOBBY_MISSIONLIST = 4;

    static constexpr float c_secondsLobbyTimeout = 30.0f;

    LoginHelper() :
        m_state(new UiStateModifiableValue(std::make_shared<LoggedOutState>(new UiStateValue(std::make_shared<NoErrorState>()), GetLoginSink())))
    {
        m_pClientEventSink = IClientEventSink::CreateDelegate(this);
        trekClient.GetClientEventSource()->AddSink(m_pClientEventSink);

        // The lobby can be gone by now. Then this is like starting the program, and OnFrame signs in.
        bool bLobbyKept = s_bLobbyKept;
        s_bLobbyKept = false;
        if (bLobbyKept && trekClient.m_fmLobby.IsConnected() && trekClient.LoggedOnToLobby()) {
            m_bAutoLoginTried = true;
            ShowLoggedIn();
            debugf("Home: back from a game, still signed in, %d games listed\n", trekClient.GetMissionList()->GetCount());
            // servers can have come or gone during the game; OnServersList compares
            trekClient.BaseClient::ServerListReq();
        }
    }

    ~LoginHelper() {
        Close();
    }

    // Stops a sign-in at any point and leaves the lobby. Nothing touches the network or the screen afterwards.
    void Close() {
        if (m_pClientEventSink) {
            trekClient.GetClientEventSource()->RemoveSink(m_pClientEventSink);
            m_pClientEventSink = nullptr;
        }
        m_bAutoLoginTried = true;
        if (trekClient.m_fm.IsJoining()) {
            trekClient.CancelJoin();
        }
        LeaveLobby();
    }

    // Call this when the player is in a game and this screen is about to go away.
    void KeepLobbyForGame() {
        m_bKeepLobby = s_bLobbyKept = IsLoggedIn() && trekClient.m_fmLobby.IsConnected();
    }

    // The classic home screen leaves the lobby, so there is nothing to come back to.
    static void ForgetKeptLobby() {
        s_bLobbyKept = false;
    }

    // Signing in (which can download the lobby's address), or on the way into a game.
    bool IsBusy() {
        return IsLoggingIn() || m_bChoosingServer || m_bPlacing || m_bHoldingPlacement
            || IsJoining();
    }

    void LeaveLobby() {
        m_pConfigDownload = nullptr;
        m_bWaitingForLobby = false;
        m_bChoosingServer = false;

        if (m_connecting.valid()) {
            debugf("Home: sign-in cancelled\n");
            trekClient.m_fmLobby.SetCancelJoin(true);
            FinishConnecting();
            trekClient.m_fmLobby.SetCancelJoin(false);
        }

        if (m_pServerlistChangedSink) {
            trekClient.GetMissionList()->GetChangedEvent()->RemoveSink(m_pServerlistChangedSink);
            m_pServerlistChangedSink = nullptr;
        }

        if (!m_bKeepLobby) {
            trekClient.DisconnectLobby();
        }
    }

    // Waits for the thread, then gives the lobby connection back to the main thread.
    void FinishConnecting() {
        m_connecting.get();
        trekClient.SetLobbyBusy(false);
    }

    TRef<IEventSink> GetLoginSink() {
        return new CallbackSink([this]() {
            // the player pressed PLAY
            s_bWaitForPlayer = false;
            this->Login();
            return true;
        });
    }

    TRef<IEventSink> GetLogoutSink() {
        return new CallbackSink([this]() {
            this->Logout();
            return true;
        });
    }

    TRef<UiStateValue> GetState() {
        return m_state;
    }

    bool IsLoggingIn() {
        return m_state->GetValue()->GetName() == "Logging in";
    }

    void SetLoginStep(int step, const std::string& message) {
        m_state->GetValue()->as<LoggingInState>()->SetStep(step, message);
    }

    void SetLoginError(std::string message) {
        debugf("Introscreen login error: %s\n", message.c_str());
        s_bWaitForPlayer = true;
        LeaveLobby();
        m_state->SetValue(std::make_shared<LoggedOutState>(new UiStateValue(std::make_shared<YesErrorState>(message)), this->GetLoginSink()));
    }

    void Logout() {
        if (m_state->GetValue()->GetName() != "Logged in") {
            ZAssert(false);
            return;
        }

        s_bWaitForPlayer = true;
        LeaveLobby();
        m_state->SetValue(std::make_shared<LoggedOutState>(new UiStateValue(std::make_shared<NoErrorState>()), this->GetLoginSink()));
    }

    void Login() {
        if (m_state->GetValue()->GetName() != "Logged out") {
            ZAssert(false);
            return;
        }

        m_state->SetValue(std::make_shared<LoggingInState>());
        SetLoginStep(STEP_CONFIG_DOWNLOAD, "Downloading configuration file");

        ZString name = trekClient.GetSavedCharacterName();

        // BT - Steam - User is logged into steam, and has a steam profile name
        // The steam reviewer was somehow launching the game with steam authorization but no persona name. If 
        // there is an player name, then the server rejects the user as a hacker with a DPlay error. 
        bool isUserLoggedIntoSteamWithValidPlayerName = SteamUser() != nullptr && strlen(name) > 0;

        if (isUserLoggedIntoSteamWithValidPlayerName == false)
        {
            SetLoginError("Invalid user supplied by Steam");
            return;
        }

        // BT - STEAM - Add players callsign and token.
        GetWindow()->WaitForSteamGroup();
        CallsignTagInfo callSignTagInfo;
        m_strCharacterName = callSignTagInfo.Render(name);

        std::string configPath = GetLobbyConfigPath();

        if (LocalTest::IsOn() && ZString(configPath.c_str()).Find("http://") != -1) {
            // -localtest never downloads; the lobby has to be named in a file on this PC
            LocalTest::Fail("Online.ConfigFile is an address, not a file on this PC");
            SetLoginError("-localtest needs Online.ConfigFile to be a file on this PC.");
            return;
        }

        if (ZString(configPath.c_str()).Find("http://") == -1)
        {
            ConnectToLobby(configPath.c_str(), "Using local lobby configuration. Reading lobby configuration");
        }
        else {
            m_pConfigDownload = Downloader().Download(configPath);
        }
    }

    void ConnectToLobby(PathString pathLocalConfig, std::string strStepMessage) {
        SetLoginStep(STEP_CONFIG_READ, strStepMessage);
        trekClient.GetCfgInfo().Load(pathLocalConfig);

        // without an address the network code would look for any lobby nearby
        if (trekClient.GetCfgInfo().strPublicLobby.IsEmpty()) {
            SetLoginError(GetNoLobbyText());
            return;
        }

        // -localtest only ever talks to a lobby on this PC, so check before connecting
        if (LocalTest::IsOn() && !LocalTest::IsThisPC(trekClient.GetCfgInfo().strPublicLobby)) {
            LocalTest::Fail("the lobby address \"" + trekClient.GetCfgInfo().strPublicLobby + "\" is not this PC");
            SetLoginError("-localtest only uses a lobby on this PC.");
            return;
        }

        SetLoginStep(STEP_LOBBY_LOGIN, "Connecting to the lobby");
        trekClient.SetIsZoneClub(false);

        std::string characterName(m_strCharacterName);
        trekClient.SetLobbyBusy(true);
        m_connecting = std::async(std::launch::async, [characterName]() {
            HRESULT hrCom = CoInitializeEx(NULL, COINIT_MULTITHREADED);
            {
                BaseClient::ConnectInfo ci;
                lstrcpyn(ci.szName, characterName.c_str(), sizeof(ci.szName));

                // not WinTrekClient's version, because that one opens popups
                trekClient.BaseClient::ConnectToLobby(&ci);
            }
            if (SUCCEEDED(hrCom)) {
                CoUninitialize();
            }
        });
    }

    void OnFrame() {
        // the screen stays usable while the name's officer sign isn't known yet
        if (!m_bAutoLoginTried && !GetWindow()->IsSteamGroupLoading()) {
            m_bAutoLoginTried = true;
            // a quick start or an update goes straight on to the old lobby screen
            if (!s_bWaitForPlayer && !g_bQuickstart && !g_bReloaded) {
                debugf("Home: signing in automatically\n");
                Login();
            }
        }

        if (m_pConfigDownload) {
            m_pConfigDownload->Update();
            if (m_pConfigDownload->IsFinished()) {
                std::shared_ptr<DownloadHandle> pDownload = std::move(m_pConfigDownload);
                try {
                    ConnectToLobby(PathString(pDownload->GetResultFilePath().c_str()), "Downloaded lobby configuration. Reading lobby configuration");
                }
                catch (const DownloadException& e) {
                    SetLoginError(std::string("Configuration: ") + e.what());
                }
            }
        }

        if (m_connecting.valid() && m_connecting.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            FinishConnecting();
            if (trekClient.m_fmLobby.IsConnected()) {
                WaitForLobby("Connected to the lobby. Waiting for the server list.");
            }
            else {
                SetLoginError("The lobby can't be reached. Check your internet connection, then choose Play to try again.");
            }
        }

        if (m_bWaitingForLobby) {
            // the lobby also hangs up when it wants an update
            if (!trekClient.m_fmLobby.IsConnected()) {
                SetLoginError("The lobby closed the connection. Choose Play to try again.");
            }
            else if (Time::Now() - m_timeWaitingForLobby > c_secondsLobbyTimeout) {
                SetLoginError("The lobby didn't answer. Choose Play to try again.");
            }
        }

        if (IsLoggedIn()) {
            LocalTest::Step("home ready");
        }

        if (m_bHoldingPlacement && LocalTest::MayBePlaced()) {
            m_bHoldingPlacement = false;
            AskForPlacement();
        }

        if (m_bChoosingServer && (!m_pServerPings || m_pServerPings->IsDone())) {
            m_bChoosingServer = false;
            CreateMissionOnClosestServer();
        }

        // -localtestjoin: what a click on the other copy's game does, once it is in the list
        if (LocalTest::TestsPassword() && IsLoggedIn() && trekClient.m_fmLobby.IsConnected())
            DoLocalTestPassword();
        else if (LocalTest::IsJoining() && LocalTest::IsWaitingFor("joined mission") && IsLoggedIn() && m_dwCookieJoining == 0) {
            if (MissionInfo* game = LocalTest::FindGame()) {
                m_state->GetValue()->as<LoggedInState>()->PressJoin(game->GetCookie());
            }
        }

        // -localtestlobbystops: what the button in the message does, once the lobby is running again
        if (LocalTest::IsWaitingFor("home ready again")) {
            if (LocalTest::MayGoBackToGames()) {
                m_bLocalTestWentBack = true;
                BackToGames();
            }
            else if (m_bLocalTestWentBack && IsLoggedIn()) {
                LocalTest::Step("home ready again");
            }
        }
    }

    // -localtestpassword: creates a named game with a password, or joins the other copy's, first without one and then with a wrong one.
    void DoLocalTestPassword() {
        auto state = m_state->GetValue()->as<LoggedInState>();
        if (!LocalTest::IsJoining()) {
            if (LocalTest::PasswordPictureStep("create window pictured", "create-window")) {
                debugf("Local test: creating \"%s\" with a password\n", LocalTest::c_szCreatedGameName);
                state->PressCreate(LocalTest::c_szCreatedGameName, LocalTest::c_szCreatedPassword);
            }
            return;
        }

        MissionInfo* game = LocalTest::FindGame();
        if (!game)
            return;
        const ZString strMessage = state->GetJoinError();
        if (LocalTest::IsWaitingFor("locked game listed")) {
            if (!game->HasPassword()) {
                LocalTest::Fail("the game list doesn't say that the game has a password");
                return;
            }
            if (LocalTest::PasswordPictureStep("locked game listed", "game-list"))
                state->PressJoin(game->GetCookie());
        }
        else if (LocalTest::IsWaitingFor("asked for the password") && !strMessage.IsEmpty()) {
            if (LocalTest::PasswordPictureStep("asked for the password", "asked-for-the-password")) {
                debugf("Local test: the home screen says \"%s\"\n", (PCC)strMessage);
                state->PressRetry("not it");
            }
        }
        else if (LocalTest::IsWaitingFor("wrong password refused") && !strMessage.IsEmpty()) {
            if (LocalTest::PasswordPictureStep("wrong password refused", "wrong-password")) {
                debugf("Local test: the home screen says \"%s\"\n", (PCC)strMessage);
                state->PressRetry(LocalTest::c_szSetupPassword);
            }
        }
    }

    void WaitForLobby(const std::string& strStepMessage) {
        SetLoginStep(STEP_LOBBY_MISSIONLIST, strStepMessage);
        m_bWaitingForLobby = true;
        m_timeWaitingForLobby = Time::Now();
    }

    bool IsLoggedIn() {
        return m_state->GetValue()->GetName() == "Logged in";
    }

    bool IsJoining() {
        return IsLoggedIn() && m_state->GetValue()->as<LoggedInState>()->IsJoining();
    }

    // With bPlaceMe the server chooses the team. Otherwise the player does, on the team screen.
    void JoinMission(DWORD dwCookie, const ZString& strPassword, bool bPlaceMe) {
        if (!IsLoggedIn()) {
            return;
        }
        m_dwCookieJoining = dwCookie;
        m_bCreating = false;
        m_bPasswordSent = !strPassword.IsEmpty();
        m_bPlaceMe = bPlaceMe;
        m_bPlacing = false;

        if (!trekClient.m_fmLobby.IsConnected()) {
            SetJoinFailed(JoinProblem::LobbyLost());
            return;
        }

        MissionInfo* game = FindGame(dwCookie);
        if (!game) {
            SetJoinFailed(JoinProblem::GameGone());
            return;
        }
        if (const char* szOtherVersion = GetOtherVersionText((PCC)UTL::GetServerVersion(dwCookie), MSGVER)) {
            SetJoinFailed(JoinProblem::Joining(szOtherVersion));
            return;
        }
        ShowJoining();
        trekClient.JoinMission(game, strPassword);
    }

    void ShowJoining() {
        m_state->GetValue()->as<LoggedInState>()->SetJoining([this]() {
            CancelJoin();
            return true;
        });
    }

    // The player's Cancel, at any step between the click and the game. Nothing of this join is left, so the next one starts afresh.
    void CancelJoin() {
        if (!IsJoining()) {
            return;
        }
        debugf("Home: the player cancelled the join\n");
        m_bPlacing = false;
        m_bHoldingPlacement = false;
        m_bChoosingServer = false;
        m_bKeepLobby = s_bLobbyKept = false;
        trekClient.CancelJoin();

        if (!GetWindow()->GetPopupContainer()->IsEmpty())
            GetWindow()->GetPopupContainer()->ClosePopup(NULL);
        GetWindow()->RestoreCursor();
        BackToGames();
    }

    // The one-click Create game: the closest server, the default core and the default name.
    void CreateMissionNow() {
        if (!IsLoggedIn() || m_state->GetValue()->as<LoggedInState>()->IsJoining()) {
            return; // a second click doesn't create a second game
        }
        SetCreating();
        m_bChoosingServer = true;
    }

    // Asks how far away the servers are, so the answers are there when the player presses Create game.
    void PingServers() {
        m_pServerPings = nullptr;
        // a test's servers are all on this PC
        if (s_servers.size() < 2 || LocalTest::IsOn()) {
            return;
        }
        std::vector<std::string> addresses;
        for (const ServerCoreInfo& server : s_servers) {
            addresses.push_back(server.szRemoteAddress);
        }
        m_pServerPings = ServerPings::Start(addresses);
    }

    // The lobby's own count is from when it sent the servers. The game list is always up to date.
    static bool IsServerFull(const ServerCoreInfo& server) {
        int cGames = 0;
        List* plist = trekClient.GetMissionList();
        for (ItemID pitem = plist->GetItem(0); pitem; pitem = plist->GetNext(pitem)) {
            if (strcmp(((MissionInfo*)pitem)->GetMissionDef().szServerName, server.szName) == 0) {
                ++cGames;
            }
        }
        return cGames >= server.iMaxGames;
    }

    void CreateMissionOnClosestServer() {
        const StaticCoreInfo* pcore = nullptr;
        DWORD dwCoreBit = 0;
        for (size_t i = 0; i < s_cores.size() && i < 32; ++i) {
            if (IsDefaultCore(s_cores[i])) {
                pcore = &s_cores[i];
                dwCoreBit = 1u << i;
                break;
            }
        }

        // Servers that don't answer a ping can still be fine, so they only come after the ones that do. Between equals,
        // the first in the lobby's list wins.
        const ServerCoreInfo* pserver = nullptr;
        int msBest = -1;
        bool bAnyWithCore = false;
        for (const ServerCoreInfo& candidate : s_servers) {
            if (!(candidate.dwCoreMask & dwCoreBit)) {
                continue;
            }
            bAnyWithCore = true;
            if (IsServerFull(candidate)) {
                continue;
            }
            int ms = m_pServerPings ? m_pServerPings->GetTime(candidate.szRemoteAddress) : -1;
            if (!pserver || (ms != -1 && (msBest == -1 || ms < msBest))) {
                pserver = &candidate;
                msBest = ms;
            }
        }

        if (!pserver) {
            SetJoinFailed(s_servers.empty() ? JoinProblem::NoServer()
                : bAnyWithCore ? JoinProblem::ServersFull() : JoinProblem::NoServerWithDefaultCore());
            return;
        }
        if (LocalTest::IsOn() && !LocalTest::IsThisPC(pserver->szRemoteAddress)) {
            LocalTest::Fail("the server address \"" + ZString(pserver->szRemoteAddress) + "\" is not this PC");
            return;
        }

        ZString strGameName = trekClient.GetDefaultGameName();
        debugf("Home: creating \"%s\" with core %s on %s (%s), ping %d ms, %d servers\n", (PCC)strGameName, pcore->cbIGCFile,
            pserver->szName, pserver->szRemoteAddress, msBest, (int)s_servers.size());
        CreateMission(*pserver, *pcore, strGameName, "");
    }

    // The lobby makes us join the new game when it is ready.
    void CreateMission(const ServerCoreInfo& server, const StaticCoreInfo& core, const ZString& strGameName, const ZString& strPassword) {
        if (!trekClient.m_fmLobby.IsConnected()) {
            SetJoinFailed(JoinProblem::LobbyLost());
            return;
        }
        SetCreating();
        trekClient.CreateMissionReq(server.szName, server.szRemoteAddress, core.cbIGCFile, strGameName, strPassword);
    }

    void SetCreating() {
        m_dwCookieJoining = 0;
        m_bCreating = true;
        m_bPlaceMe = true; // which opens the game's waiting room
        m_bPlacing = false;
        ShowJoining();
    }

    void AskForPlacement() {
        m_bPlacing = true;
        m_timePlacing = Time::Now();

        // the team screen does this too
        int wing = trekClient.GetSavedWingAssignment();
        trekClient.SetWing(wing == NA ? 1 : wing);

        debugf("Home: asking the server for a team\n");
        trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
        BEGIN_PFM_CREATE(trekClient.m_fm, pfmPlacementReq, C, PLACEMENT_REQ)
        END_PFM_CREATE
    }

    // This player was added to a game, on a team or on none. Returns false if the team screen should open.
    bool OnJoinedGame(MissionInfo* pMissionInfo, SideID sideID) {
        if (!m_bPlaceMe) {
            return false;
        }
        if (!trekClient.m_fm.IsConnected()) {
            return true; // we lost the server, and this is WinTrekClient clearing the game away
        }

        if (sideID == SIDE_TEAMLOBBY) {
            if (m_bPlacing) {
                return false; // taken off the team again
            }
            if (LocalTest::IsSlowToJoin()) {
                m_bHoldingPlacement = true; // as if our computer took longer than the next player's
                return true;
            }
            AskForPlacement();
            return true;
        }

        debugf("Home: the server chose %s\n", pMissionInfo->SideName(sideID));
        // a running game or a waiting room opens by itself once the server has described it (TrekWindow::OnEnterMission)
        KeepLobbyForGame();
        return pMissionInfo->GetStage() == STAGE_STARTED || pMissionInfo->IsWaitingRoom();
    }

    bool IsBeingPlaced() {
        return m_bPlacing;
    }

    bool IsPlacingTooSlow() {
        return m_bPlacing && Time::Now() - m_timePlacing > c_secondsPlacingTimeout;
    }

    // The game in the lobby's list, or null once the lobby has said it is gone.
    static MissionInfo* FindGame(DWORD dwCookie) {
        List* plist = trekClient.GetMissionList();
        for (ItemID pitem = plist->GetItem(0); pitem; pitem = plist->GetNext(pitem)) {
            MissionInfo* game = (MissionInfo*)pitem;
            if (game->GetCookie() == dwCookie) {
                return game;
            }
        }
        return nullptr;
    }

    // Closes the message about a failed join, and shows the newest list.
    void BackToGames() {
        if (!IsLoggedIn()) {
            return;
        }

        if (!trekClient.m_fmLobby.IsConnected()) {
            // sign in again, which ends with the game list
            debugf("Home: back to the games, connecting to the lobby again\n");
            LeaveLobby();
            s_bWaitForPlayer = false;
            m_state->SetValue(std::make_shared<LoggedOutState>(new UiStateValue(std::make_shared<NoErrorState>()), this->GetLoginSink()));
            Login();
            return;
        }

        debugf("Home: back to the games\n");
        auto state = m_state->GetValue()->as<LoggedInState>();
        state->SetJoinIdle();
        // the lobby sends every change to the games by itself; servers have to be asked for, and OnServersList compares
        state->SetMissionList(trekClient.GetMissionList());
        trekClient.BaseClient::ServerListReq();
    }

    // While signed in, this is the only place that shows why a join failed.
    void SetJoinFailed(const JoinProblem& problem) {
        debugf("Home: join failed: %s: %s\n", (PCC)problem.strTitle, (PCC)problem.strMessage);
        m_bPlacing = false;
        m_bChoosingServer = false;
        m_bKeepLobby = s_bLobbyKept = false;
        if (trekClient.m_fm.IsJoining()) {
            trekClient.CancelJoin(); // the lobby said that the game is gone while its server was still being asked
        }

        // close the "joining" popup
        if (!GetWindow()->GetPopupContainer()->IsEmpty())
            GetWindow()->GetPopupContainer()->ClosePopup(NULL);
        GetWindow()->RestoreCursor();

        DWORD dwCookie = m_dwCookieJoining;
        bool bPlaceMe = m_bPlaceMe;
        m_state->GetValue()->as<LoggedInState>()->SetJoinFailed(problem, [this, dwCookie, bPlaceMe](ZString strPassword) {
            JoinMission(dwCookie, strPassword, bPlaceMe);
        }, [this]() {
            BackToGames();
            return true;
        });
    }

    // The game server answered, but won't let us into the game.
    void OnDelRequest(MissionInfo* pMissionInfo, SideID sideID, PlayerInfo* pPlayerInfo, DelPositionReqReason reason) override {
        if (!IsLoggedIn() || pPlayerInfo != trekClient.MyPlayerInfo()) {
            return;
        }
        if (m_bPlacing) {
            return; // only a team refused, so IntroScreen opens the team screen
        }
        SetJoinFailed(reason == DPR_BadPassword && !m_bPasswordSent ? JoinProblem::PasswordNeeded() : JoinProblem::FromRefusal(reason));
        trekClient.Disconnect();
    }

    // The lobby lost the game it was creating for us, because its server went away before it was ready.
    void OnDelMission(MissionInfo* pMissionInfo) override {
        if (IsLoggedIn() && m_bCreating && m_state->GetValue()->as<LoggedInState>()->IsJoining()
            && !trekClient.m_fm.IsConnected() && pMissionInfo->GetCookie() == trekClient.GetCookieToJoin()) {
            SetJoinFailed(JoinProblem::ServerStopped());
        }
    }

    void OnLostConnection(const char * szReason) override {
        // szReason is for programmers, and BaseClient::OnSessionLost has logged it
        if (m_bWaitingForLobby && !trekClient.m_fmLobby.IsConnected()) {
            SetLoginError("The connection to the lobby was lost. Choose Play to try again.");
            return;
        }

        // losing the lobby doesn't matter once we are talking to the game server, or waiting for it to answer
        if (!IsLoggedIn() || trekClient.m_fm.IsConnected() || trekClient.m_fm.IsJoining()) {
            return;
        }
        if (!trekClient.m_fmLobby.IsConnected()) {
            SetJoinFailed(JoinProblem::LobbyLost());
            LocalTest::Step("lobby lost");
        }
        else if (m_state->GetValue()->as<LoggedInState>()->IsJoining()) {
            SetJoinFailed(JoinProblem::ServerLost(m_bCreating));
        }
    };
    void OnLogonLobby() override {
        if (!IsLoggingIn()) {
            ZAssert(false);
            return;
        }
        WaitForLobby("Logged in to the lobby. Waiting for server/core list");
        // not WinTrekClient's version, because that one opens a popup and waits for someone to close it
        trekClient.BaseClient::ServerListReq();
    };
    void OnLogonLobbyFailed(bool bRetry, const char * szReason) override {
        if (IsLoggingIn()) {
            SetLoginError(std::string("Lobby login failed: ") + std::string(szReason ? szReason : ""));
        }
    };
    void OnLogonGameServer() override {};
    void OnLogonGameServerFailed(bool bRetry, const char * szReason) override {
        if (IsLoggedIn()) {
            SetJoinFailed(JoinProblem::FromReason(szReason, m_bCreating, FindGame(m_dwCookieJoining) != nullptr));
        }
    };

    /*int m_cCores;
    StaticCoreInfo* m_pcores;
    int m_cServers;
    ServerCoreInfo* m_pservers;*/

    // Counted from when Windows started this program.
    static float GetSecondsSinceProgramStart() {
        FILETIME ftCreated, ftExit, ftKernel, ftUser, ftNow;
        GetProcessTimes(GetCurrentProcess(), &ftCreated, &ftExit, &ftKernel, &ftUser);
        GetSystemTimeAsFileTime(&ftNow);

        ULARGE_INTEGER created = { ftCreated.dwLowDateTime, ftCreated.dwHighDateTime };
        ULARGE_INTEGER now = { ftNow.dwLowDateTime, ftNow.dwHighDateTime };
        return (float)((double)(now.QuadPart - created.QuadPart) / 1e7);
    }

    // True if the choices for a new game are the same. The number of games on a server doesn't matter.
    static bool IsSameLists(int cCores, const StaticCoreInfo* pcores, int cServers, const ServerCoreInfo* pservers) {
        return std::equal(s_cores.begin(), s_cores.end(), pcores, pcores + cCores, [](const StaticCoreInfo& a, const StaticCoreInfo& b) {
            return strcmp(a.cbIGCFile, b.cbIGCFile) == 0;
        }) && std::equal(s_servers.begin(), s_servers.end(), pservers, pservers + cServers, [](const ServerCoreInfo& a, const ServerCoreInfo& b) {
            return strcmp(a.szName, b.szName) == 0 && strcmp(a.szRemoteAddress, b.szRemoteAddress) == 0 && a.dwCoreMask == b.dwCoreMask;
        });
    }

    void OnServersList(int cCores, char *Cores, int cAllServers, char *Servers) override {
        StaticCoreInfo *pcores = (StaticCoreInfo*)Cores;
        const auto servers = GetServersOfVersion((const ServerCoreInfo*)Servers, cAllServers, MSGVER);
        const int cServers = (int)servers.size();
        const ServerCoreInfo *pservers = servers.data();

        bool bRefresh = IsLoggedIn(); // asked for after coming back from a game, or from a message about a failed join
        if (!bRefresh && !IsLoggingIn()) {
            return;
        }
        if (bRefresh && (m_state->GetValue()->as<LoggedInState>()->IsJoining() || IsSameLists(cCores, pcores, cServers, pservers))) {
            return;
        }
        m_bWaitingForLobby = false;

        s_cores.assign(pcores, pcores + cCores);
        s_servers = servers;
        debugf("Home: %d of the lobby's %d servers have our version (%d)\n", cServers, cAllServers, MSGVER);
        ShowLoggedIn();

        if (bRefresh) {
            debugf("Home: the lobby's servers or cores changed\n");
            return;
        }
        debugf("Home: games listed after %.1f seconds\n", GetSecondsSinceProgramStart());

        if (LocalTest::IsWaitingFor("games listed")) {
            LocalTest::Step("games listed");
            if (LocalTest::CreatesGame()) {
                // Create game always uses the default core, so a test of another one creates its game itself
                if (LocalTest::TestsPassword()) {
                    // once its window has been pictured, see OnFrame
                }
                else if (_stricmp(LocalTest::GetCore(), c_szDefaultCore) == 0) {
                    m_state->GetValue()->as<LoggedInState>()->PressCreateGame();
                }
                else if (LocalTest::CreateGame(cCores, pcores, cServers, s_servers.data())) {
                    SetCreating();
                }
            }
        }
    };

    // Shows the game list, with the servers and cores the lobby sent last.
    void ShowLoggedIn() {
        int cCores = (int)s_cores.size();
        int cServers = (int)s_servers.size();
        StaticCoreInfo* pcores = s_cores.data();
        ServerCoreInfo* pservers = s_servers.data();

        //prepare the new game dialog

        if (!m_pcreateDialog) {
            Modeler* pmodeler = GetModeler();
            //export to mdl
            TRef<INameSpace> pnsGameScreen = pmodeler->CreateNameSpace("gamescreendata", pmodeler->GetNameSpace("effect"));
            pnsGameScreen->AddMember("playerCount", new ModifiableNumber(0));

            TRef<INameSpace> pns = pmodeler->GetNameSpace("gamescreen");

            m_pcreateDialog = new CreateGameDialogPopup(pns);
        }

        m_pcreateDialog->OnServersList(cCores, pcores, cServers, pservers);

        //finish login process
        List* plist = trekClient.GetMissionList();
        if (m_pServerlistChangedSink) {
            plist->GetChangedEvent()->RemoveSink(m_pServerlistChangedSink);
        }
        m_pServerlistChangedSink = new CallbackSink([this]() {
            if (m_state->GetValue()->GetName() != "Logged in") {
                ZAssert(false);
                return false;
            }
            m_state->GetValue()->as<LoggedInState>()->SetMissionList(trekClient.GetMissionList());
            return true;
        });

        plist->GetChangedEvent()->AddSink(m_pServerlistChangedSink);

        PingServers();

        auto state = std::make_shared<LoggedInState>(this->GetLogoutSink(), this->GetShowNewGamePopupSink(), new CallbackSink([this]() {
            CreateMissionNow();
            return true;
        }), [this](DWORD dwCookie, const ZString& strPassword, bool bPlaceMe) {
            JoinMission(dwCookie, strPassword, bPlaceMe);
        }, [this](const ServerCoreInfo& server, const StaticCoreInfo& core, const ZString& strGameName, const ZString& strPassword) {
            // the window can be opened while a game is already being created or joined
            if (!m_state->GetValue()->as<LoggedInState>()->IsJoining()) {
                CreateMission(server, core, strGameName, strPassword);
            }
        }, false, LocalTest::TestsPassword() && !LocalTest::IsJoining() && LocalTest::IsWaitingFor("games listed")); // with that window open
        // filled before the layout sees it, because what Create game chooses by itself depends on the servers and cores
        state->SetMissionList(plist);
        state->SetCoreList(cCores, pcores);
        state->SetServerList(cServers, pservers);
        m_state->SetValue(state);
    }

    TRef<IEventSink> GetShowNewGamePopupSink() {
        return new CallbackSink([this]() {
            if (!GetWindow()->GetPopupContainer()->IsEmpty())
                GetWindow()->GetPopupContainer()->ClosePopup(NULL);
            GetWindow()->RestoreCursor();

            GetWindow()->GetPopupContainer()->OpenPopup(m_pcreateDialog, false);
            return true;
        });
    }

};

bool LoginHelper::s_bWaitForPlayer = false;
bool LoginHelper::s_bLobbyKept = false;
std::vector<StaticCoreInfo> LoginHelper::s_cores;
std::vector<ServerCoreInfo> LoginHelper::s_servers;

//////////////////////////////////////////////////////////////////////////////
//
// Home screen previews (-homepreview <name> [<name> ...])
//
// These show the newer home screen in a fixed state with made-up data. A
// preview never creates a LoginHelper, so it can't sign in or download.
//
// With more than one name, each is shown in turn. "Home preview: <name>" is
// logged when it is drawn and settled, and it then stays until another program
// creates the file home-preview-next in the folder the game was started in. The
// game deletes that file and shows the next name. The last one stays.
//
// Just before that line, "Home preview shows ..." lines list the text and scroll
// bars that can be seen, for tools/check-home.ps1.
//
//////////////////////////////////////////////////////////////////////////////

// Stands in for an action that would use the network.
static std::function<bool()> PreviewAction(const char* szAction)
{
    return [szAction]() {
        debugf("Home preview: %s does nothing in a preview\n", szAction);
        return true;
    };
}

static std::shared_ptr<UiState> PreviewLoggedOut(const std::shared_ptr<UiState>& error)
{
    return std::make_shared<LoggedOutState>(new UiStateValue(error), new CallbackSink(PreviewAction("Login")));
}

// A made-up game, shown through the same code as a real one.
class PreviewMission : public MissionInfo {
public:
    PreviewMission(DWORD dwCookie, const char* szName, const char* szServer, int nPlayers, int nNoat, int minutesInProgress) :
        MissionInfo(dwCookie)
    {
        MissionParams& params = m_pfmMissionDef->misparms;
        Strncpy(params.strGameName, szName, c_cbGameName);
        Strncpy(params.szIGCStaticFile, "PCore014", c_cbFileName);
        Strncpy(m_pfmMissionDef->szServerName, szServer, c_cbName);
        params.nTotalMaxPlayersPerGame = (nPlayers / 10 + 2) * 10;
        params.iGoalTerritoryPercentage = 100; // not a territory game
        if (dwCookie % 5 == 4)
            params.nGoalTeamKills = 50;
        else
            params.iGoalConquestPercentage = 100;
        params.timeStart = Time(Time::Now().clock() - minutesInProgress * 60 * 1000);
        SetInProgress(minutesInProgress > 0);
        m_nNumPlayers = nPlayers;
        m_nNumNoatPlayers = nNoat;
        m_fHasPassword = dwCookie == 2;
    }
};

// The server and core lists stay empty unless the caller fills them.
// Long names fill every character a game name (c_cbGameName) and a server name (c_cbName) can have.
static std::shared_ptr<LoggedInState> PreviewLoggedIn(int cGames, bool bLongNames = false, bool bListAtEnd = false,
    bool bCreateGameOpen = false, const char* szButtonLook = "", const char* szLinkLook = "")
{
    static const char* const c_names[] = {
        "Friday Night Fights", "Newbies welcome", "Iron Coalition vs Bios", "Thursday pickup game", "Best of three, final round",
        "Squad practice (please ask first)", "DM", "Rixian rematch", "Anyone for a quick one?", "The Long Expected Saturday Afternoon Fleet Battle",
    };
    static const char* const c_servers[] = { "US East", "Europe 1", "Australia", "Planet Central" };
    static const char* const c_longNames[] = {
        "The Long Expected Saturday Afternoon Fleet Battle, all welcome!!",
        "WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW",
        "Mega Monday Madness: Iron Coalition vs Bios vs Giga vs Rixians 2",
    };
    static const char* const c_longServers[] = { "Planet Central Helium 01", "WWWWWWWWWWWWWWWWWWWWWWWW", "Europe West Amsterdam 22" };
    static_assert(sizeof("The Long Expected Saturday Afternoon Fleet Battle, all welcome!!") == c_cbGameName, "a longest name");
    static_assert(sizeof("WWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWWW") == c_cbGameName, "a longest name");
    static_assert(sizeof("Mega Monday Madness: Iron Coalition vs Bios vs Giga vs Rixians 2") == c_cbGameName, "a longest name");
    static_assert(sizeof("Planet Central Helium 01") == c_cbName, "a longest server name");
    static_assert(sizeof("WWWWWWWWWWWWWWWWWWWWWWWW") == c_cbName, "a longest server name");
    static_assert(sizeof("Europe West Amsterdam 22") == c_cbName, "a longest server name");

    auto state = std::make_shared<LoggedInState>(
        new CallbackSink(PreviewAction("Logout")),
        new CallbackSink(PreviewAction("Create mission dialog")),
        new CallbackSink(PreviewAction("Create mission now")),
        [](DWORD dwCookie, const ZString& strPassword, bool bPlaceMe) { PreviewAction(bPlaceMe ? "Join" : "Choose team")(); },
        [](const ServerCoreInfo& server, const StaticCoreInfo& core, const ZString& strGameName, const ZString& strPassword) {
            debugf("Home preview: would create \"%s\" with core %s on server %s%s\n", (PCC)strGameName, core.cbIGCFile, server.szName,
                strPassword.IsEmpty() ? "" : " and a password");
            PreviewAction("Create mission")();
        },
        bListAtEnd,
        bCreateGameOpen,
        szButtonLook,
        szLinkLook
    );

    std::vector<std::unique_ptr<PreviewMission>> games;
    TMapListWrapper<DWORD, MissionInfo*> list;
    for (int i = 0; i < cGames; ++i) {
        ZString strName = c_names[i % _countof(c_names)];
        if (i >= _countof(c_names))
            strName += " " + ZString(i / (int)_countof(c_names) + 1);
        const char* szServer = c_servers[i % _countof(c_servers)];
        if (bLongNames) {
            strName = c_longNames[i % _countof(c_longNames)];
            szServer = c_longServers[i % _countof(c_longServers)];
        }

        int nPlayers = (i * 17 + 5) % 60;
        games.push_back(std::make_unique<PreviewMission>(i + 1, strName, szServer,
            nPlayers, nPlayers / 4, i % 3 == 1 ? 7 + i * 13 : 0));
        list.Set(i + 1, games.back().get());
    }
    state->SetMissionList(&list);
    return state;
}

static std::shared_ptr<UiState> PreviewJoinFailed(const JoinProblem& problem)
{
    auto state = PreviewLoggedIn(3);
    state->SetJoinFailed(problem, [](ZString strPassword) {
        PreviewAction("Retry")();
    }, PreviewAction("Back to games"));
    return state;
}

// Takes the text a game server sends when it refuses a player.
static std::shared_ptr<UiState> PreviewServerRefusal(const char* szReason)
{
    return PreviewJoinFailed(JoinProblem::FromReason(WinTrekClient::GetServerRefusalMessage(szReason), false, true));
}

// The window that the Options link under Create game opens. Each server has every core, except that only the first two of several have the default one.
static std::shared_ptr<UiState> PreviewCreateGame(const std::vector<const char*>& servers, const std::vector<const char*>& cores)
{
    std::vector<StaticCoreInfo> coreInfos;
    DWORD dwDefaultCore = 0;
    for (const char* szCore : cores) {
        StaticCoreInfo core = {};
        Strncpy(core.cbIGCFile, szCore, sizeof(core.cbIGCFile));
        if (IsDefaultCore(core))
            dwDefaultCore = 1u << coreInfos.size();
        coreInfos.push_back(core);
    }

    std::vector<ServerCoreInfo> serverInfos;
    for (const char* szServer : servers) {
        ServerCoreInfo server = {};
        Strncpy(server.szName, szServer, sizeof(server.szName));
        server.iMaxGames = 5;
        server.dwCoreMask = serverInfos.size() < 2 ? ~0u : ~dwDefaultCore;
        serverInfos.push_back(server);
    }

    auto state = PreviewLoggedIn(3, false, false, true);
    state->SetCoreList((int)coreInfos.size(), coreInfos.data());
    state->SetServerList((int)serverInfos.size(), serverInfos.data());
    return state;
}

struct HomePreview {
    const char* szName;
    std::shared_ptr<UiState> (*pfnCreateState)();
    const char* szNextPlaytest; // a made-up time, or null for what Online.PlaytestFile gives, which is normally nothing
    HangarInfo (*pfnCreateHangar)(); // set for the new hangar instead of the home screen
    LoadoutInfo (*pfnCreateLoadout)(); // set for the new loadout
};

// The only list of preview names. tools/preview-home.ps1 reads it from here, so start each entry with { "name",
static const HomePreview c_homePreviews[] = {
    { "signed-out", []() -> std::shared_ptr<UiState> {
        return PreviewLoggedOut(std::make_shared<NoErrorState>());
    } },
    { "connecting", []() -> std::shared_ptr<UiState> {
        auto state = std::make_shared<LoggingInState>();
        state->SetStep(LoginHelper::STEP_LOBBY_LOGIN, "Connecting to the lobby");
        return state;
    } },
    { "error", []() -> std::shared_ptr<UiState> {
        return PreviewLoggedOut(std::make_shared<YesErrorState>("Lobby login failed: This is a sample error message."));
    } },
    { "games-0", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(0); } },
    { "games-0-playtest", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(0); }, "Saturday, 8:00 PM" },
    { "games-1", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(1); } },
    { "games-3", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(3); } },
    { "games-3-playtest", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(3); }, "Saturday, 8:00 PM" },
    { "games-long-names", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(3, true); } },
    { "games-30", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(30); } },
    { "games-30-scrolled", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(30, false, true); } },
    { "buttons-hover", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(3, false, false, false, "hover"); } },
    { "buttons-pressed", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(3, false, false, false, "pressed"); } },
    // the link under each Join
    { "choose-team", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(5); } },
    { "choose-team-hover", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(3, false, false, false, "", "hover"); } },
    { "choose-team-pressed", []() -> std::shared_ptr<UiState> { return PreviewLoggedIn(3, false, false, false, "", "pressed"); } },
    { "create-game", []() -> std::shared_ptr<UiState> {
        return PreviewCreateGame({ "US East" }, { "PCore014", "PCore016", "zone_core" });
    } },
    // most of the server names are the longest there can be
    { "create-game-many", []() -> std::shared_ptr<UiState> {
        const std::vector<const char*> servers = {
            "Planet Central Helium 01", "Europe West Amsterdam 22", "WWWWWWWWWWWWWWWWWWWWWWWW", "Australia Southeast 0003",
            "US East Virginia Nr. 004", "South America Sao Paulo1", "US West", "Asia",
        };
        const std::vector<const char*> cores = {
            "ac_19", "ac_20", "PCore014", "wc_04", "rc_04", "zone_core", "PCore016", "ac_21", "ac_22", "ac_23", "ac_24", "wc_05",
            "wc_06", "rc_05", "rc_06", "rc_07", "PCore010", "PCore011", "PCore012", "PCore013", "PCore015", "WWWWWWWWWWWW",
        };
        return PreviewCreateGame(servers, cores);
    } },
    { "create-game-no-servers", []() -> std::shared_ptr<UiState> {
        return PreviewCreateGame({}, { "PCore014", "PCore016", "zone_core" });
    } },
    { "joining", []() -> std::shared_ptr<UiState> {
        auto state = PreviewLoggedIn(3);
        state->SetJoining();
        return state;
    } },
    // these take the same reasons as a real failure, from a game server, the lobby or clintlib
    { "join-failed", []() -> std::shared_ptr<UiState> { return PreviewJoinFailed(JoinProblem::FromRefusal(DPR_PrivateGame)); } },
    { "join-full", []() -> std::shared_ptr<UiState> { return PreviewJoinFailed(JoinProblem::FromRefusal(DPR_GameFull)); } },
    { "join-gone", []() -> std::shared_ptr<UiState> {
        return PreviewJoinFailed(JoinProblem::FromReason(c_szNoRoomOnServer, false, false));
    } },
    { "server-unreachable", []() -> std::shared_ptr<UiState> {
        return PreviewJoinFailed(JoinProblem::FromReason(c_szCantConnectToServer, false, true));
    } },
    { "lobby-lost", []() -> std::shared_ptr<UiState> { return PreviewJoinFailed(JoinProblem::LobbyLost()); } },
    { "create-failed", []() -> std::shared_ptr<UiState> {
        return PreviewJoinFailed(JoinProblem::FromReason(c_szNoServerToCreateGame, true, false));
    } },
    // one-click Create game found no server to use
    { "create-no-server", []() -> std::shared_ptr<UiState> { return PreviewJoinFailed(JoinProblem::NoServer()); } },
    { "create-no-core", []() -> std::shared_ptr<UiState> { return PreviewJoinFailed(JoinProblem::NoServerWithDefaultCore()); } },
    { "create-full", []() -> std::shared_ptr<UiState> { return PreviewJoinFailed(JoinProblem::ServersFull()); } },
    { "wrong-password", []() -> std::shared_ptr<UiState> { return PreviewJoinFailed(JoinProblem::FromRefusal(DPR_BadPassword)); } },
    // the next two are what servers with the standard version of the game send
    { "server-older", []() -> std::shared_ptr<UiState> {
        return PreviewServerRefusal("The server you are trying to play on is out-of-date.  Find another server "
            "or contact the server's owner and tell them to auto-update by connecting to the zone match-making "
            "service.  If that doesn't work, have the server's owner try deleting "
            "the file 'filelist.txt' from the install directory and restarting the server.");
    } },
    { "game-older", []() -> std::shared_ptr<UiState> {
        return PreviewServerRefusal("The server you are trying to play on has a newer version than you.  "
            "Please go play online to get the latest auto-update.  If this doesn't work, try deleting "
            "the file 'filelist.txt' from the install directory and restarting the application.");
    } },
};

static HangarInfo PreviewHangar()
{
    HangarInfo info;
    info.strBase = "Alpha Station in Sol";
    info.fHull = 0.82f;
    info.strShip = "Scout";
    info.strKillBonus = "Kill bonus 25%";
    info.strOrders = "Attack Enemy Outpost";
    info.strMoney = "$12,450";
    info.chat.lines = { { "Raven", "Miner is out, cover it" }, { "Kestrel", "Bomber leaving Vega, need a gunner" }, { "Mako", "On my way" } };
    return info;
}

static TeamsRow PreviewPlayer(int id, const char* szName, const char* szShip, const char* szPlace, const char* szWing, int rank, int cKills,
    int cDeaths, int money, const char* szState = "")
{
    TeamsRow row;
    row.id = id;
    row.bHuman = rank >= 0;
    row.strName = szName;
    row.strShip = szShip;
    row.strPlace = szPlace;
    row.strWing = szWing;
    row.strState = szState;
    row.rank = rank;
    row.cKills = cKills;
    row.cDeaths = cDeaths;
    row.money = money;
    return row;
}

// The teams panel as a commander sees it, with somebody chosen who can get all the buttons
static HangarInfo PreviewTeamsPanel()
{
    HangarInfo info = PreviewHangar();
    info.strBase = "Garrison in Vega";
    info.fHull = 0.87f;
    info.strShip = "Enh Fighter";
    info.strOrders = "Defend Garrison";
    TeamsPanelInfo& teams = info.teams;
    teams.bOpen = true;
    teams.tabs = {
        { 0, "Iron Fist", GetTeamsCount(6, 1, false).c_str(), Color(0.93f, 0.78f, 0.2f) },
        { 1, "Belters of the Outer Rim", GetTeamsCount(5, 0, false).c_str(), Color(0.25f, 0.45f, 1.0f) },
        { 2, "Rix", GetTeamsCount(1, 0, true).c_str(), Color(0.75f, 0.2f, 0.65f) },
        { -1, "Not on a team", GetTeamsCount(2, 0, false).c_str(), Color(0.5f, 0.5f, 0.5f) },
    };
    teams.strFaction = "Iron Coalition";
    teams.rows = {
        PreviewPlayer(1, "Mako", "Enh Fighter", "Vega, in base", "command", 14, 3, 1, 12450,
            GetTeamsState(true, false, "", PayGoes::Nowhere, "").c_str()),
        PreviewPlayer(2, "Kestrel", "Bomber", "Altair", "attack", 9, 12, 4, 1300,
            GetTeamsState(false, false, "Attack Enemy Outpost", PayGoes::FromThemToUs, "").c_str()),
        PreviewPlayer(3, "Raven", "Turret gunner", "With Kestrel", "attack", 11, 5, 2, 740,
            GetTeamsState(false, false, "", PayGoes::FromThemToUs, "").c_str()),
        PreviewPlayer(4, "Wisp", "Scout", "Deneb", "search", 3, 0, 2, 60),
        PreviewPlayer(5, "WWWWWWWWWWWWWWWWWWWWWWWW", "Adv Stealth Fighter", "Kassimier Prime", "command", 21, 104, 98, 1240500),
        PreviewPlayer(6, "Osprey", "Hvy Interceptor", "Vega", "defend", 17, 21, 6, 3280),
        PreviewPlayer(7, ".Miner1", "Enh Miner", "Vega", "", -1, 0, 0, -1, GetTeamsState(false, false, "Mine He5861", PayGoes::Nowhere, "").c_str()),
        PreviewPlayer(8, ".Miner2", "Miner", "Altair, in base", "", -1, 0, 1, -1),
        PreviewPlayer(9, ".Outpost Constructor", "Constructor", "Altair", "", -1, 0, 0, -1,
            GetTeamsState(false, false, "Build at a9383", PayGoes::Nowhere, "").c_str()),
        PreviewPlayer(10, "Falcon", "", "", "", 6, 0, 0, -1, GetTeamsState(false, true, "", PayGoes::Nowhere, "").c_str()),
    };
    teams.rows[0].bCommander = teams.rows[0].bMe = true;
    teams.rows[9].bAsking = true;
    SortTeamsRows(teams.rows, teams.sort, teams.bReversed);
    for (size_t i = 0; i < teams.rows.size(); ++i) {
        if (teams.rows[i].strName == "Kestrel")
            teams.iSelected = (int)i;
    }
    teams.strSelected = "Kestrel";
    for (TeamsButtonState& state : teams.buttons)
        state = TeamsButtonState::Enabled;
    teams.buttons[(int)TeamsButton::Accept] = TeamsButtonState::Hidden;
    teams.buttons[(int)TeamsButton::Reject] = TeamsButtonState::Hidden;
    teams.wing = 0;
    return info;
}

// The same in a match with one player, where nobody is chosen
static HangarInfo PreviewTeamsPanelAlone()
{
    HangarInfo info = PreviewTeamsPanel();
    TeamsPanelInfo& teams = info.teams;
    teams.tabs = {
        { 0, "Team 1", GetTeamsCount(1, 0, false).c_str(), Color(0.93f, 0.78f, 0.2f) },
        { 1, "Team 2", GetTeamsCount(0, 0, false).c_str(), Color(0.25f, 0.45f, 1.0f) },
    };
    teams.rows.erase(std::remove_if(teams.rows.begin(), teams.rows.end(), [](const TeamsRow& row) { return row.id != 1 && row.id != 7; }),
        teams.rows.end());
    teams.iSelected = -1;
    teams.strSelected = "";
    for (TeamsButtonState& state : teams.buttons)
        state = TeamsButtonState::Disabled;
    for (TeamsButton button : { TeamsButton::Accept, TeamsButton::Reject, TeamsButton::Boot, TeamsButton::Deposits })
        teams.buttons[(int)button] = TeamsButtonState::Hidden;
    return info;
}

// The same as in the mockups of release-7-hangar
static HangarInfo PreviewLoot(bool bKept)
{
    HangarInfo info = PreviewHangar();
    info.strBase = "Garrison in Vega";
    info.fHull = 0.87f;
    info.strShip = "Enh Fighter";
    info.strOrders = "Defend Garrison";
    info.strMoney = bKept ? "$1,300" : "$60";
    info.loot.total = 1240;
    info.loot.rgcFrom[c_csMiner] = 2;
    info.loot.rgAmountFrom[c_csMiner] = 1000;
    info.loot.rgcFrom[c_csPilot] = 4;
    info.loot.rgAmountFrom[c_csPilot] = 240;
    info.loot.bMine = bKept;
    info.loot.bToCommander = !bKept;
    return info;
}

static HangarInfo PreviewChatLines(int cLines)
{
    HangarInfo info = PreviewHangar();
    info.chat.lines.clear();
    for (int i = 1; i <= cLines; ++i)
        info.chat.lines.push_back({ "Raven", "Line " + ZString(i) });
    return info;
}

static ConsoleTips PreviewBurst()
{
    ConsoleTips tips;
    for (const char* szSector : { "Fenris", "Kilvero", "Aeroflex", "Kassimier" })
        tips.warnings.push_back(ZString("Your Garrison has discovered an aleph from sector Kassano to sector ") + szSector);
    tips.tips = { "You received a payday of $20000.", "HQ (all): The game has started." };
    tips.cRecentTips = 2;
    return tips;
}

// The same as in the mockups of release-7-hangar: the bomber there is selected
static HangarInfo PreviewTeleport()
{
    HangarInfo info = PreviewHangar();
    info.strBase = "Garrison in Vega";
    info.fHull = 0.87f;
    info.strShip = "Enh Fighter";
    info.strOrders = "Defend Garrison";
    info.chat.lines = { { "Kestrel", "Bomber leaving Vega, need a gunner" }, { "Mako", "On my way" } };
    info.teleport.bOpen = true;
    info.teleport.rows = {
        { true, 1, "Wisp", "Devastator", "Deneb", 4, 4, false, true },
        { true, 2, "Raven", "Gunship", "Vega", 0, 2, false, true },
        { true, 3, "Kestrel", "Bomber", "Vega", 1, 2 },
        { false, 1, "Garrison", "", "Vega", 0, 0, true },
        { false, 2, "Outpost", "", "Altair" },
        { false, 3, "Refinery", "", "Altair", 0, 0, false, true },
        { false, 4, "Shipyard", "", "Deneb" },
    };
    SortTeleportRows(info.teleport.rows, info.teleport.sort, info.teleport.bReversed);
    info.teleport.iSelected = 4;
    info.teleport.strButton = "Board Kestrel's Bomber";
    return info;
}

// ---- the modern sector map of the new hangar ----

static MapSector PreviewSector(int id, const ZString& strName, float x, float y, int iOwner = -1, int cOurs = 0, int cTheirs = 0)
{
    MapSector sector;
    sector.id = id;
    sector.strName = strName;
    sector.point = Point(x, y);
    sector.iOwner = iOwner;
    sector.rgcShips[0] = cOurs;
    sector.rgcShips[1] = cTheirs;
    return sector;
}

// We are side 0
static SectorMapInfo PreviewMapInfo(int cSides)
{
    static const Color c_colors[] = { Color(1.0f, 0.75f, 0.2f), Color(0.35f, 0.55f, 1.0f), Color(0.75f, 0.4f, 0.9f), Color(0.45f, 0.85f, 0.3f) };
    SectorMapInfo map;
    map.bModern = true;
    map.bOpen = true;
    for (int i = 0; i < cSides; ++i) {
        MapSide side;
        side.kind = i == 0 ? MapSide::Own : cSides == 2 ? MapSide::Enemy : MapSide::Other;
        side.color = c_colors[i % _countof(c_colors)];
        map.sides.push_back(side);
    }
    map.iHere = 0;
    map.strHint = "Click a sector to view it";
    map.strNote = "You're here";
    return map;
}

static const char* const c_previewSectors[] = {
    "Sol", "Vega", "Altair", "Deneb", "Lyra", "Castor", "Rigel", "Mira", "Aldebaran", "Betelgeuse", "Procyon", "Capella", "Fomalhaut",
    "Arcturus", "Polaris", "Regulus", "Spica", "Antares", "Pollux", "Achernar", "Hadar", "Bellatrix", "Canopus", "Sirius",
};

static HangarInfo PreviewMap(const SectorMapInfo& map)
{
    HangarInfo info = PreviewHangar();
    info.map = map;
    return info;
}

static SectorMapInfo PreviewTwoSectors()
{
    SectorMapInfo map = PreviewMapInfo(2);
    map.sectors = { PreviewSector(1, "Sol", -0.5f, 0.0f, 0, 3), PreviewSector(2, "Vega", 0.5f, 0.2f, 1, 1, 2) };
    map.links = { { 0, 1 } };
    map.strName = "Sol Sector";
    map.strAssets = "Alpha Station \xB7 2 Scout, 1 Miner";
    map.strRocks = "He3 2,400 \xB7 1 uranium rock \xB7 2 probes";
    return map;
}

// Rings of sectors around the first one, each linked to the next and to the ring inside it
static SectorMapInfo PreviewRings(const std::vector<int>& counts, float radius)
{
    SectorMapInfo map = PreviewMapInfo(2);
    map.sectors.push_back(PreviewSector(1, c_previewSectors[0], 0, 0, 0, 4));
    int iInner = 0, cInner = 1;
    for (size_t iRing = 0; iRing < counts.size(); ++iRing) {
        const int iFirst = (int)map.sectors.size();
        for (int i = 0; i < counts[iRing]; ++i) {
            const int n = iFirst + i;
            const float angle = 2 * pi * (i + 0.5f * (iRing % 2)) / counts[iRing];
            const float distance = radius * (iRing + 1) / counts.size();
            ZString strName = c_previewSectors[n % _countof(c_previewSectors)];
            if (n >= _countof(c_previewSectors))
                strName += " " + ZString(n / (int)_countof(c_previewSectors) + 1);
            map.sectors.push_back(PreviewSector(n + 1, strName, distance * cosf(angle), distance * sinf(angle),
                n % 5 < 2 ? n % 5 : -1, n % 4 == 1 ? n % 9 : 0, n % 7 == 3 ? n % 8 : 0));
            map.links.push_back({ n, iFirst + (i + 1) % counts[iRing] });
            if (i % 2 == 0)
                map.links.push_back({ n, iInner + i * cInner / counts[iRing] });
        }
        iInner = iFirst;
        cInner = counts[iRing];
    }
    map.sectors[5].bWarning = true;
    map.sectors[8].bOrder = true;
    map.strName = "Sol Sector";
    map.strAssets = "Garrison \xB7 3 Enh Fighter, 1 Bomber";
    map.strRocks = "He3 12,400 \xB7 0 probes";
    return map;
}

// Every mark there is, with the second owners
static SectorMapInfo PreviewTeams()
{
    SectorMapInfo map = PreviewMapInfo(3);
    map.sectors = {
        PreviewSector(1, "Sol", -0.8f, 0.0f, 0, 2), PreviewSector(2, "Vega", -0.4f, 0.5f, 0, 1, 3), PreviewSector(3, "Altair", -0.4f, -0.5f, 0),
        PreviewSector(4, "Deneb", 0.0f, 0.0f, -1, 9, 4), PreviewSector(5, "Lyra", 0.4f, 0.5f, 1, 0, 5),
        PreviewSector(6, "Castor", 0.4f, -0.5f, 2), PreviewSector(7, "Rigel", 0.8f, 0.1f, 1),
    };
    map.links = { { 0, 1 }, { 0, 2 }, { 1, 3 }, { 2, 3 }, { 3, 4 }, { 3, 5 }, { 4, 6 }, { 5, 6 }, { 1, 4 }, { 2, 5 } };
    map.sectors[1].iSecondOwner = 2;
    map.sectors[4].iSecondOwner = 2;
    map.sectors[5].iSecondOwner = 0;
    map.sectors[3].rgcShips[2] = 2;
    map.sectors[5].rgcShips[2] = 6;
    map.sectors[1].bWarning = true;
    map.sectors[2].bOrder = true;
    map.sectors[3].bQueuedOrder = true;
    map.sectors[2].bRing = true;
    map.sectors[5].bRing = true;
    map.sectors[5].bWarning = true;
    map.strHint = "Ringed: has a rock to build it on";
    map.strName = "Sol Sector";
    map.strAssets = "Garrison \xB7 2 Scout \xB7 Bios: 1 Scout";
    map.strRocks = "He3 800 \xB7 2 silicon rocks \xB7 1 probe";
    return map;
}

// The same as in the mockups of release-7-hangar, with Altair under the mouse
static HangarInfo PreviewMapTeleport()
{
    static const struct { const char* szName; float x, y; int iOwner, cOurs, cTheirs; } c_sectors[] = {
        { "Vega", 264, 570, 0, 4, 0 }, { "Altair", 398, 461, 0, 2, 1 }, { "Deneb", 381, 670, 0, 1, 0 }, { "Lyra", 565, 419, -1, 0, 0 },
        { "Castor", 531, 570, -1, 1, 2 }, { "Rigel", 669, 482, 1, 0, 3 }, { "Mira", 657, 666, 1, 0, 1 },
    };
    HangarInfo info = PreviewTeleport();
    info.map = PreviewMapInfo(2);
    for (const auto& sector : c_sectors)
        info.map.sectors.push_back(PreviewSector((int)info.map.sectors.size() + 1, sector.szName, (sector.x - 466) / 150,
            (545 - sector.y) / 150, sector.iOwner, sector.cOurs, sector.cTheirs));
    info.map.links = { { 0, 1 }, { 0, 2 }, { 1, 3 }, { 1, 4 }, { 2, 4 }, { 3, 5 }, { 4, 5 }, { 4, 6 }, { 5, 6 } };
    info.map.sectors[1].bRing = true;
    info.map.sectors[1].bWarning = true;
    info.map.sectors[2].bRing = true;
    info.map.iPointed = 1;
    info.map.strHint = "Ringed: click to teleport there";
    info.map.strName = "Altair Sector";
    info.map.strNote = "Miner at risk";
    info.map.bNoteIsWarning = true;
    info.map.strAssets = "Outpost, Refinery \xB7 1 Miner, 1 Scout \xB7 Enemy: 1 Scout";
    info.map.strRocks = "He3 2,400 \xB7 1 uranium rock \xB7 2 probes";
    return info;
}

static InvestRow PreviewInvestRow(int id, const char* szName, const char* szModel, const char* szPrice, const char* szStatus,
    float fPaid = 0.0f, float fBuilt = 0.0f)
{
    InvestRow row;
    row.id = id;
    row.strName = szName;
    row.strPicture = GetInvestPicture(szModel);
    row.strClassic = GetClassicInvestPicture(szModel);
    row.strPrice = szPrice;
    row.strStatus = szStatus;
    row.fPaid = fPaid;
    row.fBuilt = fBuilt;
    return row;
}

// It can't be built now, and without bAvailable something else has to come first
static InvestRow PreviewInvestAlert(int id, const char* szName, const char* szModel, const char* szPrice, const char* szStatus,
    bool bAvailable = true, float fPaid = 0.0f)
{
    InvestRow row = PreviewInvestRow(id, szName, szModel, szPrice, szStatus, fPaid);
    row.bAvailable = bAvailable;
    row.bAlert = true;
    return row;
}

// The same as in the mockups of release-7-hangar: the outpost there is selected
static HangarInfo PreviewInvest()
{
    HangarInfo info = PreviewMapTeleport();
    info.teleport = TeleportPanelInfo();
    info.strMoney = "$1,300";
    info.invest.bOpen = true;
    info.invest.rows = {
        PreviewInvestRow(1, "Build Miner (2/4)", "utl500", "$3,500", "0m:40s left", 1.0f, 0.55f),
        PreviewInvestRow(2, "Build Outpost (1)", "ss510", "$3,750", "$1,250 of $5,000 paid", 0.25f),
        PreviewInvestRow(3, "Build Refinery (1)", "ss506", "$3,000", "Constructor en route", 1.0f, 1.0f),
        PreviewInvestAlert(4, "Build Supremacy (0)", "ss500", "$10,000", "No carbonaceous asteroid available"),
        PreviewInvestAlert(5, "Build TowerAC (4/4)", "acs02", "$1,000", "At maximum"),
        PreviewInvestAlert(6, "Build Shipyard (0)", "acs05", "$15,000", "Needs first: Upgrade Garrison", false),
        PreviewInvestAlert(7, "Build Teleport (Lt) (0)", "ss507", "$2,250", "Obsolete", false),
    };
    info.invest.iSelected = 1;
    info.invest.iGroup = 0;
    for (int i = 0; i < c_cInvestmentGroups; ++i)
        info.invest.rgbLit[i] = i != 3;
    info.invest.bShowAll = true;
    info.invest.strName = "Outpost";
    info.invest.strCost = "$5,000";
    info.invest.strTime = "60 sec";
    info.invest.strDescription = "Build to move your launch point closer to the enemy and to establish territorial control. "
        "It provides no technology benefits.";
    info.invest.strInvest = "Invest $1,300";
    info.invest.strPart = "Add 10% ($500)";
    info.invest.bCanInvest = true;
    info.invest.bCanPart = true;

    for (MapSector& sector : info.map.sectors) {
        sector.bRing = sector.iOwner != 1 && sector.strName != "Deneb";
        sector.bWarning = false;
    }
    info.map.iPointed = -1;
    info.map.strHint = "Ringed: has a rock for an Outpost";
    info.map.strName = "Vega Sector";
    info.map.strNote = "You're here";
    info.map.bNoteIsWarning = false;
    info.map.strAssets = "Garrison \xB7 3 Enh Fighter, 1 Bomber";
    info.map.strRocks = "He3 1,250 \xB7 1 silicon rock \xB7 1 probe";
    return info;
}

static void AddSlot(LoadoutInfo& info, LoadoutGroup group, const char* szName = "", const char* szModel = "", const char* szAmount = "")
{
    LoadoutSlot slot;
    slot.group = group;
    slot.strName = slot.strTitle = szName;
    slot.strModel = szModel;
    slot.strAmount = szAmount;
    info.slots.push_back(slot);
}

// What the mouse is over, and what it says about it
static void PointAt(LoadoutInfo& info, int iSlot, const char* szTitle, const char* szDescription, const std::vector<LoadoutNumber>& numbers)
{
    LoadoutSlot& slot = info.slots[iSlot];
    slot.strTitle = szTitle;
    slot.strDescription = szDescription;
    slot.numbers = numbers;
    info.iPointed = iSlot;
}

static void PreviewLoadoutStatus(LoadoutInfo& info)
{
    info.strBase = "Garrison in Vega";
    info.fHull = 0.88f;
    info.strKillBonus = "Kill bonus 25%";
    info.strOrders = "Defend Garrison";
    info.strMoney = "$1,300";
    info.strHud = "HUD: Default   CortUI v3.0";
    info.rgbSaved[1] = info.rgbSaved[2] = true;
    info.chat.lines = { { "Raven", "Miner is out, cover it" }, { "Kestrel", "Bomber leaving Vega, need a gunner" } };
}

// The ships and parts are like those of PCore016, with the numbers of the mockups.
static LoadoutInfo PreviewFighter()
{
    LoadoutInfo info;
    PreviewLoadoutStatus(info);
    info.strShip = info.strHull = "Enh Fighter";
    info.strModel = "fig21";
    info.strPrice = "Free";
    info.strDescription = "Typically deployed for prolonged combat situations that require quick response and good range, this fighter has "
        "3 weapon mounts, hardpoints for missiles, and an average scan range.";
    info.stats[lsMaxSpeed] = { "120", 0.67f, 0.67f };
    info.stats[lsAcceleration] = { "22", 0.70f, 0.78f };
    info.stats[lsTurnRate] = { "60", 1.0f, 1.0f };
    info.stats[lsHitPoints] = { "350", 0.06f, 0.06f };
    info.stats[lsEnergy] = { "1200", 0.50f, 0.50f };
    info.stats[lsScanRange] = { "700", 0.10f, 0.10f };
    info.stats[lsSignature] = { "108%", 0.46f, 0.50f };
    info.strDefense = "Light";
    AddSlot(info, LoadoutGroup::Weapons, "PW Gat Gun 3", "wep09");
    AddSlot(info, LoadoutGroup::Weapons, "PW Gat Gun 3", "wep09");
    AddSlot(info, LoadoutGroup::Weapons, "EW Disruptor 2", "wep07");
    AddSlot(info, LoadoutGroup::Missiles, "MRM Quickfire 1", "mis08", "20");
    AddSlot(info, LoadoutGroup::Equipment, "Booster 2", "acs48");
    AddSlot(info, LoadoutGroup::Equipment, "Sm Shield 2", "acs30");
    AddSlot(info, LoadoutGroup::Equipment, "Prox Mine 1", "dn_ptminprx", "3");
    AddSlot(info, LoadoutGroup::Equipment, "Counter 1", "acs40", "20");
    AddSlot(info, LoadoutGroup::Cargo, "MRM Quickfire 1", "mis08", "20");
    AddSlot(info, LoadoutGroup::Cargo, "Ammo", "acs29", "900");
    AddSlot(info, LoadoutGroup::Cargo, "Fuel", "acs36", "9");
    AddSlot(info, LoadoutGroup::Cargo);
    AddSlot(info, LoadoutGroup::Cargo);
    info.cCashSlots = 3;
    PointAt(info, 0, "PW Gat Gun 3", "A Scout and Fighter-mounted particle weapon good against Fighter-class ships.", {
        { "Damage/sec", "31", 0.62f }, { "Shots/sec", "10", 0.67f }, { "Signature", "20%", 0.10f },
        { "Range", "800", 0.40f }, { "Speed", "800", 0.64f }, { "Damage class", "very light" },
    });
    return info;
}

static LoadoutInfo PreviewBomber()
{
    LoadoutInfo info;
    PreviewLoadoutStatus(info);
    info.strShip = info.strHull = "Bomber";
    info.strModel = "bom05b";
    info.strPrice = "$500";
    info.strShipValue = "+ $500 ship";
    info.strDescription = "A medium ship with anti-base weapons and 2 turrets (AC).";
    info.stats[lsMaxSpeed] = { "60", 0.33f, 0.33f };
    info.stats[lsAcceleration] = { "14", 0.44f, 0.47f };
    info.stats[lsTurnRate] = { "20", 0.33f, 0.33f };
    info.stats[lsHitPoints] = { "800", 0.13f, 0.13f };
    info.stats[lsEnergy] = { "1500", 0.63f, 0.63f };
    info.stats[lsScanRange] = { "1600", 0.22f, 0.22f };
    info.stats[lsSignature] = { "208%", 0.24f, 0.25f };
    info.strDefense = "Medium";
    AddSlot(info, LoadoutGroup::Weapons, "ER Nanite 1", "wep18");
    AddSlot(info, LoadoutGroup::Weapons);
    AddSlot(info, LoadoutGroup::Missiles, "SRM Anti-Base 1", "mis11", "8");
    AddSlot(info, LoadoutGroup::Turrets, "PW AutoCan 1", "wep02", "Raven");
    AddSlot(info, LoadoutGroup::Turrets, "PW AutoCan 1", "wep02", "Open");
    AddSlot(info, LoadoutGroup::Equipment, "Med Shield 1", "acs39");
    AddSlot(info, LoadoutGroup::Equipment, "Counter 1", "acs40", "20");
    AddSlot(info, LoadoutGroup::Cargo, "SRM Anti-Base 1", "mis11", "8");
    AddSlot(info, LoadoutGroup::Cargo, "SRM Anti-Base 1", "mis11", "8");
    AddSlot(info, LoadoutGroup::Cargo, "Ammo", "acs29", "1200");
    AddSlot(info, LoadoutGroup::Cargo);
    AddSlot(info, LoadoutGroup::Cargo);
    info.cCashSlots = 5;
    PointAt(info, 3, "PW AutoCan 1", "A particle weapon good against Fighter-class ships.", {
        { "Damage/sec", "27", 0.54f }, { "Shots/sec", "6", 0.40f }, { "Signature", "30%", 0.15f },
        { "Range", "1000", 0.50f }, { "Speed", "900", 0.72f }, { "Damage class", "light" },
    });
    return info;
}

// With all five kinds of equipment, which makes the slots a little lower
static LoadoutInfo PreviewStealthFighter()
{
    LoadoutInfo info = PreviewFighter();
    info.strShip = info.strHull = "Stealth Fighter";
    info.strModel = "fig17";
    info.strDescription = "A light ship that is hard to see, with a cloak and long range missiles.";
    info.stats[lsSignature] = { "40%", 1.0f, 1.0f };
    info.slots.clear();
    AddSlot(info, LoadoutGroup::Weapons, "PW Gat Gun 3", "wep09");
    AddSlot(info, LoadoutGroup::Weapons, "EW Sniper 1", "wep06");
    AddSlot(info, LoadoutGroup::Missiles, "LRM Hunter 1", "mis07", "6");
    AddSlot(info, LoadoutGroup::Equipment, "Lt Booster 1", "acs48");
    AddSlot(info, LoadoutGroup::Equipment, "Sm Shield 2", "acs30");
    AddSlot(info, LoadoutGroup::Equipment, "Sig Cloak 1", "acs38");
    AddSlot(info, LoadoutGroup::Equipment, "EWS Probe 1", "utl23", "3");
    AddSlot(info, LoadoutGroup::Equipment, "Counter 1", "acs40", "20");
    AddSlot(info, LoadoutGroup::Cargo, "LRM Hunter 1", "mis07", "6");
    AddSlot(info, LoadoutGroup::Cargo, "Ammo", "acs29", "900");
    AddSlot(info, LoadoutGroup::Cargo, "Fuel", "acs36", "9");
    AddSlot(info, LoadoutGroup::Cargo);
    AddSlot(info, LoadoutGroup::Cargo);
    PointAt(info, 5, "Sig Cloak 1", "Makes the ship harder to see while it is on. It uses energy.", {
        { "Cloaking", "75%", 0.75f }, { "Duration", "unlimited" },
    });
    return info;
}

// The new screens at base, see basescreen.h. They are not in the list above because tools/check-home.ps1 tries all of that one.
// Their list and button get what we are short from GetShortfall, like those of the real screen.
static const Money c_moneyPreview = 1300;

static void AddShip(LoadoutInfo& info, const char* szName, Money cost, Money shipValue, const char* szFlying = "")
{
    const int id = (int)info.choices.size();
    const bool bLookingAt = info.strHull == szName;
    if (bLookingAt)
        info.idLit = id;
    info.choices.push_back(GetShipChoice(id, szName, cost, GetShortfall(cost, c_moneyPreview, shipValue), bLookingAt, szFlying));
}

static void AddLockedShip(LoadoutInfo& info, const char* szName, const char* szPrice, const char* szUnlock)
{
    LoadoutChoice choice;
    choice.id = (int)info.choices.size();
    choice.strName = szName;
    choice.strPrice = szPrice;
    choice.strNote = szUnlock;
    choice.bLocked = true;
    info.choices.push_back(choice);
}

static void AddParts(LoadoutInfo& info, bool bOther, const std::vector<const char*>& names)
{
    for (const char* szName : names) {
        LoadoutChoice choice;
        choice.id = (int)info.choices.size();
        choice.strName = szName;
        choice.bOther = bOther;
        info.choices.push_back(choice);
    }
}

static void SetPreviewButtons(LoadoutInfo& info, Money cost, Money shipValue, bool bModern)
{
    const Money shortfall = GetShortfall(cost, c_moneyPreview, shipValue);
    info.buy = GetBuyButton(cost, shortfall, false, false, true, bModern);
    info.bCanLaunch = shortfall == 0;
}

static LoadoutInfo PreviewChoosePart()
{
    LoadoutInfo info = PreviewFighter();
    info.list = LoadoutList::CargoParts;
    info.cListsShown = 1;
    AddParts(info, false, { "Make slot empty", "PW Gat Gun 3", "EW Disruptor 2", "MRM Quickfire 1", "Booster 2", "Sm Shield 2",
        "Counter 1", "Ammo" });
    AddParts(info, true, { "PW Mini-Gun 1", "EW Sniper 1", "SRM Anti-Base 1", "Med Shield 1", "Lrg Shield 1", "Sig Cloak 1",
        "Lt Booster 1", "EW Utl Can 3" });
    info.idLit = 1;
    info.bDetails = true;
    info.details = info.slots[0];
    info.iPointed = 11; // the first empty cargo slot
    return info;
}

// Looking at a Bomber while flying an Enh Fighter
static LoadoutInfo PreviewBuyShip(bool bModernList, bool bModernButton)
{
    LoadoutInfo info = PreviewBomber();
    info.strShip = "Enh Fighter";
    info.strShipValue = "";
    info.slots[3].strAmount = "Open";
    info.list = LoadoutList::Ships;
    info.cListsShown = 1;
    AddShip(info, "Scout", 0, 0);
    AddShip(info, "Enh Fighter", 0, 0, "Flying now");
    if (bModernList) {
        AddLockedShip(info, "Interceptor", "Free", "Build Expansion, then research it");
        AddLockedShip(info, "Stealth Fighter", "Free", "Research Stealth Fighter");
    }
    AddShip(info, "Gunship", 250, 0);
    AddShip(info, "Bomber", 500, 0);
    if (bModernList) {
        AddLockedShip(info, "Troop Transport", "$500", "Build Expansion, then research it");
        AddLockedShip(info, "Destroyer", "$3,000", "Dock at a Shipyard");
        AddLockedShip(info, "Devastator", "$4,000", "Upgrade Heavy Class, dock at Shipyard");
    }
    SetPreviewButtons(info, 500, 0, bModernButton);
    return info;
}

// Too expensive, even with the Gunship traded in
static LoadoutInfo PreviewDevastator(bool bModernButton)
{
    LoadoutInfo info;
    PreviewLoadoutStatus(info);
    info.strShip = "Gunship";
    info.strShipValue = "+ $250 ship";
    info.strHull = "Devastator";
    info.strModel = "utl17a";
    info.strPrice = "$4,000";
    info.strDescription = "A heavy capital ship with anti-base weapons and 4 turrets (AC/SC/LT).";
    info.stats[lsMaxSpeed] = { "75", 0.42f, 0.42f };
    info.stats[lsAcceleration] = { "10", 0.31f, 0.31f };
    info.stats[lsTurnRate] = { "10", 0.17f, 0.17f };
    info.stats[lsHitPoints] = { "3500", 0.58f, 0.58f };
    info.stats[lsEnergy] = { "2500", 1.0f, 1.0f };
    info.stats[lsScanRange] = { "1600", 0.22f, 0.22f };
    info.stats[lsSignature] = { "350%", 0.14f, 0.14f };
    info.strDefense = "Heavy";
    AddSlot(info, LoadoutGroup::Weapons, "EW SkyRip LE", "wep90");
    AddSlot(info, LoadoutGroup::Turrets, "PW AutoCan 2", "wep02", "Open");
    AddSlot(info, LoadoutGroup::Turrets, "PW AutoCan 2", "wep02", "Open");
    AddSlot(info, LoadoutGroup::Turrets, "PW SkyCap 1", "wep12", "Open");
    AddSlot(info, LoadoutGroup::Turrets, "PW SkyCap 1", "wep12", "Open");
    AddSlot(info, LoadoutGroup::Equipment, "Lrg Shield 1", "acs34");
    AddSlot(info, LoadoutGroup::Equipment, "Counter 1", "acs40", "40");
    AddSlot(info, LoadoutGroup::Cargo, "Ammo", "acs29", "2250");
    AddSlot(info, LoadoutGroup::Cargo, "Ammo", "acs29", "2250");
    for (int i = 0; i < 3; ++i)
        AddSlot(info, LoadoutGroup::Cargo);
    info.cCashSlots = 5;
    SetPreviewButtons(info, 4000, 250, bModernButton);
    return info;
}

// A free, an affordable and two too expensive ships, at a base that sells them all
static LoadoutInfo PreviewShipPrices(LoadoutInfo info)
{
    info.list = LoadoutList::Ships;
    info.cListsShown = 1;
    AddShip(info, "Enh Fighter", 0, 250);
    AddShip(info, "Gunship", 250, 250, "Flying now");
    AddShip(info, "Bomber", 500, 250);
    AddShip(info, "Destroyer", 3000, 250);
    AddShip(info, "Devastator", 4000, 250);
    return info;
}

// ---- the live base (livebase.h). The game draws the sector behind it, and a preview doesn't ----

static HangarInfo PreviewLiveBase()
{
    HangarInfo info = PreviewHangar();
    info.strBase = "Garrison in Vega";
    info.strShip = "Enh Fighter";
    info.strOrders = "Defend Garrison";
    info.strMoney = "$60";
    info.chat.lines = { { "Kestrel", "Bomber leaving Vega, need a gunner" }, { "Raven", "Two on Miner 2" },
        { "Halcyon", "Defend the Garrison", true, Color::White(), true }, { "Ozone (all)", "Nice miner", false, Color(0.35f, 0.55f, 1.0f) },
        { "Tamber", "Outpost in Altair is getting hit" } };

    info.map = PreviewMapInfo(2);
    info.map.sectors = { PreviewSector(1, "Vega", -0.8f, 0.1f, 0, 4, 2), PreviewSector(2, "Altair", -0.3f, 0.7f, 0, 3, 3),
        PreviewSector(3, "Deneb", -0.3f, -0.5f, 0, 1), PreviewSector(4, "Castor", 0.1f, 0.1f, -1, 1, 2),
        PreviewSector(5, "Lyra", 0.2f, 0.8f), PreviewSector(6, "Rigel", 0.8f, 0.5f, 1, 0, 5), PreviewSector(7, "Mira", 0.75f, -0.4f, 1, 0, 2) };
    info.map.links = { { 0, 1 }, { 0, 2 }, { 1, 3 }, { 2, 3 }, { 1, 4 }, { 4, 5 }, { 3, 5 }, { 3, 6 }, { 2, 6 } };
    info.map.sectors[1].bWarning = true;
    info.map.strName = "Vega Sector";
    info.map.strAssets = "Garrison \xB7 3 Enh Fighter, 1 Miner \xB7 Enemy: 2 Scout";
    info.map.strRocks = "He3 2,400 \xB7 1 uranium rock \xB7 2 probes";

    info.live.bShow = true;
    info.live.strLaunchFrom = "from Garrison in Vega";
    info.live.ship = { { "1", "PW Gat Gun 3", "" }, { "2", "PW Gat Gun 3", "" }, { "3", "EW Disruptor 2", "" }, { "5", "MRM Quickfire 1", "20" },
        { "6", "Counter 1", "20" }, { "7", "Sm Shield 2", "" }, { "9", "Booster 2", "" }, { "0", "Prox Mine 1", "3" },
        { "", "Cargo", GetLiveCargoText(3, 5) } };
    info.live.strWarning = "Outpost in Altair is at risk";
    info.live.strWarningButton = "Go there";
    info.live.launch[0].strName = "Outpost, Altair";
    info.live.launch[0].strState = "At risk";
    info.live.launch[0].bWarning = true;
    info.live.launch[1].strName = "Shipyard, Deneb";
    info.live.launch[1].strState = "Quiet";
    std::fill(std::begin(info.live.orders.rgbVerbOn), std::end(info.live.orders.rgbVerbOn), true);
    info.loot.total = 1240;
    info.loot.rgcFrom[c_csPilot] = 2;
    info.loot.rgAmountFrom[c_csPilot] = 1240;
    info.loot.bToCommander = true;
    return info;
}

// The same with the panel of another preview
static HangarInfo PreviewLiveBaseWith(const HangarInfo& infoPanel)
{
    HangarInfo info = PreviewLiveBase();
    info.teleport = infoPanel.teleport;
    info.invest = infoPanel.invest;
    info.teams = infoPanel.teams;
    return info;
}

static const HomePreview c_basePreviews[] = {
    { "live-base", nullptr, nullptr, PreviewLiveBase },
    // everything that can be there at once, with the longest names
    { "live-base-full", nullptr, nullptr, []() {
        HangarInfo info = PreviewLiveBase();
        info.strBase = "Expansion Complex 12 in WWWWWWWWWWWWWWWWWWWWWWWW";
        info.live.strLaunchFrom = "from " + info.strBase;
        info.strShip = "WWWWWWWWWWWWWWWWWWWWWWWW's Bomber";
        info.strMoney = "$1,234,567,890";
        info.strNewOrder = "Pick up the technology WWWWWWWWWWWWWWWWWWWWWWWW";
        info.strOrders = "Join WWWWWWWWWWWWWWWWWWWWWWWW in Aleph Centauri";
        info.strAboard = "You are in a turret";
        info.strAboardWhom = "Turret of WWWWWWWWWWWWWWWWWWWWWWWW";
        info.strLaunch = "Leave turret and launch";
        info.strWaitingRoom = "Waiting room: 3 players";
        info.strCountdown = "The match starts in 42 seconds";
        info.bCanStartMatch = true;
        info.chat.bUrgent = true;
        info.chat.notices = { "Raven has proposed that your team resign.  Press [Y] to vote yes, [N] to vote no." };
        info.live.strNotice = GetLiveMoveText(LiveMove::LostShip, (PCC)info.strBase, "", "WWWWWWWWWWWWWWWWWWWWWWWW", "Scout").c_str();
        info.live.bNoticeUrgent = true;
        info.live.strLooking = "Looking at WWWWWWWWWWWWWWWWWWWWWWWW";
        info.live.strNoRadar = "No radar here. You see what your team has found before.";
        info.live.bViewButtons = info.live.bCanFollow = true;
        info.live.ship.insert(info.live.ship.begin(), 4, { "4", "WWWWWWWWWWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWWWWWWWWWW" });
        info.live.ship = FitLiveShipRows(info.live.ship, c_cLiveShipRows);
        info.live.orders.recipient = c_cLiveRecipients;
        info.live.orders.strRecipient = "WWWWWWWWWWWWWWWWWWWWWWWW";
        info.live.orders.verb = c_cidBuild - c_cidAttack;
        info.live.orders.strHint = "Right click the rock to build there";
        info.live.orders.bWingsOpen = true;
        info.loot.total = 1234567890;
        return info;
    } },
    // just after a click on the base in Altair
    { "live-base-moved", nullptr, nullptr, []() {
        HangarInfo info = PreviewLiveBase();
        info.strBase = "Outpost in Altair";
        info.live.strLaunchFrom = "from " + info.strBase;
        info.live.strNotice = GetLiveMoveText(LiveMove::Arrived, (PCC)info.strBase, "", "Enh Fighter", "Enh Fighter").c_str();
        info.map.iHere = 1;
        info.map.strName = "Altair Sector";
        info.map.sectors[0].bRing = true;
        info.map.strHint = GetLiveMapHint("", "Altair", false, "", false, true).c_str();
        return info;
    } },
    { "live-base-look", nullptr, nullptr, []() {
        HangarInfo info = PreviewLiveBase();
        info.live.strLooking = "Looking at Rigel";
        info.map.sectors[1].bRing = true;
        info.map.iPointed = 5;
        info.map.strName = "Rigel Sector";
        info.map.strNote = "Enemy fighter spotted";
        info.map.bNoteIsWarning = true;
        info.map.strAssets = "Enemy: Garrison \xB7 5 Scout";
        info.map.strHint = GetLiveMapHint("Rigel", "Vega", false, "", false, true).c_str();
        return info;
    } },
    { "live-base-no-view", nullptr, nullptr, []() {
        HangarInfo info = PreviewLiveBase();
        info.live.strNoView = "Waiting for the view of Vega...";
        return info;
    } },
    { "live-base-teleport", nullptr, nullptr, []() { return PreviewLiveBaseWith(PreviewTeleport()); } },
    { "live-base-invest", nullptr, nullptr, []() { return PreviewLiveBaseWith(PreviewInvest()); } },
    { "live-base-teams", nullptr, nullptr, []() { return PreviewLiveBaseWith(PreviewTeamsPanel()); } },
    { "live-base-teams-alone", nullptr, nullptr, []() { return PreviewLiveBaseWith(PreviewTeamsPanelAlone()); } },
    // the hangar, with the way back to it
    { "live-base-hangar", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.live.bCanOpen = true;
        return info;
    } },
    { "hangar", nullptr, nullptr, PreviewHangar },
    { "hangar-teams", nullptr, nullptr, PreviewTeamsPanel },
    { "hangar-hover", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.strButtonLook = "hover";
        return info;
    } },
    { "hangar-turret", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.strShip = "Nova's Bomber";
        info.bLargeShip = true;
        info.strNewOrder = "Defend Alpha Station";
        info.strAboard = "You are in a turret";
        info.strAboardWhom = "Turret of Nova";
        info.strLaunch = "Leave turret and launch";
        return info;
    } },
    { "hangar-observer", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.strShip = "Nova's Fighter";
        info.strOrders = "None";
        info.strAboard = "You are an observer";
        info.strAboardWhom = "Observer of Nova";
        info.strLaunch = "Leave ship and launch";
        info.bCanInvest = false;
        return info;
    } },
    { "hangar-waiting", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.strOrders = "None";
        info.strWaitingRoom = "Waiting room: 3 players";
        info.strCountdown = "The match starts in 42 seconds";
        info.bCanStartMatch = true;
        return info;
    } },
    { "hangar-loot-given", nullptr, nullptr, []() { return PreviewLoot(false); } },
    { "hangar-loot-kept", nullptr, nullptr, []() {
        HangarInfo info = PreviewLoot(true);
        info.strButtonLook = "hover";
        return info;
    } },
    // a line for each source, and the largest amounts ten full slots can hold
    { "hangar-loot-all", nullptr, nullptr, []() {
        HangarInfo info = PreviewLoot(true);
        info.loot.rgcFrom[c_csMiner] = 5;
        info.loot.rgAmountFrom[c_csMiner] = 163835;
        info.loot.rgcFrom[c_csPilot] = 4;
        info.loot.rgAmountFrom[c_csPilot] = 131068;
        info.loot.rgcFrom[c_csMap] = 1;
        info.loot.rgAmountFrom[c_csMap] = 32767;
        info.loot.total = 327670;
        return info;
    } },
    // with the setting only in the game menu
    { "hangar-loot-menu", nullptr, nullptr, []() {
        HangarInfo info = PreviewLoot(true);
        info.loot.bShowSetting = false;
        return info;
    } },
    // everything at once, with the longest names
    { "hangar-full", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.strBase = "WWWWWWWWWWWWWWWWWWWWWWWW in WWWWWWWWWWWWWWWWWWWWWWWW";
        info.fShields = 0.0f;
        info.fHull = 0.01f;
        info.strShip = "WWWWWWWWWWWWWWWWWWWWWWWW's WWWWWWWWWWWWWWWWWWWWWWWW";
        info.bLargeShip = true;
        info.strKillBonus = "Kill bonus 150%";
        info.strNewOrder = "Pick up the technology WWWWWWWWWWWWWWWWWWWWWWWW";
        info.strOrders = "Pick up the technology WWWWWWWWWWWWWWWWWWWWWWWW";
        info.strAboard = "You are in a turret";
        info.strAboardWhom = "Turret of WWWWWWWWWWWWWWWWWWWWWWWW";
        info.strLaunch = "Leave turret and launch";
        info.strMoney = "$1,234,567,890";
        info.strWaitingRoom = "Waiting room: 100 players";
        info.strCountdown = "The match starts in 120 seconds";
        info.bCanStartMatch = true;
        return info;
    } },
    { "chat-empty", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.chat.lines.clear();
        return info;
    } },
    // as many lines as the game gives it, the longest texts last
    { "chat-long", nullptr, nullptr, []() {
        HangarInfo info = PreviewChatLines(96);
        info.chat.lines.push_back({ "HQ", "Defend Alpha Station in Sol", true, Color::White(), true });
        info.chat.lines.push_back({ "Blue_Falcon (all)", "Good game everyone, see you on Saturday", false, Color(1.0f, 0.75f, 0.2f) });
        info.chat.lines.push_back({ "Kestrel", "Their carrier is two jumps out with three bombers behind it, so I need everyone who can fly a fighter "
            "at the Vega aleph now, and someone has to stay here with the miners until the new outpost is finished" });
        info.chat.lines.push_back({ "WWWWWWWWWWWWWWWWWWWWWWWW (WWWWWWWWWWWWWWWWWWWWWWWW)",
            "NospacesNospacesNospacesNospacesNospacesNospacesNospacesNospacesEnd" });
        return info;
    } },
    // 40 lines: two pages up from the end and one down, and then one up and one down, which is the end again
    { "chat-scrolled", nullptr, nullptr, []() {
        HangarInfo info = PreviewChatLines(40);
        info.chatPages = { true, true, false };
        return info;
    } },
    { "chat-scrolled-back", nullptr, nullptr, []() {
        HangarInfo info = PreviewChatLines(40);
        info.chatPages = { true, false };
        return info;
    } },
    { "chat-vote", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.chat.bUrgent = true;
        info.chat.notices = { "Raven has proposed that your team resign.  Press [Y] to vote yes, [N] to vote no." };
        return info;
    } },
    // a vote, the waiting room and a warning together, with more chat than fits under them
    { "chat-notices", nullptr, nullptr, []() {
        HangarInfo info = PreviewChatLines(12);
        info.strWaitingRoom = "Waiting room: 3 players";
        info.strCountdown = "The match starts in 42 seconds";
        info.chat.bUrgent = true;
        info.chat.notices = {
            "Raven has proposed that your team resign.  Press [Y] to vote yes, [N] to vote no.",
            "Waiting room: 3 players. The match starts in 42 seconds",
            "Alpha Station is under attack",
        };
        return info;
    } },
    // the start of a match: a burst of warnings must not hide the messages, with and without chat
    { "chat-burst", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.chat.lines.clear();
        info.chat.bUrgent = true;
        info.chat.notices = ChooseNotices({}, PreviewBurst(), info.chat.lines);
        return info;
    } },
    { "chat-burst-busy", nullptr, nullptr, []() {
        HangarInfo info = PreviewChatLines(12);
        info.chat.bUrgent = true;
        info.chat.notices = ChooseNotices({}, PreviewBurst(), info.chat.lines);
        return info;
    } },
    { "chat-typing", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.chat.bTyping = true;
        info.chat.strTypingTo = "To Alpha Squad:";
        info.chat.strTyping = "I can gun for you|";
        return info;
    } },
    // shows the end of the text, with the cursor
    { "chat-typing-long", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.chat.bTyping = true;
        info.chat.strTypingTo = "To WWWWWWWWWWWWWWWWWWWWWWWW:";
        info.chat.strTyping = "Their carrier is two jumps out with three bombers behind it, so I need everyone who can fly at the Vega aleph now|";
        info.chat.nTextSize = 3;
        return info;
    } },
    { "teleport", nullptr, nullptr, PreviewTeleport },
    { "teleport-none", nullptr, nullptr, []() {
        HangarInfo info = PreviewTeleport();
        info.teleport.rows.clear();
        info.teleport.iSelected = -1;
        info.teleport.strButton = "";
        return info;
    } },
    // one that can't keep our ship, two bases that we can't launch from, and one of those selected
    { "teleport-no-ship", nullptr, nullptr, []() {
        HangarInfo info = PreviewTeleport();
        info.teleport.rows[1].strNote = "(can't keep your ship)";
        info.teleport.rows[1].bDim = true;
        info.teleport.rows[2].strNote = "(no ship for you)";
        info.teleport.rows[3].strNote = "(ships cost too much)";
        info.teleport.rows[3].bDim = true;
        info.teleport.iSelected = 3;
        info.teleport.strButton = "Teleport to Shipyard";
        info.teleport.strProblem = "You can't afford a ship at Shipyard";
        return info;
    } },
    // nothing selected yet, and sorted by turrets: the most free ones first, and then the other way around
    { "teleport-turrets", nullptr, nullptr, []() {
        HangarInfo info = PreviewTeleport();
        info.teleport.sort = TeleportSort::Turrets;
        SortTeleportRows(info.teleport.rows, info.teleport.sort, false);
        info.teleport.iSelected = -1;
        info.teleport.strButton = "";
        return info;
    } },
    { "teleport-reversed", nullptr, nullptr, []() {
        HangarInfo info = PreviewTeleport();
        info.teleport.sort = TeleportSort::Sector;
        info.teleport.bReversed = true;
        SortTeleportRows(info.teleport.rows, info.teleport.sort, true);
        info.teleport.iSelected = -1;
        info.teleport.strButton = "";
        return info;
    } },
    // more rows than fit, the longest names, a gunner with a new order, and the waiting room in the chat
    { "teleport-many", nullptr, nullptr, []() {
        HangarInfo info = PreviewTeleport();
        info.strShip = "WWWWWWWWWWWWWWWWWWWWWWWW's Bomber";
        info.strNewOrder = "Pick up the technology WWWWWWWWWWWWWWWWWWWWWWWW";
        info.strAboard = "You are in a turret";
        info.strAboardWhom = "Turret of WWWWWWWWWWWWWWWWWWWWWWWW";
        info.strLaunch = "Leave turret and launch";
        info.strWaitingRoom = "Waiting room: 3 players";
        info.strCountdown = "The match starts in 42 seconds";
        info.chat.bUrgent = true;
        info.chat.notices = { "Waiting room: 3 players. The match starts in 42 seconds", "You received a payday of $1000000.",
            "HQ (all): This is the waiting room. The game hasn't started yet." };
        info.teleport.rows.push_back({ true, 4, "WWWWWWWWWWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWWWWWWWWWW", "WWWWWWWWWWWWWWWWWWWWWWWW", 10, 10, true });
        for (int i = 5; i <= 20; ++i)
            info.teleport.rows.push_back({ true, i, "Pilot " + ZString(i), "Bomber", "Sol", 1, 2 });
        SortTeleportRows(info.teleport.rows, TeleportSort::Ship, true);
        info.teleport.sort = TeleportSort::Ship;
        info.teleport.bReversed = true;
        info.teleport.iSelected = 0;
        info.teleport.strButton = "Board WWWWWWWWWWWWWWWWWWWWWWWW's WWWWWWWWWWWWWWWWWWWWWWWW";
        return info;
    } },
    // the modern map in the ship's place: the smallest, a large one, one too large to show at once, and more than two teams
    { "map-two", nullptr, nullptr, []() { return PreviewMap(PreviewTwoSectors()); } },
    { "map-large", nullptr, nullptr, []() { return PreviewMap(PreviewRings({ 7, 16 }, 0.9f)); } },
    { "map-drag", nullptr, nullptr, []() { return PreviewMap(PreviewRings({ 6, 13, 20 }, 1.9f)); } },
    { "map-teams", nullptr, nullptr, []() { return PreviewMap(PreviewTeams()); } },
    // between the flashes, which is when the sectors that a commander marked look marked
    { "map-highlights", nullptr, nullptr, []() {
        SectorMapInfo map = PreviewTeams();
        map.bFlash = false;
        map.sectors[4].highlight = c_chImportant;
        map.sectors[5].highlight = c_chDanger;
        return PreviewMap(map);
    } },
    // beside the teleport panel
    { "map-teleport", nullptr, nullptr, PreviewMapTeleport },
    { "map-teleport-large", nullptr, nullptr, []() {
        HangarInfo info = PreviewMapTeleport();
        info.map = PreviewRings({ 7, 16 }, 0.9f);
        return info;
    } },
    // the old map, which the game draws in the gap over the ship and a preview doesn't
    { "map-classic", nullptr, nullptr, []() {
        HangarInfo info = PreviewHangar();
        info.map.bClassicOpen = true;
        info.strWaitingRoom = "Waiting room: 3 players";
        info.strCountdown = "The match starts in 42 seconds";
        info.bCanStartMatch = true;
        info.strAboard = "You are in a turret";
        info.strAboardWhom = "Turret of Nova";
        info.strLaunch = "Leave turret and launch";
        return info;
    } },
    // the least room, with the longest names
    { "map-crowded", nullptr, nullptr, []() {
        HangarInfo info = PreviewMap(PreviewTeams());
        for (MapSector& sector : info.map.sectors)
            sector.strName = "WWWWWWWWWWWWWWWWWWWWWWWW";
        info.map.strName = "WWWWWWWWWWWWWWWWWWWWWWWW Sector";
        info.map.strNote = "Enemy carrier near your station";
        info.map.bNoteIsWarning = true;
        info.map.strAssets = "Garrison, 3 Outpost, 2 Refinery, Shipyard \xB7 12 Enh Fighter, 4 Bomber, 3 Scout, 2 Miner \xB7 Bios: 1 Scout";
        info.strNewOrder = "Defend Alpha Station";
        info.strAboard = "You are in a turret";
        info.strAboardWhom = "Turret of Nova";
        info.strLaunch = "Leave turret and launch";
        info.strWaitingRoom = "Waiting room: 3 players";
        info.strCountdown = "The match starts in 42 seconds";
        info.bCanStartMatch = true;
        return info;
    } },
    { "invest", nullptr, nullptr, PreviewInvest },
    // the states that aren't in the one above, with something selected that needs others first. The old map goes on the left
    { "invest-states", nullptr, nullptr, []() {
        HangarInfo info = PreviewInvest();
        info.map = SectorMapInfo();
        InvestPanelInfo& invest = info.invest;
        invest.rows = {
            PreviewInvestRow(1, "Build Outpost (0)", "ss510", "$5,000", "Nothing paid yet"),
            PreviewInvestRow(2, "Build Garrison (1)", "ss500", "$5,000", "Preparing builder \xB7 0m:08s left", 1.0f, 0.87f),
            PreviewInvestRow(3, "Build Refinery (1)", "ss506", "$3,000", "Constructor waiting for orders", 1.0f, 1.0f),
            PreviewInvestRow(4, "Enhanced Fighter", "acs02", "$10,000", "Completed", 1.0f, 1.0f),
            PreviewInvestRow(5, "Gat Gun 2", "ss507", "$7,500", "Paid for", 1.0f),
            PreviewInvestAlert(6, "Build Supremacy (0)", "ss500", "$2,500", "No carbonaceous asteroid available", true, 0.75f),
            PreviewInvestAlert(7, "Build Shipyard (0)", "acs05", "$11,250",
                "Needs first: Upgrade Garrison, Supremacy, Tactical, Expansion, Outpost", false, 0.25f),
        };
        invest.iSelected = 6;
        invest.iGroup = 5;
        invest.bShowCompleted = false;
        invest.strName = "Shipyard";
        invest.strCost = "$15,000";
        invest.strTime = "180 sec";
        invest.strDescription = "Allows the construction of capital ships.";
        invest.strNeeds = "Needs first: Upgrade Garrison, Supremacy, Tactical, Expansion, Outpost";
        invest.strInvest = "Invest";
        invest.strPart = "Add 10%";
        invest.bCanInvest = false;
        invest.bCanPart = false;
        return info;
    } },
    { "invest-empty", nullptr, nullptr, []() {
        HangarInfo info = PreviewInvest();
        info.invest = InvestPanelInfo();
        info.invest.bOpen = true;
        info.invest.strEmpty = "There is nothing to build or research here yet. Show all lists what comes later.";
        info.map.strHint = "Click a sector to view it";
        return info;
    } },
    // one that Artwork has no picture for, and one whose core names none
    { "invest-no-picture", nullptr, nullptr, []() {
        HangarInfo info = PreviewInvest();
        info.invest.rows[0].strPicture = GetInvestPicture("no-such-picture");
        info.invest.rows[1].strPicture = GetInvestPicture("");
        info.invest.rows[5].strPicture = "";
        return info;
    } },
    // more rows than fit, and the longest texts
    { "invest-many", nullptr, nullptr, []() {
        HangarInfo info = PreviewInvest();
        InvestPanelInfo& invest = info.invest;
        invest.rows[0].strName = "Build WWWWWWWWWWWWWWWWWWWWWWWW (100/100)";
        invest.rows[0].strPrice = "$1,000,000";
        invest.rows[1].strStatus = "$1,234,567,890 of $2,345,678,901 paid";
        invest.rows[5].strStatus = "Needs first: WWWWWWWWWWWWWWWWWWWWWWWW, WWWWWWWWWWWWWWWWWWWWWWWW and more";
        for (int i = 8; i <= 30; ++i)
            invest.rows.push_back(PreviewInvestRow(i, "Build Outpost (1)", "ss510", "$5,000", "Nothing paid yet"));
        invest.strName = "WWWWWWWWWWWWWWWWWWWWWWWW";
        invest.strCost = "$2,345,678,901";
        invest.strDescription = "Build to move your launch point closer to the enemy and to establish territorial control. "
            "It provides no technology benefits. Build to move your launch point closer to the enemy and to establish territorial "
            "control. It provides no technology benefits.";
        invest.strNeeds = "Needs first: Upgrade Garrison, Supremacy, Tactical, Expansion, Outpost, Enhanced Fighter, Gat Gun 2, "
            "Upgrade Garrison, Supremacy, Tactical, Expansion, Outpost, Enhanced Fighter, Gat Gun 2";
        invest.strInvest = "Invest $1,234,567,890";
        invest.strPart = "Add 10% ($234,567,890)";
        info.strMoney = "$1,234,567,890";
        return info;
    } },
    { "loadout", nullptr, nullptr, nullptr, PreviewFighter },
    { "loadout-modern-pictures", nullptr, nullptr, nullptr, []() {
        LoadoutInfo info = PreviewFighter();
        info.bModernPictures = true;
        return info;
    } },
    { "loadout-bomber", nullptr, nullptr, nullptr, PreviewBomber },
    { "loadout-cloak", nullptr, nullptr, nullptr, PreviewStealthFighter },
    { "loadout-no-mouse", nullptr, nullptr, nullptr, []() {
        LoadoutInfo info = PreviewFighter();
        info.iPointed = -1;
        info.chat.bUrgent = true;
        info.chat.notices = { "Raven has proposed that your team resign.  Press [Y] to vote yes, [N] to vote no." };
        return info;
    } },
    { "loadout-choose-part", nullptr, nullptr, nullptr, PreviewChoosePart },
    // a slot that only takes some parts, with the mouse on none of them
    { "loadout-choose-weapon", nullptr, nullptr, nullptr, []() {
        LoadoutInfo info = PreviewFighter();
        info.list = LoadoutList::Parts;
        info.cListsShown = 1;
        AddParts(info, false, { "Make slot empty", "PW Gat Gun 3", "PW Mini-Gun 1", "EW Disruptor 2", "EW Nanite 1" });
        info.choices[4].strPrice = "$50";
        info.idLit = 1;
        return info;
    } },
    // more than fits, opened at one near the end
    { "loadout-choose-part-long", nullptr, nullptr, nullptr, []() {
        LoadoutInfo info = PreviewChoosePart();
        AddParts(info, false, { "Fuel", "Prox Mine 1", "EWS Probe 1", "EW Long Range Nanite Repair Gun 3", "SRM Dumbfire 2" });
        AddParts(info, true, { "ER Nanite 1", "PW AutoCan 1" });
        info.choices[19].strPrice = "$1,250";
        info.idLit = 19;
        return info;
    } },
    { "loadout-buy-ship", nullptr, nullptr, nullptr, []() { return PreviewBuyShip(true, true); } },
    { "loadout-buy-ship-classic", nullptr, nullptr, nullptr, []() { return PreviewBuyShip(false, false); } },
    { "loadout-list-free", nullptr, nullptr, nullptr, []() {
        LoadoutInfo info = PreviewFighter();
        info.strShip = "Gunship";
        info.strShipValue = "+ $250 ship";
        info.iPointed = -1;
        SetPreviewButtons(info, 0, 250, true);
        return PreviewShipPrices(info);
    } },
    { "loadout-list-too-expensive", nullptr, nullptr, nullptr, []() { return PreviewShipPrices(PreviewDevastator(true)); } },
    { "loadout-ask-team", nullptr, nullptr, nullptr, []() { return PreviewDevastator(true); } },
    { "loadout-ask-team-classic", nullptr, nullptr, nullptr, []() { return PreviewDevastator(false); } },
    // aboard someone else's ship, with the longest texts, while typing
    { "loadout-aboard-long", nullptr, nullptr, nullptr, []() {
        LoadoutInfo info = PreviewBomber();
        info.strBase = "Supremacy Center in Aleph Centauri";
        info.strShip = "WWWWWWWWWWWWWWWWWWWWWWWW's Heavy Troop Transport";
        info.strHull = "Heavy Troop Transport";
        info.strAboard = "You are in a turret";
        info.strNewOrder = "Join WWWWWWWWWWWWWWWWWWWWWWWW in Aleph Centauri";
        info.strMoney = "$1,234,567,890";
        info.strDescription = PreviewFighter().strDescription + " " + PreviewFighter().strDescription;
        info.slots[0].strName = "EW Long Range Nanite Repair Gun 3";
        info.slots[3].strAmount = "WWWWWWWWWWWWWWWWWWWWWWWW";
        AddSlot(info, LoadoutGroup::Turrets, "PW AutoCan 1", "wep02", "Open");
        AddSlot(info, LoadoutGroup::Turrets);
        info.slots.back().strAmount = "Open";
        PointAt(info, 4, "PW AutoCan 1", (PCC)info.strDescription, info.slots[3].numbers);
        info.chat.lines = { { "WWWWWWWWWWWWWWWWWWWWWWWW (WWWWWWWWWWWWWWWWWWWWWWWW)", PreviewFighter().strDescription } };
        info.chat.bUrgent = true;
        info.chat.notices = { "Raven has proposed that your team resign.  Press [Y] to vote yes, [N] to vote no." };
        info.chat.bTyping = true;
        info.chat.strTypingTo = "To Alpha Squad:";
        info.chat.strTyping = "I will be there in a minute, please wait for me at the gate before you go in, they have two_";
        return info;
    } },
};

// "Your matches", see gameoverscreen.cpp
void AddMatchesHome(UiEngine& engine, std::map<std::string, std::function<bool()>>& actions, std::map<std::string, std::shared_ptr<Exposer>>& values);

static const HomePreview* g_pHomePreview = nullptr;        // the one showing
static std::vector<const HomePreview*> g_homePreviewsLeft;  // the ones to show after it, in order

void AddHomePreview(const ZString& strName)
{
    auto fnAdd = [&strName](const HomePreview& preview) {
        if (strcmp(preview.szName, (PCC)strName) != 0)
            return false;
        if (g_pHomePreview)
            g_homePreviewsLeft.push_back(&preview);
        else
            g_pHomePreview = &preview;
        return true;
    };
    for (const HomePreview& preview : c_homePreviews) {
        if (fnAdd(preview))
            return;
    }
    for (const HomePreview& preview : c_basePreviews) {
        if (fnAdd(preview))
            return;
    }
    debugf("Unknown home preview ignored: \"%s\"\n", (PCC)strName);
}

// Holds the preview, and logs what it really draws instead of what its script meant to show.
// Something under a filled area counts as hidden, but something under a picture, such as a panel, does not.
class PreviewImage : public WrapImage, private IDrawListener {
private:
    struct Item {
        enum { Text, Picture, Fill } type;
        Rect rect;
        Rect rectVisible;
        Color color;
        ZString strText;
    };

    std::vector<Item> m_items;
    const char* m_szLogName = nullptr;

    void Add(const Item& item)
    {
        if (!item.rectVisible.IsEmpty())
            m_items.push_back(item);
    }

    void OnDrawString(const Rect& rect, const Rect& rectVisible, const Color& color, const ZString& str) override
    {
        if (color.A() > 0)
            Add({ Item::Text, rect, rectVisible, color, str });
    }

    void OnDrawImage(const Rect& rect, const Rect& rectVisible) override
    {
        Add({ Item::Picture, rect, rectVisible });
    }

    // What an opaque area covers is gone, so later items are the only ones that can be on top of it.
    void OnFillRect(const Rect& rect, const Rect& rectVisible, const Color& color) override
    {
        if (color.A() < 1 || rectVisible.IsEmpty())
            return;
        m_items.erase(std::remove_if(m_items.begin(), m_items.end(), [&rectVisible](const Item& item) {
            return rectVisible.Inside(item.rectVisible);
        }), m_items.end());
        Add({ Item::Fill, rect, rectVisible });
    }

    // Global.create_scroll_area draws the handle right after the track, as wide as the track and inside it.
    static bool IsScrollBar(const Item& track, const Item& handle)
    {
        return track.type == Item::Picture && handle.type == Item::Picture
            && track.rect.YSize() > 4 * track.rect.XSize()
            && fabs(track.rect.XMin() - handle.rect.XMin()) < 1 && fabs(track.rect.XMax() - handle.rect.XMax()) < 1
            && handle.rect.YMin() > track.rect.YMin() - 1 && handle.rect.YMax() < track.rect.YMax() + 1;
    }

    void LogItems()
    {
        for (size_t i = 0; i < m_items.size(); ++i) {
            const Item& item = m_items[i];
            int x = (int)item.rect.XMin();
            int y = (int)item.rect.YMin();
            if (item.type == Item::Text) {
                Rect rectAlmost = item.rect;
                rectAlmost.Expand(-1);
                debugf("Home preview shows %s at %d,%d in #%02x%02x%02x: %s\n",
                    item.rectVisible.Inside(rectAlmost) ? "text" : "cut off text", x, y,
                    (int)(item.color.R() * 255 + 0.5f), (int)(item.color.G() * 255 + 0.5f), (int)(item.color.B() * 255 + 0.5f),
                    (PCC)item.strText);
            }
            else if (i + 1 < m_items.size() && IsScrollBar(item, m_items[i + 1])) {
                const Rect& rectHandle = m_items[i + 1].rect;
                bool bTop = rectHandle.YMin() - item.rect.YMin() < 1;
                bool bEnd = item.rect.YMax() - rectHandle.YMax() < 1;
                debugf("Home preview shows scroll bar at %d,%d: %s\n", x, y,
                    bTop && bEnd ? "full" : bTop ? "at the top" : bEnd ? "at the end" : "in between");
            }
        }
    }

public:
    PreviewImage() :
        WrapImage(Image::GetEmpty())
    {
    }

    // Logs what the next frame shows, and then the line that says this preview is ready.
    void LogNextFrame(const char* szName)
    {
        m_szLogName = szName;
    }

    void Render(Context* pcontext) override
    {
        if (!m_szLogName) {
            WrapImage::Render(pcontext);
            return;
        }

        pcontext->SetDrawListener(this);
        WrapImage::Render(pcontext);
        pcontext->SetDrawListener(nullptr);
        LogItems();
        m_items.clear();
        debugf("Home preview: %s\n", m_szLogName);
        m_szLogName = nullptr;
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Next playtest
//
//////////////////////////////////////////////////////////////////////////////

// Reads the time of the next playtest from the file named by Online.PlaytestFile (see tools/playtest-sample.txt).
// The work is done on its own thread, which shares only this object, so a slow file or address never holds up the game.
class PlaytestReader {
private:
    static const DWORD c_cbMax = 16 * 1024;

    std::atomic<bool> m_bDone{ false };
    std::string m_strText;
    std::string m_strReason; // why there is no text

    // Reads to the end, or until there is more than the limit.
    template <typename ReadFunction>
    static std::string ReadAll(ReadFunction fnRead) {
        std::string strContent;
        char buffer[4096];
        DWORD cb = 0;
        do {
            if (!fnRead(buffer, (DWORD)sizeof(buffer), &cb)) {
                throw std::runtime_error("the file can't be read");
            }
            strContent.append(buffer, cb);
            if (strContent.size() > c_cbMax) {
                throw std::runtime_error("the file is too large");
            }
        } while (cb > 0);
        return strContent;
    }

    static std::string ReadAddress(const std::string& strAddress) {
        typedef std::unique_ptr<void, decltype(&InternetCloseHandle)> InternetHandle;

        InternetHandle hInternet(InternetOpenA("Allegiance", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0), InternetCloseHandle);
        DWORD msTimeout = 10000;
        InternetSetOptionA(hInternet.get(), INTERNET_OPTION_CONNECT_TIMEOUT, &msTimeout, sizeof(msTimeout));
        InternetSetOptionA(hInternet.get(), INTERNET_OPTION_RECEIVE_TIMEOUT, &msTimeout, sizeof(msTimeout));

        InternetHandle hFile(InternetOpenUrlA(hInternet.get(), strAddress.c_str(), NULL, 0,
            INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_COOKIES | INTERNET_FLAG_NO_UI, 0), InternetCloseHandle);
        if (!hFile) {
            throw std::runtime_error("the address can't be reached");
        }

        DWORD dwStatus = 0;
        DWORD cbStatus = sizeof(dwStatus);
        if (!HttpQueryInfoA(hFile.get(), HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &dwStatus, &cbStatus, NULL) || dwStatus != HTTP_STATUS_OK) {
            throw std::runtime_error("the address answered with status " + std::to_string(dwStatus));
        }

        return ReadAll([&hFile](char* pBuffer, DWORD cbBuffer, DWORD* pcb) {
            return InternetReadFile(hFile.get(), pBuffer, cbBuffer, pcb);
        });
    }

    static std::string ReadLocalFile(const std::string& strPath) {
        // config.json is UTF-8
        std::wstring strWidePath(strPath.size() + 1, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, strPath.c_str(), -1, &strWidePath[0], (int)strWidePath.size());

        HANDLE hFile = CreateFileW(strWidePath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (hFile == INVALID_HANDLE_VALUE) {
            DWORD dwError = GetLastError();
            throw std::runtime_error(dwError == ERROR_FILE_NOT_FOUND || dwError == ERROR_PATH_NOT_FOUND
                ? "the file is missing" : "the file can't be opened");
        }
        std::unique_ptr<void, decltype(&CloseHandle)> closer(hFile, CloseHandle);

        return ReadAll([hFile](char* pBuffer, DWORD cbBuffer, DWORD* pcb) {
            return ReadFile(hFile, pBuffer, cbBuffer, pcb, NULL);
        });
    }

    // The first line that isn't blank or a comment.
    static std::string FindTimeLine(const std::string& strContent) {
        const char* szSpace = " \t\r";
        std::istringstream stream(strContent.compare(0, 3, "\xEF\xBB\xBF") == 0 ? strContent.substr(3) : strContent);
        std::string strLine;
        while (std::getline(stream, strLine)) {
            size_t iFirst = strLine.find_first_not_of(szSpace);
            if (iFirst != std::string::npos && strLine[iFirst] != '#') {
                return strLine.substr(iFirst, strLine.find_last_not_of(szSpace) - iFirst + 1);
            }
        }
        throw std::runtime_error(strContent.empty() ? "the file is empty" : "the file has no time in it");
    }

    // "2026-12-19 20:00 -05:00" becomes "Saturday, December 19, 8:00 PM" for a player in that time zone.
    static std::string FormatLocalTime(const std::string& strLine) {
        static const char* const c_days[] = { "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
        static const char* const c_months[] = { "January", "February", "March", "April", "May", "June",
            "July", "August", "September", "October", "November", "December" };
        const std::runtime_error errorNotTime("the line is not a time like 2026-12-19 20:00 -05:00");

        std::smatch match;
        if (strLine.size() > 64 || !std::regex_match(strLine, match,
            std::regex("([0-9]{4})-([0-9]{2})-([0-9]{2})[ \t]+([0-9]{2}):([0-9]{2})[ \t]+([+-])([0-9]{2}):([0-9]{2})"))) {
            throw errorNotTime;
        }
        auto number = [&match](int i) { return std::stoi(match[i].str()); };

        SYSTEMTIME st = {};
        st.wYear = (WORD)number(1);
        st.wMonth = (WORD)number(2);
        st.wDay = (WORD)number(3);
        st.wHour = (WORD)number(4);
        st.wMinute = (WORD)number(5);
        int minutesOffset = number(7) * 60 + number(8);
        FILETIME ft;
        // this also refuses dates that don't exist, such as February 30
        if (number(7) > 14 || number(8) > 59 || !SystemTimeToFileTime(&st, &ft)) {
            throw errorNotTime;
        }

        auto toTicks = [](const FILETIME& ft) { return ((__int64)ft.dwHighDateTime << 32) | ft.dwLowDateTime; };
        __int64 ticks = toTicks(ft) - (match[6].str() == "-" ? -1 : 1) * minutesOffset * 60 * 10000000i64;
        FILETIME ftNow;
        GetSystemTimeAsFileTime(&ftNow);
        if (ticks <= toTicks(ftNow)) {
            throw std::runtime_error("the time is in the past");
        }

        ft.dwHighDateTime = (DWORD)(ticks >> 32);
        ft.dwLowDateTime = (DWORD)ticks;
        SYSTEMTIME stLocal;
        // uses the daylight saving rule for that date, not for today
        if (!FileTimeToSystemTime(&ft, &st) || !SystemTimeToTzSpecificLocalTime(NULL, &st, &stLocal)) {
            throw std::runtime_error("the time can't be converted");
        }

        char szText[64];
        sprintf_s(szText, "%s, %s %d, %d:%02d %s", c_days[stLocal.wDayOfWeek], c_months[stLocal.wMonth - 1], stLocal.wDay,
            stLocal.wHour % 12 == 0 ? 12 : stLocal.wHour % 12, stLocal.wMinute, stLocal.wHour < 12 ? "AM" : "PM");
        return szText;
    }

    void Read(const std::string& strSource) {
        try {
            bool bAddress = _strnicmp(strSource.c_str(), "http://", 7) == 0;
            m_strText = FormatLocalTime(FindTimeLine(bAddress ? ReadAddress(strSource) : ReadLocalFile(strSource)));
        }
        catch (const std::exception& e) {
            m_strReason = e.what();
        }
        m_bDone = true;
    }

public:
    // Returns null when the thread can't be started.
    static std::shared_ptr<PlaytestReader> Start(const std::string& strSource) {
        try {
            auto pReader = std::make_shared<PlaytestReader>();
            std::thread([pReader, strSource]() { pReader->Read(strSource); }).detach();
            return pReader;
        }
        catch (const std::exception& e) {
            debugf("Next playtest: none (%s)\n", e.what());
            return nullptr;
        }
    }

    // Only read the text and the reason once this is true.
    bool IsDone() const { return m_bDone; }
    const std::string& GetText() const { return m_strText; }
    const std::string& GetReason() const { return m_strReason; }
};

//////////////////////////////////////////////////////////////////////////////
//
// Intro Screen
//
//////////////////////////////////////////////////////////////////////////////

class IntroScreen :
    public Screen,
    public TrekClientEventSink,
    public EventTargetContainer<IntroScreen>,
    public LogonSite,
    public PasswordDialogSink
{
private:
    bool                m_bUseOldUi;
    bool                m_bLocalTestPlay = false;

    TRef<Modeler>       m_pmodeler;
    UiEngine&           m_uiEngine;
    TRef<Pane>          m_ppane;
    TRef<Image>         m_pimage;

	TRef<ButtonPane>	m_pbuttonDiscord;
    TRef<ButtonPane>    m_pbuttonSteamLeaderboard;
    TRef<ButtonPane>    m_pbuttonPlayLan;
    TRef<ButtonPane>    m_pbuttonPlayInt;
#ifdef USEAZ
    TRef<ButtonPane>    m_pbuttonZoneClub;
#endif
    //TRef<ButtonPane> m_pbuttonTraining;
    TRef<ButtonPane>    m_pbuttonTrainingBig;
    TRef<ButtonPane>    m_pbuttonZoneWeb;
    TRef<ButtonPane>    m_pbuttonOptions;
    TRef<ButtonPane>    m_pbuttonIntro;
    TRef<ButtonPane>    m_pbuttonCredits;
    //TRef<ButtonPane> m_pbuttonQuickstart;
    TRef<ButtonPane>    m_pbuttonExit;
    TRef<ButtonPane>    m_pbuttonHelp;
    TRef<IMessageBox>   m_pMsgBox;
    GUID                m_guidSession;
    ZString             m_strCharacterName;
    ZString             m_strPassword;
    MissionInfo*        m_pmissionJoining;

    TRef<LoginHelper>   m_pLoginHelper;

    // only used by previews
    TRef<PreviewImage>  m_pwrapImagePreview;
    std::map<std::string, std::function<bool()>> m_previewListeners;
    std::map<std::string, std::shared_ptr<Exposer>> m_previewMap;
    int                 m_cPreviewFrames = 0;
    DWORD               m_dwPreviewFirstFrame = 0;
    bool                m_bPreviewSettled = false;

    TRef<ModifiableString>          m_pstrNextPlaytest;
    std::shared_ptr<PlaytestReader> m_pPlaytestReader; // null when there is nothing to wait for

#ifdef ENABLE3DINTROSCREEN
	//KGJV
	TRef<Number>            m_ptime;
	TRef<Pane>              m_ppaneGeo;
    TRef<Camera>            m_pcamera;
    TRef<Viewport>          m_pviewport;
    TRef<WrapGeo>           m_pwrapGeo;
    TRef<WrapImage>         m_pwrapImageGeo;
	TRef<WrapImage>		    m_pwrapImage;
	TRef<ThingGeo>          m_pthing;
#endif

    enum
    {
        hoverNone,
        hoverPlayLan,
        hoverPlayInt,
#ifdef USEAZ
        hoverZoneClub,
#endif        
        hoverTrain,
        hoverZoneWeb,
        hoverOptions,
        hoverIntro,
        hoverCredits,
        hoverQuickstart,
        hoverExit,
        hoverHelp,
        hoverDiscord,
        hoverSteamLeaderboard
    };

    TRef<ModifiableNumber>  m_pnumberCurrentHover;

    friend class CreditsPopup;
    class CreditsPopup : public IPopup, public EventTargetContainer<CreditsPopup> 
    {
    private:
        TRef<Pane> m_ppane;
        TRef<ButtonPane> m_pbuttonClose;
        
        IntroScreen* m_pparent;

        TRef<IKeyboardInput> m_pkeyboardInputOldFocus;

    public:
        
        CreditsPopup(TRef<INameSpace> pns, IntroScreen* pparent, Number* ptime)
        {
            m_pparent = pparent;

            TRef<WrapNumber> pcreditsTime;

            CastTo(pcreditsTime,   pns->FindMember("creditsTime"));
            CastTo(m_ppane,        pns->FindMember("screen"));
            CastTo(m_pbuttonClose, pns->FindMember("closeButtonPane"));

            pcreditsTime->SetWrappedValue(NumberTransform::Subtract(ptime, new Number(ptime->GetValue())));

			AddEventTarget(&IntroScreen::CreditsPopup::OnButtonClose, m_pbuttonClose->GetEventSource());
        }

        //
        // IPopup methods
        //

        virtual void OnClose()
        {
            if (m_pkeyboardInputOldFocus)
                GetWindow()->SetFocus(m_pkeyboardInputOldFocus);

            m_pkeyboardInputOldFocus = NULL;

            IPopup::OnClose();
        }

        virtual void SetContainer(IPopupContainer* pcontainer)
        {
            // initialize the check boxes
            
            m_pkeyboardInputOldFocus = GetWindow()->GetFocus();
            
            IPopup::SetContainer(pcontainer);
        }

        Pane* GetPane()
        {
            return m_ppane;
        }

        bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate)
        {
            // we need to make sure we get OnChar calls to pass on to the edit box
            fForceTranslate = true;
            return false;
        }

        bool OnChar(IInputProvider* pprovider, const KeyState& ks)
        {
            return true;
        }

        bool OnButtonClose()
        {
            
            m_pcontainer->ClosePopup(this);
            
            return true;
        }
    };


    friend class FindServerPopup;
    class FindServerPopup : public IPopup, public EventTargetContainer<FindServerPopup>, public IItemEvent::Sink
    {
    private:
        TRef<Pane> m_ppane;
        //TRef<ButtonPane>    m_pbuttonFind;
        TRef<ButtonPane>    m_pbuttonJoin;
        TRef<ButtonPane>    m_pbuttonCancel;
        //TRef<EditPane>      m_peditPane;
        TRef<ListPane>      m_plistPane;

        TRef<IItemEvent::Source>   m_peventServerList;
        TRef<TEvent<ItemID>::Sink> m_psinkServerList;

        IntroScreen* m_pparent;
        //TRef<IKeyboardInput> m_pkeyboardInputOldFocus;
        bool m_bDoBackgroundPolling;
        TRef<LANServerInfo> m_pserverSearching;

        TRef<IMessageBox> m_pmsgBox;

        typedef TListListWrapper<TRef<LANServerInfo> > ServerList;
        TRef<ServerList> m_plistServers;

        class ServerItemPainter : public ItemPainter
        {
            int m_nWidth;
            int m_nGameNameX;

        public:

            ServerItemPainter(int nGameNameX, int nWidth)
                : m_nWidth(nWidth), m_nGameNameX(nGameNameX) {};

            int GetXSize()
            {
                return m_nWidth;
            }

            int GetYSize()
            {
                return 14;
            }

            void Paint(ItemID pitemArg, Surface* psurface, bool bSelected, bool bFocus)
            {
                LANServerInfo* serverInfo = (LANServerInfo*)pitemArg;
                const int nPlayerWidth = 40;
                
                if (bSelected) {
                    psurface->FillRect(
                        WinRect(0, 0, GetXSize(), GetYSize()),
                        Color(1, 0, 0)
                    );
                }

                TRef<IEngineFont> pfont = TrekResources::SmallFont();
                Color             color = Color::White();

                WinRect rectClipOld = psurface->GetClipRect();
                psurface->SetClipRect(WinRect(WinPoint(0, 0), WinPoint(GetXSize() - nPlayerWidth, GetYSize()))); // clip name to fit in row
                psurface->DrawString(pfont, color, WinPoint(2, 0), serverInfo->strGameName);
                psurface->RestoreClipRect(rectClipOld);

                if (serverInfo->nMaxPlayers != 0)
                {
                    char cbPlayers[20];
                    wsprintf(cbPlayers, "(%d/%d)", serverInfo->nNumPlayers, serverInfo->nMaxPlayers);
                    psurface->DrawString(pfont, color, WinPoint(GetXSize() - nPlayerWidth + 2, 0), cbPlayers);
                }
            }
        };

        static bool GameNameCompare(ItemID pitem1, ItemID pitem2)
        {
            LANServerInfo* serverInfo1 = (LANServerInfo*)pitem1;
            LANServerInfo* serverInfo2 = (LANServerInfo*)pitem2;

            return _stricmp(serverInfo1->strGameName, serverInfo2->strGameName) > 0;
        }

    public:
        
        FindServerPopup(TRef<INameSpace> pns, IntroScreen* pparent)
        {
            m_bDoBackgroundPolling = false;
            m_pparent = pparent;
            Value* pGameNameX;
            Value* pListXSize;

            CastTo(m_ppane,                 pns->FindMember("ServerDialog"));

            //CastTo(m_pbuttonFind,           pns->FindMember("serverFindButtonPane"));
            CastTo(m_pbuttonJoin,           pns->FindMember("serverJoinButtonPane"));
            CastTo(m_pbuttonCancel,         pns->FindMember("serverCancelButtonPane"));
            //CastTo(m_peditPane,      (Pane*)pns->FindMember("serverEditPane"));
            CastTo(m_plistPane,      (Pane*)pns->FindMember("serverListPane"));
            CastTo(pGameNameX,              pns->FindMember("serverListGameNameX"));
            CastTo(pListXSize,              pns->FindMember("serverListWidth"));

            //AddEventTarget(OnButtonFind, m_pbuttonFind->GetEventSource());
			AddEventTarget(&IntroScreen::FindServerPopup::OnButtonJoin, m_pbuttonJoin->GetEventSource());
            AddEventTarget(&IntroScreen::FindServerPopup::OnButtonCancel, m_pbuttonCancel->GetEventSource());
            AddEventTarget(&IntroScreen::FindServerPopup::OnButtonJoin, m_plistPane->GetDoubleClickEventSource());

            m_peventServerList = m_plistPane->GetSelectionEventSource();
            m_peventServerList->AddSink(m_psinkServerList = new IItemEvent::Delegate(this));
            m_plistPane->NeedLayout();
            m_plistPane->SetItemPainter(new ServerItemPainter(GetNumber(pGameNameX), GetNumber(pListXSize)));
            m_plistServers = new ServerList();
            m_plistPane->SetList(new SortedList<ItemIDCompareFunction>(m_plistServers, GameNameCompare));

            m_pbuttonJoin->SetEnabled(false);

            m_pserverSearching = new LANServerInfo(GUID_NULL, "Searching...", 0, 0);

            AddEventTarget(&IntroScreen::FindServerPopup::PollForServers, GetWindow(), 1.0f);
        }

        ~FindServerPopup()
        {
            m_peventServerList->RemoveSink(m_psinkServerList);
        }

        //
        // IPopup methods
        //

        Pane* GetPane()
        {
            return m_ppane;
        }

        virtual void OnClose()
        {
            //if (m_pkeyboardInputOldFocus)
            //    GetWindow()->SetFocus(m_pkeyboardInputOldFocus);

            //m_pkeyboardInputOldFocus = NULL;
            m_bDoBackgroundPolling = false;

            IPopup::OnClose();
        }

        virtual void SetContainer(IPopupContainer* pcontainer)
        {
            //m_pkeyboardInputOldFocus = GetWindow()->GetFocus();
            //GetWindow()->SetFocus(m_peditPane);
            m_bDoBackgroundPolling = true;

            FindGames("");
            IPopup::SetContainer(pcontainer);
        }

        bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate)
        {
            // we need to make sure we get OnChar calls to pass on to the edit box
            fForceTranslate = true;
            return false;
        }
        /*
        bool OnChar(IInputProvider* pprovider, const KeyState& ks)
        {
            if (ks.vk == 13)
            {
                OnButtonFind();
                return true;
            }
            else
                return ((IKeyboardInput*)m_peditPane)->OnChar(pprovider, ks);
        }
        
        bool OnButtonFind()
        {
            FindGames(m_peditPane->GetString());

            return true;
        }
        */
        bool PollForServers()
        {
            if (m_bDoBackgroundPolling)
                FindGames(NULL);

            return true;
        }

        void FindGames(const char* szServerName)
        {
			// WLP 2005 - turned off the every second search to keep the mouse responding
			// added next line to turn off polling
			// TE: Commented now that enumeration is done asynchronously
			// mmf: LAN mode is still sync so leave this in, otherwise GUI hangs on LAN game select screen
			m_bDoBackgroundPolling = false ;

            TList<TRef<LANServerInfo> > listResults;

            trekClient.FindStandaloneServersByName(szServerName, listResults);


            // WLP 2005 - DPLAY8 upgrade addition code
            // DPLAY8 EnumHosts returns duplicates in the list
            // so we have to strip them out
            // How this works =
            // destroy all dupes to the first entry
            // destroy all dupes to the second entry - etc.
            // just keep at it until the end
            
		    TList<TRef<LANServerInfo> >::Iterator iterNew(listResults);   // Walking list 
		    for( int i = 1 ; i < listResults.GetCount() ; i++ ) // Walk the entire list 
		    {
		    iterNew.First();     // set on the first one
            for ( int j = 1 ; j < i ; j++, iterNew.Next() ) ;               // find the starting position
			GUID matchGUID = iterNew.Value()->guidSession ;               // this is the one to check for dupes
		
			iterNew.Next();             // bump to the next one to start comparing
            while (!iterNew.End())                                   // walk from here to the end checking dupes
                {
				    if (memcmp(&(iterNew.Value()->guidSession),      // compare GUID for dupes
				            &matchGUID, sizeof(GUID)) == 0)
	    	        iterNew.Remove();
			        else iterNew.Next();
		        }
		    }

            // WLP - 2005 end of add for DPLAY8 upgrade

            // add to or update the the server list with the new results
            // Note: we have to maintain some degree of consistancy to 
            // make sure scrolling an selection work, so unfortunately we
            // can't just copy.

            ServerList::Iterator iterOld(*m_plistServers);
            while (!iterOld.End())
            {
                bool bFound = false;
                ZString strOldName = iterOld.Value()->strGameName;

                for (TList<TRef<LANServerInfo> >::Iterator iterNew(listResults); 
                    !iterNew.End(); iterNew.Next())
                {
                    ZString strNewName = iterNew.Value()->strGameName;
                    if (memcmp(&(iterNew.Value()->guidSession), 
                            &(iterOld.Value()->guidSession), sizeof(GUID)) == 0
                        && iterNew.Value()->nMaxPlayers > 1
                        && iterNew.Value()->nMaxPlayers < 1000)
                    {
                        // found it - update it with the new info
                        bFound = true;
                        iterOld.Value()->strGameName = iterNew.Value()->strGameName;
                        iterNew.Remove();
                        break;
                    }
                }

                // didn't find it in the new list, so nuke it.
                if (!bFound)
                    iterOld.Remove();
                else
                    iterOld.Next();
            }

            // for anything else that's new, just add it to the end.
            for (TList<TRef<LANServerInfo> >::Iterator iterNew(listResults); 
                !iterNew.End(); iterNew.Next())
            {
                // don't show single player games or zone server games
                if (iterNew.Value()->nMaxPlayers > 1
                    && iterNew.Value()->nMaxPlayers < 1000)
                {
                    ZString strNewName = iterNew.Value()->strGameName;
                    m_plistServers->PushEnd(iterNew.Value());
                }
            }

            if (m_plistServers->IsEmpty())
            {
                // put "Searching..." in the list.
                m_plistServers->PushEnd(m_pserverSearching);
            }
        }

        bool OnButtonJoin()
        {
            //GetWindow()->SetFocus(m_pkeyboardInputOldFocus);
            //m_pkeyboardInputOldFocus = NULL;
            m_bDoBackgroundPolling = false;

            if (m_ppopupOwner) {
                m_ppopupOwner->ClosePopup(this);
            } else {
                m_pcontainer->ClosePopup(this);
            }

            LANServerInfo* serverInfo = (LANServerInfo*)(m_plistPane->GetSelection());
            
            
            if (serverInfo != NULL && serverInfo != m_pserverSearching)
                m_pparent->OnPickServer(serverInfo->guidSession);

            return true;
        }

        bool OnButtonCancel()
        {
            //GetWindow()->SetFocus(m_pkeyboardInputOldFocus);
            //m_pkeyboardInputOldFocus = NULL;
            m_bDoBackgroundPolling = false;

            if (m_ppopupOwner) {
                m_ppopupOwner->ClosePopup(this);
            } else {
                m_pcontainer->ClosePopup(this);
            }

            return true;
        }

        bool OnEvent(IItemEvent::Source *pevent, ItemID pitem)
        {
            LANServerInfo* serverInfo = (LANServerInfo*)pitem;

            m_pbuttonJoin->SetEnabled(serverInfo != NULL && serverInfo != m_pserverSearching);

            return true;
        }
    };    

    TRef<CreditsPopup> m_pcreditsPopup;
    TRef<FindServerPopup> m_pfindServerPopup;

    class CloseTrainWarnSink : public IIntegerEventSink {
    public:
        IntroScreen* m_pScreen;
        TRef<ButtonPane> m_pDontAskMeAgain;

        CloseTrainWarnSink(IntroScreen* pScreen, ButtonPane* pDontAskMeAgain) 
            : m_pScreen (pScreen), m_pDontAskMeAgain (pDontAskMeAgain) {}

        bool OnEvent(IIntegerEventSource* pevent, int value)
        {
            if (value == IDOK) {
                m_pScreen->OnButtonTraining ();
            }
            
            if (m_pDontAskMeAgain->GetChecked()) {
                // here we mark things as if a training mission has been launched
                GetConfiguration()->SetBoolValue("Ui.ShowStartupTrainingSuggestion", false);
            }
            return false;
        }
    };

    class URLMessageSink : public IIntegerEventSink {
    public:
        ZString m_strURL;

        URLMessageSink(ZString strURL) :
            m_strURL(strURL)
        {
        }

        bool OnEvent(IIntegerEventSource* pevent, int value)
        {
            if (value == IDOK) {
                GetWindow()->ShowWebPage(m_strURL);
            }
            return false;
        }
    };

    bool CheckNetworkDrivers()
    {
        ZString strDriverURL;

        if (!CheckNetworkDevices(strDriverURL))
        {
            TRef<IMessageBox> pMsgBox = CreateMessageBox("The drivers of the "
                "network card you are using are known not to work with "
                "Microsoft Allegiance.  Please visit " + strDriverURL 
                + " to download updated drivers.  Press <OK> to go there now.",
                NULL, true, true);

            pMsgBox->GetEventSource()->AddSink(new URLMessageSink(strDriverURL));
            GetWindow()->GetPopupContainer()->OpenPopup(pMsgBox, false);

            return false;
        }        
        else
            return true;
    }

public:

    Image* GetImage()
    {
        return m_pimage;
    }

    IntroScreen(Modeler* pmodeler, UiEngine& uiEngine, bool bUseOldUi) :
        m_pmodeler(pmodeler),
        m_uiEngine(uiEngine),
        m_bUseOldUi(bUseOldUi && !g_pHomePreview)
    {
        if (LocalTest::IsOn() && g_pHomePreview) {
            LocalTest::Fail("-localtest doesn't work with -homepreview");
        }

        debugf("Home: showing the %s home screen\n", m_bUseOldUi ? "old" : "newer");
        LocalTest::UseHomeScreen(m_bUseOldUi);

        if (m_bUseOldUi)
            LoginHelper::ForgetKeptLobby();

        if (m_bUseOldUi == false) {
            std::map<std::string, std::function<bool()>> listeners;
            listeners["open.training"] = [this]() {
                IntroScreen::OnButtonTraining();
                return true;
            };
            listeners["open.motd"] = [this]() {
                g_bAutomaticallySkipMotdScreen = false;
                GetWindow()->screen(ScreenIDZoneClubScreen);
                return true;
            };
            listeners["open.lobby"] = [pmodeler]() {
                g_bAutomaticallySkipMotdScreen = true;
                GetWindow()->screen(ScreenIDZoneClubScreen);
                return true;
            };
            listeners["open.website"] = [this]() {
                GetWindow()->ShowWebPage();
                return true;
            };
            listeners["open.discord"] = [this]() {
                IntroScreen::OnButtonDiscord();
                return true;
            };
            listeners["open.steam"] = [this]() {
                IntroScreen::OnButtonSteamLeaderboard();
                return true;
            };
            listeners["open.options"] = [this]() {
                GetWindow()->ShowOptionsMenu();
                return true;
            };
            listeners["open.lan"] = [this]() {
                IntroScreen::OnButtonLAN();
                return true;
            };
            listeners["open.intro"] = [this]() {
                IntroScreen::OnButtonIntro();
                return true;
            };
            listeners["open.credits"] = [this]() {
                IntroScreen::OnButtonCredits();
                return true;
            };
            listeners["open.help"] = [this]() {
                IntroScreen::OnButtonHelp();
                return true;
            };
            listeners["open.exit"] = [this]() {
                IntroScreen::OnButtonExit();
                return true;
            };

            std::map<std::string, std::shared_ptr<Exposer>> map;

            map["time"] = NumberExposer::Create(GetWindow()->GetTime());
            map["callsign"] = StringExposer::CreateStatic(trekClient.GetSavedCharacterName());

            /*TRef<UiStateModifiableValue> login_state = new UiStateModifiableValue(UiState("Logged out", UiObjectContainer({
                {"event.login", (TRef<IEventSink>)new CallbackSink([]() {
                    //auto screen = CreateZoneClubScreen();
                })}
            })));*/
            if (g_pHomePreview) {
                listeners["open.motd"] = PreviewAction("open.motd");
                listeners["open.lobby"] = PreviewAction("open.lobby");
                listeners["open.lan"] = PreviewAction("open.lan");
            }
            else {
                AddMatchesHome(m_uiEngine, listeners, map);
                m_pLoginHelper = new LoginHelper();
                map["Login state"] = TypeExposer<TRef<UiStateValue>>::Create(m_pLoginHelper->GetState());
            }

            // empty until the file has been read, see OnFrame
            m_pstrNextPlaytest = new ModifiableString("");
            map["Next playtest"] = TypeExposer<TRef<StringValue>>::Create((StringValue*)m_pstrNextPlaytest);
            std::string strPlaytestFile = GetConfiguration()->GetStringValue("Online.PlaytestFile", "");
            if (!strPlaytestFile.empty()) {
                m_pPlaytestReader = PlaytestReader::Start(strPlaytestFile);
            }

            if (g_pHomePreview) {
                m_previewListeners = listeners;
                m_previewMap = map;
                m_pimage = m_pwrapImagePreview = new PreviewImage();
                LoadPreview();
            }
            else {
                m_pimage = m_uiEngine.LoadImageFromLua(UiScreenConfiguration::Create("menuintroscreen/introscreen.lua", listeners, map));
            }
        }

        trekClient.DisconnectClub();


        TRef<INameSpace> pnsIntroScreen = m_pmodeler->CreateNameSpace("introscreendata", m_pmodeler->GetNameSpace("gamepanes"));
        pnsIntroScreen->AddMember("hoverNone", new Number(hoverNone));
        pnsIntroScreen->AddMember("hoverPlayLan", new Number(hoverPlayLan));
        pnsIntroScreen->AddMember("hoverPlayInt", new Number(hoverPlayInt));
#ifdef USEAZ
        pnsIntroScreen->AddMember("hoverZoneClub", new Number(hoverZoneClub));
#endif
        pnsIntroScreen->AddMember("hoverZoneWeb", new Number(hoverZoneWeb));
        pnsIntroScreen->AddMember("hoverTrain", new Number(hoverTrain));
        pnsIntroScreen->AddMember("hoverOptions", new Number(hoverOptions));
        pnsIntroScreen->AddMember("hoverIntro", new Number(hoverIntro));
        pnsIntroScreen->AddMember("hoverCredits", new Number(hoverCredits));
        pnsIntroScreen->AddMember("hoverQuickstart", new Number(hoverQuickstart));
        pnsIntroScreen->AddMember("hoverExit", new Number(hoverExit));
        pnsIntroScreen->AddMember("hoverHelp", new Number(hoverHelp));
        pnsIntroScreen->AddMember("hoverDiscord", new Number(hoverDiscord));
        pnsIntroScreen->AddMember("hoverSteamLeaderboard", new Number(hoverSteamLeaderboard));

        pnsIntroScreen->AddMember("CurrentHover", m_pnumberCurrentHover = new ModifiableNumber(hoverNone));

#ifdef ENABLE3DINTROSCREEN
        //KGJV
        pnsIntroScreen->AddMember("bgImage", (Value*)(m_pwrapImage = new WrapImage(Image::GetEmpty())));
        m_pthing = NULL;
#endif
        TRef<INameSpace> pns = pmodeler->GetNameSpace("introscreen");
        if (m_bUseOldUi) {
            CastTo(m_ppane, pns->FindMember("screen"));
            CastTo(m_pbuttonPlayLan, pns->FindMember("playLanButtonPane"));
            CastTo(m_pbuttonPlayInt, pns->FindMember("playIntButtonPane"));
            CastTo(m_pbuttonDiscord, pns->FindMember("discordButtonPane"));
            CastTo(m_pbuttonSteamLeaderboard, pns->FindMember("steamLeaderboardButtonPane"));

    #ifdef USEAZ
            CastTo(m_pbuttonZoneClub, pns->FindMember("zoneClubButtonPane"));
    #endif
            //CastTo(m_pbuttonTraining,   pns->FindMember("trainButtonPane"));
            CastTo(m_pbuttonTrainingBig, pns->FindMember("trainBigButtonPane"));
            CastTo(m_pbuttonZoneWeb, pns->FindMember("zoneWebButtonPane"));
            CastTo(m_pbuttonOptions, pns->FindMember("optionsButtonPane"));
            CastTo(m_pbuttonIntro, pns->FindMember("introButtonPane"));
            CastTo(m_pbuttonCredits, pns->FindMember("creditsButtonPane"));
            //CastTo(m_pbuttonQuickstart, pns->FindMember("quickstartButtonPane"));
            CastTo(m_pbuttonExit, pns->FindMember("exitButtonPane"));
            CastTo(m_pbuttonHelp, pns->FindMember("helpButtonPane"));


            //AddEventTarget(OnButtonGames,       m_pbuttonPlayLan->GetEventSource());
            //AddEventTarget(OnButtonTraining,    m_pbuttonTraining->GetEventSource());


            AddEventTarget(&IntroScreen::OnButtonDiscord, m_pbuttonDiscord->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonSteamLeaderboard, m_pbuttonSteamLeaderboard->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonTraining, m_pbuttonTrainingBig->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonExit, m_pbuttonExit->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonHelp, m_pbuttonHelp->GetEventSource());
    #ifdef USEAZ
            AddEventTarget(OnButtonZoneClub, m_pbuttonZoneClub->GetEventSource());
    #endif
            AddEventTarget(&IntroScreen::OnButtonInternet, m_pbuttonPlayInt->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonLAN, m_pbuttonPlayLan->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonZoneWeb, m_pbuttonZoneWeb->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonOptions, m_pbuttonOptions->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonCredits, m_pbuttonCredits->GetEventSource());
            AddEventTarget(&IntroScreen::OnButtonIntro, m_pbuttonIntro->GetEventSource());


            AddEventTarget(&IntroScreen::OnHoverPlayLan, m_pbuttonPlayLan->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverPlayInt, m_pbuttonPlayInt->GetMouseEnterEventSource());
    #ifdef USEAZ
            AddEventTarget(OnHoverZoneClub, m_pbuttonZoneClub->GetMouseEnterEventSource());
    #endif
            //AddEventTarget(OnHoverTrain,        m_pbuttonTraining->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverTrain, m_pbuttonTrainingBig->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverZoneWeb, m_pbuttonZoneWeb->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverOptions, m_pbuttonOptions->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverIntro, m_pbuttonIntro->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverCredits, m_pbuttonCredits->GetMouseEnterEventSource());
            //AddEventTarget(OnHoverQuickstart,   m_pbuttonQuickstart->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverExit, m_pbuttonExit->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverHelp, m_pbuttonHelp->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverDiscord, m_pbuttonDiscord->GetMouseEnterEventSource());
            AddEventTarget(&IntroScreen::OnHoverSteamLeaderboard, m_pbuttonSteamLeaderboard->GetMouseEnterEventSource());

            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonPlayLan->GetMouseLeaveEventSource());
            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonPlayInt->GetMouseLeaveEventSource());
    #ifdef USEAZ
            AddEventTarget(OnHoverNone, m_pbuttonZoneClub->GetMouseLeaveEventSource());
    #endif
            //AddEventTarget(OnHoverNone,     m_pbuttonTraining->GetMouseLeaveEventSource());
            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonTrainingBig->GetMouseLeaveEventSource());
            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonZoneWeb->GetMouseLeaveEventSource());
            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonOptions->GetMouseLeaveEventSource());
            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonIntro->GetMouseLeaveEventSource());
            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonCredits->GetMouseLeaveEventSource());
            //AddEventTarget(OnHoverNone,     m_pbuttonQuickstart->GetMouseLeaveEventSource());
            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonHelp->GetMouseLeaveEventSource());
            AddEventTarget(&IntroScreen::OnHoverNone, m_pbuttonExit->GetMouseLeaveEventSource());

            //m_pbuttonPlayLan->SetEnabled(false);
            //m_pbuttonPlayInt->SetEnabled(false);

            // BT - Steam - Hiding these irrelevant buttons for now.
            //m_pbuttonPlayLan->SetHidden(false);
        }

        m_pfindServerPopup = new FindServerPopup(pns, this);
          
        pmodeler->UnloadNameSpace(pns);
        
        trekClient.Disconnect();
        // signed in already only when the player comes back from a game
        if (!m_pLoginHelper || !m_pLoginHelper->IsLoggedIn())
            trekClient.DisconnectLobby();
        trekClient.SetIsLobbied(false); // only the old game list sets it
        if ((g_bQuickstart || g_bReloaded) && !g_pHomePreview)
            AddEventTarget(&IntroScreen::OnQuickstart, GetWindow(), 0.01f);

        // we only do this once per execution, and only if training is installed
        static  bool    bHaveVisited = false;
        if (Training::IsInstalled () && !bHaveVisited && !g_pHomePreview)
        {
            // first time through, show a dialog explaining that users
            // really should do the training first
            if (GetConfiguration()->GetBoolValue("Ui.ShowStartupTrainingSuggestion", false == GetConfiguration()->GetBoolValue("HasTrained", false)))
            {
                TRef<IMessageBox>   pMsgBox = 
                    CreateMessageBox(
                        "ALLEGIANCE is a team-based massively-multiplayer space combat game, in which your goal is to conquer the universe.\n\nTraining is strongly recommended before going online, and will take approximately 30 minutes. Press the OK button to begin training now.",
                        NULL,
                        true,
                        true
                    );
                TRef<Surface> psurface = GetModeler()->LoadSurface("btndontaskmeagainbmp", true);
                TRef<ButtonPane> pDontAskMeAgain
                    = CreateTrekButton(CreateButtonFacePane(psurface, ButtonNormalCheckBox), true, mouseclickSound);
                pDontAskMeAgain->SetOffset(WinPoint(183, 140));
                pMsgBox->AddCheckBox(pDontAskMeAgain, "Don't ask me again");
                pMsgBox->GetEventSource()->AddSink(new CloseTrainWarnSink(this, pDontAskMeAgain));
                GetWindow()->GetPopupContainer()->OpenPopup (pMsgBox, false);
            }
        }

        if (g_bAskForCDKey && !bHaveVisited && trekClient.GetCDKey().IsEmpty())
        {
            TRef<IPopup> ppopupCDKey = CreateCDKeyPopup();
            GetWindow()->GetPopupContainer()->OpenPopup(ppopupCDKey, false);
        }

        // stop us from asking again during this execution
        bHaveVisited = true;

        trekClient.FlushSessionLostMessage();


#ifdef ENABLE3DINTROSCREEN
        // KGJV test
        if (m_bUseOldUi) {
            m_pwrapImage->SetImage((Image*)(Value *)pns->FindMember("bkImage"));
            m_ppaneGeo = CreateGeoPane(
                pns->FindPoint("geoSize"),
                pns->FindPoint("geoPosition")
            );
            m_ppaneGeo->SetOffset(pns->FindWinPoint("geoPosition"));
            m_ppane->InsertAtTop(m_ppaneGeo);

            TRef<StringValue> pstring; CastTo(pstring, pns->FindMember("geoModel"));
            TRef<INameSpace> pnsgeo = m_pmodeler->GetNameSpace(pstring->GetValue());

            if (pnsgeo) {
                m_pthing = ThingGeo::Create(m_pmodeler, m_ptime);
                m_pthing->LoadMDL(0, pnsgeo, NULL);
                m_pthing->SetShadeAlways(true);
                //m_pthing->SetTransparentObjects(true);
                //m_pthing->SetShowBounds(true);

                SetGeo(m_pthing->GetGeo());
            }

        }
#endif

    }

    virtual ~IntroScreen() 
    {
        m_pmodeler->UnloadNameSpace("introscreendata");
#ifdef ENABLE3DINTROSCREEN
		// only the old screen creates this
		if (m_pthing) {
			m_pthing->SetTransparentObjects(false);
			m_pthing->SetShowBounds(false);
		}
#endif
    }


    // Loads the whole layout again for each preview, so nothing is left over from the one before.
    void LoadPreview()
    {
        debugf("Home preview loading: %s\n", g_pHomePreview->szName);
        m_cPreviewFrames = 0;
        m_bPreviewSettled = false;

        if (g_pHomePreview->pfnCreateHangar) {
            HangarLayout::Actions actions;
            for (const std::string& strAction : HangarLayout::GetActionNames())
                actions[strAction] = PreviewAction(strAction.c_str()); // the names last as long as the game
            TRef<HangarLayout> playout = HangarLayout::Create(m_uiEngine, g_pHomePreview->pfnCreateHangar(), actions);
            m_pwrapImagePreview->SetImage(playout ? playout->GetImage() : Image::GetEmpty());
            return;
        }

        if (g_pHomePreview->pfnCreateLoadout) {
            LoadoutLayout::Actions actions;
            for (const std::string& strAction : LoadoutLayout::GetActionNames())
                actions[strAction] = PreviewAction(strAction.c_str());
            TRef<LoadoutLayout> playout = LoadoutLayout::Create(m_uiEngine, m_pmodeler, GetWindow()->GetTime(),
                g_pHomePreview->pfnCreateLoadout(), actions);
            m_pwrapImagePreview->SetImage(playout ? playout->GetImage() : Image::GetEmpty());
            return;
        }

        auto map = m_previewMap;
        map["Login state"] = TypeExposer<TRef<UiStateValue>>::Create(new UiStateModifiableValue(g_pHomePreview->pfnCreateState()));
        if (g_pHomePreview->szNextPlaytest)
            map["Next playtest"] = StringExposer::CreateStatic(g_pHomePreview->szNextPlaytest);
        m_pwrapImagePreview->SetImage(m_uiEngine.LoadImageFromLua(
            UiScreenConfiguration::Create("menuintroscreen/introscreen.lua", m_previewListeners, map)));
    }

    void UpdatePreview()
    {
        const int c_cFramesToSettle = 10;
        const DWORD c_msToSettle = 1000;

        if (!m_bPreviewSettled) {
            // counted from the first frame, because loading can take a while
            if (m_cPreviewFrames++ == 0)
                m_dwPreviewFirstFrame = GetTickCount();
            if (m_cPreviewFrames > c_cFramesToSettle && GetTickCount() - m_dwPreviewFirstFrame >= c_msToSettle) {
                m_bPreviewSettled = true;
                m_pwrapImagePreview->LogNextFrame(g_pHomePreview->szName);
            }
        }
        else if (!g_homePreviewsLeft.empty() && DeleteFileA("home-preview-next")) {
            // deleting fails while the file isn't there or is still being written
            g_pHomePreview = g_homePreviewsLeft.front();
            g_homePreviewsLeft.erase(g_homePreviewsLeft.begin());
            LoadPreview();
        }
    }

    void OnFrame() override
    {
        if (m_pwrapImagePreview)
            UpdatePreview();

        // only the newer home screen has a login helper, and a preview doesn't
        if (m_pLoginHelper) {
            m_pLoginHelper->OnFrame();

            if (m_pLoginHelper->IsPlacingTooSlow()) {
                debugf("Home: no team or no world yet, opening the team screen\n");
                OpenTeamScreen();
                return;
            }
        }

        // -localtest with the old home screen: go on to the old lobby screens, like its play button
        if (m_bUseOldUi && !m_bLocalTestPlay && LocalTest::IsWaitingFor("games listed")) {
            m_bLocalTestPlay = true;
            if (LocalTest::IsJoining()) {
                LocalTest::Fail("-localtestjoin needs the newer home screen");
                return;
            }
            if (ZString(GetConfiguration()->GetStringValue("Online.ConfigFile", "http://").c_str()).Find("http://") != -1)
                LocalTest::Fail("Online.ConfigFile is an address, not a file on this PC");
            else
                OnButtonInternet();
            return;
        }
        if (m_bUseOldUi)
            LocalTest::Step("home ready");

        if (m_pPlaytestReader && m_pPlaytestReader->IsDone()) {
            const std::string& strText = m_pPlaytestReader->GetText();
            if (strText.empty()) {
                debugf("Next playtest: none (%s)\n", m_pPlaytestReader->GetReason().c_str());
            }
            else {
                debugf("Next playtest: %s\n", strText.c_str());
                m_pstrNextPlaytest->SetValue(strText.c_str());
            }
            m_pPlaytestReader = nullptr;
        }
    }

    bool OnQuickstart()
    {
#ifdef USEAZ //Imago 7/4/09 #78
        OnButtonZoneClub();
#else
		OnButtonInternet();
#endif
        return false;
    }

#ifdef ENABLE3DINTROSCREEN
	// KGJV
    void SetGeo(Geo* pgeo)
    {
        m_pwrapGeo->SetGeo(pgeo);

        float radius = pgeo->GetRadius(Matrix::GetIdentity());

        //m_scaleCone = 0.75f * radius;

        m_pcamera->SetPosition(
            Vector(
                0,
                0,
                2.4f * radius
            )
        );
    }

	// KGJV    
    TRef<Pane> CreateGeoPane(const Point& size, const Point& offset)
    {
        m_pcamera = new Camera();
        m_pcamera->SetZClip(1, 10000);
        m_pcamera->SetFOV(RadiansFromDegrees(50));

        Rect rect(Point(0, 0), size);
        TRef<RectValue> prect = new RectValue(rect);

        m_pviewport = new Viewport(m_pcamera, prect);

        m_pwrapGeo  = new WrapGeo(Geo::GetEmpty());
		m_pwrapImageGeo = new WrapImage(Image::GetEmpty());
		m_ptime = GetWindow()->GetTime();
        GeoImage* pgeo =
			new GeoImage(                
                    new TransformGeo(
                        new TransformGeo(
                            m_pwrapGeo,
                            new AnimateRotateTransform(
                                new VectorValue(Vector(0, 1, 0)),
                                NumberTransform::Multiply(m_ptime, new Number(1.0))
                            )
                        ),
                        new RotateTransform(Vector(1, 0, 0), pi/8)
                    ),
                    m_pviewport,
                    true
				);
        TRef<Image> pimage = 
			new GroupImage(
				m_pwrapImageGeo,
				pgeo,
				new TranslateImage(
                    m_pwrapImage,
                    Point(-offset.X(), -(600 - size.Y() - offset.Y()))    
                )
				);

        //
        // Give this guy a zbuffer
        //

        return
            new AnimatedImagePane(
                CreatePaneImage( 
                    GetEngine(),
                    false,
                    new AnimatedImagePane(
                        pimage,
                        rect
                    )
                )
            );
    }
#endif
    //////////////////////////////////////////////////////////////////////////////
    //
    // Event handlers
    //
    //////////////////////////////////////////////////////////////////////////////

    bool OnPickServer(GUID guidSession)
    {
        assert (!trekClient.LoggedOn());
        m_guidSession = guidSession;

        //
        // pop up the call sign/login dialog
        //

        TRef<IPopup> plogonPopup = CreateLogonPopup(m_pmodeler, this, LogonLAN, 
            "Enter a call sign to use for this game.", trekClient.GetSavedCharacterName(), "", false);
        GetWindow()->GetPopupContainer()->OpenPopup(plogonPopup, false);

        return true;
    }

	bool OnButtonDiscord()
	{
		// Gonna send them to NOAT for now, maybe put a better channel here later?
		GetWindow()->ShowWebPage("https://discord.gg/WcEJ9VH");
		return true;
	}

    bool OnButtonSteamLeaderboard()
    {
        GetWindow()->ShowWebPage("https://steamcommunity.com/stats/700480/leaderboards/2212084");
        return true;
    }

	class OpenWikiSink : public IIntegerEventSink {
	public:
		TrekWindow* m_pwindow;

		OpenWikiSink(TrekWindow* pwindow) :
			m_pwindow(pwindow)
		{
		}

		bool OnEvent(IIntegerEventSource* pevent, int value)
		{
            if (value == IDOK)
                m_pwindow->screen(ScreenIDTrainScreen);
				//m_pwindow->ShowWebPage("http://www.freeallegiance.org/FAW/index.php/Quick_Crash_Course"); - not anymore - LANS
			
			m_pwindow->screen(ScreenIDTrainScreen);

			return false;
		}
	};

	TRef<IMessageBox> m_pmessageBox;

	//void StartClose()
	//{
	//	if (m_pmessageBox == NULL) {
	//		m_pmessageBox = CreateMessageBox("Quit Allegiance?", NULL, true, true);
	//		m_pmessageBox->GetEventSource()->AddSink(new CloseSink(this));
	//		GetPopupContainer()->OpenPopup(m_pmessageBox, false);
	//		m_ptrekInput->SetFocus(false);
	//	}

	//	//
	//	// Make sure the window isn't minimized
	//	//

	//	if (!GetFullscreen()) {
	//		OnCaptionRestore();
	//	}
	//}

    bool OnButtonTraining()
    {
        if (Training::IsInstalled ())
        {
            // go train, because we have all the training files installed
            trekClient.SetIsLobbied(false);
            trekClient.SetIsZoneClub(false);

            // the new screen says the same below its list (Artwork/global/training.lua)
            if (GetWindow()->GetNewLook())
            {
                GetWindow()->screen(ScreenIDTrainScreen);
                return true;
            }

			m_pmessageBox = CreateMessageBox("Welcome to Allegiance training! In addition to these training missions, you can push F1 at any time to see a quick - reference keymap. We also have a wiki and discord, which are linked from the F1 screen", NULL, true, false);
			m_pmessageBox->GetEventSource()->AddSink(new OpenWikiSink(GetWindow()));
			GetWindow()->GetPopupContainer()->OpenPopup(m_pmessageBox, false);
		
			/*if (trekClient.bTrainingFirstClick)
				GetWindow()->screen(ScreenIDTrainScreen);
			else
			{
				GetWindow()->ShowWebPage("http://www.freeallegiance.org/FAW/index.php/Quick_Crash_Course");
				trekClient.bTrainingFirstClick = true;
			}*/
        }
        else // wlp 2006 - go straight to lobby
        {
            // otherwise give the player the option to download the training files
            // if they do, then go to the download, and restart allegiance
            // otherwise don't do anything
            m_pMsgBox = CreateMessageBox ("TRAINING IS NOT INSTALLED.\n\nClick 'OK' to open the Allegiance website, then follow the directions there to download and install training.", NULL, false);
            TRef<Surface>       psurfaceOKButton = GetModeler ()->LoadImage ("btnokbmp", true)->GetSurface();
            TRef<Surface>       psurfaceAbortButton = GetModeler ()->LoadImage ("btnabortbmp", true)->GetSurface();
            TRef<ButtonPane>    pOKButton = CreateButton ( CreateButtonFacePane(psurfaceOKButton, ButtonNormal, 0, psurfaceOKButton->GetSize().X()), false, 0, 1.0);
            TRef<ButtonPane>    pAbortButton = CreateButton ( CreateButtonFacePane(psurfaceAbortButton, ButtonNormal, 0, psurfaceAbortButton->GetSize().X()), false, 0, 1.0);
            pOKButton->SetOffset (WinPoint(100, 170));
            pAbortButton->SetOffset (WinPoint(300, 170));
            m_pMsgBox->GetPane ()->InsertAtBottom (pOKButton);
            m_pMsgBox->GetPane ()->InsertAtBottom (pAbortButton);
            AddEventTarget(&IntroScreen::OnButtonBailTraining, pAbortButton->GetEventSource());
            GetWindow()->GetPopupContainer()->OpenPopup (m_pMsgBox, false);
        }
        return true;
    }

    bool    OnButtonBailTraining ()
    {
        GetWindow ()->GetPopupContainer ()->ClosePopup (m_pMsgBox);
        return true;
    }

    void OnLogon(const ZString& strName, const ZString& strPassword, BOOL fRememberPW)
    {
        // remember the character name for next time
        trekClient.SaveCharacterName(strName);
        m_strCharacterName = strName;
        m_strPassword = "";

        // pop up the Connecting... dialog.   
        GetWindow()->SetWaitCursor();
        TRef<IMessageBox> pmsgBox = CreateMessageBox("Connecting...", NULL, false);
        GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);

        // pause to let the "connecting..." box draw itself
        AddEventTarget(&IntroScreen::OnTryLogon, GetWindow(), 0.1f);
    }

    bool OnTryLogon()
    {
        trekClient.SetIsLobbied(false);
        trekClient.SetIsZoneClub(false);

        BaseClient::ConnectInfo ci;
        ci.guidSession = m_guidSession;
        strcpy(ci.szName, m_strCharacterName);        
        assert(strlen(m_strPassword) < c_cbGamePassword);

        trekClient.ConnectToServer(ci, NA, Time::Now(), m_strPassword, true);

        return false;
    }

    void OnLogonGameServer()
    {
        // wait for a join message.
        GetWindow()->OpenJoiningBox("Joining the game...");
    }

    // While signed in on the newer home screen, the login helper shows failed joins.
    bool IsJoinShownByLayout()
    {
        return m_pLoginHelper && m_pLoginHelper->IsLoggedIn();
    }

    void OnLogonGameServerFailed(bool bRetry, const char* szReason)
    {
        if (IsJoinShownByLayout())
            return;

        if (bRetry)
        {
            // pop up the call sign/login dialog
            TRef<IPopup> plogonPopup = CreateLogonPopup(m_pmodeler, this, LogonLAN, 
                szReason, trekClient.GetSavedCharacterName(), "", false);
            GetWindow()->GetPopupContainer()->OpenPopup(plogonPopup, false);
        }
        else
        {
            // tell the user why the logon failed
            TRef<IMessageBox> pmsgBox = CreateMessageBox(szReason);
            GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
        }
    }

    void OnAddPlayer(MissionInfo* pMissionInfo, SideID sideID, PlayerInfo* pPlayerInfo)
    {
        if (pMissionInfo && pPlayerInfo == trekClient.MyPlayerInfo())
        {
            if (m_pLoginHelper && m_pLoginHelper->OnJoinedGame(pMissionInfo, sideID))
                return;

            // go to the team lobby...
            OpenTeamScreen();
        }
    }

    // This screen is gone afterwards.
    void OpenTeamScreen()
    {
        if (m_pLoginHelper)
            m_pLoginHelper->KeepLobbyForGame();
        GetWindow()->screen(ScreenIDTeamScreen);
    }

    // The server chose a team, but its leader has to accept us first. The team screen is where players wait for that.
    void OnAddRequest(MissionInfo* pMissionInfo, SideID sideID, PlayerInfo* pPlayerInfo)
    {
        if (m_pLoginHelper && m_pLoginHelper->IsBeingPlaced() && pPlayerInfo == trekClient.MyPlayerInfo())
            OpenTeamScreen();
    }

    void OnDelRequest(MissionInfo* pMissionInfo, SideID sideID, PlayerInfo* pPlayerInfo, DelPositionReqReason reason)
    {
        // no team took us, so the player chooses
        if (m_pLoginHelper && m_pLoginHelper->IsBeingPlaced())
        {
            if (pPlayerInfo == trekClient.MyPlayerInfo())
                OpenTeamScreen();
            return;
        }

        if (IsJoinShownByLayout())
            return;

        if (pPlayerInfo == trekClient.MyPlayerInfo())
        {
            m_pmissionJoining = pMissionInfo;

            // rejected !!  Bad password?
            if (!GetWindow()->GetPopupContainer()->IsEmpty())
                GetWindow()->GetPopupContainer()->ClosePopup(NULL);
            GetWindow()->RestoreCursor();

            if (reason == DPR_BadPassword)
            {
                TRef<IPopup> ppopupPassword = CreatePasswordPopup(this, m_strPassword);
                GetWindow()->GetPopupContainer()->OpenPopup(ppopupPassword, false);
            }
            else if (reason == DPR_NoMission)
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("The mission you were trying to join has ended.");
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
            else if (reason == DPR_LobbyLocked)
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("The lobby for this mission is locked.");
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
            else if (reason == DPR_OutOfLives)
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("You have run out of lives in this mission.");
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
            else if (reason == DPR_Banned)
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("You have been removed (i.e. booted) from this game by the commander(s)."); // mmf 09/07 was "You have been banned from this mission."
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
            else if (reason == DPR_GameFull)
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("This server has reached its maximum number of players.");
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
            else if (reason == DPR_PrivateGame)
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("The game you tried to join is private.  Your login id does not have access to it.");
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
            else if (reason == DPR_DuplicateLogin)
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("Someone else is already using that name in this game.");
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
            else if (reason == DPR_ServerPaused)
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("The server for this game is shutting down and is not accepting new users.");
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
            else
            {
                TRef<IMessageBox> pmsgBox = CreateMessageBox("You have not been accepted into the game.");
                GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
                trekClient.Disconnect();
            }
        }
    }

    virtual void OnCancelPassword()
    {
        trekClient.Disconnect();
    }

    virtual void OnPassword(ZString strPassword)
    {
        // try the new password
        m_strPassword = strPassword;

        // pop up the Connecting... dialog.   
        GetWindow()->SetWaitCursor();
        TRef<IMessageBox> pmsgBox = CreateMessageBox("Connecting...", NULL, false);
        GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);

        // pause to let the "connecting..." box draw itself
        AddEventTarget(&IntroScreen::OnTryLogon, GetWindow(), 0.1f);
    }

    void OnAbort()
    {
        // user aborted logging on; we don't need to do anything
    };

    bool OnButtonExit()
    {
        GetWindow()->StartClose();

        return true;
    }

    bool OnButtonHelp()
    {
        GetWindow()->OnHelp (true);
        return true;
    }

    bool OnButtonZoneClub()
    {
        if (CheckNetworkDrivers())
        {
            trekClient.SetIsZoneClub(true);
            GetWindow()->screen(ScreenIDZoneClubScreen);
        }
        return true;
    }

    bool OnButtonInternet()
    {
        if (CheckNetworkDrivers())
        {
            trekClient.SetIsZoneClub(false);
            GetWindow()->screen(ScreenIDZoneClubScreen);
        }
        return true;
    }

    // The newer window with the servers on the local network, or null if it can't be made
    TRef<IPopup> CreateLanPopup()
    {
        LanWindowContent content;
        content.fnSearch = []() {
            TList<TRef<LANServerInfo> > listResults;
            trekClient.FindStandaloneServersByName("", listResults);
            std::vector<LanServer> servers;
            for (TList<TRef<LANServerInfo> >::Iterator iter(listResults); !iter.End(); iter.Next()) {
                LanServer server;
                static_assert(sizeof(server.id) == sizeof(GUID), "it holds a GUID");
                memcpy(server.id.data(), &iter.Value()->guidSession, sizeof(GUID));
                server.strName = (PCC)iter.Value()->strGameName;
                server.cPlayers = iter.Value()->nNumPlayers;
                server.cMaxPlayers = iter.Value()->nMaxPlayers;
                servers.push_back(server);
            }
            return servers;
        };
        content.fnJoin = [pthis = TRef<IntroScreen>(this)](const LanServer& server) {
            GUID guidSession;
            memcpy(&guidSession, server.id.data(), sizeof(GUID));
            pthis->OnPickServer(guidSession);
        };
        return CreateNewLanPopup(m_uiEngine, content);
    }

    bool OnButtonLAN()
    {
        if (CheckNetworkDrivers())
        {
            TRef<IPopup> ppopup = m_pfindServerPopup;
            if (!m_bUseOldUi) {
                if (TRef<IPopup> pnewer = CreateLanPopup())
                    ppopup = pnewer;
            }
            GetWindow()->GetPopupContainer()->OpenPopup(ppopup, false);
        }
        return true;
    }

    bool OnButtonZoneWeb()
    {
        GetWindow()->ShowWebPage();
        return true;
    }

    bool OnButtonOptions()
    {
        GetWindow()->ShowOptionsMenu();
        return true;
    }

    bool OnButtonCredits()
    {
		// BUILD_DX9
		GetModeler()->SetColorKeyHint( true );
		// BUILD_DX9

        TRef<INameSpace> pnsCredits = GetModeler()->GetNameSpace("creditspane");
        m_pcreditsPopup = new CreditsPopup(pnsCredits, this, GetWindow()->GetTime());
        GetWindow()->GetPopupContainer()->OpenPopup(m_pcreditsPopup, false);
        return true;
    }

    bool OnButtonIntro()
    {
        GetWindow()->screen(ScreenIDSplashScreen);
        return true;
    }

    bool OnHoverPlayLan()
    {
		debugf("************ %s\n",m_pnumberCurrentHover->GetString(0));
        m_pnumberCurrentHover->SetValue(hoverPlayLan);
        return true;
    }

    bool OnHoverPlayInt()
    {
        m_pnumberCurrentHover->SetValue(hoverPlayInt);
        return true;
    }

#ifdef USEAZ
    bool OnHoverZoneClub()
    {
        m_pnumberCurrentHover->SetValue(hoverZoneClub);
        return true;
    }
#endif

    bool OnHoverTrain()
    {
        m_pnumberCurrentHover->SetValue(hoverTrain);
        return true;
    }

    bool OnHoverZoneWeb()
    {
        m_pnumberCurrentHover->SetValue(hoverZoneWeb);
        return true;
    }

    bool OnHoverOptions()
    {
        m_pnumberCurrentHover->SetValue(hoverOptions);
        return true;
    }

    bool OnHoverIntro()
    {
        m_pnumberCurrentHover->SetValue(hoverIntro);
        return true;
    }

    bool OnHoverCredits()
    {
        m_pnumberCurrentHover->SetValue(hoverCredits);
        return true;
    }

    bool OnHoverQuickstart()
    {
        m_pnumberCurrentHover->SetValue(hoverQuickstart);
        return true;
    }

    bool OnHoverHelp()
    {
        m_pnumberCurrentHover->SetValue(hoverHelp);
        return true;
    }

    bool OnHoverDiscord()
    {
        m_pnumberCurrentHover->SetValue(hoverDiscord);
        return true;
    }

    bool OnHoverSteamLeaderboard()
    {
        m_pnumberCurrentHover->SetValue(hoverSteamLeaderboard);
        return true;
    }

    bool OnHoverExit()
    {
        m_pnumberCurrentHover->SetValue(hoverExit);
        return true;
    }
    
    bool OnHoverNone()
    {
        m_pnumberCurrentHover->SetValue(hoverNone);
        return true;
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Screen Methods
    //
    //////////////////////////////////////////////////////////////////////////////

    Pane* GetPane()
    {
        return m_ppane;
    }

    void OnClose()
    {
        if (m_pLoginHelper)
            m_pLoginHelper->Close();
    }

    bool ShowsJoining() override
    {
        return ScreenShowsJoining(m_pLoginHelper != NULL, IsJoinShownByLayout(), m_pLoginHelper && m_pLoginHelper->IsJoining());
    }

    bool CancelJoining() override
    {
        if (!m_pLoginHelper || !m_pLoginHelper->IsJoining())
            return false;
        m_pLoginHelper->CancelJoin();
        return true;
    }

    // The classic screen shows a popup while it connects or joins, which TrekWindow checks. A preview never changes.
    bool CanBeMadeAgain() override
    {
        return !g_pHomePreview && (!m_pLoginHelper || !m_pLoginHelper->IsBusy());
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<Screen> CreateIntroScreen(Modeler* pmodeler, UiEngine& uiEngine, bool bUseOldUi)
{
    return new IntroScreen(pmodeler, uiEngine, bUseOldUi);
}


