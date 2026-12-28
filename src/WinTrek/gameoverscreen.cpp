#include "pch.h"
#include "badwords.h"
#include "localtest.h"
#include "scriptpopup.h"
#include "chatpanel.h"
#include "resultsrules.h"
#include "savedmatch.h"
#include "savedmatches.h"

#include <cmath>

#include <button.h>
#include <controls.h>

//////////////////////////////////////////////////////////////////////////////
//
// What the classic results screen and the new one both do: the ways on from
// here, the chat that is sent and the file with the scores
//
//////////////////////////////////////////////////////////////////////////////

static SavedMatch CaptureMatch();
static void CapturePilots(SavedMatch& match);

// Only the client event source starts another match. Drawing a screen calls
// its own stats and players methods, sometimes more than once.
class MatchSaver : public TrekClientEventSink
{
    SavedMatch m_match;
    MatchWait m_wait;
    std::string m_utc;
    std::string m_leaf;
    std::chrono::milliseconds m_last{0};

public:
    std::string caption;
    std::string status;
    unsigned result = 0;

    MatchSaver() { OnGameoverStats(); }

    void Removed(const std::string& leaf)
    {
        if (Leaf() == leaf) {
            m_leaf.clear();
            status = "Match deleted";
        }
        if (SavedMatches::LastSave() == leaf)
            SavedMatches::LastSave().clear();
    }

    const std::string& Leaf() const
    {
        return SavedMatches::listEnabled && !m_leaf.empty() ? SavedMatches::LastSave() : m_leaf;
    }

    void OnGameoverStats() override
    {
        Sample(true);
        ++result;
        m_match = SavedMatch();
        m_utc.clear();
        m_leaf.clear();
        caption.clear();
        status.clear();
        const SideID side = trekClient.GetSideID();
        if (side < 0 || side >= trekClient.GetNumEndgameSides())
            return;

        m_utc = SavedMatches::UtcNow();
        m_match = CaptureMatch();
        caption = MatchCaption(m_match);
        status = m_utc.empty() ? "Could not save match" : "Saving...";
        m_wait = MatchWait();
        Sample(false);
    }

    void OnGameoverPlayers() override
    {
        if (m_utc.empty() || m_wait.done)
            return;
        CapturePilots(m_match);
        if ((int)m_match.pilots.size() != m_wait.pilots)
            Sample(false);
    }

    void Sample(bool leaving)
    {
        if (m_utc.empty() || m_wait.done)
            return;
        using namespace std::chrono;
        const auto now = duration_cast<milliseconds>(steady_clock::now().time_since_epoch());
        const auto elapsed = (now - m_last).count();
        m_last = now;
        const int ms = elapsed <= 0 ? 0 : elapsed >= c_matchQuietMs ? c_matchQuietMs : (int)elapsed;
        if (SaveDue(m_wait, (int)m_match.pilots.size(), ms, leaving)) {
            std::string warning;
            status = SavedMatches::Store(m_match, m_utc, m_leaf, warning) ? "Saved in Your matches" : "Could not save match";
            if (!warning.empty())
                status += ". " + warning;
        }
    }
};

static MatchSaver& Saver()
{
    static MatchSaver saver;
    return saver;
}

class ResultsScreen :
    public Screen,
    public TrekClientEventSink
{
protected:
    unsigned m_activeResult = 0;

    void ActivateResults()
    {
        if (SavedMatches::enabled)
            m_activeResult = Saver().result;
    }

    ~ResultsScreen()
    {
        if (SavedMatches::enabled && m_activeResult && m_activeResult == Saver().result)
            Saver().Sample(true);
    }

    static constexpr float      c_secondsResults = 30.0f;       // then we go there without the button
    static constexpr float      c_secondsToGetIn = 20.0f;       // as on the home screen
    Time                        m_timeOpened = Time::Now();
    bool                        m_bAskedForWaitingRoom = false;
    Time                        m_timeAskedForWaitingRoom;
    bool                        m_bLocalTestPressed = false;

    enum class WayOut
    {
        Teams,          // the button leads back to our team
        WaitingRoom,    // or to the next waiting room, if a new one comes next
        OnTheWay,       // and we have asked to go there
    };

    // Both are called every frame. secondsLeft: until we go to the waiting room without the button.
    virtual void ShowWaitingRoom(WayOut wayOut, int secondsLeft) = 0;
    virtual void ShowCountdown(int secondsLeft) = 0; // until the next game, or -1

    void StopBeingReady()
    {
		//Imago set AFK #117 7/10
		if (trekClient.MyPlayerInfo()->IsTeamLeader() && trekClient.GetPlayerInfo ()->IsReady())
		{
			trekClient.GetPlayerInfo ()->SetReady(false);
			trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
			BEGIN_PFM_CREATE(trekClient.m_fm, pfmReady, CS, PLAYER_READY)
			END_PFM_CREATE
			pfmReady->fReady = false;
			pfmReady->shipID = trekClient.GetShipID();
		}
    }

    void SendChat(const ZString& strChat)
    {
        PlayerInfo* pplayer;

        if (trekClient.ParseShellCommand(strChat))
        {
            // nothing more to do
        }
        else if (_stricmp(strChat.LeftOf(":"), "admin") == 0)
        {
            trekClient.SendChat(trekClient.GetShip(), CHAT_ADMIN, NA,
                                NA, (const char*)strChat.RightOf(":"));
        }
        else if (NULL != (pplayer = trekClient.FindPlayer(strChat.LeftOf(":"))))
        {
            trekClient.SendChat(trekClient.GetShip(), CHAT_INDIVIDUAL, pplayer->ShipID(),
                                NA, (const char*)strChat.RightOf(":"));
        }
        else
        {
            trekClient.SendChat(trekClient.GetShip(), CHAT_EVERYONE, NA,
                                NA, (const char*)strChat);
        }
    }

	// KGJV- SAVE STATS TO XML FILE
	bool OnButtonSave()
	{
		// 1. construct file name with date/time
		SYSTEMTIME sysTimeForName;
		GetLocalTime(&sysTimeForName);

		ZString statsFileName = "scores-";
		statsFileName += sysTimeForName.wYear;
		statsFileName += "-";
		statsFileName += sysTimeForName.wMonth;
		statsFileName += "-";
		statsFileName += sysTimeForName.wDay;
		statsFileName += "_";
		statsFileName += sysTimeForName.wHour;
		statsFileName += ".";
		statsFileName += sysTimeForName.wMinute;
		statsFileName += ".xml";

		// 2. open the file
		FILE* outputFile;
		outputFile = fopen(statsFileName,"wt");
		if (!outputFile)
		{
			statsFileName = "error opening file "+statsFileName;
			trekClient.SendChat(trekClient.MyPlayerInfo()->GetShip(),
				CHAT_INDIVIDUAL,
				trekClient.MyPlayerInfo()->ShipID(),
				NA,
				(const char*)statsFileName);			
			return true;
		}

		// 3. save the results
		// stats are saved unsorted, as the server sent them
		
		// store current date/time in a ZString
		char tmpbuf[128];
		ZString dateName;
		_strdate_s( tmpbuf, 128 );
		dateName = tmpbuf;
	    _strtime_s( tmpbuf, 128 );
		dateName += " ";
		dateName += tmpbuf;
		ZString s;

		// generate XML (hand made XML, fiesty!)
		s = "<xml>\n";	fwrite((const char *)s,1,s.GetLength(),outputFile);
		// game info
		s = "<GameInfo>\n";
		s += "  <Date>"; s += dateName; s += "</Date>\n";
		s += "  <Server>"; s+= trekClient.MyMission()->GetMissionDef().szServerName; s += "</Server>\n";
		s += "  <Core>"; s+= trekClient.MyMission()->GetMissionDef().misparms.szIGCStaticFile; s += "</Core>\n";
		s += "  <GameOverReason>"; s += CensorBadWords(trekClient.GetGameoverMessage()); s += "</GameOverReason>\n";
		s += "</GameInfo>\n"; fwrite((const char *)s,1,s.GetLength(),outputFile);
		// iterate thru teams
		s = "<Teams>\n"; fwrite((const char *)s,1,s.GetLength(),outputFile);
		SideEndgameInfo* si; int n = 0;
		for (SideID iSide = 0; iSide < trekClient.GetNumEndgameSides(); ++iSide)
        {
			s = "  <Team>\n";
			si = trekClient.GetSideEndgameInfo(iSide);
			s += "    <TeamNumber>"; s += n++; s += "</TeamNumber>\n";
			s += "    <Name>"; s += si->sideName; s += "</Name>\n";
			s += "    <Faction>"; s += trekClient.GetCore()->GetCivilization(si->civID)->GetName(); s += "</Faction>\n";
			s += "  </Team>\n";
			fwrite((const char *)s,1,s.GetLength(),outputFile);
		}
		s = "</Teams>\n"; fwrite((const char *)s,1,s.GetLength(),outputFile);
		// end - iterate thru teams

		// iterate thru players
		s = "<PlayersScore>\n";	fwrite((const char *)s,1,s.GetLength(),outputFile);
	
		PlayerEndgameInfo* pi;
		for (int iPlayer = 0; iPlayer < trekClient.GetNumEndgamePlayers(); ++iPlayer)
        {
			s = "  <PlayerScore>\n";
            pi = trekClient.GetEndgamePlayerInfo(iPlayer);
			s += "    <Name>"; s += pi->characterName; s += "</Name>\n";
			s += "    <TeamNumber>"; s += pi->sideId; s += "</TeamNumber>\n";
			s += "    <IsCommander>"; s += pi->scoring.GetCommander()? "true" : "false" ; s += "</IsCommander>\n";
			s += "    <Rank>"; s += pi->scoring.GetRank(); s += "</Rank>\n";
			s += "    <Assists>"; s += pi->scoring.GetRecentAssists(); s += "</Assists>\n";
			s += "    <BaseCaptures>"; s += pi->scoring.GetRecentBaseCaptures(); s += "</BaseCaptures>\n";
			s += "    <BaseKills>"; s += pi->scoring.GetRecentBaseKills(); s += "</BaseKills>\n";
			s += "    <Deaths>"; s += pi->scoring.GetRecentDeaths(); s += "</Deaths>\n";
			s += "    <Ejections>"; s += pi->scoring.GetRecentEjections(); s += "</Ejections>\n";
			s += "    <Kills>"; s += pi->scoring.GetRecentKills(); s += "</Kills>\n";
			s += "    <Score>"; s += pi->scoring.GetRecentScore(); s += "</Score>\n";
			s += "    <TimePlayed>"; s += pi->scoring.GetRecentTimePlayed(); s += "</TimePlayed>\n";
			s += "  </PlayerScore>\n";
			fwrite((const char *)s,1,s.GetLength(),outputFile);
        }
		s = "</PlayersScore>\n"; fwrite((const char *)s,1,s.GetLength(),outputFile);
		// end - iterate thru players

		s = "</xml>\n";	fwrite((const char *)s,1,s.GetLength(),outputFile);

		fclose(outputFile);

		// 4. inform player
		statsFileName = "scores saved to "+statsFileName;
		trekClient.SendChat(trekClient.MyPlayerInfo()->GetShip(),
			CHAT_INDIVIDUAL,
			trekClient.MyPlayerInfo()->ShipID(),
			NA,
			(const char*)statsFileName);			
		return true;
	}

    bool OnButtonBack()
    {
        if (trekClient.MyMission()->GetStage() == STAGE_OVER)
        {
            GetWindow()->StartQuitMission();
        }
        else
        {
            // set ourselves to ready and go back to the team lobby screen
            // REVIEW: This does not make much sense with the silly away from keyboard thing
            /*trekClient.SetMessageType(BaseClient::c_mtGuaranteed);
            BEGIN_PFM_CREATE(trekClient.m_fm, pfmReady, CS, PLAYER_READY)
            END_PFM_CREATE
            pfmReady->fReady = true;
            pfmReady->shipID = trekClient.GetShipID();
            */
            GetWindow()->screen(ScreenIDTeamScreen);
        }

        return true;
    }

    virtual void OnFrame()
    {
        if (SavedMatches::enabled)
            Saver().Sample(false);

        // -localtestmatchend: the copy that joined waits until the time is up instead
        if (!m_bLocalTestPressed && LocalTest::IsWaitingFor("in the next waiting room") && !LocalTest::IsJoining() && LocalTest::SecondsInStep() >= 1.0f)
        {
            m_bLocalTestPressed = true;
            debugf("Local test: pressing To the next waiting room on the results screen\n");
            OnButtonWaitingRoom();
        }
        UpdateCountdownText();
        if (GetWindow()->screen() == ScreenIDGameOverScreen)
            UpdateWaitingRoom();
    }

    //
    // The way to the next waiting room
    //

    bool OnButtonWaitingRoom()
    {
        if (!m_bAskedForWaitingRoom && GetWindow()->AskForWaitingRoom())
        {
            m_bAskedForWaitingRoom = true;
            m_timeAskedForWaitingRoom = Time::Now();
        }
        return true;
    }

    void UpdateWaitingRoom()
    {
        if (!GetWindow()->ReturnsToWaitingRoom())
        {
            ShowWaitingRoom(WayOut::Teams, 0);
            return;
        }

        if (!m_bAskedForWaitingRoom)
        {
            const float secondsLeft = c_secondsResults - (Time::Now() - m_timeOpened);
            if (secondsLeft <= 0.0f)
            {
                debugf("Next waiting room: the time for the results is up\n");
                OnButtonWaitingRoom();
            }
            ShowWaitingRoom(WayOut::WaitingRoom, std::max(1, (int)ceilf(secondsLeft)));
            return;
        }

        ShowWaitingRoom(WayOut::OnTheWay, 0);
        // or someone set up a game without one in the meantime, and we are on a team of it
        if ((trekClient.GetSideID() != SIDE_TEAMLOBBY && !trekClient.MyMission()->IsWaitingRoom())
            || Time::Now() - m_timeAskedForWaitingRoom > c_secondsToGetIn)
            LeaveForTeamScreen("it didn't open");
    }

    void LeaveForTeamScreen(const char* szWhy)
    {
        debugf("Next waiting room: %s, opening the team screen\n", szWhy);
        trekClient.ForgetWaitingRoomNext();
        GetWindow()->screen(ScreenIDTeamScreen);
    }

    // it is full, for example
    void OnDelRequest(MissionInfo* pMissionInfo, SideID sideID, PlayerInfo* pPlayerInfo, DelPositionReqReason reason) override
    {
        if (m_bAskedForWaitingRoom && pPlayerInfo == trekClient.MyPlayerInfo())
            LeaveForTeamScreen("the server has no place for us");
    }

    void UpdateCountdownText()
    {
        STAGE stage = trekClient.MyMission()->GetStage();

        if (trekClient.MyMission()->IsWaitingRoom())
        {
            ShowCountdown(-1); // it opens at once, and OnEnterMission takes us there
        }
        else if (stage == STAGE_STARTING
            && trekClient.GetSideID() != SIDE_TEAMLOBBY)
        {
            GetWindow()->screen(ScreenIDTeamScreen);
        }
        else if (stage == STAGE_STARTING
            || (trekClient.MyMission()->GetMissionParams().bAutoRestart && stage == STAGE_NOTSTARTED))
        {
            // note: have the timer lag by 1 second to give users the familiar countdown feel
            ShowCountdown(std::max(0, int(trekClient.MyMission()->GetMissionParams().timeStart - Time::Now()) + 1));
        }
        else
        {
            ShowCountdown(-1);
        }
    }

    virtual void OnMissionStarted(MissionInfo* pMissionDef)
    {
        // if this is our mission and we are not on the lobby side...
        if (pMissionDef == trekClient.MyMission() && trekClient.GetSideID() != SIDE_TEAMLOBBY && !pMissionDef->IsWaitingRoom())
        {
            // switch back the the lobby screen.
            GetWindow()->screen(ScreenIDTeamScreen);
            
            GetWindow()->SetWaitCursor();
            TRef<IMessageBox> pmsgBox = CreateMessageBox("The game is starting...", NULL, false, false, 1.0f);
            GetWindow()->GetPopupContainer()->OpenPopup(pmsgBox, false);
        }
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// GameOver Screen
//
//////////////////////////////////////////////////////////////////////////////

class GameOverScreen :
    public ResultsScreen,
    public EventTargetContainer<GameOverScreen>,
    public IItemEvent::Sink,
    public TEvent<ZString>::Sink
{
public:
    TRef<Pane>                  m_ppane;
    TRef<ButtonPane>            m_pbuttonBack;
    // instead of that one, if a new waiting room comes next
    TRef<ButtonPane>            m_pbuttonWaitingRoom;
    TRef<StringPane>            m_ptextWaitingRoom;
	// KGJV-save stats button
	TRef<ButtonPane>            m_pbuttonSave;
    TRef<TEvent<ZString>::Sink> m_psinkChatEdit;
    TRef<ButtonPane>            m_pbuttonSend;
    TRef<ChatListPane>          m_pchatPane;
    TRef<StringPane>            m_ptextTitle;
    TRef<StringPane>            m_ptextReason;
    TRef<StringPane>            m_ptextCountdown;
    TRef<StringPane>            m_ptextGameCounted;
    TRef<EditPane>              m_peditPane;
    TRef<ButtonBarPane>         m_pbuttonbarStats;
    TRef<ButtonBarPane>         m_pbuttonbarStatsSide;
    TRef<ListPane>              m_plistPaneStats;
    TRef<ListPane>              m_plistPaneStatsSide;

    TRef<IItemEvent::Sink>      m_psinkStats;
    TRef<IItemEvent::Sink>      m_psinkStatsSide;
    TRef<IItemEvent::Source>    m_peventStats;
    TRef<IItemEvent::Source>    m_peventStatsSide;

    TRef<TEvent<ZString>::Source> m_peventChatEdit;
    TRef<IKeyboardInput>        m_pkeyboardInputOldFocus;
    
    TVector<int>                m_viStatsColumns;
    TVector<int>                m_viStatsSideColumns;

    TRef<TListListWrapper<PlayerEndgameInfo*> > m_plistStats;
    TRef<TListListWrapper<SideEndgameInfo*> > m_plistStatsSide;
    
    TRef<List>                                  m_plistSortedStats;
    TRef<List>                                  m_plistSortedStatsSide;

            
    TRef<ModifiableNumber>      m_pnumberSquadGame;

    int m_nPlayerSort;
    bool m_bPlayerSortReverse;

    int m_nSideSort;
    bool m_bSideSortReverse;

    class PlayerPainter : public ItemPainter
    {
        const TVector<int>& m_viColumns;
        GameOverScreen* m_pparent;

    public:

        PlayerPainter(const TVector<int>& viColumns, GameOverScreen* pparent)
            : m_viColumns(viColumns), m_pparent(pparent) {};

        int GetXSize()
        {
            return m_viColumns[9];
        }

        int GetYSize()
        {
            return 14;
        }

        void Paint(ItemID pitemArg, Surface* psurface, bool bSelected, bool bFocus)
        {
            PlayerEndgameInfo* pplayer = (PlayerEndgameInfo*)pitemArg;

            if (bSelected) 
            {
                psurface->FillRect(
                    WinRect(0, 0, GetXSize(), GetYSize()),
                    Color(1, 0, 0)
                );
            }

            if (pplayer == NULL)
                return;

            int nPosition = m_pparent->m_plistSortedStats->GetIndex(pitemArg);

            // draw the player's position            

            psurface->DrawString(
                TrekResources::SmallFont(),
                (nPosition > 0) ? (0.75 * Color::White()) : Color::White(),
                WinPoint(2, 0),
                (nPosition + 1)
            );

            // draw the player's name, bold if they were the leader, dimmed if the game did not count
            
            WinRect rectClipOld = psurface->GetClipRect();
            psurface->SetClipRect(WinRect(WinPoint(m_viColumns[0] + 4, 0), WinPoint(m_viColumns[1], GetYSize()))); // clip name to fit in column
            psurface->DrawString(
                pplayer->scoring.GetCommander() ? TrekResources::SmallBoldFont() : TrekResources::SmallFont(),
                trekClient.GetEndgameSideColor(pplayer->sideId),
                WinPoint(m_viColumns[0] + 4, 0),
                pplayer->characterName
            );
            psurface->RestoreClipRect(rectClipOld);
            
            // draw the player rank
			// TE: Retrieve the PlayerInfo
			PlayerInfo* pinfo = trekClient.FindPlayer(pplayer->characterName);
			RankID PlayerRankID = pplayer->stats.GetRank();

			// Grab their rank if the player is still ingame
			if (pinfo)
				PlayerRankID = pinfo->GetPersistScore(NA).GetRank();

            rectClipOld = psurface->GetClipRect();
            psurface->SetClipRect(WinRect(WinPoint(m_viColumns[1] + 4, 0), WinPoint(m_viColumns[2], GetYSize()))); // clip rank to fit in column
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[1] + 4, 0),
                trekClient.LookupRankName(PlayerRankID, trekClient.GetEndgameSideCiv(pplayer->sideId)) // TE: Modified this to pull rank name properly
                ); 
            psurface->RestoreClipRect(rectClipOld);

            // draw the player's ratings
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[2] + 7, 0),
                pplayer->scoring.GetRecentBaseKills()
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[3] + 5, 0),
                pplayer->scoring.GetRecentBaseCaptures()
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[4] + 5, 0),
                (int)pplayer->scoring.GetRecentScore()
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[5] + 5, 0),
                pplayer->scoring.GetRecentAssists()
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[6] + 5, 0),
                pplayer->scoring.GetRecentKills()
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[7] + 9, 0),
                trekClient.GetGameoverEjectPods() 
                    ? pplayer->scoring.GetRecentEjections() 
                    : pplayer->scoring.GetRecentDeaths()
                );

            int nTime = (int)pplayer->scoring.GetRecentTimePlayed();
            int nHours = nTime/(60 * 60);
            int nMinutes = nTime/60 - nHours * 60;
            int nSeconds = nTime - nMinutes * 60 - nHours * 60 * 60;

            ZString strPlayTime = ZString(nHours) 
                + ((nMinutes > 9) ? ":" : ":0") + ZString(nMinutes)
                ;//+ ((nSeconds > 9) ? ":" : ":0") + ZString(nSeconds);

            psurface->DrawString(
                TrekResources::SmallFont(),
                (pplayer->scoring.GetGameCounted() && trekClient.GetScoresCounted()) ? Color::White() : Color::Red(),
                WinPoint(m_viColumns[8] + 5, 0),
                strPlayTime
                );
        }
    };

    class SidePainter : public ItemPainter
    {
        const TVector<int>& m_viColumns;
        GameOverScreen* m_pparent;

    public:

        SidePainter(const TVector<int>& viColumns, GameOverScreen* pparent)
            : m_viColumns(viColumns), m_pparent(pparent) {};

        int GetXSize()
        {
            return m_viColumns[7];
        }

        int GetYSize()
        {
            return 14;
        }

        void Paint(ItemID pitemArg, Surface* psurface, bool bSelected, bool bFocus)
        {
            SideEndgameInfo* pside = (SideEndgameInfo*)pitemArg;

            if (bSelected) 
            {
                psurface->FillRect(
                    WinRect(0, 0, GetXSize(), GetYSize()),
                    Color(1, 0, 0)
                );
            }

            if (pside == NULL)
                return;

            int nPosition = m_pparent->m_plistSortedStatsSide->GetIndex(pitemArg);

            // draw the side's position            

            psurface->DrawString(
                TrekResources::SmallFont(),
                (nPosition > 0) ? (0.75 * Color::White()) : Color::White(),
                WinPoint(2, 0),
                (nPosition + 1)
            );

            // draw the side's name
            
            WinRect rectClipOld = psurface->GetClipRect();
            psurface->SetClipRect(WinRect(WinPoint(m_viColumns[0] + 2, 0), WinPoint(m_viColumns[1], GetYSize()))); // clip name to fit in column
            psurface->DrawString(
                TrekResources::SmallFont(),
                pside->color,
                WinPoint(m_viColumns[0] + 2, 0),
                CensorBadWords (pside->sideName)
            );
            psurface->RestoreClipRect(rectClipOld);
   
            // draw the side's ratings
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[1] + 2, 0),
                pside->cBaseKills
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[2] + 2, 0),
                pside->cBaseCaptures
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[3] + 2, 0),
                pside->cFlags
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[4] + 2, 0),
                pside->cArtifacts
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[5] + 2, 0),
                pside->cKills
                );
            psurface->DrawString(
                TrekResources::SmallFont(),
                Color::White(),
                WinPoint(m_viColumns[6] + 2, 0),
                pside->cDeaths
                );
        }
    };


public:
    GameOverScreen(Modeler* pmodeler)
    {
        TRef<IObject> pobjStatsColumns;
        TRef<IObject> pobjStatsSideColumns;
        
        bool bDeaths = !trekClient.GetGameoverEjectPods();

        TRef<INameSpace> pnsData = pmodeler->CreateNameSpace("gameoverscreendata", pmodeler->GetNameSpace("effect"));
        pnsData->AddMember("SquadGame", m_pnumberSquadGame = new ModifiableNumber(0));
        pnsData->AddMember("headerName", new StringValue(bDeaths ? "headerendplayersbmp" : "headerendplayersejectsbmp"));

        TRef<INameSpace> pns = pmodeler->GetNameSpace("gameoverscreen");

        CastTo(m_ppane, pns->FindMember("screen"));


        CastTo(m_pbuttonBack, pns->FindMember("backButtonPane"));
        CastTo(m_pbuttonWaitingRoom, pns->FindMember("waitingRoomButtonPane"));
        CastTo(m_ptextWaitingRoom,  (Pane*)pns->FindMember("textWaitingRoom"     ));
        CastTo(m_pbuttonSave, pns->FindMember("saveButtonPane")); // KGJV- save stats button

        CastTo(m_peditPane,         (Pane*)pns->FindMember("chatEditPane"        ));
        CastTo(m_pbuttonSend,              pns->FindMember("sendButtonPane"      ));
        CastTo(m_pchatPane,         (Pane*)pns->FindMember("chatText"            ));
        CastTo(m_ptextTitle,        (Pane*)pns->FindMember("textTitle"           ));
        CastTo(m_ptextReason,       (Pane*)pns->FindMember("textReason"          ));
        CastTo(m_ptextCountdown,    (Pane*)pns->FindMember("textCountdown"       ));
        CastTo(m_ptextGameCounted,  (Pane*)pns->FindMember("textGameCounted"     ));
        CastTo(m_pbuttonbarStats,          pns->FindMember("statsListHeader"     ));
        CastTo(m_pbuttonbarStatsSide,      pns->FindMember("statsSideListHeader" ));
        CastTo(m_plistPaneStats,    (Pane*)pns->FindMember("statsListPane"       ));
        CastTo(m_plistPaneStatsSide,(Pane*)pns->FindMember("statsSideListPane"   ));
        CastTo(pobjStatsColumns,           pns->FindMember("statsColumns"        ));
        CastTo(pobjStatsSideColumns,       pns->FindMember("statsSideColumns"    ));
        
        
        
        if (trekClient.MyMission()->GetMissionParams().bSquadGame)
            m_pnumberSquadGame->SetValue(1);

        //
        // back button
        // 

        AddEventTarget(&GameOverScreen::OnButtonBack, m_pbuttonBack->GetEventSource());
        AddEventTarget(&GameOverScreen::OnButtonWaitingRoom, m_pbuttonWaitingRoom->GetEventSource());
        if (GetWindow()->ReturnsToWaitingRoom())
            debugf("Next waiting room: the results show for up to %d s\n", (int)c_secondsResults);
        UpdateWaitingRoom();

		// KGJV
		// save button
		AddEventTarget(&GameOverScreen::OnButtonSave, m_pbuttonSave->GetEventSource());

        //
        // Text messages
        // 
        
        if (trekClient.GetWonLastGame())
        {
            m_ptextTitle->SetString(ZString("You are victorious!"));
        }
        else if (trekClient.GetLostLastGame())
        {
            m_ptextTitle->SetString(ZString("You have been defeated."));
        }
        else
        {
            m_ptextTitle->SetString(ZString(""));
        }

        //
        // Player Stats
        //

        m_plistStats = new TListListWrapper<PlayerEndgameInfo*>();
        ParseIntVector(pobjStatsColumns, m_viStatsColumns);
        m_plistPaneStats->SetItemPainter(new PlayerPainter(m_viStatsColumns, this));
        m_peventStats = m_plistPaneStats->GetSelectionEventSource();
        m_peventStats->AddSink(m_psinkStats = new IItemEvent::Delegate(this));

        AddEventTarget(&GameOverScreen::OnButtonBarStats, m_pbuttonbarStats->GetEventSource());
        // WLP - 2005 - changed default to sort by score instead of players - magic number 7(kills) goes to 5(score)
        // OnButtonBarStats(7);
        OnButtonBarStats(5); // WLP sort with low scores on top
        OnButtonBarStats(5); // WLP toggle sort with high scores on top
        //
        // Side Stats
        //

        m_plistStatsSide = new TListListWrapper<SideEndgameInfo*>();
        ParseIntVector(pobjStatsSideColumns, m_viStatsSideColumns);
        m_plistPaneStatsSide->SetItemPainter(new SidePainter(m_viStatsSideColumns, this));
        m_peventStatsSide = m_plistPaneStatsSide->GetSelectionEventSource();
        m_peventStats->AddSink(m_psinkStatsSide = new IItemEvent::Delegate(this));

        AddEventTarget(&GameOverScreen::OnButtonBarStatsSide, m_pbuttonbarStatsSide->GetEventSource());
        OnButtonBarStatsSide(6);

        //
        // Chat 
        //

        GetWindow()->SetChatListPane(m_pchatPane);

        m_peventChatEdit = m_peditPane->GetChangeEvent();
        m_peventChatEdit->AddSink(m_psinkChatEdit = new TEvent<ZString>::Delegate(this));
        m_pkeyboardInputOldFocus = GetWindow()->GetFocus();
        GetWindow()->SetFocus();
        GetWindow()->SetFocus(m_peditPane);

        AddEventTarget(&GameOverScreen::OnButtonSend, m_pbuttonSend->GetEventSource());

        GetWindow()->SetLobbyChatTarget(CHAT_EVERYONE);

        pmodeler->UnloadNameSpace(pns);


		StopBeingReady();
		
		OnGameoverStats();
        OnGameoverPlayers();
        ActivateResults();
    } 

    void ShowWaitingRoom(WayOut wayOut, int secondsLeft) override
    {
        m_pbuttonBack->SetHidden(wayOut != WayOut::Teams);
        m_pbuttonWaitingRoom->SetHidden(wayOut != WayOut::WaitingRoom);
        m_ptextWaitingRoom->SetString(
            wayOut == WayOut::WaitingRoom ? "Next waiting room in " + ZString(secondsLeft) + " s"
            : wayOut == WayOut::OnTheWay ? ZString("Going to the next waiting room...")
            : ZString(""));
    }

    void ShowCountdown(int secondsLeft) override
    {
        if (secondsLeft < 0)
        {
            m_ptextCountdown->SetString("");
            return;
        }

        int nMinutesLeft = secondsLeft/60;
        int nSecondsLeft = secondsLeft - nMinutesLeft * 60;

        if (nMinutesLeft > 0)
            m_ptextCountdown->SetString(ZString(nMinutesLeft) + 
                ((nSecondsLeft > 9) ? ":" : ":0") + ZString(nSecondsLeft));
        else
            m_ptextCountdown->SetString(ZString(nSecondsLeft));
    }

    ~GameOverScreen()
    {
        m_peventChatEdit->RemoveSink(m_psinkChatEdit);
        m_peventStats->RemoveSink(m_psinkStats);
        m_peventStatsSide->RemoveSink(m_psinkStatsSide);

        GetWindow()->SetFocus(m_pkeyboardInputOldFocus);
        GetWindow()->SetChatListPane(NULL);
    }

    bool OnButtonSend()
    {
        ZString str = m_peditPane->GetString();

        if (!str.IsEmpty())
            SendChat(str);
        m_peditPane->SetString(ZString());

        return true;
    }

    bool OnEvent(TEvent<ZString>::Source* pevent, ZString str)
    {
        if (!str.IsEmpty())
            SendChat(str);
        m_peditPane->SetString(ZString());

        return true;
    }

    bool OnEvent(IItemEvent::Source *pevent, ItemID pitem)
    {
        return true;
    }

    virtual void OnGameoverStats()
    {
        m_plistStatsSide->SetEmpty();

        for (SideID iSideIndex = 0; iSideIndex < trekClient.GetNumEndgameSides(); ++iSideIndex)
        {
            m_plistStatsSide->PushEnd(trekClient.GetSideEndgameInfo(iSideIndex));
        }
        
        m_ptextReason->SetString (CensorBadWords (trekClient.GetGameoverMessage()));
        RefreshSides();
    };

    virtual void OnGameoverPlayers()
    {
        m_plistStats->SetEmpty();

        for (int iPlayerIndex = 0; iPlayerIndex < trekClient.GetNumEndgamePlayers(); ++iPlayerIndex)
        {
            m_plistStats->PushEnd(trekClient.GetEndgamePlayerInfo(iPlayerIndex));
        }
        
		// BT - STEAM - Scores always count.
        /*if (!trekClient.GetGameCounted() || !trekClient.GetScoresCounted())
        {
            if (trekClient.GetWonLastGame())
                m_ptextGameCounted->SetString("Win not counted");
            else if (trekClient.GetLostLastGame())
                m_ptextGameCounted->SetString("Loss not counted");
            else
                m_ptextGameCounted->SetString("");
        }
        else*/
            m_ptextGameCounted->SetString("");

        RefreshPlayers();
    };

    class ReverseCompare
    {
    public:

        ItemIDCompareFunction m_func;

        ReverseCompare(ItemIDCompareFunction func) 
            : m_func(func) {};

        bool operator () (ItemID id1, ItemID id2)
        {
            return m_func(id2, id1);
        };
    };

    static bool SortName(ItemID id1, ItemID id2)
    {
        return _stricmp(((PlayerEndgameInfo*)id1)->characterName, ((PlayerEndgameInfo*)id2)->characterName) > 0;
    }

    static bool SortRank(ItemID id1, ItemID id2)
    {
        PlayerEndgameInfo* pplayer1 = ((PlayerEndgameInfo*)id1);
        PlayerEndgameInfo* pplayer2 = ((PlayerEndgameInfo*)id2);
        
        RankID rank1 = pplayer1->scoring.GetRank();
        RankID rank2 = pplayer2->scoring.GetRank();
        if (rank1 == rank2)
            return trekClient.GetEndgameSideCiv(pplayer1->sideId) > trekClient.GetEndgameSideCiv(pplayer2->sideId);
        else
            return rank1 > rank2;
    }

    static bool SortBaseKills(ItemID id1, ItemID id2)
    {
        return ((PlayerEndgameInfo*)id1)->scoring.GetRecentBaseKills() > ((PlayerEndgameInfo*)id2)->scoring.GetRecentBaseKills();
    }

    static bool SortBaseCaptures(ItemID id1, ItemID id2)
    {
        return ((PlayerEndgameInfo*)id1)->scoring.GetRecentBaseCaptures() > ((PlayerEndgameInfo*)id2)->scoring.GetRecentBaseCaptures();
    }

    static bool SortRecentScore(ItemID id1, ItemID id2)
    {
        return ((PlayerEndgameInfo*)id1)->scoring.GetRecentScore() > ((PlayerEndgameInfo*)id2)->scoring.GetRecentScore();
    }

    static bool SortRecentAssists(ItemID id1, ItemID id2)
    {
        return ((PlayerEndgameInfo*)id1)->scoring.GetRecentAssists() > ((PlayerEndgameInfo*)id2)->scoring.GetRecentAssists();
    }

    static bool SortKills(ItemID id1, ItemID id2)
    {
        return ((PlayerEndgameInfo*)id1)->scoring.GetRecentKills() > ((PlayerEndgameInfo*)id2)->scoring.GetRecentKills();
    }

    static bool SortDeaths(ItemID id1, ItemID id2)
    {
        GameOverScoreObject& gso1 = ((PlayerEndgameInfo*)id1)->scoring;
        GameOverScoreObject& gso2 = ((PlayerEndgameInfo*)id2)->scoring;

        if (trekClient.GetGameoverEjectPods())
            return gso1.GetRecentEjections() > gso2.GetRecentEjections();
        else
            return gso1.GetRecentDeaths() > gso2.GetRecentDeaths();
    }

    static bool SortTimePlayed(ItemID id1, ItemID id2)
    {
        return ((PlayerEndgameInfo*)id1)->scoring.GetRecentTimePlayed() 
            > ((PlayerEndgameInfo*)id2)->scoring.GetRecentTimePlayed();
    }

    static bool SortSideName(ItemID id1, ItemID id2)
    {
        return _stricmp(((SideEndgameInfo*)id1)->sideName, ((SideEndgameInfo*)id2)->sideName) > 0;
    }
        
    static bool SortSideBaseKills(ItemID id1, ItemID id2)
    {
        return ((SideEndgameInfo*)id1)->cBaseKills > ((SideEndgameInfo*)id2)->cBaseKills;
    }

    static bool SortSideBaseCaptures(ItemID id1, ItemID id2)
    {
        return ((SideEndgameInfo*)id1)->cBaseCaptures > ((SideEndgameInfo*)id2)->cBaseCaptures;
    }

    static bool SortSideFlags(ItemID id1, ItemID id2)
    {
        return ((SideEndgameInfo*)id1)->cFlags > ((SideEndgameInfo*)id2)->cFlags;
    }

    static bool SortSideArtifacts(ItemID id1, ItemID id2)
    {
        return ((SideEndgameInfo*)id1)->cArtifacts > ((SideEndgameInfo*)id2)->cArtifacts;
    }

    static bool SortSideKills(ItemID id1, ItemID id2)
    {
        return ((SideEndgameInfo*)id1)->cKills > ((SideEndgameInfo*)id2)->cKills;
    }

    static bool SortSideDeaths(ItemID id1, ItemID id2)
    {
        return ((SideEndgameInfo*)id1)->cDeaths > ((SideEndgameInfo*)id2)->cDeaths;
    }

    List* SortingList(List* list, ItemIDCompareFunction func, bool bReverse)
    {
        if (bReverse)
        {
            return new SortedList<ReverseCompare>(list, ReverseCompare(func));
        }
        else
        {
            return new SortedList<ItemIDCompareFunction>(list, func);
        }
    }

    bool OnButtonBarStatsSide(int iButton)
    {
        // if they click on the position button, treat it as if they clicked on
        // the button defining the current sort order.
        if (iButton == 0)
        {
            iButton = 1;

            for (int i = 2; i < 8; i++)
            {
                if (m_pbuttonbarStatsSide->GetChecked(i) 
                    || m_pbuttonbarStatsSide->GetChecked2(i)
                    )
                {
                    iButton = i;
                }
            }
        }

        bool bIsChecked = m_pbuttonbarStatsSide->GetChecked2(iButton);

        // do radio-button behavior
        for (int i = 0; i < 8; i++)
        {
            m_pbuttonbarStatsSide->SetChecked(i, false);
            m_pbuttonbarStatsSide->SetChecked2(i, false);
        }
        
        if (bIsChecked)
            m_pbuttonbarStatsSide->SetChecked(iButton, true);
        else
            m_pbuttonbarStatsSide->SetChecked2(iButton, true);

        m_nSideSort = iButton;
        m_bSideSortReverse = bIsChecked;

        RefreshSides();

        return true;
    }

    void RefreshSides()
    {
        switch (m_nSideSort)
        {
        case 1:
            m_plistSortedStatsSide = SortingList(m_plistStatsSide, SortSideName, m_bSideSortReverse);
            break;

        case 2:
            m_plistSortedStatsSide = SortingList(m_plistStatsSide, SortSideBaseKills, m_bSideSortReverse);
            break;

        case 3:
            m_plistSortedStatsSide = SortingList(m_plistStatsSide, SortSideBaseCaptures, m_bSideSortReverse);
            break;

        case 4:
            m_plistSortedStatsSide = SortingList(m_plistStatsSide, SortSideFlags, m_bSideSortReverse);
            break;

        case 5:
            m_plistSortedStatsSide = SortingList(m_plistStatsSide, SortSideArtifacts, m_bSideSortReverse);
            break;

        case 6:
            m_plistSortedStatsSide = SortingList(m_plistStatsSide, SortSideKills, m_bSideSortReverse);
            break;

        case 7:
            m_plistSortedStatsSide = SortingList(m_plistStatsSide, SortSideDeaths, m_bSideSortReverse);
            break;

        default:
            assert(false);
            m_plistSortedStatsSide = m_plistStatsSide;
            break;
        }

        m_plistPaneStatsSide->SetList(m_plistSortedStatsSide);
    }

    bool OnButtonBarStats(int iButton)
    {
        // if they click on the position button, treat it as if they clicked on
        // the button defining the current sort order.
        if (iButton == 0)
        {
            iButton = 1;

            for (int i = 2; i < 10; i++)
            {
                if (m_pbuttonbarStats->GetChecked(i) 
                    || m_pbuttonbarStats->GetChecked2(i)
                    )
                {
                    iButton = i;
                }
            }
        }

        bool bIsChecked = m_pbuttonbarStats->GetChecked2(iButton);

        // do radio-button behavior
        for (int i = 0; i < 10; i++)
        {
            m_pbuttonbarStats->SetChecked(i, false);
            m_pbuttonbarStats->SetChecked2(i, false);
        }
        
        if (bIsChecked)
            m_pbuttonbarStats->SetChecked(iButton, true);
        else
            m_pbuttonbarStats->SetChecked2(iButton, true);

        m_nPlayerSort = iButton;
        m_bPlayerSortReverse = bIsChecked;
        
        RefreshPlayers();

        return true;
    };

    void RefreshPlayers()
    {
        switch (m_nPlayerSort)
        {
        case 1:
            m_plistSortedStats = SortingList(m_plistStats, SortName, m_bPlayerSortReverse);
            break;

        case 2:
            m_plistSortedStats = SortingList(m_plistStats, SortRank, m_bPlayerSortReverse);
            break;

        case 3:
            m_plistSortedStats = SortingList(m_plistStats, SortBaseKills, m_bPlayerSortReverse);
            break;

        case 4:
            m_plistSortedStats = SortingList(m_plistStats, SortBaseCaptures, m_bPlayerSortReverse);
            break;

        case 5:
            m_plistSortedStats = SortingList(m_plistStats, SortRecentScore, m_bPlayerSortReverse);
            break;

        case 6:
            m_plistSortedStats = SortingList(m_plistStats, SortRecentAssists, m_bPlayerSortReverse);
            break;

        case 7:
            m_plistSortedStats = SortingList(m_plistStats, SortKills, m_bPlayerSortReverse);
            break;

        case 8:
            m_plistSortedStats = SortingList(m_plistStats, SortDeaths, m_bPlayerSortReverse);
            break;

        case 9:
            m_plistSortedStats = SortingList(m_plistStats, SortTimePlayed, m_bPlayerSortReverse);
            break;

        default:
            assert(false);
            m_plistSortedStats = m_plistStats;
            break;
        }

        m_plistPaneStats->SetList(m_plistSortedStats);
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
};

//////////////////////////////////////////////////////////////////////////////
//
// The results while the player uses the new screens. Try menubase/results.lua
// before global/results.lua. src/Inc/resultsrules.h has the rules.
//
//////////////////////////////////////////////////////////////////////////////

static SavedMatch CaptureMatch()
{
    SavedMatch match;
    MissionInfo* mission = trekClient.MyMission();
    if (!mission)
        return match;

    const MissionParams& params = mission->GetMissionParams();
    const bool custom = params.szCustomMapFile[0] != 0;
    std::string friendly;
    if (custom) {
        for (int i = 0; i < trekClient.GetNumStaticMaps(); ++i) {
            const auto& map = trekClient.GetStaticMapInfo(i);
            if (strcmp(params.szCustomMapFile, map.cbIGCFile) == 0) {
                friendly = (PCC)RemoveColorCodes(map.cbFriendlyName);
                break;
            }
        }
    }
    match.map = MatchMap(params.mmMapType, params.iMapSize, custom, friendly);

    // InProgress is cleared when the mission reaches STAGE_OVER.
    const Time now = Time::Now();
    if ((mission->InProgress() || mission->GetStage() == STAGE_STARTED || mission->GetStage() == STAGE_OVER) &&
        params.timeStart != Time(0) && params.timeStart != Time(0xffffffff) && params.timeStart < now) {
        const float elapsed = now - params.timeStart;
        if (std::isfinite(elapsed) && elapsed >= 0 && elapsed <= 604800)
            match.seconds = (int)elapsed;
    }
    match.result = trekClient.GetWonLastGame() ? MatchResult::Won :
        trekClient.GetLostLastGame() ? MatchResult::Lost :
        trekClient.GetLastWinner() == NA ? MatchResult::Draw : MatchResult::Other;
    match.ejects = trekClient.GetGameoverEjectPods();

    // Leave the teams empty for an invalid count so a partial score cannot be saved.
    const int teams = trekClient.GetNumEndgameSides();
    const int pilots = trekClient.GetNumEndgamePlayers();
    if (teams < 1 || teams > 6 || pilots < 0 || pilots > 512)
        return match;

    for (SideID i = 0; i < teams; ++i) {
        const SideEndgameInfo& side = *trekClient.GetSideEndgameInfo(i);
        MatchTeam team;
        team.name = (PCC)RemoveColorCodes(CensorBadWords(side.sideName));
        team.taken = side.cBaseCaptures;
        team.destroyed = side.cBaseKills;
        team.kills = side.cKills;
        team.deaths = side.cDeaths;
        team.mine = i == trekClient.GetSideID();
        match.teams.push_back(team);
    }

    CapturePilots(match);
    return match;
}

static void CapturePilots(SavedMatch& match)
{
    const int teams = (int)match.teams.size();
    const int pilots = trekClient.GetNumEndgamePlayers();
    match.pilots.clear();
    if (pilots < 0 || pilots > 512) {
        // Make WriteMatch reject the copy instead of saving a partial list.
        match.pilots.resize(513);
        return;
    }
    const PlayerInfo* pme = trekClient.MyPlayerInfo();
    for (int i = 0; i < pilots; ++i) {
        const PlayerEndgameInfo& player = *trekClient.GetEndgamePlayerInfo(i);
        const GameOverScoreObject& scoring = player.scoring;
        const float points = scoring.GetRecentScore();
        MatchPilot pilot;
        pilot.name = (PCC)RemoveColorCodes(player.characterName);
        if (player.sideId >= 0 && player.sideId < teams)
            pilot.team = player.sideId;
        pilot.points = std::isfinite(points) ? (int)(std::max)(-100000000.0f, (std::min)(points, 100000000.0f)) : 0;
        pilot.kills = scoring.GetRecentKills();
        pilot.assists = scoring.GetRecentAssists();
        pilot.losses = match.ejects ? scoring.GetRecentEjections() : scoring.GetRecentDeaths();
        pilot.mine = pme && _stricmp(pme->CharacterName(), player.characterName) == 0;
        pilot.leader = scoring.GetCommander();
        pilot.pink = !scoring.GetGameCounted() || !trekClient.GetScoresCounted();
        match.pilots.push_back(pilot);
    }
}

namespace
{
    class MatchPopup : public NewPanelPopup
    {
        struct Slot {
            ScriptText when, pilots, map, outcome, length, selected;
            ScriptNumber star;
        };
        Slot slots[c_matchPage];
        SavedMatches::Listing list;
        int start = 0;
        std::string selectedKey;
        ScriptText page, warning, previous, next, total, field;
        ScriptNumber tab;
        MatchFilter filter = MatchFilter::All;
        std::string query, draft;
        bool editing = false;
        ScriptText noteText, noteStatus;
        ScriptNumber noteEditing;
        std::string noteKey, noteDraft;
        ScriptNumber deleteState;
        ScriptText deleteMap, deleteWhen;
        std::string shown, askedKey;
        SavedMatches::FileInfo askedFile;
        ScriptText caption, date, outcome, losses, pink;
        TRef<ContainerList> teams = new ContainerList({});
        TRef<ContainerList> pilots = new ContainerList({});

        static std::string When(const std::string& leaf)
        {
            // The file has the time in UTC. Shown is the time of this PC.
            const auto number = [&leaf](size_t at, size_t count) { return (WORD)atoi(leaf.substr(at, count).c_str()); };
            SYSTEMTIME utc = {}, local;
            utc.wYear = number(0, 4);
            utc.wMonth = number(4, 2);
            utc.wDay = number(6, 2);
            utc.wHour = number(8, 2);
            utc.wMinute = number(10, 2);
            utc.wSecond = number(12, 2);
            if (!SystemTimeToTzSpecificLocalTime(NULL, &utc, &local) || local.wMonth < 1 || local.wMonth > 12)
                return "";
            static const char* const months[] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
            char text[40];
            sprintf_s(text, "%s %d, %d  %d:%02d %s", months[local.wMonth - 1], local.wDay, local.wYear,
                local.wHour % 12 ? local.wHour % 12 : 12, local.wMinute, local.wHour < 12 ? "AM" : "PM");
            return text;
        }

        void Page(int number)
        {
            const int count = (int)list.keys.size();
            start = MatchPageStart(count, number);
            SetText(previous, start ? "Previous" : "");
            SetText(next, start + c_matchPage < count ? "Next" : "");
            SetText(page, count ? "Page " + std::to_string(start / c_matchPage + 1) + " of " +
                std::to_string((count + c_matchPage - 1) / c_matchPage) : list.rows.empty() ? "No saved matches" : "No matches found");
            for (int i = 0; i < c_matchPage; ++i) {
                auto& slot = slots[i];
                const auto* row = start + i < count ? &list.rows.at(list.keys[start + i]) : nullptr;
                if (slot.star)
                    SetNumber(slot.star, row && row->leaf.size() == 30 ? 1.0f : 0.0f);
                SetText(slot.when, row ? When(row->leaf) : "");
                SetText(slot.pilots, row ? std::to_string(row->pilots) + (row->pilots == 1 ? " pilot" : " pilots") : "");
                SetText(slot.map, row ? row->map : "");
                SetText(slot.outcome, row ? row->outcome : "");
                SetText(slot.length, row ? row->length : "");
                SetText(slot.selected, row && row->leaf.substr(0, 21) == selectedKey ? "Selected" : "");
            }
        }

        void DeleteState()
        {
            if (deleteState)
                SetNumber(deleteState, !askedKey.empty() ? 2.0f :
                    selectedKey.empty() || editing || !noteKey.empty() ? 0.0f : 1.0f);
        }

        void CancelDelete()
        {
            askedKey.clear();
            askedFile = SavedMatches::FileInfo();
            DeleteState();
        }

        bool Select(const std::string& leaf)
        {
            CancelDelete();
            shown.clear();
            SavedMatch match;
            SavedMatches::Summary current;
            bool complete = true;
            const bool loaded = !leaf.empty() && SavedMatches::Load(leaf, match, current, complete,
                deleteState ? &shown : nullptr) &&
                ((!noteText && !deleteState) || SavedMatches::SameFile(list.rows.at(leaf.substr(0, 21)), current));
            if (!loaded)
                match = SavedMatch();
            selectedKey = loaded ? leaf.substr(0, 21) : "";
            DeleteState();
            if (noteText) {
                SetText(noteText, loaded ? list.rows.at(selectedKey).note : "");
                SetText(noteStatus, "");
            }
            teams->RemoveAll();
            pilots->RemoveAll();
            for (int i : MatchTeamOrder(match)) {
                const MatchTeam& team = match.teams[i];
                ScriptValues row = {
                    { "Team", Plain(team.name) },
                    { "Bases taken", Plain(std::to_string(team.taken)) },
                    { "Bases destroyed", Plain(std::to_string(team.destroyed)) },
                    { "Kills", Plain(std::to_string(team.kills)) },
                    { "Deaths", Plain(std::to_string(team.deaths)) },
                    { "Mine", Plain(team.mine) },
                };
                teams->InsertAtEnd(new UiObjectContainer(row));
            }

            bool hasPink = false;
            for (int i : MatchPilotOrder(match)) {
                const MatchPilot& pilot = match.pilots[i];
                ScriptValues row = {
                    { "Pilot", Plain(pilot.name) },
                    { "Team", Plain(pilot.team < 0 ? std::string() : match.teams[pilot.team].name) },
                    { "Points", Plain(std::to_string(pilot.points)) },
                    { "Kills", Plain(std::to_string(pilot.kills)) },
                    { "Assists", Plain(std::to_string(pilot.assists)) },
                    { "Losses", Plain(std::to_string(pilot.losses)) },
                    { "Mine", Plain(pilot.mine) },
                    { "Leader", Plain(pilot.leader) },
                    { "Pink", Plain(pilot.pink) },
                };
                hasPink = hasPink || pilot.pink;
                pilots->InsertAtEnd(new UiObjectContainer(row));
            }

            SetText(caption, loaded ? MatchCaption(match) : "");
            SetText(date, loaded ? When(leaf) : "");
            SetText(outcome, loaded ? MatchOutcome(match.result) : "");
            SetText(losses, loaded ? (match.ejects ? "Ejects" : "Deaths") : "");
            SetText(pink, hasPink ? "Pink points did not count." : "");
            if (warning) {
                std::string message = list.warning;
                if (!loaded && !leaf.empty())
                    message += message.empty() ? "Could not open match" : ". Could not open match";
                SetText(warning, message);
            }
            return loaded;
        }

        bool Refresh(const std::string& leaf = {}, const std::string& unstarred = {},
            int removed = -1, const std::string& status = {})
        {
            list = SavedMatches::Scan(filter, query, unstarred);
            if (!status.empty())
                list.warning = status + (list.warning.empty() ? std::string() : ". " + list.warning);
            int index = removed >= 0 ? AfterMatchRemoval(removed, (int)list.keys.size()) :
                PickMatch(list.keys, leaf.empty() ? selectedKey : leaf.substr(0, 21));
            const std::string pick = index < 0 ? "" : list.rows.at(list.keys[index]).leaf;
            if (!leaf.empty() && pick != leaf)
                return false;
            char count[64];
            if (c_bFindMatches)
                sprintf_s(count, "%d of %d matches", (int)list.keys.size(), (int)list.rows.size());
            else
                sprintf_s(count, "%d matches   %.2f MB", (int)list.rows.size(), list.bytes / 1000000.0);
            SetText(total, count);
            const bool loaded = Select(pick);
            Page(index < 0 ? 0 : index / c_matchPage);
            return loaded || leaf.empty();
        }

        void Edit(bool active)
        {
            if (active && editing)
                return;
            editing = active;
            DeleteState();
            draft = query;
            SetText(field, editing ? draft + "|" : query.empty() ? "Find a pilot or a map" : query);
        }

        void Find()
        {
            query = draft;
            Edit(false);
            Refresh();
        }

        void EditNote()
        {
            if (selectedKey.empty() || !noteKey.empty())
                return;
            Edit(false);
            noteKey = selectedKey;
            DeleteState();
            noteDraft = list.rows.at(noteKey).note;
            SetNumber(noteEditing, 1.0f);
            SetText(noteText, noteDraft + "|");
            SetText(noteStatus, "Enter to save, Esc to cancel");
        }

        void FinishNote(bool save)
        {
            if (closed || noteKey.empty() || noteKey != selectedKey)
                return;
            auto& row = list.rows.at(noteKey);
            std::string status;
            if (save) {
                if (!list.complete || !SavedMatches::SaveNote(row, noteDraft, status)) {
                    SetText(noteStatus, list.complete ? status : "List incomplete. Note not saved");
                    return;
                }
                row.note = noteDraft;
            }
            noteKey.clear();
            DeleteState();
            noteDraft.clear();
            SetNumber(noteEditing, 0.0f);
            SetText(noteText, row.note);
            SetText(noteStatus, status);
        }

        std::function<bool()> Later(std::function<void()> call, bool duringNote = false)
        {
            return m_nextFrame.For([this, call, duringNote]() {
                m_nextFrame.Forget();
                if (!closed && askedKey.empty() && (duringNote || noteKey.empty()))
                    call();
            });
        }

        bool AskDelete()
        {
            if (closed || editing || !noteKey.empty() || !askedKey.empty() || selectedKey.empty())
                return true;
            const auto& row = list.rows.at(selectedKey);
            return Later([this, key = selectedKey, file = SavedMatches::FileInfo(row)]() {
                if (editing || key != selectedKey)
                    return;
                const auto& current = list.rows.at(key);
                if (current.leaf != file.leaf || !SavedMatches::SameFile(file, current)) {
                    SetText(warning, "Could not delete match");
                    return;
                }
                askedKey = key;
                askedFile = file;
                SetText(deleteMap, current.map);
                SetText(deleteWhen, When(file.leaf) + (file.leaf.size() == 30 ? "   Starred" : "   Not starred"));
                DeleteState();
            })();
        }

        void ConfirmDelete()
        {
            m_nextFrame.Forget();
            const std::string key = askedKey;
            const auto file = askedFile;
            CancelDelete();
            if (closed || key.empty())
                return;
            const auto found = list.rows.find(selectedKey);
            const bool same = found != list.rows.end() && found->second.leaf == file.leaf &&
                SavedMatches::SameFile(file, found->second);
            const int index = PickMatch(list.keys, key);
            std::string status;
            if (!CanRemoveMatch(key, selectedKey, same, editing || !noteKey.empty(), SavedMatches::removeEnabled) ||
                index < 0 || list.keys[index] != key || !SavedMatches::RemoveConfirmed(file, shown, status)) {
                SetText(warning, "Could not delete match");
                return;
            }
            if (SavedMatches::LastSave() == file.leaf)
                Saver().Removed(file.leaf);
            Refresh({}, {}, index, status);
        }

        std::function<bool()> RowAction(int i, bool toggle)
        {
            return [this, i, toggle]() {
                if (start + i >= (int)list.keys.size())
                    return true;
                const std::string key = list.keys[start + i];
                const std::string leaf = list.rows.at(key).leaf;
                return Later([this, i, toggle, key, leaf]() {
                    if (start + i >= (int)list.keys.size() || list.keys[start + i] != key ||
                        list.rows.at(key).leaf != leaf)
                        return;
                    if (!toggle) {
                        Select(leaf);
                        Page(start / c_matchPage);
                        return;
                    }
                    const bool star = leaf.size() == 25;
                    std::string changed;
                    if (!SavedMatches::SetStar(leaf, star, changed)) {
                        SetText(warning, star ? "Could not star match" : "Could not unstar match");
                        return;
                    }
                    Refresh({}, star ? "" : changed);
                })();
            };
        }

    public:
        bool closed = false;

        bool Show(UiEngine& engine, const std::string& leaf)
        {
            ScriptValues values = {
                { "Teams", TypeExposer<TRef<ContainerList>>::Create(teams) },
                { "Pilots", TypeExposer<TRef<ContainerList>>::Create(pilots) },
            };
            ScriptActions actions = { { "back", m_nextFrame.For([this]() { Close(); }) } };
            caption = MakeText(values, "Match caption");
            date = MakeText(values, "Date");
            outcome = MakeText(values, "Outcome");
            losses = MakeText(values, "Loss heading");
            pink = MakeText(values, "Pink note");
            if (!SavedMatches::listEnabled) {
                if (!Select(leaf))
                    return false;
            } else {
                page = MakeText(values, "Page");
                warning = MakeText(values, "Warning");
                previous = MakeText(values, "Previous");
                next = MakeText(values, "Next");
                total = MakeText(values, "Total");
                if (SavedMatches::removeEnabled) {
                    deleteState = MakeNumber(values, "Delete state");
                    deleteMap = MakeText(values, "Delete map");
                    deleteWhen = MakeText(values, "Delete when");
                    actions["Delete this match"] = [this]() { return AskDelete(); };
                    actions["Delete"] = [this]() {
                        if (closed || askedKey.empty())
                            return true;
                        return m_nextFrame.For([this]() { ConfirmDelete(); })();
                    };
                    actions["Cancel delete"] = [this]() {
                        if (closed || askedKey.empty())
                            return true;
                        m_nextFrame.Forget();
                        return m_nextFrame.For([this]() { m_nextFrame.Forget(); CancelDelete(); })();
                    };
                    actions["back"] = [this, close = actions["back"], cancel = actions["Cancel delete"]]() {
                        return askedKey.empty() ? close() : cancel();
                    };
                }
                if (c_bFindMatches) {
                    tab = MakeNumber(values, "Tab");
                    field = MakeText(values, "Query");
                    if (SavedMatches::notesEnabled) {
                        noteText = MakeText(values, "Your note");
                        noteStatus = MakeText(values, "Note status");
                        noteEditing = MakeNumber(values, "Note editing");
                        actions["Edit"] = Later([this]() { EditNote(); });
                        actions["Save note"] = Later([this]() { FinishNote(true); }, true);
                        actions["Cancel"] = Later([this]() { FinishNote(false); }, true);
                    }
                    Edit(false);
                    const char* tabs[] = { "All", "Won", "Lost", "Starred" };
                    for (int i = 0; i < 4; ++i) {
                        actions[tabs[i]] = Later([this, i]() {
                            filter = (MatchFilter)i;
                            SetNumber(tab, (float)i);
                            Refresh();
                        });
                    }
                    actions["edit"] = Later([this]() { Edit(true); });
                    actions["find"] = Later([this]() { Find(); });
                    actions["clear"] = Later([this]() { draft.clear(); Find(); });
                }
                for (int i = 0; i < c_matchPage; ++i) {
                    const std::string suffix = " " + std::to_string(i + 1);
                    slots[i] = { MakeText(values, "When" + suffix), MakeText(values, "Pilot count" + suffix),
                        MakeText(values, "Map" + suffix), MakeText(values, "Result" + suffix),
                        MakeText(values, "Length" + suffix), MakeText(values, "Selected" + suffix) };
                    actions["Open" + suffix] = RowAction(i, false);
                    if (c_bFindMatches) {
                        slots[i].star = MakeNumber(values, "Star" + suffix);
                        actions["Star" + suffix] = RowAction(i, true);
                    }
                }
                actions["previous"] = Later([this]() { Page(start / c_matchPage - 1); });
                actions["next"] = Later([this]() { Page(start / c_matchPage + 1); });
                if (!Refresh(leaf))
                    return false;
            }
            return Draw(engine, "menubase/matches.lua", actions, values);
        }

        void OnClose() override
        {
            // The next waiting room can close this list in the middle of a word, and Back does too. What was typed stays. Only Esc forgets it.
            // An emptied line may be the start of a new note, so the old note stays.
            if (!noteKey.empty() && noteKey == selectedKey && !noteDraft.empty() && noteDraft != list.rows.at(noteKey).note) {
                FinishNote(true);
                if (!noteKey.empty())
                    debugf("Matches: the note wasn't saved while the list closed\n");
            }
            closed = true;
            CancelDelete();
            NewPanelPopup::OnClose();
        }

        bool OnKey(IInputProvider*, const KeyState& ks, bool& fForceTranslate) override
        {
            fForceTranslate = (editing || !noteKey.empty()) && ks.bDown && ks.vk != VK_ESCAPE;
            if (ks.bDown && !askedKey.empty() && (ks.vk == VK_ESCAPE || ks.vk == VK_RETURN)) {
                m_nextFrame.Forget();
                CancelDelete();
            } else if (ks.bDown && ks.vk == VK_ESCAPE) {
                if (!noteKey.empty())
                    FinishNote(false);
                else if (editing)
                    Edit(false);
                else
                    Close();
            }
            return true;
        }

        bool OnChar(IInputProvider*, const KeyState& ks) override
        {
            if (!noteKey.empty()) {
                if (ks.vk == VK_RETURN)
                    FinishNote(true);
                else if (EditMatchNote(noteDraft, ks.vk))
                    SetText(noteText, noteDraft + "|");
            } else if (editing) {
                if (ks.vk == VK_RETURN)
                    Find();
                else if (EditMatchQuery(draft, ks.vk))
                    SetText(field, draft + "|");
            }
            return true;
        }
    };
}

void AddMatchesHome(UiEngine& engine, ScriptActions& actions, ScriptValues& values)
{
    if (!SavedMatches::listEnabled)
        return;
    values["Has matches"] = Plain(true);
    actions["open.matches"] = [&engine]() {
        if (GetWindow()->GetPopupContainer()->IsEmpty()) {
            TRef<MatchPopup> popup = new MatchPopup();
            if (popup->Show(engine, ""))
                GetWindow()->GetPopupContainer()->OpenPopup(popup, false);
        }
        return true;
    };
}

class NewResultsScreen : public ResultsScreen
{
private:
    // Has the keys as long as the screen shows, as the line of the classic one
    class TypingInput : public IKeyboardInput
    {
    private:
        std::function<void()> m_fnSend;

    public:
        TypedLine m_line;

        TypingInput(std::function<void()> fnSend) : m_fnSend(fnSend) {}

        bool OnKey(IInputProvider* pprovider, const KeyState& ks, bool& fForceTranslate) override
        {
            fForceTranslate = true;
            return false;
        }

        bool OnChar(IInputProvider* pprovider, const KeyState& ks) override
        {
            if (m_line.OnChar(ks.vk))
                m_fnSend();
            return true;
        }
    };

    TRef<Image>                 m_pimage;       // as large as the window
    TRef<TypingInput>           m_pinput;
    TRef<IKeyboardInput>        m_pinputOld;
    std::vector<std::function<void()>> m_calls; // of the buttons, which wait for the next frame: some of them close the screen

    ChatPanelInfo               m_chat;
    ChatPanelReader             m_chatReader;
    TRef<ChatPanel>             m_pchatPanel;
    bool                        m_bChatScrolled = false;
    Time                        m_timeChatScrolled;

    bool                        m_bMatchResults = false;
    ScriptText                  m_ptextMatchStatus;
    ScriptText                  m_ptextOpenLabel;
    std::string                 m_matchLeaf;
    bool                        m_openFailed = false;
    TRef<MatchPopup>            m_pmatchPopup;
    ScriptText                  m_ptextTitle;
    ScriptText                  m_ptextReason;
    ScriptText                  m_ptextNextLabel;
    ScriptText                  m_ptextNextValue;
    ScriptText                  m_ptextTyped;
    ScriptNumber                m_pnumberWayOut;
    TRef<SimpleModifiableValue<bool>> m_pbShowsEjects = new SimpleModifiableValue<bool>(false);
    TRef<SimpleModifiableValue<bool>> m_pbHasPink = new SimpleModifiableValue<bool>(false);
    int                         m_secondsToNextGame = -1;
    WayOut                      m_wayOut = WayOut::Teams;
    int                         m_secondsToWaitingRoom = 0;

    // A list with what sorts it. The best on top at first: the players by their points and the teams by their kills.
    struct Table {
        ResultsSort             sort;
        TRef<ContainerList>     plist = new ContainerList({});
        ScriptNumber            pnumberSort;
        TRef<SimpleModifiableValue<bool>> pbHighestFirst = new SimpleModifiableValue<bool>(true);

        void AddTo(ScriptValues& values, ScriptActions& actions, const std::string& strList, const std::string& strRow, int cColumns,
                   const std::function<std::function<bool()>(std::function<void()>)>& fnQueue, const std::function<void()>& fnRefresh)
        {
            values[strList] = TypeExposer<TRef<ContainerList>>::Create(plist);
            pnumberSort = MakeNumber(values, strRow + " sort", (float)sort.column);
            values[strRow + " highest first"] = Expose<bool>(pbHighestFirst);
            const std::string strAction = strRow == "Team" ? "sort.team." : "sort.player.";
            for (int i = 0; i < cColumns; ++i) {
                actions[strAction + std::to_string(i)] = fnQueue([this, i, fnRefresh]() {
                    sort.Click(i);
                    fnRefresh();
                });
            }
        }

        void ShowSort()
        {
            SetNumber(pnumberSort, (float)sort.column);
            SetIfChanged<bool>(pbHighestFirst, sort.bHighestFirst);
        }
    };
    Table                       m_teams;
    Table                       m_players;

    std::function<bool()> Queue(std::function<void()> fnCall)
    {
        return [this, fnCall]() {
            m_calls.push_back(fnCall);
            return true;
        };
    }

    static ScriptValues MakeRow(const std::vector<std::string>& cells, const Color& color)
    {
        ScriptValues values;
        for (size_t i = 0; i < cells.size(); ++i)
            values["Cell " + std::to_string(i)] = StringExposer::CreateStatic(ZString(cells[i].c_str()));
        values["Red"] = TypeExposer<float>::Create(color.R());
        values["Green"] = TypeExposer<float>::Create(color.G());
        values["Blue"] = TypeExposer<float>::Create(color.B());
        return values;
    }

    void RefreshTeams()
    {
        std::vector<ResultsRow> rows;
        for (SideID id = 0; id < trekClient.GetNumEndgameSides(); ++id) {
            const SideEndgameInfo& side = *trekClient.GetSideEndgameInfo(id);
            ResultsRow row;
            row.strName = side.sideName;
            row.numbers = { 0, 0, (double)side.cBaseKills, (double)side.cBaseCaptures, (double)side.cFlags, (double)side.cArtifacts,
                (double)side.cKills, (double)side.cDeaths };
            rows.push_back(row);
        }

        m_teams.plist->RemoveAll();
        int place = 0;
        for (int i : SortResults(rows, m_teams.sort, (int)ResultsTeamColumn::Name)) {
            std::vector<std::string> cells = { std::to_string(++place), std::string((PCC)ZString(CensorBadWords(rows[i].strName.c_str()))) };
            for (size_t column = cells.size(); column < rows[i].numbers.size(); ++column)
                cells.push_back(std::to_string((int)rows[i].numbers[column]));
            ScriptValues values = MakeRow(cells, trekClient.GetSideEndgameInfo((SideID)i)->color);
            values["Mine"] = Plain(m_bMatchResults && i == trekClient.GetSideID());
            values["Leader"] = Plain(false);
            values["Pink"] = Plain(false);
            m_teams.plist->InsertAtEnd(new UiObjectContainer(values));
        }
        m_teams.ShowSort();
    }

    void RefreshPlayers()
    {
        const bool bEjects = trekClient.GetGameoverEjectPods();
        std::vector<ResultsRow> rows;
        for (int i = 0; i < trekClient.GetNumEndgamePlayers(); ++i) {
            PlayerEndgameInfo& player = *trekClient.GetEndgamePlayerInfo(i);
            const GameOverScoreObject& scoring = player.scoring;
            ResultsRow row;
            row.strName = player.characterName;
            row.numbers = { 0, 0, (double)scoring.GetRank(), (double)scoring.GetRecentBaseKills(), (double)scoring.GetRecentBaseCaptures(),
                scoring.GetRecentScore(), (double)scoring.GetRecentAssists(), (double)scoring.GetRecentKills(),
                (double)(bEjects ? scoring.GetRecentEjections() : scoring.GetRecentDeaths()), scoring.GetRecentTimePlayed() };
            row.second = trekClient.GetEndgameSideCiv(player.sideId);
            rows.push_back(row);
        }

        const PlayerInfo* pme = trekClient.MyPlayerInfo();
        bool bHasPink = false;
        int place = 0;
        m_players.plist->RemoveAll();
        for (int i : SortResults(rows, m_players.sort, (int)ResultsPlayerColumn::Name, (int)ResultsPlayerColumn::Rank)) {
            PlayerEndgameInfo& player = *trekClient.GetEndgamePlayerInfo(i);

            // the rank that somebody who is still here has now, as on the classic screen
            RankID rank = player.stats.GetRank();
            if (PlayerInfo* pinfo = trekClient.FindPlayer(player.characterName))
                rank = pinfo->GetPersistScore(NA).GetRank();
            const ZString strRank = trekClient.LookupRankName(rank, trekClient.GetEndgameSideCiv(player.sideId));

            std::vector<std::string> cells = { std::to_string(++place), player.characterName, std::string((PCC)strRank) };
            for (size_t column = cells.size(); column < (size_t)ResultsPlayerColumn::Time; ++column)
                cells.push_back(std::to_string((int)rows[i].numbers[column]));
            cells.push_back(GetResultsPlayTime((int)rows[i].numbers[(size_t)ResultsPlayerColumn::Time]));

            const bool bPink = !player.scoring.GetGameCounted() || !trekClient.GetScoresCounted();
            bHasPink = bHasPink || bPink;
            ScriptValues values = MakeRow(cells, trekClient.GetEndgameSideColor(player.sideId));
            values["Mine"] = Plain(pme && _stricmp(pme->CharacterName(), player.characterName) == 0);
            values["Leader"] = Plain(player.scoring.GetCommander());
            values["Pink"] = Plain(bPink);
            m_players.plist->InsertAtEnd(new UiObjectContainer(values));
        }
        m_players.ShowSort();
        SetIfChanged<bool>(m_pbShowsEjects, bEjects);
        SetIfChanged<bool>(m_pbHasPink, bHasPink);
    }

    void Send()
    {
        const std::string str = m_pinput->m_line.Take();
        if (!str.empty())
            SendChat(ZString(str.c_str()));
        m_pchatPanel->ShowNewest();
    }

    void ReadChat()
    {
        // back to the newest line after a while, as at base
        if (m_bChatScrolled && Time::Now() - m_timeChatScrolled > 10.0f) {
            m_bChatScrolled = false;
            m_pchatPanel->ShowNewest();
        }
        m_chatReader.ReadChat(m_chat, ChatPanelReader::c_cMaxLines, m_bChatScrolled);
        m_pchatPanel->SetInfo(m_chat);
        SetText(m_ptextTyped, m_pinput->m_line.str);
    }

    void ShowWaitingRoom(WayOut wayOut, int secondsLeft) override
    {
        m_wayOut = wayOut;
        m_secondsToWaitingRoom = secondsLeft;
    }

    void ShowCountdown(int secondsLeft) override
    {
        m_secondsToNextGame = secondsLeft;
    }

    void ShowSave()
    {
        if (!m_ptextMatchStatus || m_activeResult != Saver().result)
            return;
        SetText(m_ptextMatchStatus, m_openFailed ? "Could not open match" : Saver().status);
        if (m_ptextOpenLabel) {
            m_matchLeaf = Saver().Leaf();
            SetText(m_ptextOpenLabel, MatchOpenLabel(!m_matchLeaf.empty()));
        }
    }

    void OpenMatch(UiEngine& engine, bool list = false)
    {
        if ((!list && (m_matchLeaf.empty() || m_matchLeaf != Saver().Leaf())) ||
            !GetWindow()->GetPopupContainer()->IsEmpty())
            return;
        TRef<MatchPopup> popup = new MatchPopup();
        m_openFailed = !popup->Show(engine, list ? "" : m_matchLeaf);
        if (m_openFailed) {
            SetText(m_ptextMatchStatus, "Could not open match");
            return;
        }
        m_pmatchPopup = popup;
        GetWindow()->GetPopupContainer()->OpenPopup(popup, false);
    }

    void ShowNext()
    {
        std::string strLabel, strValue;
        if (m_wayOut == WayOut::OnTheWay)
            strLabel = "Going to the next waiting room...";
        else if (m_wayOut == WayOut::WaitingRoom) {
            strLabel = "Next waiting room in";
            strValue = m_bMatchResults ? GetResultsCountdown(m_secondsToWaitingRoom) : std::to_string(m_secondsToWaitingRoom) + " s";
        }
        else if (m_secondsToNextGame >= 0) {
            strLabel = "Next game in";
            strValue = GetResultsCountdown(m_secondsToNextGame);
        }
        SetText(m_ptextNextLabel, strLabel);
        SetText(m_ptextNextValue, strValue);
        SetNumber(m_pnumberWayOut, (float)(int)m_wayOut);
    }

    NewResultsScreen() :
        m_pinput(new TypingInput(Queue([this]() { Send(); })))
    {
        m_teams.sort = ResultsSort((int)ResultsTeamColumn::Kills, true);
        m_players.sort = ResultsSort((int)ResultsPlayerColumn::Points, true);
        m_chatReader.ReadChat(m_chat);
        m_pchatPanel = new ChatPanel(m_chat);
    }

    bool Draw(UiEngine& uiEngine, bool bMatchResults)
    {
        m_bMatchResults = bMatchResults;
        const char* szScript = m_bMatchResults ? "menubase/results.lua" : "global/results.lua";
        const auto start = std::chrono::steady_clock::now();
        const auto fnQueue = [this](std::function<void()> fnCall) { return Queue(fnCall); };

        ScriptActions actions = {
            { "send", Queue([this]() { Send(); }) },
            { "save", Queue([this]() { OnButtonSave(); }) },
            { "back", Queue([this]() { OnButtonBack(); }) },
            { "room", Queue([this]() { OnButtonWaitingRoom(); }) },
        };
        ScriptValues values;
        m_ptextTitle = MakeText(values, "Title");
        m_ptextReason = MakeText(values, "Reason");
        m_ptextNextLabel = MakeText(values, "Next label");
        m_ptextNextValue = MakeText(values, "Next value");
        m_ptextTyped = MakeText(values, "Typed");
        m_pnumberWayOut = MakeNumber(values, "Way out");
        values["Squad game"] = Plain((bool)trekClient.MyMission()->GetMissionParams().bSquadGame);
        values["Shows ejects"] = Expose<bool>(m_pbShowsEjects);
        values["Has pink"] = Expose<bool>(m_pbHasPink);
        m_teams.AddTo(values, actions, "Teams", "Team", (int)ResultsTeamColumn::Deaths + 1, fnQueue, [this]() { RefreshTeams(); });
        m_players.AddTo(values, actions, "Players", "Player", (int)ResultsPlayerColumn::Time + 1, fnQueue, [this]() { RefreshPlayers(); });
        m_pchatPanel->AddTo(values);
        if (m_bMatchResults) {
            if (c_bMatchRecord) {
                const std::string caption = SavedMatches::enabled && !Saver().caption.empty() ?
                    Saver().caption : MatchCaption(CaptureMatch());
                values["Match caption"] = StringExposer::CreateStatic(ZString(caption.c_str()));
                if (SavedMatches::enabled) {
                    m_ptextMatchStatus = MakeText(values, "Match status");
                    SetText(m_ptextMatchStatus, Saver().status);
                    if (c_bOpenMatch) {
                        m_ptextOpenLabel = MakeText(values, "Open label");
                        actions["match.open"] = Queue([this, &uiEngine]() { OpenMatch(uiEngine); });
                        if (SavedMatches::listEnabled)
                            actions["matches.list"] = Queue([this, &uiEngine]() { OpenMatch(uiEngine, true); });
                    }
                }
            }
            for (int i = 0; i < 5; ++i) {
                values["Team index " + std::to_string(i)] = Plain(MatchColumn(true, i));
                values["Player index " + std::to_string(i)] = Plain(MatchColumn(false, i));
            }
        }
        OnGameoverStats();
        OnGameoverPlayers();

        m_pimage = uiEngine.LoadImageFromLua(UiScreenConfiguration::Create(szScript, actions, values));
        if (m_pimage)
            m_pimage->Update();
        const auto elapsed = std::chrono::steady_clock::now() - start;
        debugf("Results: %s took %d ms\n", szScript, (int)std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count());
        if (!m_pimage || m_pimage->GetBounds().GetRect().IsEmpty()) {
            debugf("Results: %s failed, see lua.log. The old one shows.\n", szScript);
            return false;
        }

        // only now, so that a failed script leaves nothing behind
        m_pinputOld = GetWindow()->GetFocus();
        GetWindow()->SetFocus();
        GetWindow()->SetFocus(m_pinput);
        GetWindow()->SetLobbyChatTarget(CHAT_EVERYONE);
        if (GetWindow()->ReturnsToWaitingRoom())
            debugf("Next waiting room: the results show for up to %d s\n", (int)c_secondsResults);
        StopBeingReady();
        UpdateWaitingRoom();
        ShowNext();
        ActivateResults();
        ShowSave();
        return true;
    }

public:
    // null if the script failed
    static TRef<Screen> Create(UiEngine& uiEngine)
    {
        if (c_bMatchResults) {
            TRef<NewResultsScreen> pscreen = new NewResultsScreen();
            if (pscreen->Draw(uiEngine, true))
                return (Screen*)pscreen;
        }
        TRef<NewResultsScreen> pscreen = new NewResultsScreen();
        return pscreen->Draw(uiEngine, false) ? (Screen*)pscreen : NULL;
    }

    ~NewResultsScreen()
    {
        if (m_pmatchPopup && !m_pmatchPopup->closed)
            GetWindow()->GetPopupContainer()->ClosePopup(m_pmatchPopup);
        if (m_pinputOld)
            GetWindow()->SetFocus(m_pinputOld);
        else if (GetWindow()->GetFocus() == m_pinput)
            GetWindow()->RemoveFocus(m_pinput);
    }

    Image* GetImage() override { return m_pimage; }

    void OnChatPage(bool bUp) override
    {
        m_pchatPanel->Page(bUp);
        m_bChatScrolled = true;
        m_timeChatScrolled = Time::Now();
    }

    void OnFrame() override
    {
        // The next screen takes this one away at once. It has to go before that one gets the keys, so nothing here may keep it.
        std::vector<std::function<void()>> calls;
        calls.swap(m_calls);
        for (const std::function<void()>& fnCall : calls) {
            if (m_pmatchPopup && !m_pmatchPopup->closed)
                break;
            fnCall();
            if (GetWindow()->screen() != ScreenIDGameOverScreen)
                return;
        }
        ResultsScreen::OnFrame();
        if (GetWindow()->screen() != ScreenIDGameOverScreen)
            return;
        if (m_pmatchPopup && m_pmatchPopup->closed)
            m_pmatchPopup = NULL;
        ShowSave();
        ShowNext();
        ReadChat();
    }

    void OnGameoverStats() override
    {
        SetText(m_ptextTitle, MatchHeadline(trekClient.GetWonLastGame(), trekClient.GetLostLastGame(),
            trekClient.GetLastWinner() == NA, m_bMatchResults));
        SetText(m_ptextReason, std::string((PCC)RemoveColorCodes(CensorBadWords(trekClient.GetGameoverMessage()))));
        RefreshTeams();
    }

    void OnGameoverPlayers() override
    {
        RefreshPlayers();
    }
};

//////////////////////////////////////////////////////////////////////////////
//
// Constructor
//
//////////////////////////////////////////////////////////////////////////////

TRef<Screen> CreateGameOverScreen(Modeler* pmodeler, UiEngine* puiEngine)
{
    // SetGameoverInfo already sent the first stats before opening results.
    if (SavedMatches::enabled)
        Saver();
    if (puiEngine) {
        if (TRef<Screen> pscreen = NewResultsScreen::Create(*puiEngine))
            return pscreen;
    }
    return new GameOverScreen(pmodeler);
}
