    TRef<ViewPictures> m_pviewPictures;
    PictureHold m_pictureHold;
    bool m_bWaitPictureButtons = false;
    OrderPick m_orderPick;

    SectorSize m_sectorSize;
    bool m_bSectorLarge = false;    // the size in m_lookLayout until UpdateSecondView

    bool SectorShown()
    {
        return c_bSmallSize && m_bMapInWindow && HasShipViews() && GetShipViewNow() == shipViewSwapped
            && m_lookControls.IsSharing() && m_lookControls.PictureClicks() && trekClient.GetCluster() && trekClient.flyingF()
            && GetMapCluster() && m_idSectorInWindow == GetMapCluster()->GetObjectID()
            && !m_lookLayout.second.IsEmpty() && m_psecondView && m_psecondView->IsShown();
    }

    SectorTap m_firstTap;
    unsigned m_tapId = 0;
    float m_tapWidth = 0, m_tapHeight = 0;

    void CancelSectorTap()
    {
        m_firstTap = {};
        ++m_tapId;
    }

    bool CanSizeSector(bool allowPull)
    {
        if (!SectorShown() || m_sectorSize.large != m_bSectorLarge || !m_bActive || !GetFocus()
            || GetUI() || !GetPopupContainer()->IsEmpty() || IsGameSetupOpen() || IsTypingChat() || m_bFreeLook
            || m_pictureHold.showing || m_bWaitPictureButtons || GetMouseOwner() != MouseOwner::Map
            || m_pjoystickImage->GetButtonsEnabled() || m_bTurningCommand || (!allowPull && IsPullReady())
            || !m_pconsoleImage || m_pconsoleImage->DrawSelectionBox())
            return false;
        return true;
    }

    void RequestSectorSize(SizeRequest request)
    {
        CancelSectorTap();
        if (CanSizeSector(false))
            SizeSector(m_sectorSize, true, request);
    }

    bool CanTapSector()
    {
        const Rect& rect = GetRenderRectValue()->GetValue();
        return c_bSectorTaps && !m_bSectorLarge && m_waitSectorButton < 0 && HasCommandView()
            && rect.XSize() == m_tapWidth && rect.YSize() == m_tapHeight && CanSizeSector(true)
            && m_psecondView->SectorCamera(GetMapCluster());
    }

    void OnSectorTap(SectorTap tap)
    {
        if (tap.part == SectorPart::Other || !CanTapSector() || IsPullReady()
            || tap.sector != GetMapCluster()->GetObjectID()) {
            CancelSectorTap();
            return;
        }
        if (SectorTwice(m_firstTap, tap, !m_sectorSize.large))
            RequestSectorSize(SizeRequest::Open);
    }

    bool OnSectorEscape(const KeyState& ks)
    {
        if (!c_bSmallSize || ks.vk != VK_ESCAPE)
            return false;
        if (ks.bDown)
            return SizeSector(m_sectorSize, SectorShown(), GetPopupContainer()->IsEmpty() ? SizeRequest::Escape : SizeRequest::Menu);
        const bool eaten = m_sectorSize.ateEscape;
        m_sectorSize.ateEscape = false;
        return eaten;
    }

    bool PanelTakesMouse()
    {
        if (KeepFlightPanels())
            return (GetOverlayFlags() & OtherPanes()) != 0 || PanelsTakeMouse(OpenPanels(), m_freshPanels);
        return (GetOverlayFlags() & (c_omBanishablePanes & ~ofInvestment)) != 0
            || (m_freshPanels & c_panelInvest) != 0;
    }

    MouseOwner GetMouseOwner()
    {
        if (m_pictureHold.showing || m_bWaitPictureButtons)
            return MouseOwner::Window;
        MouseFacts facts;
        facts.bActive = m_bActive;
        facts.bMenu = !GetPopupContainer()->IsEmpty();
        facts.bGameSetup = IsGameSetupOpen();
        facts.bFlying = trekClient.flyingF();
        facts.bFlightView = m_viewmode == vmCombat || m_viewmode == vmOverride;
        facts.bPanel = PanelTakesMouse();
        facts.bMapView = CommandCamera(m_cm) && HasCommandView();
        return ::GetMouseOwner(m_lookControls, facts);
    }

    void UpdateMouseEnabled() {
        // OnActivateApp comes here even if there is no frame while we are away.
        if (c_bSectorTaps && m_bMapInWindow && (!m_bActive || !GetFocus() || GetMouseOwner() != MouseOwner::Map))
            CancelSectorTap();
        if (!m_bActive)
            m_sectorSize.ateEscape = false;
        if (!m_bActive && m_sectorButton >= 0)
            StopPull();
        if (!m_bActive && m_pictureHold.showing)
            UpdatePictureHold(false, false);
        m_lookControls.SetMouseIsStick(m_bEnableVirtualJoystick);
        if (m_viewHold.borrowed && !m_lookControls.HasBorrowedPointer())
            KeepViewChoice();    // the mouse key changed the cockpit setting
        bool bEnable = GetMouseOwner() == MouseOwner::Ship;
        if (bEnable && m_lookControls.PictureClicks() && !m_pjoystickImage->GetButtonsEnabled()
            && ((m_pconsoleImage && m_pconsoleImage->DrawSelectionBox()) || IsPullReady()))
            bEnable = false;    // let the console finish the drag

        if (c_bSmallMove && (m_sectorButton >= 0 || m_waitSectorButton >= 0))
            bEnable = false;

        //enabling mouse means that we listen to the mouse manually and ignore window events
        m_pmouse->SetEnabled((bEnable || m_pengine->IsFullscreen()));
        // during free look the mouse doesn't steer, and the steering is centered
        m_pjoystickImage->SetEnabled(bEnable && !m_bFreeLook, bEnable);
        SetMoveOnHide(!bEnable);
        // The pointer hides when it rests, so that it isn't in the way of flying. Not over a menu, and with the newer pointers not over any
        // other screen that is there to click on.
        SetHideCursorTimer(!m_pictureHold.showing && m_screen == ScreenIDCombat && GetPopupContainer()->IsEmpty() && !IsGameSetupOpen()
            && (!WantsModernPointers() || (m_viewmode == vmCombat && !m_lookControls.IsLooking()) || m_viewmode == vmOverride));
        ShowCursor(!bEnable && !(m_bFreeLook && m_bLookMoved));
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Your ship while you look at a sector: who has the mouse and the keys (lookcontrols.h), and which of the four ways the player chose to
    // see the ship meanwhile (shipviews.h). F3 is a look at your own sector. Without the two debug settings it is as it always was.
    //
    //////////////////////////////////////////////////////////////////////////////

    // Whether there can be a look with the four views. By the setting and not by ShowsOtherSectors, so that Controls and the menu have what
    // belongs to them before the player is in a game
    bool CanHaveShipViews() const
    {
        return OfferViews(IsModernHUD(), m_bLookInOwnSector, m_bShipViews, m_pOtherSectors->GetValue());
    }

    // Our ship flies, and the server shows us another sector beside its own
    bool IsLookingAway() const
    {
        return trekClient.GetLookCluster() && trekClient.GetCluster() && trekClient.GetLookCluster() != trekClient.GetCluster() && trekClient.flyingF();
    }

    // Whether the look that is on now has them
    bool HasShipViews() const
    {
        // Without that rule F3 is as it always was: the map has the mouse and the turn keys
        return IsFeatureOn(Feature::FlyFromSmallWindow) && OfferViews(IsModernHUD(), m_bLookInOwnSector, m_bShipViews, IsLookingAway());
    }

    bool HasLooks() const override
    {
        return m_lookSharing != lookAsToday || CanHaveShipViews();
    }

    bool IsMapInWindow() const override
    {
        return m_bMapInWindow;
    }

    // F3 shows the sector that we asked for, large or in the window
    bool IsLooking() const override
    {
        return m_bMapInWindow ? IsLookingAway() : IsLookOnScreen();
    }

    // The sector on the map, large or in the window. Our ship's own picture always has GetCluster
    IclusterIGC* GetMapCluster() const
    {
        return m_bMapInWindow && IsLookingAway() ? trekClient.GetLookCluster() : GetSceneCluster();
    }

    ViewHold m_viewHold;

    bool ViewHoldDown()
    {
        // Away from the game, wait for a release we can see.
        return c_bViewHold && (!m_bActive || (GetKeyState(VK_LMENU) & 0x8000) != 0);
    }

    void KeepViewChoice()
    {
        StepViewHold(m_viewHold, true, false, ViewHoldDown(), true, false);
        m_lookControls.BorrowPointer(false);
    }

    bool PictureButtonDown()
    {
        for (int key : { VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2 })
            if ((GetKeyState(key) | GetAsyncKeyState(key)) & 0x8000)
                return true;
        // In full screen the engine gets the buttons. Only ask for ones the mouse sent.
        if (m_pmouse->IsEnabled() && m_pviewPictures && (m_pictureHold.showing || m_bWaitPictureButtons)) {
            const unsigned held = m_pviewPictures->HeldButtons();
            for (int i = 0; i < 8; ++i)
                if ((held & (1u << i)) && m_pmouse->IsDown(i)->GetValue())
                    return true;
        }
        // Turning off the joystick clears its buttons. Leave a shot with it until release.
        if (m_pjoystickImage->GetButtonsEnabled())
            for (int i = 0; i < m_pjoystickImage->GetButtonCount(); ++i)
                if (m_pjoystickImage->IsDown(i)->GetValue())
                    return true;
        return false;
    }

    int PictureAtMouse(int width, int height)
    {
        const Point point = GetMousePosition();
        return PointedView((int)point.X(), height - 1 - (int)point.Y(), width, height);
    }

    bool CanChoosePicture()
    {
        return m_bActive && GetFocus() && m_screen == ScreenIDCombat && !GetUI() && trekClient.flyingF()
            && HasCommandView() && HasShipViews() && m_lookControls.IsSharing() && trekClient.GetCluster() && GetMapCluster()
            && GetPopupContainer()->IsEmpty() && !IsGameSetupOpen() && !PanelTakesMouse() && !m_bFreeLook
            && !ViewHoldDown() && !m_viewHold.borrowed && !m_lookControls.HasBorrowedPointer()
            && !m_bTurningCommand && !IsPullReady() && m_pconsoleImage && !IsTypingChat() && !m_pconsoleImage->DrawSelectionBox();
    }

    void UpdatePictureHold(bool allowed, bool refresh = true)
    {
        if (!c_bViewPictures)
            return;
        const bool down = !m_bActive || (GetKeyState(VK_APPS) & 0x8000) != 0;
        const bool showing = m_pictureHold.showing;
        const bool waiting = m_bWaitPictureButtons;
        if (!down && !showing && !waiting && !m_pictureHold.waitUp)
            return;

        const bool buttons = PictureButtonDown();
        allowed = allowed && CanChoosePicture() && (showing || !buttons);
        const Rect& rect = GetRenderRectValue()->GetValue();
        const int pointed = showing && allowed && !down ? PictureAtMouse((int)rect.XSize(), (int)rect.YSize()) : -1;
        const int picked = ChoosePicture(m_pictureHold, allowed, down, pointed);
        if (!m_pictureHold.showing && showing && m_pviewPictures)
            m_pviewPictures->Hide();
        m_bWaitPictureButtons = !m_pictureHold.showing && (showing || waiting) && buttons;
        m_lookControls.SetChoosingView(m_pictureHold.showing);
        if (picked >= 0 && picked != GetShipViewNow())
            SetShipView(picked);
        if (refresh && (showing != m_pictureHold.showing || waiting != m_bWaitPictureButtons))
            UpdateMouseEnabled();
    }

    void UpdateLook()
    {
        const bool down = ViewHoldDown();
        // The other keys work while left Alt has the pointer out, and until it is let go after a choice
        m_ptrekInput->SetHoldAlt(m_viewHold.borrowed || (m_viewHold.waitUp && m_lookControls.PictureClicks()));
        const bool bCan = trekClient.GetCluster() && !GetUI() && trekClient.flyingF();
        if (m_bMapInWindow && bCan && !HasShipViews())
            EndLook();      // the ship came to the sector in the window
        else if (m_bMapInWindow && (!bCan || m_viewmode != vmCombat)) {
            if (trekClient.GetShip()->GetStation())
                EndMapInWindow();   // the live hangar goes on with the look (TakeLookIntoBase)
            else
                EndLook();
        }
        if (!bCan || !HasCommandView()) {
            const HoldStep step = StepViewHold(m_viewHold, false, false, down, false, false);
            m_lookControls.Stop();
            m_orderPick.Take(false, false);
            UpdatePictureHold(false);
            if (step == HoldStep::Restore)
                OnLookHanded(false);
            return;
        }
        // not under an open menu, because a new view mode closes that
        if (HasShipViews() && IsShipLarge(m_shipView) != m_bMapInWindow && GetPopupContainer()->IsEmpty())
            SwapLook();

        const LookSharing sharing = m_lookSharing == lookAsToday && HasShipViews() ? m_lookSharingAway : m_lookSharing;
        const bool bHalves = HasShipViews() && GetShipViewNow() == shipViewSideBySide;
        const bool bClicks = c_bViewClick && HasShipViews() && HasSecondPicture(GetShipViewNow());
        const bool bChanged = m_lookControls.PictureClicks() != bClicks;
        if (bChanged || !m_lookControls.IsLooking() || m_lookControls.IsShipLarge() != m_bMapInWindow || m_lookControls.IsHalves() != bHalves
            || m_lookControls.GetSharing() != sharing) {
            StepViewHold(m_viewHold, false, false, down, false, false);
            m_lookControls.Start(sharing, m_bMapInWindow, m_bEnableVirtualJoystick, bHalves);
            m_lookControls.EnablePictureClicks(bClicks);
            if (bHalves) {
                // while the autopilot flies, the mouse stays with the map: moving it would switch the autopilot off
                if (trekClient.autoPilot() && m_lookControls.DoesMouseSteer())
                    m_lookControls.HandOver();
            }
            if (bHalves || bClicks || bChanged)
                OnLookHanded(false);
        }
        // An open menu can still hold back the change of the pictures
        const int idOrdered = m_orderPick.Take(true, !HasShipViews() || IsShipLarge(m_shipView) == m_bMapInWindow);
        if (idOrdered >= 0)
            PickForOrder(trekClient.GetCore()->GetShip(ShipID(idOrdered)));
        const bool bKeyboard = m_pconsoleImage != NULL && !m_pconsoleImage->IsComposing() && GetPopupContainer()->IsEmpty();
        UpdatePictureHold(true);
        if (m_lookControls.SetKey(m_ptrekInput->IsTrekKeyDown(TK_LookHandOver, bKeyboard))) {
            OnLookHanded();
            return;
        }

        if (c_bViewHold && (down || m_viewHold.borrowed || m_viewHold.waitUp)) {
            const bool allowed = bClicks && m_lookControls.IsSharing() && m_bActive && GetFocus() && bKeyboard
                && !m_bFreeLook && GetMouseOwner() != MouseOwner::Window;
            const bool steering = m_pjoystickImage->GetJoystickEnabled() && m_pjoystickImage->GetButtonsEnabled();
            bool busy = m_bTurningCommand || IsPullReady() || (GetKeyState(VK_LBUTTON) & 0x8000)
                || (GetKeyState(VK_RBUTTON) & 0x8000);
            // Disabling the stick clears its buttons. Leave a shot with it until release.
            for (int button = 0; allowed && steering && !busy && button < m_pjoystickImage->GetButtonCount(); ++button)
                busy = m_pjoystickImage->IsDown(button)->GetValue();
            const HoldStep step = StepViewHold(m_viewHold, allowed, steering, down, false, busy);
            if (step == HoldStep::Borrow || step == HoldStep::Restore) {
                m_lookControls.BorrowPointer(step == HoldStep::Borrow);
                OnLookHanded(false);
            }
        }
    }

    void StartOrder(IshipIGC* pship, bool bCloseTeams) override
    {
        if (bCloseTeams) {
            // Each view keeps its own list of open windows, and the change of the pictures goes through both
            m_voverlaymask[vmCombat] &= ~(ofTeam | ofExpandedTeam);
            m_voverlaymask[vmCommand] &= ~(ofTeam | ofExpandedTeam);
            TurnOffOverlayFlags(ofTeam | ofExpandedTeam);
        }
        if (!HasCommandView() && !trekClient.GetShip()->GetStation())
            SetViewMode(vmCommand);
        if (trekClient.flyingF() && HasCommandView())
            m_orderPick.Start(pship->GetObjectID());
        else
            PickForOrder(pship);
    }

    // A ship can have gone or changed sides since the player chose it, and the player can have started to type
    void PickForOrder(IshipIGC* pship)
    {
        if (!pship || pship->GetSide() != trekClient.GetSide() || !m_pconsoleImage || m_pconsoleImage->IsComposing())
            return;
        m_pconsoleImage->GetConsoleData()->PickShip(pship);
        KeepViewChoice();   // or the mouse would steer again once left Alt goes up
        if (m_lookControls.GiveMapTheMouse())
            OnLookHanded();
    }

    // The ship or the map got the mouse
    void OnLookHanded(bool chose = true)
    {
        CancelSectorTap();
        if (chose)
            KeepViewChoice();
        m_bTurningCommand = false;
        // where the mouse is now is no reason to switch the autopilot off
        if (trekClient.autoPilot())
            trekClient.bInitTrekJoyStick = true;
        UpdateMouseEnabled();
    }

    void StartMapInWindow()
    {
        m_turnCommand.Reset();
        m_bMapInWindow = true;
        PlaceMapInWindow();
    }

    // As the player left it, or else over our ship, or all of another sector
    void PlaceMapInWindow()
    {
        CancelSectorTap();
        m_idSectorInWindow = GetMapCluster()->GetObjectID();
        if (!IsLookingAway())
            ForgetLookDistance();
        else if (m_distanceBeforeLook == 0.0f)
            m_distanceBeforeLook = GetViewDistance();
        const bool bWasFree = m_bFreeCamera;
        PlaceInFlight(StartSectorView(false), bWasFree);
    }

    // The zoom to come back to. The free camera has one of its own, right at the point that it looks at
    float GetViewDistance() const
    {
        return m_bFreeCamera ? s_fCommandViewDistanceDefault : m_distanceCommandCamera;
    }

    // The zoom that the map of our own sector had before the look at another one
    void ForgetLookDistance()
    {
        if (m_distanceBeforeLook == 0.0f)
            return;
        m_distanceCommandCamera = m_distanceBeforeLook;
        m_distanceBeforeLook = 0.0f;
    }

    void EndMapInWindow()
    {
        CancelSectorTap();
        SizeSector(m_sectorSize, false, SizeRequest::Keep);
        m_bSectorLarge = false;
        m_bMapInWindow = false;
        m_bTurningCommand = false;
    }

    // Back to our ship, from the look with the map in the window
    void EndLook()
    {
        EndMapInWindow();
        if (trekClient.GetLookCluster() || trekClient.GetLookWanted())
            trekClient.LookAtSector(NULL);
        ForgetLookDistance();
    }

    // The view that shows now. Large and small change places at the next frame, or when an open menu closes
    int GetShipViewNow() const
    {
        return IsShipLarge(m_shipView) == m_bMapInWindow ? m_shipView : m_bMapInWindow ? (int)shipViewSwapped : (int)shipViewWindow;
    }

    // The panels count down from the top, and the pictures up from the bottom
    Rect GetAreaRect(const ViewArea& area)
    {
        const float height = GetRenderRectValue()->GetValue().YSize();
        return Rect(area.left, height - area.bottom, area.right, height - area.top);
    }

    // Where our pilot looks from, or the gunner of a turret
    void GetShipEye(Vector& position, Orientation& orientation)
    {
        IshipIGC* pship = trekClient.GetShip();
        IshipIGC* pshipSource = pship->GetSourceShip();
        const Mount turret = pship->GetTurretID();
        const bool bGunner = pshipSource != pship && turret != NA;
        const Vector& offset = bGunner ? pshipSource->GetHullType()->GetWeaponPosition(turret) : pshipSource->GetHullType()->GetCockpit();
        position = pshipSource->GetPosition() + offset * pshipSource->GetOrientation();
        orientation = bGunner ? pship->GetOrientation() : pshipSource->GetOrientation();
    }

    // The large picture only takes its half of the window side by side
    void SetHalfLarge(bool bHalf)
    {
        if (bHalf) {
            const Rect rect = GetAreaRect(m_lookLayout.large);
            if (!m_prectHalf)
                m_prectHalf = new ModifiableRectValue(rect);
            const Rect& rectNow = m_prectHalf->GetValue();
            if (rectNow.XMin() != rect.XMin() || rectNow.YMin() != rect.YMin() || rectNow.XMax() != rect.XMax() || rectNow.YMax() != rect.YMax())
                m_prectHalf->SetValue(rect);
        }
        if (bHalf == m_bHalfLarge)
            return;
        m_bHalfLarge = bHalf;
        RectValue* prect = bHalf ? (RectValue*)m_prectHalf : GetRenderRectValue();
        m_pviewport->SetViewRect(prect);
        m_pviewportPosters->SetViewRect(prect);
        m_pwrapImageLarge->SetImage(bHalf ? CreateClipImage(m_pwrapImageBackdrop, m_prectHalf) : TRef<Image>(m_pwrapImageBackdrop));
    }

    void ShowViewPictures(const Rect& rect)
    {
        if (!m_pictureHold.showing)
            return;
        if (!CanChoosePicture()) {
            UpdatePictureHold(false);
            return;
        }
        if (!m_pviewPictures) {
            m_pviewPictures = ViewPictures::Create(GetModeler(), GetTime(), m_debrisDensity);
            m_pgroupImageGame->AddImageToTop(m_pviewPictures->GetImage());
        }
        LivePicture ship;
        ship.pcluster = trekClient.GetCluster();
        ship.bInLarge = ship.pcluster == GetSceneCluster();
        ship.fov = s_fDefaultFOV;
        ship.bBidirectional = m_bBidirectionalLighting;
        ship.bThumbnail = true;
        ship.bUpdateEngines = m_lookLayout.second.IsEmpty();
        GetShipEye(ship.position, ship.orientation);

        LivePicture map = ship;
        map.bMap = true;
        map.pcluster = GetMapCluster();
        map.bInLarge = map.pcluster == GetSceneCluster();
        map.bUpdateEngines = false;
        map.orientation = GetCommandOrientation();
        map.position = m_positionCommandView + map.orientation.GetBackward() * m_distanceCommandCamera;
        map.marks = 0.6f;
        const int width = (int)rect.XSize(), height = (int)rect.YSize();
        m_pviewPictures->Show(ship, map, width, height, PictureAtMouse(width, height));
    }

    // After the large camera has its place
    void UpdateSecondView(Time time)
    {
        IshipIGC* pship = trekClient.GetShip();
        const bool bLooking = HasShipViews() && m_lookControls.IsLooking() && trekClient.GetCluster() && trekClient.flyingF();
        const bool bWarn = bLooking && !IsShipLarge(GetShipViewNow());     // otherwise the player sees it in the cockpit
        const bool bSeen = bWarn && !((PlayerInfo*)pship->GetPrivateData())->GetDetected();
        m_shipWarning.Update(time.clock() / 1000.0, bWarn, true, bSeen, m_secondsHit);
        if (m_shipWarning.StartsSound())
            trekClient.PlaySoundEffect(newCriticalMsgSound);

        const Rect& rectAll = GetRenderRectValue()->GetValue();
        if (c_bSectorTaps && m_bMapInWindow) {
            if (!bLooking || !CanTapSector())
                CancelSectorTap();
            m_tapWidth = rectAll.XSize();
            m_tapHeight = rectAll.YSize();
        }
        const bool sector = c_bSmallSize && bLooking && m_bMapInWindow && GetShipViewNow() == shipViewSwapped
            && m_lookControls.IsSharing() && m_lookControls.PictureClicks();
        SizeSector(m_sectorSize, sector && SectorShown(), SizeRequest::Keep);
        if (!bLooking)
            m_lookLayout = ShipViewLayout();
        else if (sector)
            m_lookLayout = SectorLayout((int)rectAll.XSize(), (int)rectAll.YSize(), m_sectorSize.large);
        else if (GetShipViewNow() == shipViewSideBySide)
            m_lookLayout = FitHalves((int)rectAll.XSize(), (int)rectAll.YSize());
        else if (c_bLiveFrame && GetShipViewNow() == shipViewWindow)
            m_lookLayout = LiveLayout((int)rectAll.XSize(), (int)rectAll.YSize(), LookPanel::LiveBox(), m_shipWarning.Get() == ShipWarning::Hit);
        else
            m_lookLayout = GetShipViewLayout(GetShipViewNow(), rectAll.XSize(), rectAll.YSize(), m_shipWarning.Get() == ShipWarning::Hit);
        if (m_lookLayout.second.IsEmpty())
            SizeSector(m_sectorSize, false, SizeRequest::Keep);
        m_bSectorLarge = m_sectorSize.large;
        // ReadLook can stop running when we leave the command view.
        if (c_bLiveFront && !m_bSectorLarge && (!bLooking || !m_lookControls.IsSharing() || !IsShowingCommandView() || GetShipViewNow() != shipViewWindow))
            m_psecondView->Raise(false);
        SetHalfLarge(bLooking && GetShipViewNow() == shipViewSideBySide && !m_lookLayout.second.IsEmpty());
        if (IsLookingAway() && HasCommandView())
            KeepWholeScene();
        if (m_lookLayout.second.IsEmpty()) {
            m_psecondView->Hide();
            ShowViewPictures(rectAll);
            return;
        }

        LivePicture picture;
        picture.pcluster = m_bMapInWindow ? GetMapCluster() : trekClient.GetCluster();
        picture.bInLarge = !IsLookingAway();
        picture.bMap = m_bMapInWindow;
        picture.fov = s_fDefaultFOV;
        picture.bBidirectional = m_bBidirectionalLighting;
        if (m_bMapInWindow) {
            if (m_idSectorInWindow != picture.pcluster->GetObjectID())
                PlaceMapInWindow();
            UpdateCommandPosition();
            picture.orientation = GetCommandOrientation();
            picture.position = m_positionCommandView + picture.orientation.GetBackward() * m_distanceCommandCamera;
            picture.marks = 0.8f;
            picture.bPickRocks = c_bSmallPick && c_bSmallMove;
        } else {
            GetShipEye(picture.position, picture.orientation);
            picture.marks = std::max(m_lookLayout.gauges, 0.6f);
            picture.gauges = m_lookLayout.gauges;
        }
        m_psecondView->Show(picture, GetAreaRect(m_lookLayout.second));
        ShowViewPictures(rectAll);
    }

    void GetLookPanelInfo(LookPanelInfo& info) override
    {
        info = LookPanelInfo();
        info.bLooking = m_lookControls.IsSharing() && trekClient.GetCluster();
        if (!info.bLooking)
            return;
        info.bViews = HasShipViews();
        info.view = info.bViews ? GetShipViewNow() : (int)shipViewBars;
        info.layout = m_lookLayout;
        if (SectorShown()) {
            info.bSectorLarge = m_bSectorLarge;
            info.requestSize = [this](SizeRequest request) { RequestSectorSize(request); };
        }
        if (info.bSectorLarge || (c_bLiveFront && info.view == shipViewWindow))
            info.live = m_psecondView;
        if (c_bSmallMove && m_bMapInWindow && info.view == shipViewSwapped && !info.layout.second.IsEmpty()
            && m_psecondView && m_psecondView->SectorCamera(GetMapCluster())) {
            info.live = m_psecondView;
            info.sector = GetMapCluster();
            info.sectorTurning = m_bTurningCommand;
            info.sectorPointer = m_lookControls.PictureClicks() && HasCommandView() && trekClient.flyingF()
                && m_bActive && GetFocus() && !GetUI() && !IsTypingChat() && !m_bFreeLook
                && !m_pictureHold.showing && !m_bWaitPictureButtons && m_waitSectorButton < 0
                && GetMouseOwner() == MouseOwner::Map && !m_pjoystickImage->GetButtonsEnabled();
            info.sectorOwns = !m_lookControls.HasBorrowedPointer() && m_lookControls.GetMouse() == LookOwner::Map;
            if (c_bSectorTaps && info.sectorPointer && CanTapSector()) {
                info.tapId = m_tapId;
                info.tap = [this](SectorTap tap) { OnSectorTap(tap); };
            }
            info.beginPull = [this](int button, const Point& point) { BeginSectorPull(button, point); };
        }
        info.warning = m_shipWarning.Get();
        info.edge = !m_lookControls.HasEdge() ? lookEdgeNone : m_lookControls.GetMouse() == LookOwner::Ship ? lookEdgeShip : lookEdgeMap;
        if (m_lookControls.PictureClicks())
            info.edge = m_pjoystickImage->GetButtonsEnabled() ? lookEdgeShip : GetMouseOwner() == MouseOwner::Map ? lookEdgeMap : lookEdgeNone;
        info.szHint = m_lookControls.GetHint();
        info.strShipSector = trekClient.GetCluster()->GetName();
        if (IclusterIGC* cluster = GetMapCluster())
            info.strMapSector = cluster->GetName();
    }

    void OnShipViewClick(ShipViewClick click) override
    {
        CancelSectorTap();
        if (click >= ShipViewClick::PickMap && click <= ShipViewClick::PickMapOnly) {
            if (!m_lookControls.IsSharing() || m_lookControls.DoesMouseSteer() || !HasShipViews()
                || !HasCommandView() || !trekClient.GetCluster() || !trekClient.flyingF() || GetUI())
                return;
            const int picked = ViewAtButton((int)click - (int)ShipViewClick::PickMap);
            if (picked >= 0 && picked != GetShipViewNow())
                SetShipView(picked);
            return;
        }
        const int view = GetShipViewAfter(GetShipViewNow(), click);
        if (view == c_shipViewEndsLook)
            EndLook();
        else if (HasShipViews() && view != GetShipViewNow())
            SetShipView(view);
    }

    bool OnSecondPictureClick(const Point& point) override
    {
        if (m_lookLayout.second.IsEmpty() || !m_psecondView->IsShown())
            return false;
        if (c_bViewClick) {
            const int view = GetShipViewNow();
            if (!m_lookControls.PictureClicks() || !HasShipViews() || !HasSecondPicture(view)
                || !HasCommandView() || !trekClient.GetCluster() || !trekClient.flyingF() || GetUI() || IsTypingChat()
                || GetMouseOwner() != MouseOwner::Map || m_pjoystickImage->GetButtonsEnabled())
                return false;

            const float y = GetRenderRectValue()->GetValue().YSize() - 1.0f - point.Y();
            const bool mapOwns = !m_lookControls.HasBorrowedPointer() && m_lookControls.GetMouse() == LookOwner::Map;
            const ViewHit hit = GetViewHit(view, m_lookLayout, point.X(), y, true, mapOwns);
            if (hit == ViewHit::Fly || hit == ViewHit::Map) {
                m_lookControls.TakePicture(hit == ViewHit::Fly ? LookOwner::Ship : LookOwner::Map);
                KeepViewChoice();
                OnLookHanded(false);
            }
            return hit != ViewHit::Pass;
        }
        if (!GetAreaRect(m_lookLayout.second).Inside(point))
            return false;
        OnShipViewClick(ShipViewClick::Window);
        return true;
    }

    // The menu, the key and the window all come here, and the choice is kept. UpdateLook does the rest
    void SetShipView(int view)
    {
        CancelSectorTap();
        if (m_pictureHold.showing && view != m_shipView)
            UpdatePictureHold(false);
        m_shipView = CleanShipView(view);
        SavePreference("ShipView", (DWORD)m_shipView);
    }

    // Large and small change places, and the map stays where the player moved it
    void SwapLook()
    {
        const Vector position = m_positionCommandView, displacement = m_displacementCommandView;
        const float distance = m_distanceCommandCamera;
        const CommandTurn turn = m_turnCommand;
        m_bSwapsLook = true;
        if (m_bMapInWindow) {
            EndMapInWindow();
            SetViewMode(vmCommand);
        } else {
            SetViewMode(vmCombat);
            m_bMapInWindow = true;
            m_idSectorInWindow = GetMapCluster()->GetObjectID();
        }
        m_bSwapsLook = false;
        if (IsLookingAway())
            SetCluster(m_bMapInWindow ? trekClient.GetCluster() : GetMapCluster());
        m_positionCommandView = position;
        m_displacementCommandView = displacement;
        m_distanceCommandCamera = distance;
        m_turnCommand = turn;
        OrientCommandView();
        m_cameraControl.SetAnimation(0.0f);
    }

    bool IsMouseOnMap() const override
    {
        return m_bMapInWindow && m_lookControls.DoesMouseMoveMap();
    }

    // A key that both could use, for the ship. On a joystick it is always the ship's
    bool IsShipKeyDown(TrekKey tk, LookKey key, bool bKeyboard)
    {
        return m_ptrekInput->IsTrekKeyDown(tk, bKeyboard && m_lookControls.GetOwner(key) == LookOwner::Ship);
    }

    // The same for the map
    bool IsMapKeyDown(TrekKey tk, LookKey key, bool bKeyboard)
    {
        bool bArrow = tk == TK_YawLeft || tk == TK_YawRight || tk == TK_PitchUp || tk == TK_PitchDown;
        if (!CanUseMapInput(m_bTurningCommand, m_viewmode == vmCommand || m_bMapInWindow, bArrow))
            return false;
        if (!m_lookControls.IsSharing())
            return m_ptrekInput->IsTrekKeyDown(tk, bKeyboard);
        return m_lookControls.GetOwner(key) == LookOwner::Map && m_ptrekInput->IsTrekKeyDown(tk, bKeyboard) && !m_ptrekInput->IsTrekKeyDown(tk, false);
    }

    // S thrusts backward in flight, and down is X. A player who moves the map with W, A and D expects S to move it down, so wherever the map has
    // those three it has S as well, and the ship doesn't
    bool DoesMapTakeBackKey() const
    {
        return m_lookControls.IsSharing() ? m_lookControls.GetOwner(LookKey::Slide) == LookOwner::Map : CommandCamera(m_cm);
    }

    bool IsMapBackKeyDown(bool bKeyboard)
    {
        if (!CanUseMapInput(m_bTurningCommand, m_viewmode == vmCommand || m_bMapInWindow, false))
            return false;
        return DoesMapTakeBackKey() && m_ptrekInput->IsTrekKeyDown(TK_ThrustBackward, bKeyboard) && !m_ptrekInput->IsTrekKeyDown(TK_ThrustBackward, false);
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Free look: while TK_FreeLook is held, the mouse turns the view in any direction and the ship flies straight on. Letting
    // go turns the view back to straight ahead. Works in every view while flying, whether the mouse steers or moves the cursor.
    //
    //////////////////////////////////////////////////////////////////////////////

    bool IsFreeLooking() const
    {
        return m_bFreeLook && (m_bLookMoved || m_bLookSteering);
    }

    bool CanFreeLook()
    {
        return trekClient.GetCluster() && !GetUI() && trekClient.flyingF() && m_viewmode == vmCombat
            && !CommandCamera(m_cm) && m_cm != cmExternalOverride;
    }

    // The view is turned by free look, or still on its way back.
    bool IsLookTurned()
    {
        return (m_bFreeLook || m_secondsLookGlide > 0.0f) && CanFreeLook();
    }

    void ReleaseFreeLookButton()
    {
        m_ptrekInput->SetMouseTrekKey(TK_FreeLook, TRef<Boolean>(new Boolean(false)));
    }

    bool OnFreeLookButton(bool bDown)
    {
        if (m_ptrekInput->OnRightClick() != TK_FreeLook)
            return false;

        if (!bDown) {
            ReleaseFreeLookButton();
            return m_bLookMoved;
        }
        m_bLookMoved = false;
        if (CanFreeLook())
            m_ptrekInput->SetMouseTrekKey(TK_FreeLook, TRef<Boolean>(new Boolean(true)));
        return false;
    }

    // y goes up in both cases
    Point GetLookMouse()
    {
        if (m_bLookEngineMouse)
            return m_pmouse->GetPosition();
        POINT point = { 0, 0 };
        ::GetCursorPos(&point);
        return Point((float)point.x, (float)-point.y);
    }

    void SetLookMouse(const Point& point)
    {
        if (m_bLookEngineMouse)
            m_pmouse->SetPosition(point);
        else
            ::SetCursorPos((int)point.X(), (int)-point.Y());
    }

    // The middle of our window, so that the mouse has room to move in any direction.
    Point GetLookCenter()
    {
        if (m_bLookEngineMouse)
            return GetScreenRectValue()->GetValue().Center();
        RECT rect = { 0, 0, 0, 0 };
        ::GetClientRect(GetHWND(), &rect);
        POINT point = { rect.right / 2, rect.bottom / 2 };
        ::ClientToScreen(GetHWND(), &point);
        return Point((float)point.x, (float)-point.y);
    }

    void UpdateFreeLook(float dt)
    {
        const float c_lookPerPixel = pi / 1024.0f;  // a quarter turn for what would deflect the steering fully
        const float c_pitchMax = RadiansFromDegrees(89.0f);
        const float c_secondsGlide = 0.5f;
        const float c_pixelsClick = 4.0f;

        const bool bCan = CanFreeLook();
        const bool bSteering = m_pjoystickImage->GetButtonsEnabled();

        // The release may go elsewhere if a popup opens or the mouse starts or stops steering while the button is down.
        const bool bInterrupted = !bCan || !m_bActive || !GetFocus() || !GetPopupContainer()->IsEmpty()
            || (m_bFreeLook && bSteering != m_bLookSteering);
        if (bInterrupted)
            ReleaseFreeLookButton();

        const bool bHeld = !bInterrupted
            && m_ptrekInput->IsTrekKeyDown(TK_FreeLook, m_pconsoleImage != NULL && !m_pconsoleImage->IsComposing());

        if (bHeld && !m_bFreeLook) {
            if (m_secondsLookGlide <= 0.0f) {
                m_yawLook = m_cameraControl.GetHeadYaw();   // from the keys or the hat
                m_pitchLook = 0.0f;
            }
            m_bFreeLook = true;
            m_secondsLookGlide = 0.0f;
            m_bLookMoved = false;
            m_bLookSteering = bSteering;
            m_bLookEngineMouse = m_pmouse->IsEnabled();
            m_pointLookStart = m_pointLookFrom = GetLookMouse();
            UpdateMouseEnabled();
        } else if (!bHeld && m_bFreeLook) {
            m_bFreeLook = false;
            if (m_bLookMoved && !m_bLookSteering && m_bLookEngineMouse == m_pmouse->IsEnabled())
                SetLookMouse(m_pointLookStart);
            // back the shorter way round
            m_yawLook = (float)remainder(m_yawLook, 2.0f * pi);
            m_yawLookReleased = m_yawLook;
            m_pitchLookReleased = m_pitchLook;
            m_secondsLookGlide = c_secondsGlide;
            // where the controls are now is no reason to switch the autopilot off
            if (bCan && trekClient.autoPilot())
                trekClient.bInitTrekJoyStick = true;
            UpdateMouseEnabled();
        } else if (m_bFreeLook) {
            if (m_bLookEngineMouse != m_pmouse->IsEnabled()) {  // switched to full screen or back
                m_bLookEngineMouse = m_pmouse->IsEnabled();
                m_pointLookStart = m_pointLookFrom = GetLookMouse();
            }
            const Point pointMoved = GetLookMouse() - m_pointLookFrom;
            if (m_bLookMoved || pointMoved.Length() >= (m_bLookSteering ? 0.5f : c_pixelsClick)) {
                m_bLookMoved = true;
                m_yawLook += pointMoved.X() * c_lookPerPixel;
                // up and down like steering
                m_pitchLook += (m_bFlipY ? -pointMoved.Y() : pointMoved.Y()) * c_lookPerPixel;
                m_pitchLook = std::max(-c_pitchMax, std::min(c_pitchMax, m_pitchLook));
                m_pointLookFrom = GetLookCenter();
                SetLookMouse(m_pointLookFrom);
            }
        } else if (m_secondsLookGlide > 0.0f) {
            m_secondsLookGlide = std::max(0.0f, m_secondsLookGlide - dt);
            const float left = 0.5f - 0.5f * (float)cos(pi * m_secondsLookGlide / c_secondsGlide);
            m_yawLook = m_yawLookReleased * left;
            m_pitchLook = m_pitchLookReleased * left;
            if (m_secondsLookGlide == 0.0f)
                m_cameraControl.SetHeadOrientation(0.0f);
        }

        if (!bCan && m_secondsLookGlide > 0.0f) {
            m_secondsLookGlide = 0.0f;
            m_cameraControl.SetHeadOrientation(0.0f);
        }
        if (IsLookTurned())
            m_cameraControl.SetHeadLook(m_yawLook, m_pitchLook);
    }
