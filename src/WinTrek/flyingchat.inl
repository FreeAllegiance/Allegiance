    // Older messages are only read for the page keys: the script makes every line again when a message comes in
    void ReadChat()
    {
        m_chatReader.ReadChat(m_chatInfo, m_bChatPaged ? ChatPanelReader::c_cMaxLines : c_cNewestMessages, m_bChatPaged);
        m_pchat->SetInfo(m_chatInfo);
    }
