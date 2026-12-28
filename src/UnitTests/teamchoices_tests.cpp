#include "teamchoices.h"
#include "doctest/doctest.h"

static TeamChoice Teammate()
{
  TeamChoice who;
  who.other = who.ours = who.human = true;
  who.wing = who.leaderAllowed = true;
  return who;
}

TEST_SUITE("Teams choices")
{
  TEST_CASE("team choices start on")
  {
    CHECK(c_bTeamChoices);
  }

  TEST_CASE("all four buttons work for a teammate")
  {
    const TeamChoice who = Teammate();
    for (int button = 0; button < 4; ++button)
    {
      CAPTURE(button);
      CHECK(CanTeamChoice(button, who));
    }
    CHECK_FALSE(CanTeamChoice(4, who));
  }

  TEST_CASE("only order works for our drone and only message for a foreign player")
  {
    TeamChoice drone = Teammate();
    drone.human = false;
    TeamChoice foreign = Teammate();
    foreign.ours = false;
    for (int button = 0; button < 4; ++button)
    {
      CAPTURE(button);
      CHECK(CanTeamChoice(button, drone) == (button == 0));
      CHECK(CanTeamChoice(button, foreign) == (button == 1));
    }
  }

  TEST_CASE("self, a request, training or the switch off blocks every button")
  {
    TeamChoice self = Teammate();
    self.other = false;
    TeamChoice request = Teammate();
    request.request = true;
    TeamChoice training = Teammate();
    training.training = true;
    for (int button = 0; button < 4; ++button)
    {
      CAPTURE(button);
      CHECK_FALSE(CanTeamChoice(button, self));
      CHECK_FALSE(CanTeamChoice(button, request));
      CHECK_FALSE(CanTeamChoice(button, training));
      CHECK_FALSE(CanTeamChoice(button, Teammate(), false));
    }
  }

  TEST_CASE("invite needs a wing and hand over needs permission")
  {
    TeamChoice who = Teammate();
    who.wing = false;
    CHECK_FALSE(CanTeamChoice(2, who));
    who.wing = true;
    who.leaderAllowed = false;
    CHECK_FALSE(CanTeamChoice(3, who));
  }

  TEST_CASE("in play anyone can vote to resign and only a nonleader can call a mutiny")
  {
    CHECK(TeamVote(false, true, false, false, false) == "#resign");
    CHECK(TeamVote(true, true, false, false, false) == "#mutiny");
    CHECK(TeamVote(false, true, false, true, false) == "#resign");
    CHECK(TeamVote(true, true, false, true, false).empty());
  }

  TEST_CASE("while waiting a nonleader can only take command even if playing")
  {
    for (bool playing : { false, true })
    {
      CAPTURE(playing);
      CHECK(TeamVote(true, playing, true, false, false) == "#command");
      CHECK(TeamVote(false, playing, true, false, false).empty());
    }
  }

  TEST_CASE("no votes outside play and waiting, in training, when off or for a waiting leader")
  {
    for (bool take : { false, true })
    {
      CAPTURE(take);
      CHECK(TeamVote(take, false, false, false, false).empty());
      CHECK(TeamVote(take, true, false, false, true).empty());
      CHECK(TeamVote(take, false, true, false, true).empty());
      CHECK(TeamVote(take, true, false, false, false, false).empty());
      CHECK(TeamVote(take, false, true, false, false, false).empty());
      CHECK(TeamVote(take, false, true, true, false).empty());
      CHECK(TeamVote(take, true, true, true, false).empty());
    }
  }

  TEST_CASE("follow needs permission, local visibility, a moving view and no current follow")
  {
    CHECK(CanTeamFollow(true, true, true, false));
    CHECK_FALSE(CanTeamFollow(false, true, true, false));
    CHECK_FALSE(CanTeamFollow(true, false, true, false));
    CHECK_FALSE(CanTeamFollow(true, true, false, false));
    CHECK_FALSE(CanTeamFollow(true, true, true, true));
  }
}
