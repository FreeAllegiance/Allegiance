// Which answers of the lobby still count after the player cancelled a join (src/Inc/joinrequests.h)
#include "doctest/doctest.h"
#include "joinrequests.h"

TEST_SUITE("Cancelling a join")
{
  TEST_CASE("an answer to what was asked for counts, once")
  {
    JoinRequests requests;
    requests.AskToJoin(500);
    CHECK(requests.OnJoin(500));
    CHECK_FALSE(requests.OnJoin(500));
  }

  TEST_CASE("nothing counts that nobody asked for")
  {
    JoinRequests requests;
    CHECK_FALSE(requests.OnJoin(500));
    CHECK_FALSE(requests.OnJoin(0));
    CHECK_FALSE(requests.OnJoinRefused());
    CHECK_FALSE(requests.OnCreateAck(500));
    CHECK_FALSE(requests.OnCreateRefused());
  }

  TEST_CASE("a late answer to a cancelled join doesn't disturb the next one")
  {
    JoinRequests requests;
    requests.AskToJoin(500);
    requests.CancelAll();
    requests.AskToJoin(600);
    CHECK_FALSE(requests.OnJoin(500));
    CHECK(requests.OnJoin(600));
  }

  TEST_CASE("the same game again: the first answer is the cancelled one's")
  {
    JoinRequests requests;
    requests.AskToJoin(500);
    requests.CancelAll();
    requests.AskToJoin(500);
    CHECK_FALSE(requests.OnJoin(500));
    CHECK(requests.OnJoin(500));
  }

  TEST_CASE("a refusal doesn't name its game, so they go in order")
  {
    JoinRequests requests;
    requests.AskToJoin(500);
    requests.CancelAll();
    requests.AskToJoin(600);
    CHECK_FALSE(requests.OnJoinRefused());
    CHECK(requests.OnJoinRefused());
  }

  TEST_CASE("a cancelled game is ready after the player joined another")
  {
    JoinRequests requests;
    requests.AskToCreate();
    CHECK(requests.OnCreateAck(700));
    requests.CancelAll();
    requests.AskToJoin(600);
    CHECK(requests.OnJoin(600));
    CHECK_FALSE(requests.OnJoin(700));
  }

  TEST_CASE("cancelled before the lobby even said yes, and then created again")
  {
    JoinRequests requests;
    requests.AskToCreate();
    requests.CancelAll();
    requests.AskToCreate();
    CHECK_FALSE(requests.OnCreateAck(700));
    CHECK(requests.OnCreateAck(800));
    CHECK_FALSE(requests.OnJoin(700));
    CHECK(requests.OnJoin(800));
  }

  TEST_CASE("the lobby refuses a cancelled game, and creates the next")
  {
    JoinRequests requests;
    requests.AskToCreate();
    requests.CancelAll();
    requests.AskToCreate();
    CHECK_FALSE(requests.OnCreateRefused());
    CHECK(requests.OnCreateAck(800));
    CHECK(requests.OnJoin(800));
  }

  TEST_CASE("a game that is gone before it was ready leaves nothing, and joins aren't touched")
  {
    JoinRequests requests;
    requests.AskToCreate();
    CHECK(requests.OnCreateAck(700));
    requests.AskToJoin(600);
    requests.OnGameGone(700);
    requests.OnGameGone(600); // the lobby still refuses this one
    CHECK_FALSE(requests.OnJoin(700));
    CHECK(requests.OnJoinRefused());
  }

  TEST_CASE("with the lobby gone, nothing is waited for")
  {
    JoinRequests requests;
    requests.AskToJoin(500);
    requests.Clear();
    CHECK_FALSE(requests.OnJoin(500));
  }
}
