    void HideEye()
    {
        SetIfChanged<float>(m_eyeBox.width, 0.0f);
        SetIfChanged<float>(m_eyeBox.height, 0.0f);
        SetIfChanged<bool>(m_pbEyeSeen, false);
        SetIfChanged<float>(m_pfEyeReplacesSeen, 0.0f);
        SetIfChanged<float>(m_pfKeepLookWords, 1.0f);
    }

    void ReadEye(const LookPanelInfo& info, const FlyingValues& values)
    {
        const bool status = c_bFlightStatus && UseFlightStatus(GetWindow()->IsModernHUD(), m_view == viewFlight,
            GetWindow()->GetPartStyle(HudStylePart::Center) == hudRaveen, m_pboolCenterInMenu->GetValue());
        const bool cockpit = m_view == viewFlight && EyeHasCockpit(
            m_ppanelGauges->GetModernLook(m_view) != PanelLook::Old, status);
        const bool command = m_view == viewCommandInFlight && info.bLooking;
        const bool inSpace = values.pdataMe && values.pdataMe->IsNotNull();
        if (!inSpace || (!cockpit && !command) || m_ppanelEye->HasFailed()) {
            HideEye();
            return;
        }

        const WinPoint size = GetEngine()->GetResolutionSizeModifiable()->GetValue();
        FlightBox eye = GetEyeBox(size.X(), size.Y());
        if (command && (info.view == shipViewWindow || info.view == shipViewSideBySide)) {
            const ViewArea& picture = info.layout.second;
            eye = GetPictureEyeBox(size.X(), size.Y(), (int)picture.left, (int)picture.top,
                (int)picture.Width(), (int)picture.Height());
        }
        else if (command && info.view == shipViewBars)
            eye = FitFlightBox({942, 14, 36, 32}, size.X(), size.Y());

        SetIfChanged<float>(m_eyeBox.x, (float)eye.x);
        SetIfChanged<float>(m_eyeBox.y, (float)eye.y);
        SetIfChanged<float>(m_eyeBox.width, (float)eye.width);
        SetIfChanged<float>(m_eyeBox.height, (float)eye.height);
        if (eye.width == 0 || eye.height == 0) {
            HideEye();
            return;
        }
        SetIfChanged<bool>(m_pbEyeSeen, !m_ppanelEye->IsOff() && ShowFlightEye(inSpace, values.bSeen));
        SetIfChanged<float>(m_pfEyeReplacesSeen, 1.0f);
        const bool keepRoom = command && info.view == shipViewBars;
        SetIfChanged<float>(m_pfKeepLookWords, keepRoom || KeepLookWords((int)info.warning) ? 1.0f : 0.0f);
    }

    class LivePickImage : public Image
    {
    public:
        ViewArea picture;
        TRef<SecondView> live;

        MouseResult HitTest(IInputProvider* pprovider, const Point& point, bool bCaptured) override
        {
            const float height = GetWindow()->GetRenderRectValue()->GetValue().YSize();
            return LiveShipPress(picture, point.X(), height - 1.0f - point.Y(), live && live->IsRaised(), GetWindow()->IsCursorWanted())
                ? MouseResultHit() : MouseResult();
        }

        MouseResult Button(IInputProvider* pprovider, const Point& point, int button, bool bCaptured, bool bInside, bool bDown) override
        {
            if (button == 0 && bDown && !bCaptured && bInside && HitTest(pprovider, point, false).Test(MouseResultHit()))
                GetWindow()->OnSecondPictureClick(point);
            return MouseResultHit();
        }
    };

    TRef<WrapImage>           m_pwrapLook, m_pwrapLive, m_pwrapPicture;
    TRef<GroupImage>          m_pgroupLive;
    TRef<LivePickImage>       m_ppickLive;
    TRef<ModifiableRectValue> m_prectLive;

    void SetLiveFront(const LookPanelInfo& info, bool raised)
    {
        if (!raised) {
            if (m_ppickLive && m_ppickLive->live) {
                m_ppickLive->live->Raise(false);
                m_ppickLive->live = nullptr;
                m_pwrapPicture->SetImage(Image::GetEmpty());
                m_pwrapLive->SetImage(Image::GetEmpty());
                m_pwrapLook->SetImage(m_ppanelLook);
            }
            return;
        }

        const ViewArea& picture = info.layout.second;
        const float height = GetWindow()->GetRenderRectValue()->GetValue().YSize();
        const Rect rect(picture.left, height - picture.bottom, picture.right, height - picture.top);
        if (!m_pgroupLive) {
            // Replace the direct entry in m_pgroupMouse in place, before adding the panel anywhere else.
            m_pwrapLook = new WrapImage(Image::GetEmpty());
            m_ppanelLook->ChangeTo(m_pwrapLook);

            m_ppickLive = new LivePickImage();
            m_pwrapPicture = new WrapImage(Image::GetEmpty());
            m_prectLive = new ModifiableRectValue(rect);
            TRef<GroupImage> gauges = new GroupImage();
            if (m_ppanelEye)
                gauges->AddImage(m_ppanelEye);
            if (m_ppanelWindowGauges)
                gauges->AddImage(m_ppanelWindowGauges);

            // Front to back. The opaque scene hides the usual drawing of the gauges here.
            m_pgroupLive = new GroupImage(m_ppanelLook,
                m_plook->ForLiveMap(new GroupImage(m_ppickLive, CreateUndetectableImage(CreateClipImage(gauges, m_prectLive)))),
                CreateUndetectableImage(m_pwrapPicture));
            m_pwrapLive = new WrapImage(Image::GetEmpty());
            m_layers[(int)FlyingPanel::Layer::Window]->AddImageToTop(m_pwrapLive);
        }
        if (!(m_prectLive->GetValue() == rect))
            m_prectLive->SetValue(rect);
        m_ppickLive->picture = picture;
        if (m_ppickLive->live != info.live) {
            if (m_ppickLive->live)
                m_ppickLive->live->Raise(false);
            m_ppickLive->live = info.live;
            m_pwrapPicture->SetImage(info.live->FrontImage());
            m_pwrapLook->SetImage(Image::GetEmpty());
            m_pwrapLive->SetImage(m_pgroupLive);
        }
        info.live->Raise(true);
    }

    void ReadLook(const FlyingValues& values)
    {
        const LookPanelInfo& info = m_plook->Read();
        if (m_ppanelEye)
            ReadEye(info, values);
        const bool command = info.bLooking && m_view == viewCommandInFlight;
        const bool window = command && info.view == shipViewWindow;
        const bool working = window && info.bViews && m_ppanelLook && !m_ppanelLook->HasFailed();
        m_plook->UpdateLive(working);
        bool raised = false;
        if (c_bLiveFront) {
            const FlightBox box = LookPanel::LiveBox();
            const bool ready = working && info.live && box.width > 0 && box.height > 0;
            raised = RaiseLiveShip(command, info.view, ready, info.layout.second);
            SetLiveFront(info, raised || (info.bSectorLarge && info.live && m_ppanelLook && !m_ppanelLook->HasFailed()));
        }
        const bool bCovered = window && !raised;
        m_ppanelWeapons->SetOpen(!bCovered || m_ppartWeapons->IsMoved());
        m_ppanelCargo->SetOpen(!m_ppanelWeapons->HasFailed()       // the old one has the cargo in it
            && (!bCovered || m_ppartCargo->IsMoved()));
        m_ppanelVersion->SetOpen(!bCovered);
    }
