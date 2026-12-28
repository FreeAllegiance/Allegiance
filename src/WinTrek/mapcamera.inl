    CommandDirection GetCommandDirection() const
    {
        return m_turnCommand.GetForward(GetCommandTilt());
    }

    Orientation GetCommandOrientation() const
    {
        const CommandDirection forward = GetCommandDirection();
        const CommandDirection up = m_turnCommand.GetUp(GetCommandTilt());
        Orientation o;
        o.Set(Vector(forward.x, forward.y, forward.z), Vector(up.x, up.y, up.z));    //Remember negated in set
        o.PostRoll(m_rollCommandCamera);
        return o;
    }

    void OrientCommandView(void)
    {
        if (m_bMapInWindow)
            return;     // the window reads GetCommandOrientation
        assert (CommandCamera(m_cm));
        m_cameraControl.SetOrientation(GetCommandOrientation());
    }

    // What the view starts with: from above and in front, or straight down
    float GetCommandTilt() const
    {
        // in base, and with the map in the window, it is the one that the command view would have
        return (m_cm == cmExternalLiveBase || m_bMapInWindow ? m_cmPreviousCommand : m_cm) == cmExternalCommandViewTD ? 0.0f : pi / 4.0f;
    }

    // Where the mouse is, with y going up
    Point GetTurnMouse()
    {
        if (m_pmouse->IsEnabled())
            return m_pmouse->GetPosition();
        POINT point = { 0, 0 };
        ::GetCursorPos(&point);
        return Point((float)point.x, (float)-point.y);
    }

    // F3, or the same view behind the hangar's panels
    bool IsShowingCommandView() const
    {
        return CommandCamera(m_cm) && (m_viewmode == vmCommand || IsShowingLiveBase());
    }

    // The map of a sector is on the screen, large or in the window, and the player can move it
    bool HasCommandView() const
    {
        return m_bMapInWindow || IsShowingCommandView();
    }

    // The middle button over the command view, and nowhere else: the map turns and tilts with the mouse while it is held. Returns whether the
    // button was for that, and otherwise it does what it does in flight.
    bool OnCommandTurnButton(bool bDown)
    {
        const bool bWasTurning = m_bTurningCommand;
        m_bTurningCommand = bDown && HasCommandView() && CanMapHaveMouse(m_lookControls)
            && GetPopupContainer()->IsEmpty() && !IsGameSetupOpen();
        if (m_bTurningCommand)
            m_pointTurnFrom = GetTurnMouse();
        return m_bTurningCommand || bWasTurning;
    }

    int m_sectorButton = -1;
    int m_waitSectorButton = -1;    // canceled while the button was still down
    int m_pullSector = -1;
    ViewArea m_pullPicture;

    bool CanPullSector(LookPanelInfo& info)
    {
        GetLookPanelInfo(info);
        return info.sectorPointer && info.sectorOwns && !info.sectorTurning
            && info.sector->GetObjectID() == m_pullSector && info.layout.second == m_pullPicture;
    }

    void CheckSectorButton()
    {
        if (m_waitSectorButton >= 0 && !SectorButtonHeld(m_waitSectorButton)) {
            m_waitSectorButton = -1;
            UpdateMouseEnabled();
        }
    }

    void UpdateCommandTurn()
    {
        CheckSectorButton();
        if (m_sectorButton >= 0) {
            LookPanelInfo info;
            if (!CanPullSector(info))
                EndPull();
            else if (SectorButtonHeld(m_sectorButton))
                m_timePullHeld = Time::Now();
            else if (Time::Now() - m_timePullHeld > 0.5f)
                EndPull();
        }
        // The right button, let go outside our window or over a panel. A moment later, because its own message can still be on the way, and
        // without the pull that would be a click with an order
        else if (m_mapPull.IsReady()) {
            if (m_pmouse->IsEnabled() || (::GetAsyncKeyState(::GetSystemMetrics(SM_SWAPBUTTON) ? VK_LBUTTON : VK_RBUTTON) & 0x8000) != 0)
                m_timePullHeld = Time::Now();
            else if (Time::Now() - m_timePullHeld > 0.5f)
                EndPull();
        }
        if (!m_bTurningCommand)
            return;
        // the button can be let go outside our window
        if (!m_bActive || !HasCommandView()
            || (!m_pmouse->IsEnabled() && (::GetAsyncKeyState(VK_MBUTTON) & 0x8000) == 0)) {
            m_bTurningCommand = false;
            return;
        }
        const Point point = GetTurnMouse();
        const Point moved = point - m_pointTurnFrom;
        if (moved.X() == 0.0f && moved.Y() == 0.0f)
            return;
        m_pointTurnFrom = point;
        MoveCommandTurn(moved);
    }

    void MoveCommandTurn(const Point& moved)
    {
        const float height = std::max(1.0f, GetScreenRectValue()->GetValue().YSize());
        const Vector positionCamera = m_positionCommandView + GetCommandOrientation().GetBackward() * m_distanceCommandCamera;
        m_turnCommand.Move(GetCommandTilt(), moved.X() / height, moved.Y() / height);
        if (m_bFreeCamera)
            m_positionCommandView = positionCamera - GetCommandOrientation().GetBackward() * m_distanceCommandCamera;
        OnViewMoved(m_bFreeCamera);
        if (!m_bMapInWindow)
            m_cameraControl.SetAnimation(0.0f);
        OrientCommandView();
    }

    static void  GetDefaultPosition(Vector*    pposition, float*   pradiusMin)
    {
        IstationIGC*    pstation = trekClient.GetShip()->GetStation();
        if (pstation && pstation->GetCluster() == trekClient.GetCluster())
        {
            *pposition = pstation->GetPosition();
            *pradiusMin = pstation->GetRadius() * 2.0f;
        }
        else
        {
            IshipIGC*   pship = trekClient.GetShip()->GetSourceShip();
            assert (pship);

            *pposition = pship->GetPosition();
            *pradiusMin = 5.0f + pship->GetRadius() * 2.0f;
        }
    }

    void PositionCommandView(const Vector*  pposition, float dt)
    {
        if (CommandCamera(m_cm))
        {
            m_cameraControl.SetHeadOrientation(0.0f);
            m_cameraControl.SetAnimation(dt);

            const bool bLiveBase = m_cm == cmExternalLiveBase;
            const bool bWasFree = m_bFreeCamera;
            const SectorView* pview = StartSectorView(pposition != NULL);
            if (bLiveBase)
                m_shareLivePanel = IsLivePanelOpen() ? 1.0f : 0.0f;

            if (pview && pview->bPlaced)
            {
                if (bLiveBase)
                    m_distanceLiveView = GetLiveViewFit().distance;
                PlaceAsKept(*pview);
            }
            else if (pposition)
            {
                m_positionCommandView = *pposition;
                m_distanceCommandCamera = s_fCommandViewDistanceMax / 2.0f;
                m_shareLiveView = 0.0f;
            }
            else if (bLiveBase)
            {
                m_distanceCommandCamera = m_distanceLiveView = GetLiveViewFit().distance;
                if (pview && !pview->bWhole)
                    m_distanceCommandCamera = std::min(pview->distance, m_distanceLiveView);
            }
            else
                PlaceInFlight(pview, bWasFree);

            if (bLiveBase && trekClient.GetCluster())
                PlaceLiveView();
        }
    }

    //////////////////////////////////////////////////////////////////////////////
    //
    // Every sector stays the way the player left it until the match ends (sectorviews.h), and they can pull the map, follow a ship and fly a
    // free camera. With "Other sectors in F3" off, all of it is as it was before that.
    //
    //////////////////////////////////////////////////////////////////////////////

    // The sector on the map is another one than our ship's
    bool IsMapAway() const
    {
        return GetMapCluster() != trekClient.GetCluster();
    }

    // How the player left the sector that shows now, or null. The one that we docked at starts with all of it
    const SectorView* FindSectorView() const
    {
        IclusterIGC* pcluster = GetMapCluster();
        if (!ShowsOtherSectors() || !pcluster || (m_cm == cmExternalLiveBase && pcluster->GetObjectID() == m_idStartsWhole))
            return NULL;
        return m_sectorViews.Find(pcluster->GetObjectID());
    }

    void ForgetSectorView()
    {
        if (IclusterIGC* pcluster = GetMapCluster())
            m_sectorViews.Forget(pcluster->GetObjectID());
        m_turnCommand.Reset();
        m_rollCommandCamera = 0.0f;
    }

    // A sector comes to the map, large or in the window: turned as the player left it, and what they did with the one before is over. Returns how
    // they left it. bAtPlace if the view goes to a place of its own there, and then it's null
    const SectorView* StartSectorView(bool bAtPlace)
    {
        const SectorView* pview = FindSectorView();
        if (pview)
        {
            m_turnCommand = pview->turn;
            m_rollCommandCamera = pview->roll;
        }
        else if (m_cm == cmExternalLiveBase || ShowsOtherSectors())
        {
            m_turnCommand.Reset();
            m_rollCommandCamera = 0.0f;
        }
        OrientCommandView();
        if (bAtPlace)
            pview = NULL;

        m_displacementCommandView = Vector::GetZero();
        m_bFreeCamera = pview && pview->bFree;
        m_idFollowed = pview ? pview->idFollowed : -1;
        m_bViewPlaced = bAtPlace || (pview && pview->bPlaced);
        m_bViewWhole = false;
        m_bViewMoved = bAtPlace;
        m_bLiveViewWhole = !m_bViewPlaced;
        return pview;
    }

    void PlaceAsKept(const SectorView& view)
    {
        if (m_cm != cmExternalLiveBase && IsMapAway())
            ShowWholeScene();   // for how far out the zoom goes
        m_positionCommandView = Vector(view.x, view.y, view.z);
        m_displacementCommandView = Vector(view.dx, view.dy, view.dz);
        m_distanceCommandCamera = view.distance;
        m_shareLiveView = view.share;
    }

    // As the player left it, or else over our ship, or all of another sector
    void PlaceInFlight(const SectorView* pview, bool bWasFree)
    {
        if (pview && pview->bPlaced)
            PlaceAsKept(*pview);
        else if (IsMapAway() || (pview && pview->bWhole))
        {
            ShowWholeScene();
            m_bViewWhole = true;
        }
        else
        {
            float   fMin;
            GetDefaultPosition(&m_positionCommandView, &fMin);
            if (pview)
                m_distanceCommandCamera = pview->distance;
            else if (ShowsOtherSectors() && (bWasFree || m_distanceCommandCamera > s_fCommandViewDistanceMax))
                m_distanceCommandCamera = s_fCommandViewDistanceDefault;    // not the free camera's, nor the one for all of a sector
            if (m_distanceCommandCamera < fMin)
                m_distanceCommandCamera = fMin;
        }
    }

    // The player did something to the view. bPlaces if they moved the point that it looks at
    void OnViewMoved(bool bPlaces)
    {
        m_bViewMoved = true;
        m_bViewPlaced = m_bViewPlaced || bPlaces || (m_cm != cmExternalLiveBase && (m_bViewWhole || IsMapAway()));
        m_bViewWhole = false;
        if (bPlaces)
            m_bLiveViewWhole = false;
    }

    // In the same frame as that, once the camera has its place
    void KeepSectorView(IclusterIGC* pcluster)
    {
        if (!m_bViewMoved)
            return;
        m_bViewMoved = false;
        if (!ShowsOtherSectors())
            return;
        SectorView view;
        view.turn = m_turnCommand;
        view.roll = m_rollCommandCamera;
        view.distance = m_distanceCommandCamera;
        view.bWhole = m_cm == cmExternalLiveBase ? m_bLiveViewWhole && m_distanceCommandCamera >= m_distanceLiveView : m_bViewWhole;
        view.share = m_cm == cmExternalLiveBase ? m_shareLiveView : 0.0f;
        view.bPlaced = m_bViewPlaced;
        view.x = m_positionCommandView.x;
        view.y = m_positionCommandView.y;
        view.z = m_positionCommandView.z;
        view.idFollowed = m_idFollowed;
        view.dx = m_displacementCommandView.x;
        view.dy = m_displacementCommandView.y;
        view.dz = m_displacementCommandView.z;
        view.bFree = m_bFreeCamera;
        m_sectorViews.Keep(pcluster->GetObjectID(), view);
        if (pcluster->GetObjectID() == m_idStartsWhole)
            m_idStartsWhole = -1;
    }

    bool CanMoveView() const
    {
        return ShowsOtherSectors() && IsShowingCommandView() && GetSceneCluster();
    }

    void MoveView(const Vector& v)
    {
        m_positionCommandView += v;
        m_displacementCommandView += v;
        OnViewMoved(true);
    }

    void StartPull(const Point& point) override
    {
        // not while the mouse steers the ship beside the map
        if (CanMoveView() && CanMapHaveMouse(m_lookControls) && GetPopupContainer()->IsEmpty() && !IsGameSetupOpen())
        {
            m_mapPull.Start(point.X(), point.Y());
            m_timePullHeld = Time::Now();
        }
    }

    void BeginSectorPull(int button, const Point& point)
    {
        LookPanelInfo info;
        GetLookPanelInfo(info);
        const float y = GetRenderRectValue()->GetValue().YSize() - 1.0f - point.Y();
        const SectorPress press = SectorDown(info.view, info.layout.second, point.X(), y, button,
            info.sectorPointer, info.sectorOwns, info.sectorTurning || IsPullReady());
        if (press != SectorPress::Slide && press != SectorPress::Turn)
            return;
        m_sectorButton = button;
        m_pullSector = info.sector->GetObjectID();
        m_pullPicture = info.layout.second;
        m_mapPull.Start(point.X(), point.Y());
        m_timePullHeld = Time::Now();
    }

    // The place on the sector's plane that is there in the window. False if that is the sky, or far off
    bool GetGroundPoint(Camera* camera, const Rect& rect, float x, float y, Vector& ground)
    {
        const Vector direction = camera->TransformImageToDirection((Point(x, y) - rect.Center()) / (0.5f * rect.XSize()));
        const Vector& position = camera->GetPosition();
        if (fabsf(direction.z) < 0.05f * direction.Length())
            return false;
        const float t = -position.z / direction.z;
        if (t <= 0.0f)
            return false;
        ground = position + direction * t;
        return true;
    }

    // What was under the mouse stays under it
    void Pull(const Point& point) override
    {
        if (!m_mapPull.IsReady())
            return;
        const bool bSmall = m_sectorButton >= 0;
        LookPanelInfo info;
        if (bSmall) {
            if (!CanPullSector(info)) {
                EndPull();
                return;
            }
        } else if (!CanMoveView())
            return;
        const bool bFirst = !m_mapPull.Pulls();
        float xFrom, yFrom;
        if (!m_mapPull.Move(point.X(), point.Y(), xFrom, yFrom))
            return;
        // the mouse steers the ship now. The pull still knows where the mouse is, so the map doesn't jump afterwards, and the release is no click
        if (!bSmall && !CanMapHaveMouse(m_lookControls))
            return;
        if (bFirst)
            SetCursor(AWF_CURSOR_DRAG);
        if (bSmall) {
            if (m_sectorButton == 1) {
                const float scale = SectorTurnScale(GetScreenRectValue()->GetValue().YSize(), m_pullPicture.Height());
                MoveCommandTurn((point - Point(xFrom, yFrom)) * scale);
            } else
                SlideMap(info.live->SectorCamera(info.sector), GetAreaRect(m_lookLayout.second), s_fDefaultFOV, xFrom, yFrom, point);
            return;
        }
        m_cameraControl.SetAnimation(0.0f);
        if (c_bMapRightDrag && m_viewmode == vmCommand && (GetKeyState(VK_CONTROL) & 0x8000) != 0)
        {
            MoveCommandTurn(Point(point.X() - xFrom, point.Y() - yFrom));
            return;
        }
        SlideMap(m_pcamera, m_pviewport->GetViewRect()->GetValue(), m_cameraControl.GetFOV(), xFrom, yFrom, point);
    }

    void SlideMap(Camera* camera, const Rect& rect, float fov, float xFrom, float yFrom, const Point& point)
    {
        Vector from, to;
        if (GetGroundPoint(camera, rect, xFrom, yFrom, from) && GetGroundPoint(camera, rect, point.X(), point.Y(), to))
            MoveView(from - to);
        else {
            // over the sky it goes along the window
            const float half = 0.5f * fov;
            const float scale = 2.0f * m_distanceCommandCamera * sinf(half) / cosf(half) / std::max(1.0f, rect.XSize());
            const Orientation o = GetCommandOrientation();
            MoveView((o.GetRight() * (xFrom - point.X()) + o.GetUp() * (yFrom - point.Y())) * scale);
        }
    }

    bool StopPull()
    {
        const bool bPulled = m_mapPull.Stop();
        if (bPulled)
            SetCursor(AWF_CURSOR_DEFAULT);
        if (m_sectorButton >= 0) {
            if (SectorButtonHeld(m_sectorButton))
                m_waitSectorButton = m_sectorButton;
            m_sectorButton = -1;
        }
        return bPulled;
    }

    bool EndPull() override
    {
        const bool sector = m_sectorButton >= 0;
        const bool bPulled = StopPull();
        if (sector)
            UpdateMouseEnabled();
        else
            CheckSectorButton();
        return bPulled;
    }

    bool IsPullReady() const override
    {
        return m_mapPull.IsReady();
    }

    // The ship that the player picked in the view, or else our target, or else our own, if we see it in the sector that shows
    IshipIGC* FindShipToFollow()
    {
        IclusterIGC* pcluster = GetSceneCluster();
        ConsoleData* pconsole = m_pconsoleImage ? m_pconsoleImage->GetConsoleData() : NULL;
        IbaseIGC* ppicked = pconsole && pconsole->IsComposingCommand() ? pconsole->GetPickedObject() : NULL;
        ImodelIGC* ptarget = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);
        IshipIGC* ships[] = {
            ppicked && ppicked->GetObjectType() == OT_ship ? (IshipIGC*)ppicked : NULL,
            ptarget && ptarget->GetObjectType() == OT_ship ? (IshipIGC*)ptarget : NULL,
            trekClient.GetShip(),
        };
        for (IshipIGC* pship : ships) {
            pship = pship ? pship->GetSourceShip() : NULL;
            if (pship && pcluster && pship->GetCluster() == pcluster
                && (pship == trekClient.GetShip()->GetSourceShip() || trekClient.GetShip()->CanSee(pship)))
                return pship;
        }
        return NULL;
    }

    bool IsFollowing() const override
    {
        return m_idFollowed != -1;
    }

    bool CanFollow() override
    {
        return CanMoveView() && (IsFollowing() || FindShipToFollow() != NULL);
    }

    void ToggleFollow() override
    {
        if (!CanMoveView())
            return;
        IshipIGC* pship = IsFollowing() ? NULL : FindShipToFollow();
        if (pship && m_bFreeCamera)
            ToggleFreeCamera();
        m_idFollowed = pship ? (int)pship->GetObjectID() : -1;
        m_displacementCommandView = Vector::GetZero();
        m_cameraControl.SetAnimation(1.0f);
        OnViewMoved(pship != NULL);
        debugf("Command view: following %s\n", pship ? pship->GetName() : "nobody");
    }

    // If the ship slips out of sight, the view stays on its mark, which is where we saw it last
    void FollowShip(IclusterIGC* pcluster)
    {
        if (m_idFollowed == -1)
            return;
        Vector position;
        IshipIGC* pship = trekClient.m_pCoreIGC->GetShip((ShipID)m_idFollowed);
        if (pship && pship->GetCluster() == pcluster
            && (pship == trekClient.GetShip()->GetSourceShip() || trekClient.GetShip()->CanSee(pship)))
            position = pship->GetPosition();
        else {
            std::vector<ShipMark> marks;
            trekClient.GetShownMarks(pcluster, Time::Now(), marks);
            auto it = std::find_if(marks.begin(), marks.end(), [this](const ShipMark& mark) { return (int)mark.shipID == m_idFollowed; });
            if (it == marks.end())
                return;
            position = it->position;
        }
        position += m_displacementCommandView;
        if ((position - m_positionCommandView).LengthSquared() == 0.0f)
            return;
        m_positionCommandView = position;
        OnViewMoved(true);
    }

    bool IsFreeCamera() const override
    {
        return m_bFreeCamera;
    }

    void ToggleFreeCamera() override
    {
        if (!CanMoveView())
            return;
        // the camera stays where it is, and only the point that it looks at changes
        const Vector backward = GetCommandOrientation().GetBackward();
        const Vector position = m_positionCommandView + backward * m_distanceCommandCamera;
        m_bFreeCamera = !m_bFreeCamera;
        m_idFollowed = -1;
        if (m_bFreeCamera)
            m_distanceCommandCamera = s_fFreeCameraDistance;
        else {
            // the sector's plane, if that is in front
            const float distance = fabsf(backward.z) > 0.05f ? position.z / backward.z : 0.0f;
            m_distanceCommandCamera = distance > 0.0f
                ? std::min(std::max(distance, s_fCommandViewDistanceMin), GetCommandDistanceMax()) : s_fCommandViewDistanceDefault / 3.0f;
        }
        m_positionCommandView = position - backward * m_distanceCommandCamera;
        m_displacementCommandView = Vector::GetZero();
        OnViewMoved(true);
        debugf("Command view: free camera %s\n", m_bFreeCamera ? "on" : "off");
    }

    // Where on the screen the map is that the mouse moves, down from the top as the mouse counts
    Rect GetMapRect(bool edge = true)
    {
        if (c_bSmallMove && edge && m_bMapInWindow && (m_sectorButton >= 0 || m_waitSectorButton >= 0
            || SectorButtonHeld(0) || SectorButtonHeld(1)))
            return Rect(-2, -2, -1, -1);
        const ViewArea& area = m_bMapInWindow ? m_lookLayout.second : m_lookLayout.large;
        return area.IsEmpty() ? GetScreenRectValue()->GetValue() : Rect(area.left, area.top, area.right, area.bottom);
    }

    // In flight: all of the sector that shows, in the middle of the window
    void ShowWholeScene()
    {
        const Rect rect = GetMapRect(false);
        const float half = 0.5f * (m_bMapInWindow ? s_fDefaultFOV : m_cameraControl.GetFOV());     // the cockpit's can be zoomed
        const Orientation o = GetCommandOrientation();
        const LiveViewFit fit = FitLiveView({ 0.0f, 0.0f, rect.XSize(), rect.YSize() }, rect.XSize(), rect.YSize(), c_fCommandGridRadius,
            GetCommandDirection().z, cosf(half) / sinf(half));
        m_positionCommandView = o.GetUp() * -(fit.distance * sinf(half) / cosf(half) * fit.lift);
        m_distanceCommandCamera = fit.distance;
        // the point to look at is in the plane of the sector, so that zooming in goes there
        const Vector forward = o.GetBackward() * -1.0f;
        if (fabsf(forward.z) > 0.1f)
        {
            const float down = m_positionCommandView.z / forward.z;
            m_positionCommandView = m_positionCommandView - forward * down;
            m_distanceCommandCamera -= down;
        }
        m_distanceWholeScene = m_distanceCommandCamera;
        m_positionWholeScene = m_positionCommandView;
        m_sizeWholeScene = rect.Size();
    }

    // The map gets another size when large and small change places, and side by side. All of the sector still shows then, unless the player
    // moved it.
    void KeepWholeScene()
    {
        const Point size = GetMapRect(false).Size();
        if (size.X() == m_sizeWholeScene.X() && size.Y() == m_sizeWholeScene.Y())
            return;
        if (m_distanceCommandCamera == m_distanceWholeScene && (m_positionCommandView - m_positionWholeScene).LengthSquared() < 1.0f)
            ShowWholeScene();
        m_sizeWholeScene = size;
    }

    // The investments or the teams, small and at the top right of livebase.lua. The teleport panel takes the whole right side, over the sector
    bool IsLivePanelOpen() const
    {
        const OverlayMask om = GetOverlayFlags();
        return (om & (ofInvestment | ofTeam | ofExpandedTeam)) && !(om & ofTeleportPane);
    }

    // Where the whole sector lies between the panels, seen from where the camera looks from now
    LiveViewFit GetLiveViewFit()
    {
        const Rect rect = GetScreenRectValue()->GetValue();
        const float half = 0.5f * m_cameraControl.GetFOV();
        LiveViewSpace space = GetLiveViewSpace(rect.XSize(), rect.YSize(), m_shareLivePanel, m_liveDoorSpace);
        if (m_bSetupInHangar)
        {
            const SpaceBesideSetup beside = GetSpaceBesideSetup(rect.XSize(), rect.YSize());
            space = { beside.left, beside.top, beside.right, beside.bottom };
        }
        return FitLiveView(space, rect.XSize(), rect.YSize(), c_fCommandGridRadius, GetCommandDirection().z, cosf(half) / sinf(half));
    }

    // In base. The rest of what steers it is the same as in the command view.
    void PlaceLiveView()
    {
        const float sharePanel = m_shareLivePanel;
        m_shareLivePanel = MoveLivePanelShare(sharePanel, IsLivePanelOpen(), m_fDeltaTime);
        const LiveViewFit fit = GetLiveViewFit();
        if (m_bLiveViewWhole)
        {
            // all of it still shows after it was turned or the window got another size
            if (m_distanceCommandCamera >= m_distanceLiveView)
                m_distanceCommandCamera = fit.distance;
            m_shareLiveView = GetLiveViewShare(m_distanceCommandCamera, fit.distance);
            IstationIGC* pstation = trekClient.GetShip()->GetStation();
            m_positionCommandView = pstation && pstation->GetCluster() == trekClient.GetCluster()
                ? pstation->GetPosition() * (1.0f - m_shareLiveView) : Vector::GetZero();
        }
        else if (m_shareLivePanel < sharePanel && !m_bFreeCamera)
            m_distanceCommandCamera = std::min(m_distanceCommandCamera, std::max(fit.distance, s_fCommandViewDistanceMin)); // no farther out than the zoom goes
        m_distanceLiveView = fit.distance;

        const Orientation o = GetCommandOrientation();
        const float half = 0.5f * m_cameraControl.GetFOV();
        const float width = m_distanceCommandCamera * sinf(half) / cosf(half); // half of what the window shows there
        m_cameraControl.SetPosition(m_positionCommandView + o.GetBackward() * m_distanceCommandCamera
            - o.GetRight() * (width * fit.x) - o.GetUp() * (width * (fit.y + fit.lift * m_shareLiveView)));
    }

    // Farther out or in. The free camera flies back or ahead for it
    void ZoomCommandView(float step)
    {
        if (m_bFreeCamera)
            m_positionCommandView += GetCommandOrientation().GetBackward() * step;
        else
            m_distanceCommandCamera = step > 0.0f ? std::min(m_distanceCommandCamera + step, GetCommandDistanceMax())
                : std::max(m_distanceCommandCamera + step, s_fCommandViewDistanceMin);
        OnViewMoved(m_bFreeCamera);
    }

    // How far out the zoom goes: in base until the whole sector shows, and in a wide window that is farther than in the command view
    float GetCommandDistanceMax() const
    {
        return m_cm == cmExternalLiveBase ? std::max(m_distanceLiveView, s_fCommandViewDistanceMin)
            : IsMapAway() || ShowsOtherSectors() ? std::max(m_distanceWholeScene, s_fCommandViewDistanceMax) : s_fCommandViewDistanceMax;
    }

    // F3 and "Whole sector" in base. From then on the map only looks. In the command view it's a button
    void ShowWholeSector() override
    {
        if (!IsShowingLiveBase())
        {
            if (!CanMoveView())
                return;
            ForgetSectorView();
            PositionCommandView(NULL, 1.0f);
            ShowWholeScene();
            m_bViewMoved = m_bViewWhole = true;     // over our own sector too, where it isn't what F3 starts with
            return;
        }
        ForgetSectorView();
        SetMapAtLook(ShowsOtherSectors());
        TurnOffOverlayFlags(c_omBanishablePanes);
        PositionCommandView(NULL, 1.0f);
    }

	// mdvalley: the func return type has to be explicit now.
    virtual void UpdateCommandView(void)
    {
        assert (CommandCamera(m_cm));
        UpdateCommandPosition();
        if (m_cm == cmExternalLiveBase)
        {
            PlaceLiveView();
            return;
        }

        const Orientation&  myOrientation = m_cameraControl.GetOrientation();
        m_cameraControl.SetPosition(m_positionCommandView + (myOrientation.GetBackward() * m_distanceCommandCamera));
    }

    // Keeps the view on the target that it follows, and inside the sector
    void UpdateCommandPosition()
    {
        IclusterIGC*    pcluster = GetMapCluster();
        assert (pcluster);

        if (!m_pconsoleImage->DrawSelectionBox())
        {
            float   fMin = s_fCommandViewDistanceMin;
            Vector  positionTarget;
            ImodelIGC*  pmodelTarget = trekClient.GetShip()->GetCommandTarget(c_cmdCurrent);
            if (pmodelTarget != NULL)
            {
                if (m_bTrackCommandView)
                {
                    if (pmodelTarget->GetObjectType() == OT_ship)
                        pmodelTarget = ((IshipIGC*)pmodelTarget)->GetSourceShip();

                    if ((pmodelTarget->GetCluster() == pcluster) &&
                        trekClient.GetShip()->CanSee(pmodelTarget))
                    {
                        positionTarget = pmodelTarget->GetPosition();
                        fMin = 5.0f + pmodelTarget->GetRadius() * 2.0f;

                        if (m_distanceCommandCamera < fMin)
                            m_distanceCommandCamera = fMin;

                        m_positionCommandView = positionTarget +
                                                m_displacementCommandView;
                    }
                }
            }
            /*
            else
            {
                GetDefaultPosition(&positionTarget, &fMin);
                if (m_distanceCommandCamera < fMin)
                    m_distanceCommandCamera = fMin;

                m_positionCommandView = positionTarget +
                                        m_displacementCommandView;
            }
            */

            FollowShip(pcluster);

            {
                //No matter what ... never allow displacement over twice the normal max. The free camera is itself as far out as the others look from
                const float most = (m_bFreeCamera ? 3.0f : 2.0f) * s_fCommandViewDisplacementMax;
                float   l2 = m_positionCommandView.LengthSquared();
                if (l2 > most * most)
                    m_positionCommandView *= most / float(sqrt(l2));
            }

            KeepSectorView(pcluster);
        }
    }
