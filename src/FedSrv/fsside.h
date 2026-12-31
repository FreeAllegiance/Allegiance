
class CFSMission;
class CFSPlayer;

class CFSSide
{
public:

  CFSSide(TRef<IsideIGC> pSide, CFSMission * pfsmission);
  virtual ~CFSSide();

  CFSMission *        GetMission() {return m_pfsmission;}
  const IsideIGC *    GetSideIGC() {return m_pIsideIGC;}
  CFMGroup *          GetGroup() {return m_pgrpSide;}
  static CFSSide *    FromIGC(IsideIGC * pside) 
  { 
    return pside ? (CFSSide *) pside->GetPrivateData() : NULL;
  }

  bool         IsInvited(CFSPlayer * pfsPlayer);
  void         AddInvitation(const char * szPlayerName);
  const char*  GetInvitedSquadName();

  //Rate-limit repeated danger-highlight replans for the same sector so a leader
  //rapidly cycling highlights cannot trigger back-to-back whole-side path searches.
  bool         ShouldReplanDanger(SectorID sid, Time now, float dtCooldown = 1.0f)
  {
    for (size_t i = 0; i < m_dangerReplans.size(); i++)
    {
      if (m_dangerReplans[i].sid == sid)
      {
        if ((now - m_dangerReplans[i].time) < dtCooldown)
          return false;
        m_dangerReplans[i].time = now;
        return true;
      }
    }
    DangerReplanEntry entry = { sid, now };
    m_dangerReplans.push_back(entry);
    return true;
  }

private:

  struct DangerReplanEntry
  {
    SectorID sid;
    Time     time;
  };

  IsideIGC *          m_pIsideIGC;
  CFMGroup *          m_pgrpSide;
  CFSMission *        m_pfsmission;

  std::vector<ZString>           m_Invitations; // who is invited to play on this team?
  std::vector<DangerReplanEntry> m_dangerReplans;
};

