    bool IsBriefingOpen()
    {
        return m_pbriefing != NULL;
    }

    bool IsStartCovered()
    {
        return m_pimageLaunchCover != NULL;
    }

    bool IsSkipButtonHeld()
    {
        if (m_buttonSkippedWith < 0)
            return false;
        // it may have been let go outside our window, where we don't hear of it
        if (Time::Now() - m_timeSkippedWithButton < 1.0f)
            return true;
        for (int vk : { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2 })
        {
            if (GetAsyncKeyState(vk) & 0x8000)
                return true;
        }
        return false;
    }

    void OnSkipButtonUp(int button)
    {
        if (button == m_buttonSkippedWith)
            m_buttonSkippedWith = -1;
    }

    Time    m_timeHangarShown;
    bool    m_bHangarJustShown = false;

    void OnHangarShown()
    {
        m_timeHangarShown = Time::Now();
        m_bHangarJustShown = true;
    }

    // Launch lies near where "skip" was, and near where a pilot who fires while docking has the pointer
    bool IsHangarJustShown()
    {
        return m_bHangarJustShown;
    }

    void UpdateHangarShown()
    {
        if (!m_bHangarJustShown)
            return;
        if (GetAsyncKeyState(VK_LBUTTON) & 0x8000)
            m_timeHangarShown = Time::Now(); // a click counts when the button goes up, so this one is still from before
        else if (TakesLaunchClick(Time::Now() - m_timeHangarShown))
            m_bHangarJustShown = false;
    }

    // "Loading out ship...." would take every key and click until the server answers. "Match starting" waits for that anyway.
    void DropLockdownMessage()
    {
        if (m_pmessageBoxLockdown)
        {
            GetPopupContainer()->ClosePopup(m_pmessageBoxLockdown);
            m_pmessageBoxLockdown = NULL;
            RestoreCursor();
        }
    }

    // "Match starting" stays up until the hangar is ready
    void WaitForHangar()
    {
        m_bWaitsForHangar = true;
        // in case the hangar never gets ready. If the ship is still being loaded out, that comes first
        const bool bLoading = trekClient.IsLockedDown();
        m_timeCoverEnds = Time::Now() + (bLoading ? 15.0f : 3.0f);
        if (bLoading)
            debugf("Match starting: the ship is still being loaded out\n");
    }

    // Our own team's, in the match after a waiting room. Whoever left such a match early can be in another waiting room by now
    bool CanShowBriefing()
    {
        MissionInfo* pmission = trekClient.MyMission();
        if (!pmission || !trekClient.GetCore() || pmission->IsWaitingRoom())
            return false;
        if (UsesHangarStart(pmission) ? pmission->GetStage() != STAGE_STARTED : c_bBriefingFirst || !trekClient.HasLeftWaitingRoom())
            return false;
        return m_screen == ScreenIDCombat && !Training::IsTraining() && trekClient.IsInGame()
            && trekClient.GetSideID() >= 0 && !trekClient.GetBriefingText().IsEmpty() && trekClient.GetShip() && trekClient.GetShip()->GetStation();
    }

    // The hangar's button. The page covers the hangar as "Match starting" does, and goes away the same way.
    bool ShowBriefing()
    {
        if (!CanShowBriefing() || m_pimageLaunchCover)
            return false;
        m_pscreenLaunchCover = CreateGameStartingScreen(m_pUseOldBaseUi->GetValue() ? NULL : (UiEngine*)m_pUiEngine);
        m_pMatrixTransformCover = new MatrixTransform2(Matrix2::GetIdentity());
        Image* pimage = m_pscreenLaunchCover->GetImage();
        Pane* ppane = m_pscreenLaunchCover->GetPane();
        m_pimageLaunchCover = new GroupImage(new BriefingClickImage(this), new TransformImage(
            new GroupImage(ppane ? CreatePaneImage(GetEngine(), false, ppane) : Image::GetEmpty(), pimage ? pimage : Image::GetEmpty()),
            m_pMatrixTransformCover
        ));
        m_pwrapImageTop->RemoveCapture();
        m_pwrapImageTop->SetImage(m_pimageLaunchCover);
        UpdateBackdropCentering();
        OpenBriefing(true);
        return true;
    }

    void OpenBriefing(bool bInHangar = false)
    {
        if (!bInHangar && UsesHangarStart(trekClient.MyMission()))
        {
            DropLockdownMessage();
            WaitForHangar();
            return;
        }
        m_bBriefingInHangar = bInHangar;
        m_pbriefing = CreateMissionBriefing();
        m_pscreenLaunchCover->ShowBriefing(m_pbriefing, bInHangar);
        m_timeBriefingOpened = Time::Now();

        DropLockdownMessage();
        for (int vk = 0; vk < 256; vk++)
            m_keysHeld[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
        if (bInHangar)
            debugf("Briefing: opened in the hangar\n");
        else
            debugf("Briefing: opened over \"Match starting\", for up to %d s\n", (int)c_secondsBriefing);
    }

    void CloseBriefing(const char* szWhy, bool bHangar)
    {
        debugf("Briefing: %s after %.1f s\n", szWhy, Time::Now() - m_timeBriefingOpened);
        if (!m_bBriefingInHangar)
            m_pscreenLaunchCover->ShowBriefing(NULL); // the page of the hangar goes away without another one behind it
        m_pbriefing = NULL;
        m_bWaitsForHangar = false;
        m_timeCoverEnds = Time::Now() + 3.0f;
        if (bHangar)
            WaitForHangar();
    }

    float GetSecondsBriefingKept()
    {
        return m_bBriefingInHangar ? c_secondsBriefingKeptInHangar : c_secondsBriefingKept;
    }

    void SkipBriefing(const char* szWith)
    {
        if (IsBriefingOpen() && Time::Now() - m_timeBriefingOpened >= GetSecondsBriefingKept())
            CloseBriefing((m_bBriefingInHangar ? "closed with " : "skipped with ") + ZString(szWith), true);
    }

    void SkipBriefingWithButton(int button)
    {
        if (!IsBriefingOpen())
            return;
        SkipBriefing("a click");
        if (!IsBriefingOpen())
        {
            m_buttonSkippedWith = button;
            m_timeSkippedWithButton = Time::Now();
        }
    }

    // Returns true if the key was for the briefing. While that is open it gets every key that goes down, such as Esc, except the
    // screenshot key and those for a message over it. The window itself has already taken Alt+F4 and Alt+Enter.
    bool OnBriefingKey(const KeyState& ks)
    {
        if (!ks.bDown)
        {
            // the game has to know that a key it was using was let go
            if (ks.vk == m_vkSkippedWith)
                m_vkSkippedWith = 0;
            return false;
        }
        if (!IsBriefingOpen())
        {
            if (m_vkSkippedWith != 0 && ks.vk == m_vkSkippedWith)
                return true;
            // Until the ship is loaded out, the hangar behind "Match starting" gets no keys, as nobody can see it yet.
            // "Loading out ship...." would have kept them away.
            return m_bWaitsForHangar && GetPopupContainer()->IsEmpty() && ks.vk != VK_SNAPSHOT
                && m_ptrekInput->TranslateKeyMessage(ks) != TK_ScrnShot;
        }
        if (ks.vk < 0 || ks.vk >= 256)
            return true;
        if (!GetPopupContainer()->IsEmpty() || ks.vk == VK_SNAPSHOT || m_ptrekInput->TranslateKeyMessage(ks) == TK_ScrnShot)
            return false;
        if (Time::Now() - m_timeBriefingOpened < GetSecondsBriefingKept())
            m_keysHeld[ks.vk] = true;

        switch (ks.vk)
        {
            // alone these do nothing, and they begin Alt+Tab, a screenshot and the like
            case VK_SHIFT:
            case VK_CONTROL:
            case VK_MENU:
            case VK_LWIN:
            case VK_RWIN:
                return true;
        }
        if (!ks.bAlt && !m_keysHeld[ks.vk])
        {
            SkipBriefing("key " + ZString(ks.vk));
            if (!IsBriefingOpen())
                m_vkSkippedWith = ks.vk;
        }
        return true;
    }

    void UpdateBriefing()
    {
        IshipIGC* pship = trekClient.GetShip();
        if (IsBriefingOpen())
        {
            for (int vk = 0; vk < 256; vk++)
            {
                if (m_keysHeld[vk] && !(GetAsyncKeyState(vk) & 0x8000))
                    m_keysHeld[vk] = false;
            }

            const float secondsLeft = (m_bBriefingInHangar ? c_secondsBriefingClassic : c_secondsBriefing) - (Time::Now() - m_timeBriefingOpened);
            if (!pship || !pship->GetStation())
                CloseBriefing("closed, as we aren't in base any more,", false);
            else if (m_bBriefingInHangar && !m_pscreenLaunchCover->GetPane())
                return; // until the player closes it
            else if (secondsLeft <= 0.0f)
                CloseBriefing("read to the end", true);
            else
                SetMissionBriefingCountdown(m_pbriefing, (int)ceilf(secondsLeft));
        }
    }

    void DropLaunchCover()
    {
        if (IsBriefingOpen())
            CloseBriefing("closed, as another screen opened,", false);
        m_bWaitsForHangar = m_bBriefingInHangar = false;
        m_buttonSkippedWith = -1;
        m_pimageLaunchCover = NULL;
        m_pscreenLaunchCover = NULL;
        m_pMatrixTransformCover = NULL;
    }

    void UpdateLaunchCover()
    {
        if (!m_pimageLaunchCover)
            return;

        // any other screen has already taken its place
        if (m_screen == ScreenIDCombat)
        {
            IshipIGC* pship = trekClient.GetShip();
            UpdateBriefing();
            const bool bFlying = pship && pship->GetStation() == NULL && pship->GetCluster() != NULL;
            const bool bHangarReady = pship && pship->GetStation() && pship->GetBaseHullType() && !trekClient.IsLockedDown()
                && !IsSkipButtonHeld();
            if (!StartCoverLifts(IsBriefingOpen(), bFlying, bHangarReady, Time::Now() >= m_timeCoverEnds))
                return;
            debugf("%s: gone, %s\n", m_bBriefingInHangar ? "Briefing" : "Match starting", bFlying ? "as we are flying" : bHangarReady ? "as the hangar is ready" : "as its time is up");

            m_pwrapImageTop->SetImage(m_pgroupImageGame);
            DropLaunchCover();
            OnHangarShown();

            // the briefing kept this message away
            if (trekClient.IsLockedDown() && !m_pmessageBoxLockdown)
                StartLockDown(trekClient.GetLockDownReason());
            return;
        }
        DropLaunchCover();
    }
