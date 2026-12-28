    void AddWaitingRoomOptions(std::vector<GameOption>& options)
    {
        const char* const c_szRoom = "Waiting room";
        if (CanConfirmReady()) {
            options.push_back(MakeMenuButton(c_szRoom, "I'm ready", "Everyone sees it. The Y key does it too", "Ready", idmReady));
            options.back().chKey = 'Y'; // the server's messages say "Press Esc, then Y"
        }
        if (CanStartMatch())
            options.push_back(MakeMenuButton(c_szRoom, "Start the match", "", "Start", idmStartMatch));
        if (IsGameSetupOpen())
            options.push_back(MakeMenuButton(c_szRoom, "Back to the waiting room", "", "Go back", idmLeaveGameSetup));
        else if (CanOpenGameSetup())
            options.push_back(MakeMenuButton(c_szRoom, "Game setup", "Map, teams and rules", "Open", idmGameSetup));
        if (CanVolunteer())
            options.push_back(MakeMenuButton(c_szRoom, "I'll command", "Lead a team in this match", "Volunteer", idmVolunteer));
        if (IsWaitingToPlay())
            options.push_back(MakeMenuButton(c_szRoom, "I won't command", "", "Decline", idmDecline));
        if (CanReturnToHangar())
            options.push_back(MakeMenuButton(c_szRoom, "Pick another ship", "", "Hangar", idmHangar));
        if (IsWaitingToPlay()) {
            // the lines with the teams have lists of their own
            TRef<MenuLines> pteams = new MenuLines();
            AddTeamItems(pteams);
            for (const auto& line : pteams->m_lines) {
                TRef<MenuLines> plist = new MenuLines();
                AddPickItems(plist, line.first);
                AddLines(options, c_szRoom, line.second, *plist, "Choose", line.first == idmYourTeam ? "Asks to play on this team in the next match"
                    : line.first == idmJoinFriend ? "Asks to play on the team that this player picks" : "You decide who plays on your team in the next match");
            }
        }
    }

    HudCardHost m_cardHost{ [this](HudPart* ppart) { ShowHudCard(ppart); } };

    GameOption MakePartLook(int i)
    {
        return MakeChoice("Graphics", c_hudPartLooks[i].szName, "In the Modern HUD style",
            [this, i]() { return std::string(IsModernHUD() ? PartLookText(m_vpartLook[i]) : "As HUD style"); },
            [this, i]() { if (IsModernHUD()) CyclePartLook((HudStylePart)i); });
    }

    GameOption MakeTargetSwitch()
    {
        return MakeMenuSwitch(c_bHudGroups ? "HUD style" : "Graphics", "Target in cockpit",
            "Show the target outside the command view", idmToggleTargetHUD, [this]() { return m_pboolTargetHUD->GetValue(); });
    }

    void ShowHudOptions()
    {
        if (!ShowEscapeMenu(c_bHudGroups ? "HUD style" : "Graphics"))
            ShowClassicMenu();
    }

    GameOption MakeBarsSwitch()
    {
        return MakeMenuSwitch("HUD style", "Round bars", "", idmToggleCenterHUD,
            [this]() { return m_pboolCenterHUD->GetValue(); });
    }

    void ShowHudTable()
    {
        UiEngine* puiEngine = GetNewLook();
        if (!puiEngine)
            puiEngine = GetMenuEngine();
        if (puiEngine) {
            const bool bLiveHangar = !m_pUseOldBaseUi->GetValue() && GetChosenHangarView() == HangarView::LiveSector;
            TRef<IPopup> ppopup = CreateHudTablePopup(*puiEngine, HudPart::ViewParts(), IsModernHUD(), bLiveHangar,
                MakeTargetSwitch(), MakeBarsSwitch(), m_cardHost.fnOpen, [this]() { ShowHudOptions(); }, [this](int style) {
                    if (!Training::IsTraining() && (style != hudModern || c_bModernHudInMenu || m_bStartedModernHUD)
                        && m_pnumberStyleHUD->GetValue() != float(style)) {
                        m_pnumberStyleHUD->SetValue(float(style));
                        if (m_pitemStyleHUD != NULL)
                            m_pitemStyleHUD->SetString(GetStyleHUDMenuString());
                        SavePreference("StyleHUD", HudStyleSetting(style));
                        // Let the parts pick up the new style before listing them.
                        const auto view = GetViewMode();
                        const Time frame = m_timeLastFrame;
                        GetWindow()->GetTimer()->AddSink(new CallbackSink([this, view, frame]() {
                            if (GetViewMode() != view || !GetPopupContainer()->IsEmpty())
                                return false;
                            if (m_timeLastFrame == frame)
                                return true;
                            ShowHudTable();
                            return false;
                        }), 0.001f);
                        return;
                    }
                    ShowHudTable();
                });
            if (ppopup) {
                OpenPopup(ppopup, Point(0, 0));
                return;
            }
        }
        ShowHudOptions();
    }

    void ShowHudCard(HudPart* ppart)
    {
        UiEngine* puiEngine = GetNewLook();
        if (!puiEngine)
            puiEngine = GetMenuEngine();
        if (!puiEngine)
            return;
        const bool bLiveHangar = !m_pUseOldBaseUi->GetValue() && GetChosenHangarView() == HangarView::LiveSector;
        TRef<IPopup> ppopup = CreateHudCardPopup(*puiEngine, ppart, ppart->GetName(), ppart->GetCardScreen(), bLiveHangar,
            [this](int i) { return IsModernHUD() && !Training::IsTraining() ? MakePartLook(i) : GameOption(); },
            [this](int part, int style) {
                m_vpartLook[part] = style;
                SavePreference(c_hudPartLooks[part].szSetting, HudStyleSetting(style));
            }, MakeTargetSwitch(), MakeBarsSwitch(), [this]() {
                if (c_bHudTable)
                    ShowHudTable();
                else
                    ShowHudOptions();
            });
        if (ppopup)
            OpenPopup(ppopup, Point(0, 0));
    }

#ifdef HELIUM_LOCALTEAM_H
    static const char* PaintKey(int slot)
    {
        static const char* keys[] = {
            "Ui.TeamPaint0", "Ui.TeamPaint1", "Ui.TeamPaint2", "Ui.TeamPaint3", "Ui.TeamPaint4", "Ui.TeamPaint5"
        };
        return keys[slot];
    }

    static TeamPaint ReadTeamPaint()
    {
        static const auto settings = []() {
            std::array<TRef<SimpleModifiableValue<float>>, 6> values;
            const TeamPaint start = StartTeamPaint();
            for (int i = 0; i < 6; ++i)
                values[i] = GetConfiguration()->GetInt(PaintKey(i), start[i]);
            return values;
        }();
        TeamPaint paint;
        for (int i = 0; i < 6; ++i)
            paint[i] = (int)settings[i]->GetValue();
        return paint;
    }

    static TeamPaint CurrentPaint()
    {
        const TeamPaint paint = ReadTeamPaint();
        return PaintFits(paint) ? paint : StartTeamPaint();
    }

    static int CurrentTeamSet()
    {
        static auto setting = GetConfiguration()->GetInt("Ui.TeamSet", 0);
        return (int)setting->GetValue();
    }

    static int ReadTeamColor(int side)
    {
        if (!trekClient.GetShip() || !GetConfiguration())
            return -1;
        const int set = CurrentTeamSet();
        if (c_bDoorColors && set == 3)
            return AccessibleColor(side, trekClient.GetSideID());
        if (c_bTeamEdit && set == 2)
            return EditedColor(ReadTeamPaint(), set, side, trekClient.GetSideID());
        return ReadyTeamColor(set, side, trekClient.GetSideID());
    }

    bool m_bTeamReader = c_bTeamSets && (LocalTeamReader() = &ReadTeamColor);

    int GetTeamSet()
    {
        const int set = CurrentTeamSet();
        if (!c_bDoorColors && set == 3)
            return 0;
        return !c_bTeamEdit && set == 2 ? 0 : set;
    }

    void SetTeamSet(int next)
    {
        SavePreference("Ui.TeamSet", (DWORD)next);
    }

    static const char* PaintSlotName(int slot)
    {
        static const char* names[] = {
            "Your team", "Other team 1", "Other team 2", "Other team 3", "Other team 4", "Other team 5"
        };
        static const char* letters[] = {
            "A Your team", "B Other team 1", "C Other team 2", "D Other team 3", "E Other team 4", "F Other team 5"
        };
        return c_bDoorColors ? letters[slot] : names[slot];
    }

    static int PaintIndex(int rgb)
    {
        for (int i = 0; i < 7; ++i)
            if (VividColor(i) == rgb)
                return i;
        return -1;
    }

    static std::string PaintName(int rgb)
    {
        static const char* names[] = { "Yellow", "Blue", "Orange", "Green", "Violet", "Red", "White" };
        const int i = PaintIndex(rgb);
        if (i >= 0)
            return names[i];
        char hex[8];
        sprintf_s(hex, "#%06X", (unsigned)rgb);
        return hex;
    }

    bool UsePaint(int slot, int rgb)
    {
        const TeamPaint saved = ReadTeamPaint();
        const bool valid = PaintFits(saved);
        const TeamPaint next = PickPaint(valid ? saved : StartTeamPaint(), slot, rgb);
        if (next[slot] != rgb)
            return false;
        for (int i = 0; i < 6; ++i)
            if (!valid || next[i] != saved[i])
                SavePreference(PaintKey(i), (DWORD)next[i]);
        SetTeamSet(2);
        return true;
    }

    struct PaintDraft
    {
        int slot = 0;
        int bytes[3];
        bool refused = false;

        void Load(int next)
        {
            slot = next;
            const int rgb = CurrentPaint()[slot];
            bytes[0] = rgb >> 16;
            bytes[1] = (rgb >> 8) & 255;
            bytes[2] = rgb & 255;
            refused = false;
        }
    };

    void AddPaintOptions(std::vector<GameOption>& options)
    {
        auto draft = std::make_shared<PaintDraft>();
        draft->Load(0);
        const char* help = "My own set. Choose a color or mix below.";
        for (int i = 0; i < 6; ++i) {
            const char* rowHelp = c_bDoorColors && i == 0 ? "My own set. Also the OUT door color."
                : c_bDoorColors && i == 1 ? "My own set. Also the IN door color." : help;
            options.push_back(MakeChoice("Graphics", PaintSlotName(i), rowHelp,
                [i]() { return PaintName(CurrentPaint()[i]); },
                [this, draft, i]() {
                    const int index = PaintIndex(CurrentPaint()[i]);
                    for (int n = 1; n <= 7; ++n)
                        if (UsePaint(i, VividColor((index + n) % 7)))
                            break;
                    draft->Load(i);
                }));
        }
        options.push_back(MakeChoice("Graphics", "+ Mix for", help,
            [draft]() { return std::string(PaintSlotName(draft->slot)); },
            [draft]() { draft->Load((draft->slot + 1) % 6); }));
        const char* channels[] = { "Red", "Green", "Blue" };
        for (int i = 0; i < 3; ++i) {
            GameOption slider = MakeSlider("Graphics", channels[i], help,
                [draft, i]() { return draft->bytes[i] / 255.0f; },
                [draft, i](float value) { draft->bytes[i] = PaintByte(value); });
            slider.fnText = [draft, i]() { return std::to_string(draft->bytes[i]); };
            options.push_back(slider);
        }
        GameOption use = MakeButton("Graphics", "Use this color", "Use different colors. Black is hidden.", "Use",
            [this, draft]() {
                const int rgb = MixPaint(draft->bytes[0], draft->bytes[1], draft->bytes[2]);
                draft->refused = !UsePaint(draft->slot, rgb);
            }, false);
        use.fnText = [draft]() { return std::string(draft->refused ? "Too close" : "Use"); };
        options.push_back(use);
    }

    int CurrentDoorMode()
    {
        return (int)LoadPreference("Ui.DoorMode", (DWORD)0);
    }

    void AddDoorOptions(std::vector<GameOption>& options)
    {
        options.push_back(MakeChoice("Graphics", "Keep these colors apart", "Base doors say OUT and IN.",
            [this]() {
                static const char* names[] = { "Off", "Red and green", "Blue and yellow", "All colors", "My own set" };
                const int mode = CurrentDoorMode();
                return std::string(names[mode >= 0 && mode <= 4 ? mode : 0]);
            },
            [this]() {
                const int mode = CurrentDoorMode();
                SavePreference("Ui.DoorMode", (DWORD)(mode >= 0 && mode < 4 ? mode + 1 : 0));
            }));
    }

    void AddTeamColors(std::vector<GameOption>& options)
    {
        options.push_back(MakeChoice("Graphics", "Team colors", "Only your own screen changes.",
            [this]() {
                const int set = GetTeamSet();
                return std::string(set == 3 ? "Color-blind" : set == 2 ? "My own set" : set == 1 ? "Vivid" : "Classic");
            },
            [this]() {
                const int next = NextAccessibleSet(GetTeamSet());
                SetTeamSet(next);
                if (next == 3 && CurrentDoorMode() == 0)
                    SavePreference("Ui.DoorMode", (DWORD)1);
            }));
        if (c_bTeamEdit)
            AddPaintOptions(options);
    }
#endif

    void AddGraphicsOptions(std::vector<GameOption>& options)
    {
        const char* const c_szGraphics = "Graphics";
        if (c_bHudTable)
            options.push_back(MakeButton(c_bHudGroups ? "HUD style" : c_szGraphics, "Your screen",
                "Size and see-through for all parts", "Open", [this]() { ShowHudTable(); }));
        options.push_back(MakeMenuChoice(c_szGraphics, "HUD style", "The flying screen: six older looks, and Modern", idmStyleHUD, &TrekWindowImpl::GetStyleHUDMenuString));
        // Each part of it by itself. In an older style they all have that one, and a click changes nothing.
        for (int i = 0; i < (int)HudStylePart::Count; ++i)
            options.push_back(MakePartLook(i));
        if (c_bCardLook)
            options.push_back(MakeTargetSwitch());
        if (c_bHudOnOff)
            options.push_back(MakeSwitch(c_szGraphics, "The original's eye", "A small amber eye while an enemy sees you",
                []() { return !HudPart::IsPartOff("eye", HudScreen::Flight); },
                []() { HudPart::SetPartOff("eye", HudScreen::Flight, !HudPart::IsPartOff("eye", HudScreen::Flight)); }));
        options.push_back(MakeButton(c_szGraphics, "Transparency", "", "Open", [this]() { OpenTransparency(); }));
        if (CanHaveShipViews())
            options.push_back(MakeMenuChoice(c_szGraphics, "Your ship while you look", "At another sector: in a window, only its bars, or large", idmShipView, &TrekWindowImpl::GetShipViewMenuString));
        GameOption screen = MakeChoice(c_szGraphics, "Screen", "", [this]() { return std::string(GetFullscreen() ? "Full screen" : "Window"); }, [this]() { SetFullscreen(!GetFullscreen()); });
        screen.bReopens = true;
        options.push_back(screen);
        GameOption colors = MakeMenuChoice(c_szGraphics, "Colors", "Of the new screens", idmOriginalColors, &TrekWindowImpl::GetOriginalColorsMenuString);
        colors.bReopens = true;
        options.push_back(colors);
        options.push_back(MakeMenuChoice(c_szGraphics, "Smooth edges", "Antialiasing", idmAA, &TrekWindowImpl::GetAAString));
        options.push_back(MakeMenuChoice(c_szGraphics, "Wait for the screen (VSync)", "Stops tearing, in full screen", idmVsync, &TrekWindowImpl::GetVsyncString));
        options.push_back(MakeMenuChoice(c_szGraphics, "Texture size", "Larger is sharper ships and bases", idmMaxTextureSize, &TrekWindowImpl::GetMaxTextureSizeMenuString));
        options.push_back(MakeButton(c_szGraphics, "Brighter", "", "Brighter", [this]() { GetEngine()->SetGammaLevel(GetEngine()->GetGammaLevel() * 1.03f); }, false));
        options.push_back(MakeButton(c_szGraphics, "Darker", "", "Darker", [this]() { GetEngine()->SetGammaLevel(GetEngine()->GetGammaLevel() / 1.03f); }, false));
        for (const bool bLarger : { true, false }) {
            GameOption size = MakeButton(c_szGraphics, bLarger ? "Higher resolution" : "Lower resolution", std::string((PCC)GetResolutionString()) + ". Changes in full screen", bLarger ? "Higher" : "Lower",
                [this, bLarger]() { ChangeFullscreenSize(bLarger); });
            size.bReopens = true;
            options.push_back(size);
        }
        options.push_back(MakeMenuSwitch(c_szGraphics, "Background", "Space around the sector", idmToggleEnvironment, [this]() { return m_pwrapImageEnvironment->GetImage() == m_pimageEnvironment; }));
        options.push_back(MakeMenuSwitch(c_szGraphics, "Posters", "Planets and nebulas far away", idmTogglePosters, [this]() { return m_pwrapImagePosters->GetImage() != Image::GetEmpty(); }));
        if (IsModernHUD())
            options.push_back(MakeChoice(c_szGraphics, "Skies and rocks", "Planets, clouds and asteroid ground. New at the next start",
                []() { return std::string(GetConfiguration()->GetBoolValue("Graphics.ModernSkies", true) ? "Modern" : "Classic"); },
                []() { GetConfiguration()->SetBoolValue("Graphics.ModernSkies", !GetConfiguration()->GetBoolValue("Graphics.ModernSkies", true)); }));
        options.push_back(MakeMenuSwitch(c_szGraphics, "Stars", "", idmToggleStars, [this]() { return m_pwrapImageStars->GetImage() != Image::GetEmpty(); }));
        options.push_back(MakeMenuChoice(c_szGraphics, "Debris", "Specks that show how fast you fly", idmToggleDebris, &TrekWindowImpl::GetDebrisMenuString));
        options.push_back(MakeMenuChoice(c_szGraphics, "Smoke and particles", "", idmToggleSmoke, &TrekWindowImpl::GetSmokeMenuString));
        options.push_back(MakeMenuSwitch(c_szGraphics, "Engine trails", "", idmToggleTrails, []() { return ThingGeo::GetShowTrails() != 0; }));
        options.push_back(MakeMenuSwitch(c_szGraphics, "Blinking lights", "Strobes on ships and bases", idmToggleStrobes, []() { return ThingGeo::GetShowLights() != 0; }));
        options.push_back(MakeMenuSwitch(c_szGraphics, "Lens flare", "", idmToggleLensFlare, [this]() { return m_bLensFlare; }));
        options.push_back(MakeMenuSwitch(c_szGraphics, "Light from two sides", "", idmToggleBidirectionalLighting, [this]() { return m_bBidirectionalLighting; }));
        options.push_back(MakeMenuChoice(c_szGraphics, "Marker colors", "Around ships and bases", idmModernMarkerColors, &TrekWindowImpl::GetModernMarkerColorsMenuString));
        if (IsModernHUD())
            options.push_back(MakeMenuChoice(c_szGraphics, "Chat and map in flight", "", idmModernChatAndMap, &TrekWindowImpl::GetModernChatAndMapMenuString));
        options.push_back(MakeHudSizeOption(HudMiddle::RoundBars, c_szGraphics, "Size of the round bars", "Fuel, ammo, energy, armor and shield around the crosshair"));
        options.push_back(MakeHudSizeOption(HudMiddle::AimingMark, c_szGraphics, "Size of the aiming mark", "The crosshair, and the marks that show where to shoot"));
        options.push_back(MakeButton(c_szGraphics, "Places of the HUD", "Puts every part back where it started, pins it and switches it on again", "Put back", []() { HudPart::PutAllBack(); }, false));
        GameOption menu = MakeMenuChoice(c_szGraphics, "Escape menu", "Shift+Escape opens the classic one at any time", idmEscapeMenu, &TrekWindowImpl::GetEscapeMenuMenuString);
        menu.bCloses = true;
        options.push_back(menu);
        GameOption home = MakeMenuChoice(c_szGraphics, "Home screen", "Classic brings back the old menus too", idmOldUi, &TrekWindowImpl::GetOldUiMenuString);
        home.bCloses = true;
        options.push_back(home);
        options.push_back(MakeMenuChoice(c_szGraphics, "Hangar", "", idmNewBaseUi, &TrekWindowImpl::GetNewBaseUiMenuString));
        options.push_back(MakeMenuChoice(c_szGraphics, "View in the new hangar", "", idmLiveBase, &TrekWindowImpl::GetLiveBaseMenuString));
        options.push_back(MakeMenuChoice(c_szGraphics, "Map in the new hangar", "", idmModernMap, &TrekWindowImpl::GetModernMapMenuString));
        options.push_back(MakeMenuSwitch(c_szGraphics, "Other sectors in F3", "A click on the map in F3 shows that sector while you fly on", idmOtherSectors, [this]() { return m_pOtherSectors->GetValue(); }));
        options.push_back(MakeMenuSwitch(c_szGraphics, GetZonesName(),
            c_bFlatFog ? "What your side can scan, as see-through shapes above the lit ground. The same switch as in the Show row of F3. Off when the game starts"
                       : "What your team's radar covers, as a see-through space. Off: flat light. Needs the switch above",
            idmRadarIn3D, [this]() { return ZonesLineIsOn(m_pRadarIn3D->GetValue(), { ShowsScanZones() }); }));
        options.push_back(MakeMenuChoice(c_szGraphics, "Pictures in the new loadout", "", idmModernParts, &TrekWindowImpl::GetModernPartsMenuString));
        options.push_back(MakeMenuChoice(c_szGraphics, "Ship list in the new loadout", "", idmModernShips, &TrekWindowImpl::GetModernShipsMenuString));
        options.push_back(MakeMenuChoice(c_szGraphics, "Buy button in the new loadout", "", idmModernBuy, &TrekWindowImpl::GetModernBuyMenuString));
        options.push_back(MakeMenuChoice(c_szGraphics, "Balance buttons of the team screen", "", idmModernTeams, &TrekWindowImpl::GetModernTeamsMenuString));
        if (c_bPartCard) {
            for (const auto& ppart : HudPart::CardParts()) {
                const HudScreen screen = ppart->GetCardScreen();
                const unsigned box = ppart->CardBoxId();
                options.push_back(MakeButton(c_bHudGroups ? "HUD style" : c_szGraphics, "Adjust " + ppart->GetCardTitle(),
                    "Size and pin this part", "Open", [ppart, screen, box]() {
                        if (ppart->GetCardScreen() == screen && ppart->CardBoxId() == box)
                            ppart->OpenCard();
                    }));
            }
        }
#ifdef HELIUM_LOCALTEAM_H
        if (c_bTeamSets)
            AddTeamColors(options);
        if (c_bDoorColors)
            AddDoorOptions(options);
#endif
    }

    void AddGameOptions(std::vector<GameOption>& options)
    {
        const char* const c_szGame = "Game and chat";
        options.push_back(MakeMenuSwitch(c_szGame, "Give found cash to the commander", "Off: you keep it for ship upgrades", idmToggleContributeLoot, [this]() { return m_pContributeLoot->GetValue(); }));
        options.push_back(MakeMenuSwitch(c_szGame, "Cash setting in the hangar", "Shows the same choice there", idmLootSettingPlace, [this]() { return m_pLootSettingInHangar->GetValue(); }));
        options.push_back(MakeMenuSwitch(c_szGame, "Start in the chase view", "Behind the ship. Off: in the cockpit", idmToggleStickyChase, [this]() { return m_bPreferChaseView; }));
        options.push_back(MakeMenuChoice(c_szGame, "Chat text size", "", idmCycleChatSize, &TrekWindowImpl::GetChangeChatSizeMenuString));
        GameOption chatLines = MakeSlider(c_szGame, "Lines of chat", "From 1 to 20. The older HUD styles show up to 10",
            [this]() { return (GetChatLines() - c_cChatLinesMin) / (float)(c_cChatLinesMax - c_cChatLinesMin); },
            [this](float value) {
                const int cLines = c_cChatLinesMin + (int)(value * (c_cChatLinesMax - c_cChatLinesMin) + 0.5f);
                if (cLines != GetChatLines())
                    ShowChatLines(cLines, true);
            });
        chatLines.fnText = [this]() { return std::to_string(GetChatLines()); };
        options.push_back(chatLines);
        options.push_back(MakeMenuSwitch(c_szGame, "Hide swearing", "", idmToggleCensorChats, []() { return CensorDisplay() != 0; }));
        options.push_back(MakeMenuSwitch(c_szGame, "Hide chat sent to everyone", "Chat of your team still shows", idmFilterChatsToAll, []() { return trekClient.FilterChatsToAll() != 0; }));
        options.push_back(MakeMenuSwitch(c_szGame, "Mute voice commands", "", idmFilterQuickComms, []() { return trekClient.FilterQuickComms() != 0; }));
        options.push_back(MakeMenuSwitch(c_szGame, "Hide unknown voice commands", "", idmFilterUnknownChats, []() { return trekClient.FilterUnknownChats() != 0; }));
        options.push_back(MakeChoice(c_szGame, "Chat from the waiting room", "While you play",
            [this]() {
                const std::string strText = (PCC)GetFilterLobbyChatsMenuString();
                return std::string(strText.compare(0, 5, "Don't") == 0 ? "Show" : strText.find("PMs") != std::string::npos ? "Hide all" : "Only to me");
            },
            [this]() { DoMenuCommand(idmFilterLobbyChats); }));

#ifdef STEAM_APP_ID
        // as in the old menu: only before connecting to the lobby
        if (m_availableSteamClans.GetAvailableCallsignTags()->GetCount() > 0 && (m_screen == ScreenIDSplashScreen || m_screen == ScreenIDIntroScreen || m_screen == ScreenIDZoneClubScreen)) {
            std::string strNow = "None";
            if (m_currentCallsignTag.m_steamGroupID > 0)
                strNow = (PCC)m_currentCallsignTag.Render(trekClient.GetSavedCharacterName());
            options.push_back(MakeHeading(c_szGame, "Squad tag: " + strNow, "Before your name. It can be changed until you go online"));
            TRef<MenuLines> ptags = new MenuLines();
            AddAvailablePlayerTagsToMenu((IMenu*)ptags);
            for (const auto& line : ptags->m_lines)
                if (line.first != 0)
                    options.push_back(MakeMenuButton(c_szGame, line.first == idmCallsignTagNone ? "No tag" : line.second,
                        line.first == idmCallsignTagNone ? "Your name stands alone" : "Puts this tag before your name", "Use", line.first));
            const ZString tokens = m_currentCallsignTag.GetAvailableTokens();
            for (int i = 0; i < tokens.GetLength(); i++)
                if (tokens[i] != m_currentCallsignTag.m_callsignToken[0])
                    options.push_back(MakeMenuButton(c_szGame, std::string("Officer mark ") + tokens[i], "Adds this mark to your squad tag", "Add", idmToken0 + i));
        }
#endif
        if (c_bResetLines)
            AddResetLines(options);
    }

    ResetUndo m_resetUndo;

    bool ReadResetKeys(const char* file, ControlMap& map)
    {
        if (!ReadGameControls(file, map))
            return false;
        TRef<INameSpace> ns = GetModeler()->GetNameSpace(file, false);
        if (!ns) return false;
        GetModeler()->UnloadNameSpace(ns);
        if (!ns->FindList("keyCommandMap") || !ns->FindList("buttonCommandMap")) return false;
        // LoadMap also reads the older axis list, with roll and throttle exchanged.
        if (!ns->FindList("numericValuesNew")) {
            TRef<IObjectList> axes = ns->FindList("numericValues");
            if (!axes) return false;
            axes->GetFirst();
            for (int i = 0; i < c_cControlAxes && axes->GetCurrent(); ++i, axes->GetNext()) {
                TRef<IObjectPair> pair; CastTo(pair, axes->GetCurrent());
                int value = (int)::GetNumber(pair->GetSecond());
                SetAxisFromFile(map, i, (int)::GetNumber(pair->GetFirst()), value == 2 ? 3 : value == 3 ? 2 : value);
            }
        }
        return true;
    }

    bool WriteResetKeys(const std::string& path, const ControlMap& map)
    {
        const std::string next = path + ".new", saved = path + ".rollback", text = WriteControlFile(map);
        FILE* file = fopen(next.c_str(), "wb");
        if (!file) return false;
        bool ok = fwrite(text.data(), 1, text.size(), file) == text.size();
        if (fclose(file) != 0 || !ok) return false;
        // Keep the actual file until the new map is live, also on Undo.
        const bool copied = ::CopyFileA(path.c_str(), saved.c_str(), FALSE) != FALSE;
        if (!copied && ::GetLastError() != ERROR_FILE_NOT_FOUND) return false;
        if (!::MoveFileExA(next.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING)) {
            if (copied) ::DeleteFileA(saved.c_str());
            return false;
        }
        // LoadMap clears the live keys before looking for these lists. Check its cached namespace first.
        TRef<INameSpace> ns = GetModeler()->GetNameSpace(INPUTMAP_FILE, false);
        if (ns && ns->FindList("keyCommandMap") && ns->FindList("buttonCommandMap") &&
            ns->FindList("numericValuesNew") && m_ptrekInput->LoadMap(INPUTMAP_FILE)) {
            if (copied) ::DeleteFileA(saved.c_str());
            return true;
        }
        GetModeler()->UnloadNameSpace(ZString(INPUTMAP_FILE));
        ns = NULL;
        const bool restored = copied ? ::MoveFileExA(saved.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) : ::DeleteFileA(path.c_str());
        if (!restored || !m_ptrekInput->LoadMap(copied ? INPUTMAP_FILE : DEFAULTINPUTMAP_FILE))
            debugf("Could not restore the input map\n");
        return false;
    }

    bool PrepareResetKeys(ResetChange& change, ResetChange& before)
    {
        const std::string path = std::string((PCC)GetModeler()->GetArtPath()) + "\\" INPUTMAP_FILE ".mdl";
        ControlMap usual, old;
        if (!ReadResetKeys(DEFAULTINPUTMAP_FILE, usual)) return false;
        WIN32_FILE_ATTRIBUTE_DATA info;
        if (!::GetFileAttributesExA(path.c_str(), GetFileExInfoStandard, &info))
            return ::GetLastError() == ERROR_FILE_NOT_FOUND;
        if (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY || (!info.nFileSizeHigh && info.nFileSizeLow < 4))
            return false;
        if (!ReadResetKeys(INPUTMAP_FILE, old)) return false;
        if (!(old == usual)) {
            change.keys = [this, path, usual]() { return WriteResetKeys(path, usual); };
            before.keys = [this, path, old]() { return WriteResetKeys(path, old); };
        }
        return true;
    }

    void AddResetLines(std::vector<GameOption>& options)
    {
        ResetLines reset;
        reset.undo = &m_resetUndo;
        if (c_bGroupReset)
            reset.prepareKeys = [this](ResetChange& change, ResetChange& before) { return PrepareResetKeys(change, before); };
        for (int i = 0; i < (int)options.size(); ++i) {
            const auto& option = options[i];
            if (option.strSection != "Sound" && option.strSection != "Controls" && option.strSection != "Game and chat")
                continue;
            const auto& name = option.strName;
            const ResetStart start = GetLineStart(name);
            if (start.label.empty())
                continue;
            auto press = option.fnPress;
            auto cycle = [&](std::function<double()> read, int limit) {
                reset.lines[i] = { start, read, [read, press, limit](double value) {
                    double now = read();
                    for (int n = 0; n < limit && now != value; ++n) {
                        press();
                        const double next = read();
                        if (next == now)
                            break;
                        now = next;
                    }
                } };
            };
            if (option.kind == OptionKind::Switch) {
                const auto on = option.fnIsOn;
                reset.lines[i] = { start, on, [this, on, press, name](double value) {
                    if (on() == (value != 0))
                        return;
                    press();
                    // These start false and toggle on a false preference.
                    if (name == "Hide chat sent to everyone")
                        SavePreference("FilterChatsToAll", (DWORD)!value);
                    if (name == "Mute voice commands")
                        SavePreference("FilterQuickComms", (DWORD)!value);
                } };
            } else if (option.kind == OptionKind::Slider) {
                // Correct any rounding left by the delta before the gain is saved as a whole number.
                auto slider = [&](auto number, void (TrekWindowImpl::*adjust)(float)) {
                    reset.lines[i] = { start, [number]() { return number->GetValue(); }, [this, number, adjust](double value) {
                        for (int n = 0; n < 2 && number->GetValue() != (float)value; ++n)
                            (this->*adjust)((float)value - number->GetValue());
                    } };
                };
                if (name == "Sound effects") slider(m_pnumSFXGain, &TrekWindowImpl::AdjustSFXVolume);
                if (name == "Voices") slider(m_pnumVoiceOverGain, &TrekWindowImpl::AdjustVoiceOverVolume);
                if (name == "Mouse speed") slider(m_pnumMouseSens, &TrekWindowImpl::AdjustMouseSens);
                if (name == "Force feedback strength") slider(m_pnumFFGain, &TrekWindowImpl::AdjustFFGain);
                if (name == "Lines of chat")
                    reset.lines[i] = { start, [this]() { return GetChatLines(); }, [this](double value) { ShowChatLines((int)value, true); } };
            } else if (option.kind == OptionKind::Choice) {
                if (name == "Sound quality")
                    cycle([this]() {
                        switch (m_soundquality) {
                        case ISoundEngine::minQuality: return 0;
                        case ISoundEngine::midQuality: return 1;
                        case ISoundEngine::maxQuality: return 2;
                        default: return -1;
                        }
                    }, 3);
                if (name == "Sound system") cycle([this]() { return m_bUseDSound8; }, 1);
                if (name == "Mouse acceleration") cycle([this]() { return m_iMouseAccel; }, 3);
                if (name == "Throttle delay") cycle([this]() { return m_iWheelDelay; }, 5);
                if (name == "Mouse and keys on the map")
                    cycle([this]() { return m_lookSharing != lookAsToday ? m_lookSharing : m_lookSharingAway; }, 3);
                if (name == "Chat text size") {
                    press = [this]() { CycleChatSize(); }; // updates the pane and preference
                    cycle([this]() { return m_pchatSize->GetValue(); }, 3);
                }
                if (name == "Dead zone of a joystick")
                    reset.lines[i] = { start, []() { return std::round(g_fJoystickDeadZone * 100); },
                        [this](double value) { SetDeadzone((DWORD)value); } };
                if (name == "Chat from the waiting room")
                    reset.lines[i] = { start, []() { return trekClient.FilterLobbyChats(); }, [this](double value) {
                        trekClient.FilterLobbyChats((DWORD)value);
                        SavePreference("FilterLobbyChats", (DWORD)value);
                    } };
            }
        }
        if (c_bResetDisplay)
            AddDisplayResets(options, reset);
        GameOption carrier;
        carrier.fnPress = reset;
        options.push_back(carrier);
    }

    void AddDisplayResets(std::vector<GameOption>& options, ResetLines& reset)
    {
        const bool wine = IsWine();
        const WinPoint size = GetFullscreenSize();
        ScreenMode target, previous;
        for (const auto& mode : GetScreenSizes()) {
            if (mode.width == 1366 && mode.height == 768)
                target = mode;
            if ((int)mode.width == size.X() && (int)mode.height == size.Y() && (int)mode.refreshRate == g_DX9Settings.m_refreshrate)
                previous = mode;
        }

        auto bind = [&](int i, const GameOption& option) {
            const auto& name = option.strName;
#ifdef HELIUM_LOCALTEAM_H
            if (c_bDoorColors && option.strSection == "Graphics" && name == "Keep these colors apart") {
                reset.lines[i] = { ResetStart{0, "Off"}, [this]() { return CurrentDoorMode(); },
                    [this](double value) { SavePreference("Ui.DoorMode", (DWORD)(int)value); } };
                return;
            }
            if (c_bTeamSets && name == "Team colors") {
                reset.lines[i] = { ResetStart{0, "Classic"}, [this]() { return GetTeamSet(); },
                    [this](double value) { SetTeamSet((int)value); } };
                return;
            }
            if (c_bTeamEdit && option.strSection == "Graphics") {
                for (int slot = 0; slot < 6; ++slot) {
                    if (name != PaintSlotName(slot))
                        continue;
                    const int rgb = StartTeamPaint()[slot];
                    ResetLine& line = reset.lines[i];
                    line.start = { (double)rgb, PaintName(rgb) };
                    line.read = [slot]() { return ReadTeamPaint()[slot]; };
                    line.write = [this, slot](double value) { SavePreference(PaintKey(slot), (DWORD)(int)value); };
                    // Only the single arrow needs to fit alongside the other five.
                    line.masked = [slot, rgb]() {
                        TeamPaint paint = ReadTeamPaint();
                        paint[slot] = rgb;
                        return !PaintFits(paint);
                    };
                    return;
                }
            }
#endif
            const auto start = GetDisplayStart(name, wine, target.width && previous.width);
            if (start.label.empty())
                return;
            ResetLine line;
            line.start = { start.value, start.label };
            line.places = start.places;
            auto cycle = [&](std::function<double()> read, std::function<void()> press, int limit = 1) {
                line.read = read;
                line.write = [read, press, limit](double value) {
                    for (int step = 0; step < limit && read() != value; ++step)
                        press();
                };
            };
            auto choice = [&](auto setting, ResetOrder order = ResetOrder::Ordinary) {
                cycle([setting]() { return setting->GetValue(); }, option.fnPress);
                line.order = order;
            };
            if (option.kind == OptionKind::Switch)
                cycle(option.fnIsOn, option.fnPress);
            if (name == "Debris")
                cycle([this]() { return m_debrisDensity->GetValue(); }, [this]() { ToggleDebris(); }, 4);
            if (name == "Smoke and particles")
                line = { line.start, []() { return ThingGeo::GetShowSmoke(); }, [this](double value) {
                    ThingGeo::SetPerformance(false);
                    SetSmoke((DWORD)value);
                    SavePreference("SmokeEffects", (DWORD)value);
                } };
            if (name == "Brighter" || name == "Darker") {
                line = { line.start, [this]() { return GetEngine()->GetGammaLevel(); }, [this](double value) {
                    ZString gamma((float)value, 0, 9);
                    SetGamma(gamma);
                } };
                line.second = name == "Darker";
            }
            if (name == "Higher resolution" || name == "Lower resolution") {
                line.read = [this]() {
                    const WinPoint size = GetFullscreenSize();
                    return size.X() * 10000 + size.Y();
                };
                line.write = [this, target](double) { SetFullscreenSize(Vector(target.width, target.height, target.refreshRate)); };
                line.remember = [this, previous]() -> ResetWriter {
                    const WinPoint now = GetFullscreenSize();
                    if ((int)previous.width != now.X() || (int)previous.height != now.Y() || (int)previous.refreshRate != g_DX9Settings.m_refreshrate)
                        return {};
                    return [this, previous](double) { SetFullscreenSize(Vector(previous.width, previous.height, previous.refreshRate)); };
                };
                line.order = ResetOrder::Screen;
                line.second = name == "Lower resolution";
            }
            if (name == "Screen")
                line = { line.start, [this]() { return GetFullscreen(); }, [this](double value) { SetFullscreen(value != 0); }, ResetOrder::Screen };
            if (name == "Smooth edges")
                line = { line.start, []() { return g_DX9Settings.m_dwAA; }, [this](double value) {
                    GetEngine()->SetAA((DWORD)value);
                    SavePreference("UseAntialiasing", g_DX9Settings.m_dwAA);
                }, ResetOrder::Screen };
            if (name == "Wait for the screen (VSync)")
                line = { line.start, []() { return g_DX9Settings.m_bVSync; }, [this](double value) {
                    GetEngine()->SetVSync(value != 0);
                    SavePreference("UseVSync", g_DX9Settings.m_bVSync);
                }, ResetOrder::Screen };
            if (name == "Texture size")
                line = { line.start, []() { return g_DX9Settings.m_iMaxTextureSize; }, [this](double value) {
                    GetEngine()->SetMaxTextureSize((int)value);
                    SavePreference("MaxTextureSize", g_DX9Settings.m_iMaxTextureSize);
                }, ResetOrder::Screen };

            auto canStyle = [this]() { return !Training::IsTraining() && (c_bModernHudInMenu || m_bStartedModernHUD); };
            if (name == "HUD style") {
                line.allowed = canStyle;
                line.read = [this]() { return m_pnumberStyleHUD->GetValue(); };
                line.write = [this](double value) {
                    const int style = (int)value;
                    if (Training::IsTraining() || (style == hudModern && !c_bModernHudInMenu && !m_bStartedModernHUD)
                        || m_pnumberStyleHUD->GetValue() == float(style))
                        return;
                    m_pnumberStyleHUD->SetValue(float(style));
                    if (m_pitemStyleHUD != NULL)
                        m_pitemStyleHUD->SetString(GetStyleHUDMenuString());
                    SavePreference("StyleHUD", HudStyleSetting(style));
                };
                line.order = ResetOrder::Screen;
            }
            for (int part = 0; part < (int)HudStylePart::Count; ++part) {
                if (name != c_hudPartLooks[part].szName)
                    continue;
                line.allowed = canStyle;
                line.masked = [this]() { return !IsModernHUD(); };
                line.read = [this, part]() { return m_vpartLook[part]; };
                line.write = [this, part](double value) {
                    const int style = (int)value;
                    m_vpartLook[part] = style;
                    SavePreference(c_hudPartLooks[part].szSetting, HudStyleSetting(style));
                };
            }
            if (start.places) {
                const auto middle = name == "Size of the round bars" ? HudMiddle::RoundBars : HudMiddle::AimingMark;
                line.read = [middle]() { return std::round(GetHudMiddleSize(middle) * 100.0f); };
                line.write = [middle](double percent) { SetHudMiddleSize(middle, (float)percent / 100.0f); };
            }
            if (name == "Transparency") {
                line.read = []() { return AnyGroundChanged(HudGrounds::GetPercents()); };
                line.write = [](double) { HudGrounds::SetAll(0); };
                line.remember = HudGrounds::RememberGrounds;
                options[i].fnPress = [this]() {
                    UiEngine* puiEngine = GetMenuEngine();
                    const bool live = !m_pUseOldBaseUi->GetValue() && GetChosenHangarView() == HangarView::LiveSector;
                    TRef<IPopup> ppopup = puiEngine ? CreateTransparencyPopup(*puiEngine, IsModernHUD(), live, &m_resetUndo) : NULL;
                    if (ppopup)
                        OpenPopup(ppopup, Point(0, 0));
                };
            }
            if (name == "Your ship while you look")
                line = { line.start, [this]() { return m_shipView; }, [this](double view) { SetShipView((int)view); } };
            if (name == "View in the new hangar")
                cycle([this]() { return (int)GetChosenHangarView(); }, [this]() { ToggleLiveBase(); }, 4);
            if (name == "Escape menu")
                line = { line.start, [this]() { return m_pClassicEscapeMenu->GetValue(); },
                    [this](double value) { m_pClassicEscapeMenu->SetValue(value != 0); }, ResetOrder::Screen };
            if (name == "Home screen") choice(m_pUseOldUi, ResetOrder::Home);
            if (name == "Hangar") choice(m_pUseOldBaseUi, ResetOrder::Screen);
            if (name == "Colors") choice(m_pOriginalColors, ResetOrder::Colors);
            if (name == "Marker colors") choice(m_pModernMarkerColors);
            if (name == "Chat and map in flight") {
                choice(m_pModernChatAndMap);
                line.masked = [this]() { return !IsModernHUD(); };
            }
            if (name == "Map in the new hangar") choice(m_pModernSectorMap);
            if (name == "Pictures in the new loadout") choice(m_pModernPartPictures);
            if (name == "Ship list in the new loadout") choice(m_pModernShipList);
            if (name == "Buy button in the new loadout") choice(m_pModernBuyButton);
            if (name == "Balance buttons of the team screen") choice(m_pModernTeamButtons);
            if (line.read && line.write)
                reset.lines[i] = line;
        };
        for (int i = 0; i < (int)options.size(); ++i)
            if (options[i].strSection == "Graphics" || options[i].strSection == "HUD style")
                bind(i, options[i]);
        // Negative indices are HUD page settings without a row.
        bind(-1, MakeBarsSwitch());
        if (!IsModernHUD())
            bind(-2, MakeMenuChoice("HUD style", "Chat and map in flight", "", idmModernChatAndMap, &TrekWindowImpl::GetModernChatAndMapMenuString));
    }
