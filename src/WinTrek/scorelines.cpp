#include "pch.h"
#include "badwords.h"
#include "teamcolor.h"
#include <scoreboard.h>

//////////////////////////////////////////////////////////////////////////////
//
// Reads the game into the lines of the score panel of the Modern flying
// screen: the ways to win that this game has, in the order and with the words
// and figures of the old panel (InitializeGameStateContainer and the
// WinConditionInfo classes in WinTrek.cpp), and then the kills.
//
//////////////////////////////////////////////////////////////////////////////

namespace {
    // With more ways to win than this, only my team's row shows for each, so that the panel stays clear of the chat. places.lua has the sums.
    const int c_cFullGoals = 3;

    void SetColor(ScoreLine& line, IsideIGC* pside)
    {
        if (pside) {
            const Color color = GetTeamColor(pside);
            line.red = color.R();
            line.green = color.G();
            line.blue = color.B();
        }
    }

    // How much of the reinforcements a team has paid
    int GetInvestedPercent(IsideIGC* pside)
    {
        BucketLinkIGC* pbl = pside->GetBuckets()->last();
        if (pbl) {
            IbuyableIGC* pbuyable = pbl->data()->GetBuyable();
            if (pbuyable->GetObjectType() == OT_development && pbuyable->GetObjectID() == c_didTeamMoney)
                return pbl->data()->GetPercentComplete();
        }
        return 0;
    }

    template <typename T>
    void SetKills(ScoreLine& line, T* pscore)
    {
        line.cFigures = 3;
        line.strFigures[0] = GetCountText(pscore->GetDeaths(), "death");
        line.strFigures[1] = GetCountText(pscore->GetEjections(), "eject");
        line.strFigures[2] = GetCountText(pscore->GetKills(), "kill");
    }

    class LineReader
    {
    private:
        std::vector<ScoreLine>  m_lines;
        std::vector<IsideIGC*>  m_sides;
        IsideIGC*               m_psideMe = trekClient.GetSide();
        int                     m_cGoals;
        int                     m_section = -1;

        // The one or two rows of a list. fill writes the name, the figures and the color of one of them.
        void AddRows(const std::vector<ScoreEntry>& entries, bool bOnlyMine, const std::function<void(ScoreLine&, int)>& fill)
        {
            const ScorePick pick = PickScores(entries);
            const auto add = [&](int index, int rank) {
                if (index == -1 || (bOnlyMine && !entries[index].bMine))
                    return;
                ScoreLine line;
                line.section = m_section;
                line.strRank = GetRankText(rank);
                fill(line, index);
                m_lines.push_back(line);
            };
            add(pick.first, 1);
            add(pick.second, pick.rankSecond);
        }

        void AddTitle(ScoreLineKind kind, const std::string& strTitle, const std::string& strSentence)
        {
            ++m_section;
            ScoreLine line;
            line.kind = kind;
            line.section = m_section;
            line.strText = strTitle;
            m_lines.push_back(line);
            if (!strSentence.empty()) {
                line.kind = ScoreLineKind::Sentence;
                line.strText = strSentence;
                m_lines.push_back(line);
            }
        }

        void AddSides(const std::vector<ScoreEntry>& entries, bool bOnlyMine, const std::function<void(ScoreLine&, IsideIGC*)>& fill)
        {
            AddRows(entries, bOnlyMine, [&](ScoreLine& line, int index) {
                line.strText = (PCC)CensorBadWords(m_sides[index]->GetName());
                SetColor(line, m_sides[index]);
                fill(line, m_sides[index]);
            });
        }

    public:
        LineReader(int cGoals) :
            m_cGoals(cGoals)
        {
            for (SideLinkIGC* psl = trekClient.m_pCoreIGC->GetSides()->first(); psl != NULL; psl = psl->next())
                m_sides.push_back(psl->data());
        }

        // A way to win. score is what the teams are ranked by, and figure the text at the right.
        void AddGoal(const std::string& strTitle, const std::string& strSentence, const std::function<int(IsideIGC*)>& score,
            const std::function<std::string(IsideIGC*)>& figure)
        {
            AddTitle(ScoreLineKind::Goal, strTitle, strSentence);
            std::vector<ScoreEntry> entries;
            for (IsideIGC* pside : m_sides) {
                ScoreEntry entry;
                entry.score = score(pside);
                entry.bMine = pside == m_psideMe;
                entries.push_back(entry);
            }
            AddSides(entries, m_cGoals > c_cFullGoals, [&](ScoreLine& line, IsideIGC* pside) {
                line.cFigures = 1;
                line.strFigures[0] = figure(pside);
            });
        }

        void AddKills(const std::string& strTitle, const std::string& strSentence)
        {
            AddTitle(ScoreLineKind::Kills, strTitle, strSentence);

            std::vector<ScoreEntry> entries;
            for (IsideIGC* pside : m_sides) {
                ScoreEntry entry;
                entry.score = pside->GetKills();
                entry.cost = pside->GetDeaths();
                entry.bMine = pside == m_psideMe;
                entries.push_back(entry);
            }
            AddSides(entries, false, [](ScoreLine& line, IsideIGC* pside) { SetKills(line, pside); });

            // The pilots, without the drones
            IshipIGC* const pshipMe = trekClient.GetShip();
            std::vector<IshipIGC*> ships;
            entries.clear();
            for (ShipLinkIGC* psl = trekClient.m_pCoreIGC->GetShips()->first(); psl != NULL; psl = psl->next()) {
                IshipIGC* const pship = psl->data();
                if (pship == pshipMe || pship->GetPilotType() < c_ptPlayer)
                    continue;
                ScoreEntry entry;
                entry.score = pship->GetKills();
                entry.cost = pship->GetDeaths();
                entries.push_back(entry);
                ships.push_back(pship);
            }
            if (pshipMe) {
                ScoreEntry entry;
                entry.score = pshipMe->GetKills();
                entry.cost = pshipMe->GetDeaths();
                entry.bMine = true;
                entries.push_back(entry);
                ships.push_back(pshipMe);
            }
            AddRows(entries, false, [&](ScoreLine& line, int index) {
                line.strText = ships[index]->GetName();
                SetColor(line, ships[index]->GetSide());
                SetKills(line, ships[index]);
            });
        }

        const std::vector<ScoreLine>& GetLines() const
        {
            return m_lines;
        }
    };
}

std::vector<ScoreLine> ReadScoreLines()
{
    const MissionParams* pmp = trekClient.m_pCoreIGC->GetMissionParams();
    LineReader reader(int(pmp->IsConquestGame()) + int(pmp->IsTerritoryGame()) + int(pmp->IsProsperityGame()) + int(pmp->IsArtifactsGame())
        + int(pmp->IsFlagsGame()));

    if (pmp->IsConquestGame()) {
        const int percent = pmp->GetConquestPercentage();
        reader.AddGoal("Conquest", "1st team to own " + (percent == 100 ? std::string("all") : std::to_string(percent) + "%") + " of the starbases wins",
            [](IsideIGC* pside) { return int(pside->GetConquestPercent()); },
            [](IsideIGC* pside) { return std::to_string(int(pside->GetConquestPercent())) + "% owned"; });
    }
    if (pmp->IsTerritoryGame()) {
        const int cSectors = (50 + trekClient.m_pCoreIGC->GetClusters()->n() * pmp->GetTerritoryPercentage()) / 100;
        reader.AddGoal("Territory", "1st team to own " + GetCountText(cSectors, "sector") + " wins",
            [](IsideIGC* pside) { return int(pside->GetTerritoryCount()); },
            [](IsideIGC* pside) { return GetCountText(pside->GetTerritoryCount(), "sector") + " owned"; });
    }
    if (pmp->IsProsperityGame()) {
        // The old panel ranks no team above another here either.
        reader.AddGoal("Prosperity", "1st team to buy reinforcements wins",
            [](IsideIGC*) { return 0; },
            [](IsideIGC* pside) { return std::to_string(GetInvestedPercent(pside)) + "% invested"; });
    }
    if (pmp->IsArtifactsGame()) {
        reader.AddGoal("Artifacts", "1st team to own " + GetCountText(pmp->nGoalArtifactsCount, "artifact") + " wins",
            [](IsideIGC* pside) { return int(pside->GetArtifacts()); },
            [](IsideIGC* pside) { return std::to_string(pside->GetArtifacts()) + " owned"; });
    }
    if (pmp->IsFlagsGame()) {
        reader.AddGoal("Flags", "1st team to capture " + GetCountText(pmp->nGoalFlagsCount, "flag") + " wins",
            [](IsideIGC* pside) { return int(pside->GetFlags()); },
            [](IsideIGC* pside) { return std::to_string(pside->GetFlags()) + " captured"; });
    }
    if (pmp->IsDeathMatchGame())
        reader.AddKills("Deathmatch", "1st team to kill " + GetCountText(pmp->GetDeathMatchKillLimit(), "ship") + " wins");
    else
        reader.AddKills("Kills & deaths", "");
    return reader.GetLines();
}
