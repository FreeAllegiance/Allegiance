    virtual void OnMissionCountdown(MissionInfo* pMissionDef)
    {
        m_nLastCountdown = c_nCountdownMax;
        // The teams of the match had no room for us, so it starts without us
        if (m_screen == ScreenIDGameStarting && trekClient.GetSideID() == SIDE_TEAMLOBBY)
            screen(ScreenIDTeamScreen);
        if (pMissionDef->IsWaitingRoom())
            return; // it opens at once
        trekClient.PlaySoundEffect(countdownStartingSound);
    }

    void OnMissionStarted(MissionInfo* pMissionDef) override
    {
        if (pMissionDef == trekClient.MyMission() && UsesHangarStart(pMissionDef)
            && pMissionDef->GetStage() == STAGE_STARTED && trekClient.GetSideID() >= 0)
            NoteHangarStart(pMissionDef);
    }

    void CheckCountdownSound()
    {
        const bool bWaitingRoom = trekClient.MyMission() && trekClient.MyMission()->IsWaitingRoom();
        // the automatic start, or the last seconds after the ready check. Only one of them runs
        const int secondsRoom = bWaitingRoom ? std::max(trekClient.MyMission()->GetAutoStartSeconds(), trekClient.MyMission()->GetMatchCount()) : 0;
        if (bWaitingRoom && secondsRoom == 0)
            m_nLastCountdown = c_nCountdownMax; // the next one begins with its first number
        // the match after a waiting room starts at once, and everyone has just heard the numbers
        if (trekClient.MyMission() && trekClient.MyMission()->GetStage() == STAGE_STARTING && trekClient.HasLeftWaitingRoom() && c_bMatchCountdown)
            return;
        if (bWaitingRoom ? secondsRoom > 0
            : trekClient.MyMission()
            && (trekClient.MyMission()->GetStage() == STAGE_STARTING
                || (trekClient.MyMission()->GetStage() == STAGE_STARTED
                    && trekClient.MyMission()->GetMissionParams().IsCountdownGame())))
        {
            // note: have the timer lag by 1 second to give users the familiar countdown feel
            int nTimeLeft;

            if (bWaitingRoom)
                nTimeLeft = secondsRoom;
            else if (trekClient.MyMission()->GetStage() == STAGE_STARTING)
                nTimeLeft = std::max(0, int(trekClient.MyMission()->GetMissionParams().timeStart - Time::Now()) + 1);
            else
                nTimeLeft = std::max(0, int(
                    trekClient.MyMission()->GetMissionParams().GetCountDownTime()
                        - (Time::Now() - trekClient.MyMission()->GetMissionParams().timeStart) + 1));

            if (nTimeLeft != m_nLastCountdown)
            {
                m_nLastCountdown = nTimeLeft;

                switch (m_nLastCountdown)
                {
                case 10 * 60:
                    trekClient.PlaySoundEffect(countdown10minSound);
                    break;

                case 5 * 60:
                    trekClient.PlaySoundEffect(countdown5minSound);
                    break;

                case 1 * 60:
                    trekClient.PlaySoundEffect(countdown1minSound);
                    break;

                case 30:
                    trekClient.PlaySoundEffect(countdown30Sound);
                    break;

                case 10:
                    trekClient.PlaySoundEffect(countdown10Sound);
                    break;

                case 9:
                    trekClient.PlaySoundEffect(countdown9Sound);
                    break;

                case 8:
                    trekClient.PlaySoundEffect(countdown8Sound);
                    break;

                case 7:
                    trekClient.PlaySoundEffect(countdown7Sound);
                    break;

                case 6:
                    trekClient.PlaySoundEffect(countdown6Sound);
                    break;

                case 5:
                    trekClient.PlaySoundEffect(countdown5Sound);
                    break;

                case 4:
                    trekClient.PlaySoundEffect(countdown4Sound);
                    break;

                case 3:
                    trekClient.PlaySoundEffect(countdown3Sound);
                    break;

                case 2:
                    trekClient.PlaySoundEffect(countdown2Sound);
                    break;

                case 1:
                    trekClient.PlaySoundEffect(countdown1Sound);
                    break;
                }
            }
        }
    }
