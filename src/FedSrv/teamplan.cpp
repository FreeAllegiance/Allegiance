#include "pch.h"
#include "teamplan.h"
#include <limits.h>
#include <tuple>

namespace
{

class TeamPlan
{
  std::vector<TeamPlanPlayer>& m_players;
  const TeamPlanRules&         m_rules;
  std::vector<int>             m_groups;      // players with the same number are friends, directly or through others
  int                          m_rgcPlayers[8] = {};
  int                          m_rgRankSum[8] = {};
  int                          m_cOpen = 0;
  int                          m_nMinPlayers = 0; // 0 if there aren't enough players for every open team

  void Put(int i, int side)
  {
    TeamPlanPlayer& player = m_players[i];
    if (player.side >= 0)
    {
      m_rgcPlayers[player.side]--;
      m_rgRankSum[player.side] -= player.rank;
    }
    player.side = side;
    if (side >= 0)
    {
      m_rgcPlayers[side]++;
      m_rgRankSum[side] += player.rank;
    }
  }

  bool CanTake(int side, const TeamPlanPlayer& player) const
  {
    return side >= 0 && side < m_rules.nTeams && m_rules.rgbOpen[side] && !(player.refused & (1u << side));
  }

  // The team with the lowest ranks, or with the fewest players if that one would have too many. As CFSMission::PickNewSide.
  int PickSide(const TeamPlanPlayer& player) const
  {
    int sideLowest = -1, sideFewest = -1;
    for (int side = 0; side < m_rules.nTeams; side++)
    {
      if (!CanTake(side, player) || m_rgcPlayers[side] >= m_rules.nMaxPlayers)
        continue;
      if (sideLowest < 0 || m_rgRankSum[side] < m_rgRankSum[sideLowest]
          || (m_rgRankSum[side] == m_rgRankSum[sideLowest] && m_rgcPlayers[side] < m_rgcPlayers[sideLowest]))
        sideLowest = side;
      if (sideFewest < 0 || m_rgcPlayers[side] < m_rgcPlayers[sideFewest])
        sideFewest = side;
    }
    if (sideLowest >= 0 && m_rules.maxDifference >= 0 && m_rgcPlayers[sideLowest] + 1 > m_rgcPlayers[sideFewest] + m_rules.maxDifference)
      return sideFewest;
    return sideLowest;
  }

  void FindGroups()
  {
    const int c = (int)m_players.size();
    m_groups.resize(c);
    for (int i = 0; i < c; i++)
      m_groups[i] = i;
    for (int i = 0; i < c; i++)
    {
      const int other = m_players[i].friendIndex;
      if (other < 0 || m_groups[other] == m_groups[i])
        continue;
      const int from = m_groups[i], to = m_groups[other];
      for (int& group : m_groups)
      {
        if (group == from)
          group = to;
      }
    }
  }

  // How many players the open teams still need for the smallest size
  int CountMissing(const int* rgcPlayers) const
  {
    int cMissing = 0;
    for (int side = 0; side < m_rules.nTeams; side++)
      cMissing += m_rules.rgbOpen[side] ? std::max(0, m_nMinPlayers - rgcPlayers[side]) : 0;
    return cMissing;
  }

  // How far the teams are from what the rules allow, 0 if they are fine. A team that stays empty will be closed, so it doesn't
  // count, but there have to be two.
  long long GetUnevenness(const int* rgcPlayers, const int* rgRankSum) const
  {
    int cTotal = 0, cTeams = 0, cTooMany = CountMissing(rgcPlayers);
    int least = INT_MAX, most = 0, lowest = INT_MAX, highest = 0;
    for (int side = 0; side < m_rules.nTeams; side++)
    {
      if (rgcPlayers[side] == 0)
        continue;
      cTeams++;
      cTotal += rgcPlayers[side];
      cTooMany += std::max(0, rgcPlayers[side] - m_rules.nMaxPlayers);
      least = std::min(least, rgcPlayers[side]);
      most = std::max(most, rgcPlayers[side]);
      lowest = std::min(lowest, rgRankSum[side]);
      highest = std::max(highest, rgRankSum[side]);
    }
    if (cTeams == 0)
      return 0;

    const bool bNoOpponents = cTeams < 2 && cTotal > 1 && m_cOpen > 1;
    const int cDifference = m_rules.maxDifference < 0 ? 0 : std::max(0, most - least - m_rules.maxDifference);
    const int gap = m_rules.maxRankGap < 0 ? 0 : std::max(0, highest - lowest - m_rules.maxRankGap);
    return (cTooMany + (bNoOpponents ? 1 : 0)) * 100000000LL + cDifference * 100000LL + std::min(gap, 99999);
  }

  long long GetUnevennessAfter(int i, int sideTo, int j) const // j goes the other way, if it isn't -1
  {
    int rgcPlayers[8], rgRankSum[8];
    memcpy(rgcPlayers, m_rgcPlayers, sizeof(rgcPlayers));
    memcpy(rgRankSum, m_rgRankSum, sizeof(rgRankSum));
    const int sideFrom = m_players[i].side;
    rgcPlayers[sideFrom]--;
    rgRankSum[sideFrom] -= m_players[i].rank;
    rgcPlayers[sideTo]++;
    rgRankSum[sideTo] += m_players[i].rank;
    if (j >= 0)
    {
      rgcPlayers[sideTo]--;
      rgRankSum[sideTo] -= m_players[j].rank;
      rgcPlayers[sideFrom]++;
      rgRankSum[sideFrom] += m_players[j].rank;
    }
    return GetUnevenness(rgcPlayers, rgRankSum);
  }

  // Makes the one move that helps and bothers the least. False if there is none.
  bool Improve()
  {
    const long long uneven = GetUnevenness(m_rgcPlayers, m_rgRankSum);
    if (uneven == 0)
      return false;

    std::tuple<int, int, long long> best(INT_MAX, INT_MAX, LLONG_MAX);
    int iBest = -1, jBest = -1, sideBest = -1;
    auto Try = [&](int i, int side, int j)
    {
      const long long after = GetUnevennessAfter(i, side, j);
      if (after >= uneven)
        return;
      const int kindI = m_players[i].kind, kindJ = j < 0 ? 0 : m_players[j].kind;
      const std::tuple<int, int, long long> cost(std::max(kindI, kindJ), kindI + kindJ, after);
      if (cost > best)
        return;
      best = cost; // of two that are as good, the later one, who has the lower rank
      iBest = i;
      jBest = j;
      sideBest = side;
    };

    const int c = (int)m_players.size();
    for (int i = 0; i < c; i++)
    {
      const TeamPlanPlayer& player = m_players[i];
      if (player.kind == c_tpkFixed || player.side < 0)
        continue;
      for (int side = 0; side < m_rules.nTeams; side++)
      {
        if (side != player.side && CanTake(side, player))
          Try(i, side, -1);
      }
      for (int j = i + 1; j < c; j++)
      {
        const TeamPlanPlayer& other = m_players[j];
        if (other.kind != c_tpkFixed && other.side >= 0 && other.side != player.side && CanTake(other.side, player) && CanTake(player.side, other))
          Try(i, other.side, j);
      }
    }
    if (iBest < 0)
      return false;

    const int sideFrom = m_players[iBest].side;
    Put(iBest, sideBest);
    if (jBest >= 0)
      Put(jBest, sideFrom);
    return true;
  }

public:
  TeamPlan(std::vector<TeamPlanPlayer>& players, const TeamPlanRules& rules) :
    m_players(players),
    m_rules(rules)
  {
  }

  void Make()
  {
    for (int side = 0; side < m_rules.nTeams; side++)
      m_cOpen += m_rules.rgbOpen[side] ? 1 : 0;
    m_nMinPlayers = (int)m_players.size() >= m_cOpen * m_rules.nMinPlayers ? m_rules.nMinPlayers : 0;

    // commanders and whoever picked a team
    const int c = (int)m_players.size();
    bool bChosen = false;
    for (int i = 0; i < c; i++)
    {
      TeamPlanPlayer& player = m_players[i];
      const int side = player.side;
      player.side = -1;
      if (player.kind == c_tpkFixed)
        Put(i, side);
      else if (player.kind == c_tpkPick && CanTake(side, player))
      {
        Put(i, side);
        bChosen = true;
      }
      else
        player.kind = c_tpkAny;
    }

    // everyone else, each group of friends at once
    FindGroups();
    for (int i = 0; i < c; i++)
    {
      if (m_players[i].side >= 0)
        continue;

      int sideFriend = -1;
      for (int j = 0; j < c && sideFriend < 0; j++)
      {
        if (j != i && m_groups[j] == m_groups[i])
          sideFriend = m_players[j].side;
      }
      const bool bRoom = sideFriend >= 0 && CanTake(sideFriend, m_players[i]) && m_rgcPlayers[sideFriend] < m_rules.nMaxPlayers;
      Put(i, bRoom ? sideFriend : PickSide(m_players[i]));

      for (int j = i + 1; j < c; j++)
      {
        if (m_groups[j] == m_groups[i] && m_players[j].side < 0 && m_players[i].side >= 0
            && CanTake(m_players[i].side, m_players[j]) && m_rgcPlayers[m_players[i].side] < m_rules.nMaxPlayers)
          Put(j, m_players[i].side);
      }
    }
    for (int i = 0; i < c; i++)
    {
      for (int j = 0; j < c && m_players[i].kind == c_tpkAny; j++)
      {
        if (j != i && m_groups[j] == m_groups[i])
        {
          m_players[i].kind = c_tpkFriend;
          bChosen = true;
        }
      }
    }

    // Each move leaves the teams less uneven, so this ends
    while ((bChosen || CountMissing(m_rgcPlayers) > 0) && Improve())
      ;
  }
};

}

void MakeTeamPlan(std::vector<TeamPlanPlayer>& players, const TeamPlanRules& rules)
{
  TeamPlan(players, rules).Make();
}
