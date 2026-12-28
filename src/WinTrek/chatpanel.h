#ifndef _chatpanel_h_
#define _chatpanel_h_

//////////////////////////////////////////////////////////////////////////////
//
// The newer chat panel: the chat, the line being typed, and votes, warnings
// and tips at the top. Its layout is Artwork/menubase/chat.lua, which any
// screen's script can put anywhere.
//
//////////////////////////////////////////////////////////////////////////////

int ReadTypingButton();
void PressTypingButton(int button);

struct ChatPanelLine {
    ZString strName;        // who said it, and to whom if not to our team. Can be empty
    ZString strText;
    bool    bOwnSide = true;
    Color   color = Color::White(); // of the name, if it isn't from our side
    bool    bLeader = false;
    int     idSector = -1;          // that the text names. A click on the line shows it
    ZString strTypingName;
    bool    bTeam = false;
    bool    bAll = false;

    bool operator==(const ChatPanelLine& other) const;
};

// What the panel shows
struct ChatPanelInfo {
    std::vector<ChatPanelLine>  lines;          // the newest last
    std::vector<ZString>        notices;        // in the box at the top, the most important first
    std::vector<int>            noticeSectors;  // as idSector, for each of them. Can be shorter
    bool                        bClicks = false; // the player is where a click on a line shows its sector
    bool                        bUrgent = false; // a vote, a warning or the like is among them, so that box has a red edge
    bool                        bTyping = false;
    ZString                     strTypingTo;    // "To Alpha Squad:"
    ZString                     strTyping;
    int                         nTextSize = 2;  // the "Chat Size" of the options menu, from 1 to 3
};

// Which of these go in the box at the top, so that a burst of warnings never hides the newest messages. All of the first
// ones do (a vote, say). Tips are messages such as "HQ (all): The game has started."; old ones only show if the chat leaves room.
std::vector<ZString> ChooseNotices(const std::vector<ZString>& first, const ConsoleTips& tips, const std::vector<ChatPanelLine>& lines);

// Scripts wrap texts without knowing about the codes for colored words, and could break a line inside one.
ZString RemoveColorCodes(const ZString& str);

// The values behind the layout. It knows nothing of the game, so previews use it too.
class ChatPanel : public IObject {
private:
    ChatPanelInfo                           m_info;
    TRef<ContainerList>                     m_plistLines;
    TRef<ContainerList>                     m_plistTypingLines;
    TRef<ContainerList>                     m_plistNotices;
    TRef<SimpleModifiableValue<bool>>       m_pbUrgent;
    TRef<SimpleModifiableValue<bool>>       m_pbTyping;
    TRef<SimpleModifiableValue<bool>>       m_pbClicks;
    TRef<SimpleModifiableValue<ZString>>    m_pstrTypingTo;
    TRef<SimpleModifiableValue<ZString>>    m_pstrTyping;
    TRef<SimpleModifiableValue<float>>      m_pfTextSize;
    TRef<SimpleModifiableValue<float>>      m_pfTypingX;
    TRef<SimpleModifiableValue<float>>      m_pfTypingY;
    TRef<SimpleModifiableValue<float>>      m_pfTypingWidth;
    TRef<SimpleModifiableValue<float>>      m_pfTypingHeight;
    TRef<SimpleModifiableValue<float>>      m_pfTypingButton;
    TRef<SimpleModifiableValue<float>>      m_pfTypingWing;
    TRef<EventSourceImpl>                   m_psourcePageUp;
    TRef<EventSourceImpl>                   m_psourcePageDown;
    TRef<EventSourceImpl>                   m_psourceNewest;

    void FillLines();
    void FillNotices();

public:
    ChatPanel(const ChatPanelInfo& info);

    // Adds what chat.lua needs to the values of a screen.
    void AddTo(std::map<std::string, std::shared_ptr<Exposer>>& map);

    // Only touches what changed, so it can be called every frame.
    void SetInfo(const ChatPanelInfo& info);

    void Page(bool bUp);
    void ShowNewest();
};

// Reads the panel's contents from the game.
class ChatPanelReader : public TrekClientEventSink {
private:
    bool    m_bChatChanged = true;
    size_t  m_cMaxLinesRead = 0;    // for the lines that the caller has now
    size_t  m_cNewLines = 0;        // that came in while the oldest one had to stay
    std::vector<ZString>    m_noticesRead;      // the last ones
    std::vector<int>        m_noticeSectors;    // and what they name

public:
    static const size_t c_cMaxLines = 100;  // every one of them is laid out again when a new one comes in

    // Call it every frame. The extra notice comes right after a vote, unless it is empty.
    void Read(ChatPanelInfo& info, const ZString& strExtraNotice = ZString());

    // The same without the notices, for a screen that shows votes, warnings and tips elsewhere. bKeepOldest is for while the player
    // reads older lines: new ones then come on top of cMaxLines, so that none goes at the other end and moves the text.
    void ReadChat(ChatPanelInfo& info, size_t cMaxLines = c_cMaxLines, bool bKeepOldest = false);

    void OnNewChatMessage() override;
    void OnDeleteChatMessage(ChatInfo*) override    { m_bChatChanged = true; }
    void OnClearChat() override                     { m_bChatChanged = true; }
    void OnChatMessageChange() override             { m_bChatChanged = true; }
};

#endif
