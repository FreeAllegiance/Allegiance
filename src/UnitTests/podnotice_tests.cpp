// The pickup notice shown to nearby pilots.
#include "podnotice.h"
#include "doctest/doctest.h"

#include <limits>

TEST_SUITE("Pod notice")
{
  TEST_CASE("a live pickup offer shows")
  {
    CHECK(ShowPodOffer({31, 7, true, true, true, true, 130}));
  }

  TEST_CASE("an offer needs a serial and a caller")
  {
    CHECK_FALSE(ShowPodOffer({0, 7, true, true, true, true, 130}));
    CHECK_FALSE(ShowPodOffer({31, -1, true, true, true, true, 130}));
  }

  TEST_CASE("only a rescuer can answer for a live friendly pod visible here")
  {
    const PodOffer hidden[] = {
      {31, 7, false, true, true, true, 130},
      {31, 7, true, false, true, true, 130},
      {31, 7, true, true, false, true, 130},
      {31, 7, true, true, true, false, 130}
    };
    for (const PodOffer& offer : hidden)
    {
      CHECK_FALSE(ShowPodOffer(offer));
      CHECK(ReplyToPod(offer, 31, 7, true, true, true) == PodReply::Ignore);
      CHECK(ReplyToPod(offer, 31, 7, true, false, true) == PodReply::Ignore);
    }
  }

  TEST_CASE("showing and answering need finite positive time left")
  {
    const float times[] = {0, -1, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()};
    for (float seconds : times)
    {
      const PodOffer offer = {31, 7, true, true, true, true, seconds};
      CHECK_FALSE(ShowPodOffer(offer));
      CHECK(ReplyToPod(offer, 31, 7, true, true, true) == PodReply::Ignore);
      CHECK(ReplyToPod(offer, 31, 7, true, false, true) == PodReply::Ignore);
    }
  }

  // ReplyToPod(current, shownSerial, shownCaller, pointer, take, legal)

  TEST_CASE("taking the offer needs a legal pickup order")
  {
    const PodOffer offer = {31, 7, true, true, true, true, 130};
    CHECK(ReplyToPod(offer, 31, 7, true, true, true) == PodReply::Take);
    CHECK(ReplyToPod(offer, 31, 7, true, true, false) == PodReply::Ignore);
  }

  TEST_CASE("either way the pilot can dismiss the notice")
  {
    const PodOffer offer = {31, 7, true, true, true, true, 130};
    CHECK(ReplyToPod(offer, 31, 7, true, false, true) == PodReply::Dismiss);
    CHECK(ReplyToPod(offer, 31, 7, true, false, false) == PodReply::Dismiss);
  }

  TEST_CASE("both buttons need the same serial and caller and the pointer")
  {
    const PodOffer offer = {31, 7, true, true, true, true, 130};
    for (bool take : {true, false})
    {
      CHECK(ReplyToPod(offer, 30, 7, true, take, true) == PodReply::Ignore);
      CHECK(ReplyToPod(offer, 31, 8, true, take, true) == PodReply::Ignore);
      CHECK(ReplyToPod(offer, 31, 7, false, take, true) == PodReply::Ignore);
    }
  }

  TEST_CASE("the pilot in the pod sees how to call for help")
  {
    CHECK(PodHintLine("") == "Fly home, or call for help and let a friend pick you up.");
    CHECK(PodHintLine("Space") == "Fly home, or press Space for the mouse pointer and call for help.");
  }

  TEST_CASE("the rescuer sees who needs a pickup and how to answer")
  {
    CHECK(PickupHintLine("Sam", "") == "Fly into the pod, and Sam is back in base at once. You get the rescue in your score.");
    CHECK(PickupHintLine("Jo", "Tab") == "Press Tab for the mouse pointer to answer. Jo is back in base once you fly into the pod.");
  }

  TEST_CASE("the notice gives the distance and travel time when known")
  {
    CHECK(PodNoticeLine("1,900 m", "14 seconds") == "In a pod, 1,900 m from you, about 14 seconds away.");
    CHECK(PodNoticeLine("1,900 m", "") == "In a pod, 1,900 m from you.");
    CHECK(PodNoticeLine("", "14 seconds") == "In a pod.");
    CHECK(PodNoticeLine("", "") == "In a pod.");
  }
}
