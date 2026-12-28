    //////////////////////////////////////////////////////////////////////////////
    //
    // Quick Chat
    //
    //////////////////////////////////////////////////////////////////////////////

    class QuickChatMenuCommandSink :
        public IMenuCommandSink,
        public ISubmenuEventSink
    {
    private:
        TrekWindowImpl*     m_pwindow;
        TRef<QuickChatMenu> m_pqcmenu;

    public:
        QuickChatMenuCommandSink(TrekWindowImpl* pwindow, QuickChatMenu* pqcmenu) :
            m_pwindow(pwindow),
            m_pqcmenu(pqcmenu)
        {
        }

        void OnMenuCommand(IMenuItem* pitem)
        {
            m_pwindow->OnQuickChatMenuCommand(m_pqcmenu, pitem);
        }

        void OnMenuSelect(IMenuItem* pitem)
        {
        }

        void OnMenuClose(IMenu* pmenu)
        {
            m_pwindow->OnQuickChatMenuClose(pmenu);
        }

        TRef<IPopup> GetSubMenu(IMenuItem* pitem)
        {
            return m_pwindow->OnQuickChatMenuCommand(m_pqcmenu, pitem);
        }
    };
    friend class QuickChatMenuCommandSink;

    TVector<TRef<SonicChat> > m_vsonicChats;
    TRef<IMenu>               m_pmenuQuickChat;
    bool                      m_bQuickBox = false;
    TRef<QuickChatMenu>       m_pqcmenuMain;
    TRef<MDLType>             m_pmdlTypeMenu;
    ChatTarget                m_ctLobbyChat;
	ObjectID	              m_ctLobbyChatRecip;
    bool                      m_bQuitComposing;

    void OnQuickChatMenuClose(IMenu* pmenu)
    {
        if (pmenu == m_pmenuQuickChat) {
            m_pmenuQuickChat = NULL;

            if (m_pconsoleImage && m_bQuitComposing)
                m_pconsoleImage->QuitComposing();
        }
    }

    void CollectVoiceLines(QuickChatMenu* menu, const std::string& group,
                           std::vector<VoiceLine>& lines, std::vector<TRef<QuickChatCommand>>& commands)
    {
        TRef<IObjectList> items = menu->GetItems();
        for (items->GetFirst(); items->GetCurrent(); items->GetNext()) {
            QuickChatMenuItem* item = (QuickChatMenuItem*)items->GetCurrent();
            QuickChatNode* node = item->GetNode();
            std::string label(item->GetString());
            if (node->GetType()->IsTypeOf(m_pmdlTypeMenu)) {
                label.erase(0, label.find_first_not_of(" ."));
                label.erase(label.find_last_not_of(" .") + 1);
                CollectVoiceLines((QuickChatMenu*)node, label, lines, commands);
            } else {
                lines.push_back({label, group});
                commands.push_back((QuickChatCommand*)node);
            }
        }
    }

    TRef<IPopup> CreateVoiceSearch()
    {
        std::vector<VoiceLine> lines;
        std::vector<TRef<QuickChatCommand>> commands;
        CollectVoiceLines(m_pqcmenuMain, "Quick chat", lines, commands);

        auto look = GetQuickChatLook();
        FlightBox box = {};
        if (m_bQuickBox && look) {
            const Rect& rect = GetScreenRectValue()->GetValue();
            box = GetFindBox((int)rect.XSize(), (int)rect.YSize());
            const auto colors = m_pUiEngine->ReadColors();
            auto warning = colors.find("warning");
            if (warning != colors.end()) {
                auto copy = std::make_shared<MenuLook>(*look);
                copy->colorHeading = warning->second;
                look = copy;
            }
        }
        TRef<IMenu> menu = CreateMenu(GetModeler(), TrekResources::GetFont((int)m_pchatSize->GetValue(), false),
                                      NULL, look);
        if (box.width > 0)
            SetQuickBox(menu, box, true);
        SetVoiceSearch(menu, lines, [this, commands](int index) {
            SayQuickChat(commands[index]);
        });
        return menu;
    }

    TRef<IPopup> OnQuickChatMenuCommand(QuickChatMenu* pqcmenu, IMenuItem* pmenuItem)
    {
        if (c_bVoiceFind && pqcmenu == m_pqcmenuMain && pmenuItem->GetID() == c_findVoiceItem)
            return CreateVoiceSearch();

        //
        // Find the QuickChatMenuItem
        //

        TRef<IObjectList> plist  = pqcmenu->GetItems();
        QuickChatMenuItem* pitem = (QuickChatMenuItem*)plist->GetNth(pmenuItem->GetID() - 1);

        //
        // Handle the Node
        //

        QuickChatNode* pnode = pitem->GetNode();

        if (pnode->GetType()->IsTypeOf(m_pmdlTypeMenu)) {
            //
            // It's a menu
            //

            return CreateQuickChatMenu((QuickChatMenu*)pnode, GetQuickChatLook());
        }

        SayQuickChat((QuickChatCommand*)pnode);
        return NULL;
    }

    void SayQuickChat(QuickChatCommand* pqcc)
    {
        TRef<IMenu> keepRoot = m_pmenuQuickChat;
        Training::CommandAcknowledgedCondition::SetCommandAcknowledged (static_cast<char> (pqcc->GetCommandID ()));

        if (m_pconsoleImage)
        {
            m_pconsoleImage->SendQuickChat(
                pqcc->GetSonicChat()->GetIndex(),
                (int)pqcc->GetTargetType(),
                (char)pqcc->GetCommandID(),
                (short)pqcc->GetAbilityMask()
            );
        }
        else
        {
            // if the console is not around, send it to the lobby chat recipient. //Imago #8 7/10
            trekClient.SendChat(trekClient.GetShip(), m_ctLobbyChat,
                m_ctLobbyChatRecip, pqcc->GetSonicChat()->GetIndex(), NULL);
        }

        m_pmenuQuickChat = NULL;

        //
        // Close the current menu
        //

        GetPopupContainer()->ClosePopup(m_pmenuQuickChat);
    }

    void OpenMainQuickChatMenu()
    {
        if (m_pconsoleImage)
            m_pconsoleImage->StartQuickChat(CHAT_NOSELECTION, NA, NULL);
        OpenQuickChatMenu(m_pqcmenuMain);
    }

    // In a game, the quick chat menu has the look of the new screens where they are in use. Null if the old one stays. Either way its letters are
    // as large as those of the chat beside it.
    std::shared_ptr<const MenuLook> GetQuickChatLook()
    {
        const ScreenPlace place = GetScreenPlace();
        std::shared_ptr<const MenuLook> pmenuLook = place == ScreenPlace::Home ? nullptr : GetMenuLook();
        if (!pmenuLook)
            return nullptr;

        auto plook = std::make_shared<MenuLook>(*pmenuLook);
        const Rect& rect = GetScreenRectValue()->GetValue();
        plook->heightFont = GetChatFontHeight((int)rect.XSize(), (int)rect.YSize(), (int)m_pchatSize->GetValue(), place == ScreenPlace::Flight);
        return plook;
    }

    TRef<IMenu> CreateQuickChatMenu(QuickChatMenu* pqcmenu, const std::shared_ptr<const MenuLook>& look)
    {
        TRef<QuickChatMenuCommandSink> pmenuCommandSinkQuickChat = new QuickChatMenuCommandSink(this, pqcmenu);

        TRef<IMenu> pmenu =
            CreateMenu(
                GetModeler(),
                TrekResources::GetFont((int)m_pchatSize->GetValue(), false),
                pmenuCommandSinkQuickChat,
                look
            );

        TRef<IObjectList> plist = pqcmenu->GetItems();

        plist->GetFirst();

        int index = 1; // a line with 0 can't be chosen in the new look
        while (plist->GetCurrent() != NULL) {
            QuickChatMenuItem* pitem = (QuickChatMenuItem*)plist->GetCurrent();

            QuickChatNode* pnode = pitem->GetNode();

            if (pnode->GetType()->IsTypeOf(m_pmdlTypeMenu)) {
                pmenu->AddMenuItem(
                    index,
                    pitem->GetString(),
                    (char)pitem->GetChar(),
                    pmenuCommandSinkQuickChat
                );
            } else {
                pmenu->AddMenuItem(index, pitem->GetString(), (char)pitem->GetChar());
            }

            index++;
            plist->GetNext();
        }

        if (c_bVoiceFind && pqcmenu == m_pqcmenuMain) {
            SetVoiceRoot(pmenu);
            pmenu->AddMenuItem(c_findVoiceItem, "Find a line   [Space]", ' ', pmenuCommandSinkQuickChat);
        }

        return pmenu;
    }

    void OpenQuickChatMenu(QuickChatMenu* pqcmenu)
    {
        auto look = GetQuickChatLook();
        m_pmenuQuickChat = CreateQuickChatMenu(pqcmenu, look);
        const Rect& rect = GetScreenRectValue()->GetValue();
        const FlightBox box = GetQuickBox((int)rect.XSize(), (int)rect.YSize(),
            GetScreenPlace() == ScreenPlace::Flight && GetViewMode() == vmCombat, look != nullptr);
        m_bQuickBox = pqcmenu == m_pqcmenuMain && box.width > 0;
        if (m_bQuickBox) {
            SetQuickBox(m_pmenuQuickChat, box, false);
            const Point size = m_pmenuQuickChat->GetRect().Size();
            OpenPopup(m_pmenuQuickChat, KeepMenuInWindow(Point((float)box.x, rect.YSize() - box.y - size.Y()), size));
            return;
        }

        Point point = Point(10, GetEngine()->GetFullscreenSize().Y() - 10);
        OpenPopup(m_pmenuQuickChat, Rect(point, point));
    }

    void CloseQuickChatMenu()
    {
        if (m_pmenuQuickChat) {
            GetPopupContainer()->ClosePopup(m_pmenuQuickChat);
            m_pmenuQuickChat = NULL;
        }
    }

    void InitializeQuickChatMenu()
    {
        TRef<INameSpace>  pnsQuickChat = GetModeler()->GetNameSpace("quickchat");

        TRef<IObjectList> plist; CastTo(plist, pnsQuickChat->FindMember("sonicChats"));
        TLookup<SonicChat, DoSetIndex<SonicChat> >::Parse(plist, 0, m_vsonicChats);

        m_pqcmenuMain  = (QuickChatMenu*)pnsQuickChat->FindMember("mainMenu");
        m_pmdlTypeMenu = pnsQuickChat->FindType("QuickChatMenu");
    }
