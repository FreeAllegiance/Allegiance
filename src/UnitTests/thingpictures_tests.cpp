#include "thingpictures.h"
#include "doctest/doctest.h"

#include <set>

namespace {
  const ThingIcon icons[] = {
    ThingIcon::Rock, ThingIcon::Helium, ThingIcon::Uranium, ThingIcon::Silicon, ThingIcon::Carbon,
    ThingIcon::Probe, ThingIcon::Pickup, ThingIcon::Pulse, ThingIcon::Tech, ThingIcon::Power, ThingIcon::Artifact,
    ThingIcon::Aleph, ThingIcon::Mine, ThingIcon::Missile, ThingIcon::Cash, ThingIcon::Flag, ThingIcon::Point
  };

  void CheckFile(ThingIcon icon, const std::string& name, const std::string& file) {
    CAPTURE(name);
    CHECK(GetThingFile(icon) == file);
    CHECK(GetThingFile(GetThingIcon(name)) == file);
  }
}

TEST_SUITE("Thing pictures") {
  TEST_CASE("The five rocks keep their own pictures") {
    CheckFile(ThingIcon::Rock, "meteoricon", "space-rock");
    CheckFile(ThingIcon::Helium, "heliumrock", "space-helium");
    CheckFile(ThingIcon::Uranium, "hotrock", "space-uranium");
    CheckFile(ThingIcon::Silicon, "copperrock", "space-silicon");
    CheckFile(ThingIcon::Carbon, "carbonrock", "space-carbon");
  }

  TEST_CASE("The three probes keep their own pictures") {
    CheckFile(ThingIcon::Probe, "probe", "space-probe");
    CheckFile(ThingIcon::Pickup, "pickupprobe", "space-pickup");
    CheckFile(ThingIcon::Pulse, "pulseprobe", "space-pulse");
  }

  TEST_CASE("Tech, power and artifact crates keep their own pictures") {
    CheckFile(ThingIcon::Tech, "icontech", "space-tech");
    CheckFile(ThingIcon::Power, "iconpu", "space-power");
    CheckFile(ThingIcon::Artifact, "articon", "space-artifact");
  }

  TEST_CASE("Aleph, mine, missile, cash, flag and point have pictures in space") {
    CheckFile(ThingIcon::Aleph, "aleph", "space-aleph");
    CheckFile(ThingIcon::Mine, "minefield", "space-mine");
    CheckFile(ThingIcon::Missile, "missle", "space-missile");
    CHECK(GetThingFile(ThingIcon::Missile) != "sharp-missile");
    CheckFile(ThingIcon::Cash, "cashicon", "space-cash");
    CheckFile(ThingIcon::Flag, "flag", "space-flag");
    CheckFile(ThingIcon::Point, "buoyicon", "space-point");
  }

  TEST_CASE("All 17 names are different and have no path, extension or capital letters") {
    std::set<std::string> files;
    for (ThingIcon icon : icons) {
      const std::string file = GetThingFile(icon);
      CHECK(file.find_first_of("/\\.ABCDEFGHIJKLMNOPQRSTUVWXYZ") == std::string::npos);
      files.insert(file);
    }
    CHECK(files.size() == 17);
  }

  TEST_CASE("None, unknown and dericon have no picture") {
    CHECK(GetThingFile(ThingIcon::None).empty());
    CHECK(GetThingFile(GetThingIcon("unknown")).empty());
    CHECK(GetThingFile(GetThingIcon("dericon")).empty());
  }

  TEST_CASE("Both pictures and shapes must be on for every icon") {
    for (ThingIcon icon : icons) {
      CAPTURE(static_cast<int>(icon));
      CHECK_FALSE(GetThingFile(icon, true, true).empty());
      CHECK(GetThingFile(icon, true, false).empty());
      CHECK(GetThingFile(icon, false, true).empty());
      CHECK(GetThingFile(icon, false, false).empty());
    }
  }
}
