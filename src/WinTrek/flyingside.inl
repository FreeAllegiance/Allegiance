    void ReadSidePanels()
    {
        const bool bTeamsWereSmall = m_pbTeamsSmall->GetValue();
        m_investReader.Read(m_investInfo);
        m_teamsReader.Read(m_teamsInfo);
        if (m_investInfo.bOpen)
            SetIfChanged<ZString>(m_pstrMoney, FormatMoney(trekClient.GetMoney()));
        if (m_teamsInfo.bOpen) // otherwise it is on its way out
            SetIfChanged<bool>(m_pbTeamsSmall, (GetWindow()->GetOverlayFlags() & ofTeam) != 0);
        if (bTeamsWereSmall != m_pbTeamsSmall->GetValue())
            m_idTeamsRow = -1;
        m_pinvest->SetInfo(m_investInfo);
        m_pteams->SetInfo(m_teamsInfo);
        m_ppanelInvest->SetOpen(m_investInfo.bOpen);
        m_ppanelTeams->SetOpen(m_teamsInfo.bOpen);
    }
