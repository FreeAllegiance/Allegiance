    void ReadMap()
    {
        NamedMap* const pnamed = GetNamedMap();
        if (pnamed) {
            pnamed->reader.Read(pnamed->info);
            pnamed->info.bNearNames = pnamed == &m_flightMap;
            pnamed->pmap->SetInfo(pnamed->info, 0);     // the number that command_map.lua and flight_map.lua give the place
        }
        else {
            m_mapReader.Read(m_mapInfo);
            m_pmap->SetInfo(m_mapInfo, 0);      // the number that map.lua gives the place
        }
        const bool bCommandMapOpen = pnamed == &m_commandMap && m_commandMap.info.bOpen;
        const bool bFlightMapOpen = pnamed == &m_flightMap && m_flightMap.info.bOpen;
        const bool bCovered = IsLargeMapOpen();     // the rest stays where it is meanwhile
        m_commandMap.ppanel->SetOpen(bCommandMapOpen && !bCovered);
        m_flightMap.ppanel->SetOpen(bFlightMapOpen && !bCovered);
        m_ppanelMap->SetOpen(!pnamed && m_mapInfo.bOpen && !bCovered);
        SetIfChanged<bool>(m_pbMapOpen, bFlightMapOpen || (!pnamed && m_mapInfo.bOpen));
        SetIfChanged<bool>(m_pbCommandMapOpen, bCommandMapOpen);
    }

    // In every view, because it shows in the hangar too
    void ReadLargeMap()
    {
        if (m_ppanelLarge->HasFailed())
            SetLargeMapFailed();
        m_plarge->Read();
        SetIfChanged<bool>(m_pbLargeOpen, IsLargeMapOpen());
        SetIfChanged<bool>(m_pbLargeLow, (m_view & (viewFlight | viewOutside)) && !m_pbModernPlaces->GetValue());
    }
