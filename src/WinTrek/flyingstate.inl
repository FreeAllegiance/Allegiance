    // The same sources as the old panels (EjectPodImage, RipcordCountdownImage, DeathBannerPane and TurretOfImage in dialog.mdl)
    void ReadState(const FlyingValues& values)
    {
        ModelData* pdata = values.pdataMe;
        const bool bInSpace = m_view != viewCommandInBase && m_view != viewLost && pdata->IsNotNull();
        const bool bPod = bInSpace && HasHull(pdata) && pdata->IsEjectPod() == 1.0f;
        SetIfChanged<bool>(m_pbIsPod, bPod);
        if (bPod)
            SetIfChanged<float>(m_pfEndurance, GetGaugeFraction(pdata->GetEndurance()));

        const State state = trekClient.GetShip()->IsGhost() ? State::NoLives
            : bInSpace && pdata->IsRipcording() == 1.0f ? State::Ripcord
            : bPod ? State::Pod : State::None;
        if (state == State::Ripcord)
            SetText(m_pstrState, GetRipcordText(pdata->GetRipcordTimeLeft()));
        else if (state != m_state && state == State::Pod) {
            std::string strBaseKey = GetPlayerKeyName(TK_TargetFriendlyBase);
            if (strBaseKey.empty())
                strBaseKey = GetPlayerKeyName(TK_TargetFriendlyBaseNearest);
            SetText(m_pstrState, GetPodText(strBaseKey, GetPlayerKeyName(TK_ToggleAutoPilot)));
        }
        else if (state != m_state && state == State::NoLives)
            SetText(m_pstrState, "You have no lives left. Press Esc to leave");
        m_state = state;
        SetIfChanged<float>(m_pfState, (float)(int)state);
        SetIfChanged<bool>(m_pbStateBox, state == State::Pod || state == State::NoLives);

        const bool bTurret = values.boardState == 2 && pdata->IsNotNull();
        if (bTurret)
            SetIfChanged<ZString>(m_pstrTurretOf, pdata->GetName());
        SetIfChanged<bool>(m_pbHasTurretOf, bTurret);
    }
