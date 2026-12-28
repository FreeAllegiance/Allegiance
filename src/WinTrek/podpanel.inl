    Changeable<bool>    m_pbPodCockpit = new SimpleModifiableValue<bool>(false);
    Changeable<float>   m_pfPodRoom = new SimpleModifiableValue<float>(0.0f);   // 1 while the pod's panel has the bottom middle
    Changeable<ZString> m_pstrPodTime = new SimpleModifiableValue<ZString>("");
    Changeable<float>   m_pfPodAir = new SimpleModifiableValue<float>(0.0f);
    Changeable<ZString> m_pstrPodFriend = new SimpleModifiableValue<ZString>("");
    Changeable<ZString> m_pstrPodTrip = new SimpleModifiableValue<ZString>("");
    Changeable<ZString> m_pstrPodHint = new SimpleModifiableValue<ZString>(PodHintLine("").c_str());
    Changeable<bool>    m_pbPodReady = new SimpleModifiableValue<bool>(false);
    Time                m_timePodCall;
    bool                m_bCalledPod = false;
    Changeable<bool>    m_pbPickupShows = new SimpleModifiableValue<bool>(false);
    Changeable<ZString> m_pstrPickupTitle = new SimpleModifiableValue<ZString>("");
    Changeable<ZString> m_pstrPickupTrip = new SimpleModifiableValue<ZString>("");
    Changeable<ZString> m_pstrPickupTime = new SimpleModifiableValue<ZString>("");
    Changeable<ZString> m_pstrPickupHint = new SimpleModifiableValue<ZString>("");
    Changeable<float>   m_pfPickupAir = new SimpleModifiableValue<float>(0.0f);
    unsigned int        m_pickupSerial = 0;
    int                 m_pickupCaller = -1;
    std::string         m_strPointerKey;                // for the buttons of both, empty while the pointer is there
    bool                m_bPointerAway = false;

    bool InLivePod() const
    {
        IshipIGC* pship = trekClient.GetShip();
        return pship && pship->GetCluster() && !pship->GetStation() && !pship->GetParentShip()
            && !pship->IsGhost() && pship->GetBaseHullType() && pship->GetBaseHullType()->HasCapability(c_habmLifepod);
    }

    bool PodCallReady(bool live, bool pointer) const
    {
        return CanCallPod(live, pointer, trekClient.m_fm.IsConnected(),
            m_bCalledPod ? Time::Now() - m_timePodCall : c_podCallInterval);
    }

    void AddPodValues(FlyingPanel::Values& values, FlyingPanel::Options& options)
    {
        options.bMouse = true;
        options.layer = FlyingPanel::Layer::Moved;
        options.keepNamesOff = PanelAreas::Keep::EachPart;
        values["Pod cockpit"] = Expose<bool>(m_pbPodCockpit);
        values["Pod time"] = Expose<ZString>(m_pstrPodTime);
        values["Pod air"] = Expose<float>(m_pfPodAir);
        values["Pod friend"] = Expose<ZString>(m_pstrPodFriend);
        values["Pod trip"] = Expose<ZString>(m_pstrPodTrip);
        values["Pod hint"] = Expose<ZString>(m_pstrPodHint);
        values["Pod ready"] = Expose<bool>(m_pbPodReady);
        values["Pickup shows"] = Expose<bool>(m_pbPickupShows);
        values["Pickup title"] = Expose<ZString>(m_pstrPickupTitle);
        values["Pickup trip"] = Expose<ZString>(m_pstrPickupTrip);
        values["Pickup time"] = Expose<ZString>(m_pstrPickupTime);
        values["Pickup hint"] = Expose<ZString>(m_pstrPickupHint);
        values["Pickup air"] = Expose<float>(m_pfPickupAir);
        values["Take pickup"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this]() {
            AnswerPickup(true);
            return true;
        }));
        values["Skip pickup"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this]() {
            AnswerPickup(false);
            return true;
        }));
        values["Call pod help"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this]() {
            if (GetWindow() && GetWindow()->IsModernHUD() && m_state == State::Pod
                && (m_view == viewFlight || m_view == viewCommandInFlight)
                && PodCallReady(InLivePod() && m_pfEndurance->GetValue() > 0, m_pbPointer->GetValue())
                && SendPodCall()) {
                m_timePodCall = Time::Now();
                m_bCalledPod = true;
                SetIfChanged<bool>(m_pbPodReady, false);
            }
            return true;
        }));
        values["Watch pod map"] = TypeExposer<TRef<IEventSink>>::Create(new CallbackSink([this]() {
            if (OpenPodMap(m_pbPodCockpit->GetValue() && m_view == viewFlight, m_pbPointer->GetValue(), InLivePod())
                && GetWindow() && GetWindow()->GetInput() && GetWindow()->GetInput()->GetInputSite())
                GetWindow()->GetInput()->GetInputSite()->OnTrekKey(TK_ViewCommand);
            return true;
        }));
    }

    void ReadPodFriend(std::string& name, std::string& trip)
    {
        name = "No rescue pilot in sight";
        IshipIGC* pod = trekClient.GetShip();
        IclusterIGC* cluster = pod->GetCluster();
        IsideIGC* side = pod->GetSide();
        if (!side || !cluster->GetShips())
            return;

        std::vector<PodFriend> ships;
        for (ShipLinkIGC* link = cluster->GetShips()->first(); link; link = link->next()) {
            IshipIGC* ship = link->data();
            if (!ship || ship == pod)
                continue;
            IsideIGC* other = ship->GetSide();
            IhullTypeIGC* base = ship->GetBaseHullType();
            PodFriend pilot;
            pilot.id = ship->GetObjectID();
            pilot.pilot = ship->GetPilotType() >= c_ptPlayer && !ship->GetParentShip()
                && !ship->GetStation() && !ship->IsGhost();
            pilot.friendly = other && (side == other || IsideIGC::AlliedSides(side, other));
            pilot.rescues = base && base->HasCapability(c_habmRescue) && !base->HasCapability(c_habmLifepod);
            pilot.visibleHere = other && base && ship->GetCluster() == cluster && pod->CanSee(ship) && ship->CanSee(pod);
            if (pilot.visibleHere) {
                pilot.metres = (ship->GetPosition() - pod->GetPosition()).Length();
                if (ship->GetHullType())
                    pilot.speed = ship->GetHullType()->GetMaxSpeed();
            }
            ships.push_back(pilot);
        }

        const int id = NearestPodFriend(ships);
        IshipIGC* nearest = id >= 0 ? trekClient.GetCore()->GetShip(ShipID(id)) : nullptr;
        if (!nearest || !nearest->GetName())
            return;
        for (const PodFriend& pilot : ships) {
            if (pilot.id == id) {
                name = std::string("Nearest friend: ") + nearest->GetName() + ",";
                trip = PodDistance(roundf(pilot.metres / 10) * 10) + " away";     // or the text is drawn again in every frame
                const std::string travel = PodTravel(pilot.metres, pilot.speed);
                if (!travel.empty())
                    trip += ", " + travel;
                break;
            }
        }
    }

    static bool LivePilot(IshipIGC* ship)
    {
        return ship && ship->GetBaseHullType() && ship->GetSide() && ship->GetCluster()
            && ship->GetPilotType() >= c_ptPlayer && !ship->GetParentShip() && !ship->GetStation()
            && !ship->IsGhost() && ship->GetFraction() > 0;
    }

    PodOffer ReadPickupOffer(IshipIGC* ship, IshipIGC*& caller)
    {
        PodOffer offer;
        PodCall call;
        if (!GetWindow() || !GetWindow()->IsModernHUD() || m_state != State::None
            || (m_view != viewFlight && m_view != viewCommandInFlight)
            || !trekClient.GetCore() || !ReadPodCall(call))
            return offer;

        offer.serial = call.serial;
        offer.caller = call.caller;
        offer.seconds = call.secondsLeft;
        caller = call.caller >= 0 ? trekClient.GetCore()->GetShip(ShipID(call.caller)) : nullptr;
        if (!LivePilot(ship) || !LivePilot(caller) || caller == ship || !caller->GetName()
            || caller->GetObjectID() != call.caller)
            return offer;

        IhullTypeIGC* base = ship->GetBaseHullType();
        offer.rescuer = base->HasCapability(c_habmRescue) && !base->HasCapability(c_habmLifepod);
        offer.livePod = caller->GetBaseHullType()->HasCapability(c_habmLifepod);
        offer.friendly = ship->GetSide() == caller->GetSide() || IsideIGC::AlliedSides(ship->GetSide(), caller->GetSide());
        offer.visibleHere = ship->GetCluster() == caller->GetCluster() && ship->CanSee(caller) && caller->CanSee(ship);
        return offer;
    }

    void ClearPickup()
    {
        m_pickupSerial = 0;
        m_pickupCaller = -1;
        SetIfChanged<bool>(m_pbPickupShows, false);
        SetText(m_pstrPickupTitle, "");
        SetText(m_pstrPickupTrip, "");
        SetText(m_pstrPickupTime, "");
        SetText(m_pstrPickupHint, "");
        SetIfChanged<float>(m_pfPickupAir, 0.0f);
    }

    void AnswerPickup(bool take)
    {
        IshipIGC* ship = trekClient.GetShip();
        IshipIGC* caller = nullptr;
        const PodOffer offer = ReadPickupOffer(ship, caller);
        const bool legal = take && ShowPodOffer(offer) && ship->LegalCommand(c_cidPickup, caller);
        const PodReply reply = ReplyToPod(offer, m_pickupSerial, m_pickupCaller, m_pbPointer->GetValue(), take, legal);
        if (reply == PodReply::Ignore)
            return;
        if (reply == PodReply::Take) {
            trekClient.SendChat(ship, CHAT_INDIVIDUAL, caller->GetObjectID(), NA, NULL,
                                c_cidPickup, OT_ship, trekClient.GetShipID(), ship);
            GetWindow()->SetTarget(caller, c_cidPickup);
        }
        ClosePodCall(offer.serial);
        ClearPickup();
    }

    // Reads the player's keys from their file only when the pointer goes away
    const std::string& ReadPointerKey()
    {
        const bool away = !GetWindow()->IsCursorWanted();
        if (away != m_bPointerAway) {
            m_bPointerAway = away;
            m_strPointerKey = away ? GetPlayerKeyName(TK_ToggleMouse) : std::string();
            if (away && m_strPointerKey.empty())
                m_strPointerKey = "a key from Controls";
        }
        return m_strPointerKey;
    }

    void ReadPickup()
    {
        IshipIGC* ship = trekClient.GetShip();
        IshipIGC* caller = nullptr;
        const PodOffer offer = ReadPickupOffer(ship, caller);
        if (!ShowPodOffer(offer)) {
            // Out of sight for a moment only hides it. The server ends a call that no longer counts.
            const bool gone = !LivePilot(caller) || !caller->GetBaseHullType()->HasCapability(c_habmLifepod);
            if (offer.serial && gone)
                ClosePodCall(offer.serial);
            else if (offer.serial)
                PutPodCallLast(offer.serial);
            ClearPickup();
            return;
        }

        const float life = trekClient.GetCore()->GetFloatConstant(c_fcidLifepodEndurance);
        const PodClock clock = GetPodClock(life > 0 ? offer.seconds / life : 0, life);
        const float metres = (ship->GetPosition() - caller->GetPosition()).Length();
        const float speed = ship->GetHullType() ? ship->GetHullType()->GetMaxSpeed() : 0;
        const std::string name = caller->GetName();
        m_pickupSerial = offer.serial;
        m_pickupCaller = offer.caller;
        SetText(m_pstrPickupTitle, name + " needs a pickup");
        SetText(m_pstrPickupTrip, PodNoticeLine(PodDistance(roundf(metres / 10) * 10), PodTravel(metres, speed)));
        SetText(m_pstrPickupTime, clock.text);
        SetText(m_pstrPickupHint, PickupHintLine(name, ReadPointerKey()));
        SetIfChanged<float>(m_pfPickupAir, clock.fraction);
        SetIfChanged<bool>(m_pbPickupShows, true);
    }

    void ReadPod()
    {
        ReadPickup();
        const bool pod = m_state == State::Pod && InLivePod() && trekClient.GetCore();
        const bool show = ShowPodCockpit(pod, m_view == viewFlight);
        const bool live = pod && m_pfEndurance->GetValue() > 0;
        std::string name, trip;
        if (live)
            ReadPodFriend(name, trip);
        SetText(m_pstrPodFriend, name);
        SetText(m_pstrPodTrip, trip);
        if (show)
            SetText(m_pstrPodHint, PodHintLine(ReadPointerKey()));
        SetIfChanged<bool>(m_pbPodReady, PodCallReady(live, true));
        PodClock clock;
        if (show)
            clock = GetPodClock(m_pfEndurance->GetValue(), trekClient.GetCore()->GetFloatConstant(c_fcidLifepodEndurance));
        SetIfChanged<bool>(m_pbPodCockpit, show);
        SetIfChanged<float>(m_pfPodRoom, show ? 1.0f : 0.0f);
        SetText(m_pstrPodTime, clock.text);
        SetIfChanged<float>(m_pfPodAir, clock.fraction);
    }

    void AddPodFrame()
    {
        FlyingPanel::Options options;
        options.bMouse = true;
        options.bOldInOther = false;
        options.viewsNew = viewFlight;
        options.keepNamesOff = PanelAreas::Keep::Words;
        // Older state.lua builds all three pictures even when State is zero.
        FlyingPanel::Values values = {
            { "Pod frame", Expose<bool>(m_pbPodCockpit) },
            { "State", Expose<float>(new SimpleModifiableValue<float>(0.0f)) },
            { "State text", Expose<ZString>(new SimpleModifiableValue<ZString>("")) },
            { "Endurance", Expose<float>(new SimpleModifiableValue<float>(0.0f)) },
        };
        AddPanel("pod frame", "flying/state.lua", nullptr, values, options);
    }
