#include "teamfilter.h"
#include "doctest/doctest.h"
#include <vector>

TEST_SUITE("Teams filters")
{
  TEST_CASE("the filters start on")
  {
    CHECK(c_bTeamFilters);
  }

  struct Member
  {
    int id;
    int side;
    bool human;
    bool visible;
  };

  static std::vector<int> Members(TeamFilter filter)
  {
    const Member rows[] = {
      { 1, 1, true, true }, { 2, 1, false, true },
      { 3, 2, true, true }, { 4, 2, false, true },
      { 5, 1, false, false }
    };
    std::vector<int> ids;
    for (const Member& row : rows)
      if (InTeamFilter(filter, row.side == 1, row.human, row.visible, false, false))
        ids.push_back(row.id);
    return ids;
  }

  TEST_CASE("Ours keeps our visible pilot and drone and drops both from side 2")
  {
    CHECK(Members(TeamFilter::Ours) == std::vector<int>({ 1, 2 }));
  }

  TEST_CASE("Everyone includes side 2 and leaves out the hidden drone")
  {
    CHECK(Members(TeamFilter::Everyone) == std::vector<int>({ 1, 2, 3, 4 }));
  }

  TEST_CASE("Drones keeps only our visible drone")
  {
    CHECK(Members(TeamFilter::Drones) == std::vector<int>({ 2 }));
  }

  TEST_CASE("Ours and Everyone show a request once if we can review it, Drones never does")
  {
    for (bool visible : { false, true })
    {
      for (TeamFilter filter : { TeamFilter::Ours, TeamFilter::Everyone })
      {
        CHECK(InTeamFilter(filter, true, true, visible, true, true));
        CHECK_FALSE(InTeamFilter(filter, true, true, visible, true, false));
      }
      CHECK_FALSE(InTeamFilter(TeamFilter::Drones, true, true, visible, true, true));
      CHECK_FALSE(InTeamFilter(TeamFilter::Drones, true, true, visible, true, false));
    }
  }

  TEST_CASE("filters off: visibility decides for members and review decides for requests")
  {
    for (TeamFilter filter : { TeamFilter::Ours, TeamFilter::Everyone, TeamFilter::Drones })
    {
      CHECK(InTeamFilter(filter, false, true, true, false, false, false));
      CHECK_FALSE(InTeamFilter(filter, true, false, false, false, true, false));
      CHECK(InTeamFilter(filter, true, true, false, true, true, false));
      CHECK_FALSE(InTeamFilter(filter, true, true, true, true, false, false));
    }
  }

  TEST_CASE("ship 17 must still be on side 2, listed and allowed")
  {
    CHECK(CanPickTeamRow(17, 2, 2, true, true));
    CHECK_FALSE(CanPickTeamRow(17, 2, 3, true, true));
    CHECK_FALSE(CanPickTeamRow(17, 2, 2, false, true));
    CHECK_FALSE(CanPickTeamRow(17, 2, 2, true, false));
  }

  TEST_CASE("id -1 always fails")
  {
    CHECK_FALSE(CanPickTeamRow(-1, 2, 2, true, true));
  }
}
