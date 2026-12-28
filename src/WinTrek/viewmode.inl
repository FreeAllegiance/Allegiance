    void SetViewMode(ViewMode vm, bool bForce = false)
    {
        ZDebugOutput("SetViewMode(" + ZString((int)vm) + ")\n");

        //
        // Ignore the set display mode.
        //

        if (m_cm == cmExternalOverride)
            return;

        //
        // Switch the image
        //

        if (vm != m_viewmode)
        {
            debugf("Changing view mode from %d to %d\n", m_viewmode, vm);

            // Closing F3 in flight ends the look. The live hangar goes on with it after docking
            if (vm != vmHangar && m_viewmode == vmCommand && !m_bSwapsLook && !trekClient.GetShip()->GetStation())
                trekClient.LookAtSector(NULL);
            if (m_distanceBeforeLook != 0.0f && !m_bSwapsLook)
            {
                m_distanceCommandCamera = m_distanceBeforeLook;
                m_distanceBeforeLook = 0.0f;
            }

            const bool bFromCommand = m_viewmode == vmCommand;
            const bool bFromLiveBase = IsShowingLiveBase();
            const bool keptBefore = KeepFlightPanels();
            m_viewmode = vm;

            GetConsoleImage()->OnSwitchViewMode();

            // destroy any open popups
            if (!GetPopupContainer()->IsEmpty())
                GetPopupContainer()->ClosePopup(NULL);
            m_pmessageBox = NULL;
            m_pmessageBoxLockdown = NULL;
            GetWindow()->RestoreCursor();

            // kill any mouse capture
            m_pwrapImageTop->RemoveCapture();

			// yp - Your_Persona buttons get stuck patch. aug-03-2006
			// clear the keyboard buttons.
			m_ptrekInput->ClearButtonStates(); //Possibly not needed any more with server side fix.

			// #294 - Turkey / #361 Use different number of chatlines for the loadout screen cos there's less space
			ShowOldChatLines(vm);

            switch (vm)
            {
            case vmHangar:
                m_bLiveBaseFailed = false;
				OpenHangarScreen();
                OnHangarShown();
                if (m_bLiveBase || m_bLiveWindow)
                {
                    SetHangarView(bFromCommand);
                    break;
                }

                // this hangar has no place for the sector that we looked at in flight
                trekClient.LookAtSector(NULL);
                LiveBaseReader::AskToLook(NULL, NULL);

                // reset the current selected cluster
                trekClient.RequestViewCluster(NULL);

                UpdateOverlayFlags();
                {
                    const bool bMapWasOpen = (GetOverlayFlags() & ofSectorPane) != 0;
                    SetCameraMode(cmCockpit);
                    if (IsShowingNewHangar())
                        SetMapInHangar(bMapWasOpen);
                }
                m_pradarImage->SetRadarLOD(RadarImage::c_rlNone);
                break;

            case vmLoadout:
				OpenLoadoutScreen();

                // reset the current selected cluster
                trekClient.RequestViewCluster(NULL);

                UpdateOverlayFlags();
                SetCameraMode(cmCockpit);
                m_pradarImage->SetRadarLOD(RadarImage::c_rlNone);
                break;

            case vmCommand:
                m_turnCommand.Reset();
                SetCameraMode(m_cmPreviousCommand);
                m_idStationInCommand = trekClient.GetShip()->GetStation() ? trekClient.GetShip()->GetStation()->GetObjectID() : NA;
                if (bFromLiveBase && trekClient.GetCluster())
                {
                    // the server shows us this sector already, so nothing else will put the camera in its place
                    PositionCommandView(NULL, 2.0f);
                }
                else if (!trekClient.flyingF() && trekClient.GetCluster())
                {
                    // the view of the sector came before this camera did, as it always does in a training mission. Nothing else will put the
                    // camera in its place: it would look along the plane from where it was last
                    PositionCommandView(NULL, 0.0f);
                }
                m_pwrapImageBackdrop->SetImage(trekClient.GetCluster() ? m_pgroupImage3D : Image::GetEmpty());
                m_pscreen = NULL;
                m_pimageScreen = NULL;
                break;

            case vmCombat:
                assert (trekClient.GetViewCluster() == NULL);
                SetCameraMode(cmCockpit);
                m_pwrapImageBackdrop->SetImage(trekClient.GetCluster() ? m_pgroupImage3D : Image::GetEmpty());
				m_pscreen = NULL;
				m_pimageScreen = NULL;
                break;

            case vmOverride:
                assert(false); // must call OverrideCamera()
                break;

            case vmUI:
                assert(false); // must call screen()
                break;

            default:
                assert(false);
                break;
            }

            const bool keepsNow = KeepFlightPanels();
            const unsigned close = PanelsToCloseOnView(keptBefore, keepsNow);
            OverlayMask panels = 0;
            if (close & c_panelInvest) panels |= ofInvestment;
            if (close & c_panelTeam) panels |= ofTeam | ofExpandedTeam;
            if (close & c_panelScore) panels |= ofGameState;
            TurnOffOverlayFlags(OtherPanes() | panels);

            // The other flight view must not bring back windows from the last flight.
            if (c_bPanelsTogether && close)
            {
                m_voverlaymask[vmCombat] &= ~panels;
                m_voverlaymask[vmCommand] &= ~panels;
            }
            if (keepsNow)
                m_freshPanels = 0;
            UpdateOverlayFlags();

            //
            // if we are transitioning from the override camera or UI stuff,
            // we may be locked down but not displaying the message box.
            //

            if (trekClient.IsLockedDown())
                StartLockDown(trekClient.GetLockDownReason());
        }
    }
