#ifndef _TEAMPLAN_H_
#define _TEAMPLAN_H_

// Who plays on which team when a waiting room's match starts. This has nothing but numbers in it, and changes nothing in the game:
// CFSMission::RandomizeSides (fsmission.cpp) fills it in and does what it says.

// The first that fits. Players are moved in this order when the teams are too uneven.
enum TeamPlanKind
{
  c_tpkAny,     // goes anywhere
  c_tpkFriend,  // goes anywhere, with a friend
  c_tpkPick,    // picked a team
  c_tpkFixed    // commands one, and never moves
};

struct TeamPlanPlayer
{
  int           rank;             // at least 1
  TeamPlanKind  kind = c_tpkAny;
  int           side = -1;        // which team they picked or command. MakeTeamPlan sets it for the others, or -1 if no team can take them
  int           friendIndex = -1; // the player whose team they join, or -1
  unsigned      refused = 0;      // a bit for each team that doesn't want them
};

struct TeamPlanRules
{
  int           nTeams;
  bool          rgbOpen[8];
  int           nMaxPlayers;      // on each team
  int           nMinPlayers = 0;  // on each open team, as long as there are enough players for it
  int           maxDifference;    // in players between two teams, or less than 0 for no limit
  int           maxRankGap;       // between the sums of two teams' ranks, or less than 0 for no limit
};

// players has to be sorted by rank, the highest first. Those with a team are placed first, then the others where today's rule
// for picking a team puts them, with their friends. If somebody picked a team or a friend and the teams are then too uneven, or if one is too small,
// players move or change places until they aren't or nothing helps, with as few of those who chose as possible.
void MakeTeamPlan(std::vector<TeamPlanPlayer>& players, const TeamPlanRules& rules);

#endif
