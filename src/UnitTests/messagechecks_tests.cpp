// Received messages: the checks a server or lobby makes before it reads one (IsWholeMessage, GetSteamTicketSize,
// GetMessageText and GetMessageName in src/Inc/messagecore.h). Messages come in packets, one after another, and each gives its
// own size.
#include "../FedSrv/pch.h"
#include "doctest/doctest.h"
#include <messageslc.h> // the lobby's messages to players, which the server doesn't include

#include <limits>
#include <string>
#include <vector>

namespace
{

const size_t c_cbHeader = sizeof(FEDMESSAGE);

bool IsWhole(CB cbmsg, FEDMSGID fmid, size_t cbLeft)
{
  FEDMESSAGE fm;
  fm.cbmsg = cbmsg;
  fm.fmid = fmid;
  return IsWholeMessage(&fm, cbLeft);
}

// A logon as the client sends it, with a ticket of this size
unsigned int TicketSize(uint32_t cbTicket, int cbmsgChange = 0)
{
  std::vector<BYTE> buffer(sizeof(FMD_C_LOGONREQ) + 100);
  FMD_C_LOGONREQ* pfm = reinterpret_cast<FMD_C_LOGONREQ*>(buffer.data());
  pfm->cbmsg = static_cast<CB>(sizeof(FMD_C_LOGONREQ) + cbmsgChange);
  pfm->fmid = FM_C_LOGONREQ;
  pfm->steamAuthTicketLength = cbTicket;
  return GetSteamTicketSize(*pfm);
}

// The text a server reads from a message that holds just this text after its header. Says "(none)" if it won't take it.
std::string Text(const std::string& strBytes, size_t cbRoom, int ibChange = 0, int cbChange = 0)
{
  std::vector<BYTE> buffer(c_cbHeader + strBytes.size());
  FEDMESSAGE* pfm = reinterpret_cast<FEDMESSAGE*>(buffer.data());
  pfm->cbmsg = static_cast<CB>(buffer.size());
  pfm->fmid = 1;
  memcpy(buffer.data() + c_cbHeader, strBytes.data(), strBytes.size());
  const char* psz = GetMessageText(*pfm, c_cbHeader + ibChange, strBytes.size() + cbChange, cbRoom);
  return psz ? psz : "(none)";
}

// A chat message as it's received, with this many bytes of text after its fixed part and room for more
struct Chat
{
  std::vector<BYTE> buffer;
  FMD_CS_CHATMESSAGE* pfm;

  explicit Chat(const std::string& strBytes) :
    buffer(sizeof(FMD_CS_CHATMESSAGE) + strBytes.size() + 100)
  {
    pfm = reinterpret_cast<FMD_CS_CHATMESSAGE*>(buffer.data());
    pfm->fmid = FM_CS_CHATMESSAGE;
    pfm->cbmsg = static_cast<CB>(sizeof(FMD_CS_CHATMESSAGE) + strBytes.size());
    pfm->ibMessage = sizeof(FMD_CS_CHATMESSAGE);
    pfm->cbMessage = static_cast<CB>(strBytes.size());
    memcpy(buffer.data() + sizeof(FMD_CS_CHATMESSAGE), strBytes.data(), strBytes.size());
  }
};

// A listed game without texts or squads
FMD_LS_LOBBYMISSIONINFO ListedGame(int cTeams, size_t cSquads = 0)
{
  FMD_LS_LOBBYMISSIONINFO fm;
  memset(&fm, 0, sizeof(fm));
  fm.fmid = FM_LS_LOBBYMISSIONINFO;
  fm.cbmsg = sizeof(fm);
  fm.nTeams = cTeams;
  fm.cbrgSquadIDs = static_cast<CB>(cSquads * sizeof(int));
  return fm;
}

std::string RankName(const char* szName, int n)
{
  char szOut[16];
  FormatRankName(szOut, szName, n);
  return szOut;
}

}

TEST_SUITE("Received messages")
{
  TEST_CASE("a message that ends inside its packet is whole")
  {
    CHECK(IsWhole(static_cast<CB>(c_cbHeader), 1, c_cbHeader));
    CHECK(IsWhole(100, 1, 100));
    CHECK(IsWhole(100, 1, 500));
  }

  TEST_CASE("a message that is longer than what is left of its packet is not")
  {
    CHECK_FALSE(IsWhole(101, 1, 100));
    CHECK_FALSE(IsWhole(0xffff, 1, 100));
  }

  TEST_CASE("a message shorter than its own header, or without a number, is not")
  {
    CHECK_FALSE(IsWhole(0, 1, 100));
    CHECK_FALSE(IsWhole(static_cast<CB>(c_cbHeader - 1), 1, 100));
    CHECK_FALSE(IsWhole(100, 0, 100));
  }

  TEST_CASE("what is left of a packet can be too short for a header")
  {
    CHECK_FALSE(IsWholeMessage(NULL, 0));
    CHECK_FALSE(IsWhole(static_cast<CB>(c_cbHeader), 1, c_cbHeader - 1));
  }

  TEST_CASE("a logon's Steam ticket can have any size up to the space for it")
  {
    CHECK(TicketSize(0) == 0);
    CHECK(TicketSize(234) == 234);
    CHECK(TicketSize(1024) == 1024);
    CHECK(TicketSize(234, 100) == 234); // with names and passwords after it
  }

  TEST_CASE("a larger size, or a logon that is too short to hold a ticket, counts as no ticket")
  {
    CHECK(TicketSize(1025) == 0);
    CHECK(TicketSize(0xffffffff) == 0);
    CHECK(TicketSize(234, -1) == 0);
  }

  TEST_CASE("any message number has a name for the logs")
  {
    CHECK(std::string(GetMessageName(FM_C_LOGONREQ)) == "FM_C_LOGONREQ");
    CHECK(std::string(GetMessageName(0)) == "<unknown>");
    CHECK(std::string(GetMessageName(MAXMESSAGES)) == "<unknown>"); // the last place in the list, not used yet
    CHECK(std::string(GetMessageName(MAXMESSAGES + 1)) == "<unknown>");
    CHECK(std::string(GetMessageName(0xffff)) == "<unknown>");
  }

  TEST_CASE("a text is read if it fits with its ending zero")
  {
    const std::string str("Pilot\0", 6);
    CHECK(Text(str, 6) == "Pilot");
    CHECK(Text(str, 100) == "Pilot");
    CHECK(Text(str, 5) == "(none)");
    CHECK(Text(std::string(1, '\0'), 6) == ""); // empty, but there
  }

  TEST_CASE("a text that is missing, has no end or lies outside its message is not read")
  {
    const std::string str("Pilot\0", 6);
    CHECK(Text("", 100) == "(none)");
    CHECK(Text("Pilot", 100) == "(none)");
    CHECK(Text(str, 100, 1) == "(none)");     // starts too late to fit
    CHECK(Text(str, 100, 0, 1) == "(none)");  // longer than the message
    CHECK(Text(str, 100, -1) == "(none)");    // starts in the header
  }

  TEST_CASE("the program knows the size and items of its messages")
  {
    CHECK(GetMsgShapeFromId(FM_CS_CHATMESSAGE).cbFixed == sizeof(FMD_CS_CHATMESSAGE));
    CHECK(GetMsgShapeFromId(FM_CS_CHATMESSAGE).cItems == 1);
    CHECK(GetMsgShapeFromId(FM_LS_LOBBYMISSIONINFO).cItems == 8);
    CHECK(GetMsgShapeFromId(FM_CS_LOGOFF).cItems == 0);
    CHECK(GetMsgShapeFromId(MAXMESSAGES + 1).cbFixed == 0);
  }

  TEST_CASE("a message is sound if its items lie after its fixed part and inside it")
  {
    Chat chat(std::string("Hello\0", 6));
    CHECK(IsSoundMessage(*chat.pfm));
    chat.pfm->cbMessage = 7;
    CHECK_FALSE(IsSoundMessage(*chat.pfm)); // ends after the message
    chat.pfm->cbMessage = 6;
    chat.pfm->ibMessage = sizeof(FMD_CS_CHATMESSAGE) - 1;
    CHECK_FALSE(IsSoundMessage(*chat.pfm)); // starts in the fixed part
    chat.pfm->ibMessage = 0xffff;
    CHECK_FALSE(IsSoundMessage(*chat.pfm));
    chat.pfm->cbMessage = 0;
    CHECK(IsSoundMessage(*chat.pfm)); // empty, so where it starts doesn't matter
  }

  TEST_CASE("a message that is too short for its number, or too long to pass on, is not sound")
  {
    Chat chat("");
    CHECK(IsSoundMessage(*chat.pfm));
    chat.pfm->cbmsg = sizeof(FMD_CS_CHATMESSAGE) - 1;
    CHECK_FALSE(IsSoundMessage(*chat.pfm));
    chat.pfm->cbmsg = c_cbMsgMax;
    CHECK(IsSoundMessage(*chat.pfm));
    chat.pfm->cbmsg = c_cbMsgMax + 1;
    CHECK_FALSE(IsSoundMessage(*chat.pfm));
  }

  TEST_CASE("a text may be left out, but not damaged")
  {
    CHECK(FM_VAR_TEXT_OK(Chat(std::string("Hello\0", 6)).pfm, Message));
    CHECK(FM_VAR_TEXT_OK(Chat("").pfm, Message));
    CHECK_FALSE(FM_VAR_TEXT_OK(Chat("Hello").pfm, Message));
  }

  TEST_CASE("a text without an ending stops at the end of its item")
  {
    Chat chat("Hello");
    chat.buffer[sizeof(FMD_CS_CHATMESSAGE) + 5] = 'X';
    CHECK(FM_VAR_REF_STDSTRING(chat.pfm, Message) == "Hello");
  }

  TEST_CASE("a fixed size text gets an ending")
  {
    char sz[4] = { 'a', 'b', 'c', 'd' };
    EndText(sz);
    CHECK(std::string(sz) == "abc");
  }

  TEST_CASE("a rank's name gets its number, and nothing else in it counts as a format")
  {
    CHECK(RankName("Pilot %d", 3) == "Pilot 3");
    CHECK(RankName("Pilot", 3) == "Pilot");
    CHECK(RankName("%s %n %d", 3) == "%s %n 3");
    CHECK(RankName("%d %d", 3) == "3 %d");
    CHECK(RankName("A name that is much too long", 3) == "A name that is ");
  }

  TEST_CASE("only as many ranks are read as were sent")
  {
    CHECK(GetUsableRankCount(5, 5) == 5);
    CHECK(GetUsableRankCount(6, 5) == 5);
    CHECK(GetUsableRankCount(4, 5) == 4);
    CHECK(GetUsableRankCount(-1, 5) == 0);
  }

  TEST_CASE("a listed game has at most six teams and squads")
  {
    CHECK(IsUsableMissionInfo(ListedGame(6, 6)));
    CHECK_FALSE(IsUsableMissionInfo(ListedGame(7)));
    CHECK_FALSE(IsUsableMissionInfo(ListedGame(2, 7)));
  }

  TEST_CASE("a server's cores are counted from what it sent, up to 32")
  {
    CHECK(GetUsableCoreCount(3, 3 * sizeof(StaticCoreInfo)) == 3);
    CHECK(GetUsableCoreCount(4, 3 * sizeof(StaticCoreInfo)) == 3);
    CHECK(GetUsableCoreCount(-1, 3 * sizeof(StaticCoreInfo)) == 0);
    CHECK(GetUsableCoreCount(40, 40 * sizeof(StaticCoreInfo)) == 32);
  }

  TEST_CASE("a game server can't send the lobby's messages, except for squads")
  {
    CHECK(IsFromLobbyOnly(FM_LS_LOBBYMISSIONINFO));
    CHECK(IsFromLobbyOnly(FM_LS_MISSION_GONE));
    CHECK(IsFromLobbyOnly(FM_L_TOKEN));
    CHECK_FALSE(IsFromLobbyOnly(FM_LS_SQUAD_MEMBERSHIPS));
    CHECK_FALSE(IsFromLobbyOnly(FM_S_LOGONACK));
  }
}

TEST_SUITE("Values from other computers")
{
  TEST_CASE("orders")
  {
    CHECK(IsCommandSlot(0));
    CHECK(IsCommandSlot(c_cmdMax - 1));
    CHECK_FALSE(IsCommandSlot(-1));
    CHECK_FALSE(IsCommandSlot(c_cmdMax));
    CHECK(IsCommandID(c_cidDoNothing));
    CHECK(IsCommandID(c_cidMax - 1));
    CHECK_FALSE(IsCommandID(c_cidDoNothing - 1));
    CHECK_FALSE(IsCommandID(c_cidMax));
  }

  TEST_CASE("team numbers")
  {
    CHECK(IsTeamNumber(0));
    CHECK(IsTeamNumber(c_cSidesMax - 1));
    CHECK_FALSE(IsTeamNumber(c_cSidesMax));
    CHECK_FALSE(IsTeamNumber(SIDE_TEAMLOBBY));
  }

  TEST_CASE("a rack fires no more missiles than it holds")
  {
    CHECK(GetMissilesToFire(2, 5) == 2);
    CHECK(GetMissilesToFire(5, 2) == 2);
    CHECK(GetMissilesToFire(1, 0) == 0);
    CHECK(GetMissilesToFire(1, -1) == 0);
  }

  TEST_CASE("a missile's lock")
  {
    CHECK(GetUsableLock(0.0f) == 0.0f);
    CHECK(GetUsableLock(0.5f) == 0.5f);
    CHECK(GetUsableLock(1.0f) == 1.0f);
    CHECK(GetUsableLock(-1.0f) == 0.0f);
    CHECK(GetUsableLock(1000.0f) == 1.0f);
    CHECK(GetUsableLock(std::numeric_limits<float>::quiet_NaN()) == 0.0f);
  }

  TEST_CASE("turrets come after the weapons that the pilot fires")
  {
    CHECK(IsTurretPlace(2, 2, 4));
    CHECK(IsTurretPlace(3, 2, 4));
    CHECK_FALSE(IsTurretPlace(1, 2, 4));
    CHECK_FALSE(IsTurretPlace(4, 2, 4));
    CHECK_FALSE(IsTurretPlace(NA, 0, 4)); // an observer
    CHECK_FALSE(IsTurretPlace(c_maxMountedWeapons, 0, c_maxMountedWeapons + 1));
  }

  TEST_CASE("alliance numbers")
  {
    CHECK(GetUsableAlliance(NA) == NA);
    CHECK(GetUsableAlliance(0) == 0);
    CHECK(GetUsableAlliance(c_cAlliancesMax - 1) == c_cAlliancesMax - 1);
    CHECK(GetUsableAlliance(c_cAlliancesMax) == NA);
    CHECK(GetUsableAlliance(-2) == NA);
    CHECK(GetUsableAlliance(127) == NA);
  }

  TEST_CASE("scrambling a text without a key leaves it as it is")
  {
    char szScrambled[16] = "";
    char szBack[16] = "";
    ZScramble(szScrambled, "12345", "");
    CHECK(std::string(szScrambled) == "12345");
    ZUnscramble(szBack, szScrambled, "");
    CHECK(std::string(szBack) == "12345");

    ZScramble(szScrambled, "12345", "name");
    ZUnscramble(szBack, szScrambled, "name");
    CHECK(std::string(szBack) == "12345");
  }

  TEST_CASE("only chaff, mines and probes are dropped")
  {
    CHECK(IsDispenserSlot(ET_ChaffLauncher));
    CHECK(IsDispenserSlot(ET_Dispenser));
    CHECK_FALSE(IsDispenserSlot(ET_Weapon));
    CHECK_FALSE(IsDispenserSlot(ET_Magazine));
    CHECK_FALSE(IsDispenserSlot(-1));
    CHECK_FALSE(IsDispenserSlot(ET_MAX));
  }

  TEST_CASE("a client takes only the exported form of an object")
  {
    std::vector<BYTE> zeros(2000);
    CHECK(IsExportedObject(OT_station, zeros.data(), sizeof(DataStationIGC)));
    CHECK_FALSE(IsExportedObject(OT_station, zeros.data(), sizeof(DataStationIGC) - 1));
    CHECK_FALSE(IsExportedObject(OT_ship, zeros.data(), sizeof(DataShipIGC)));
    CHECK_FALSE(IsExportedObject(OT_station, NULL, 0));

    DataMineExport mine;
    memset(&mine, 0, sizeof(mine));
    CHECK_FALSE(IsExportedObject(OT_mine, &mine, sizeof(mine)));
    mine.exportF = true;
    CHECK(IsExportedObject(OT_mine, &mine, sizeof(mine)));
  }

  TEST_CASE("types come from the static core file, not from a server")
  {
    std::vector<BYTE> zeros(sizeof(DataWeaponTypeIGC) + sizeof(DataStationTypeIGC));
    CHECK_FALSE(IsExportedObject(OT_partType, zeros.data(), sizeof(DataLauncherTypeIGC)));
    CHECK_FALSE(IsExportedObject(OT_stationType, zeros.data(), sizeof(DataStationTypeIGC)));
  }

  TEST_CASE("nothing is made from a server's objects before the static core is there")
  {
    std::vector<BYTE> zeros(2000);
    CHECK_FALSE(PrepareExportedObject(NULL, OT_cluster, zeros.data(), sizeof(DataClusterIGC)));

    ImissionIGC* pMission = CreateMission();
    CHECK_FALSE(PrepareExportedObject(pMission, OT_cluster, zeros.data(), sizeof(DataClusterIGC)));
    CHECK_FALSE(PrepareExportedObject(pMission, OT_station, zeros.data(), sizeof(DataStationIGC)));
    delete pMission;
  }

  TEST_CASE("wing numbers")
  {
    CHECK(IsWingNumber(NA)); // no wing
    CHECK(IsWingNumber(0));
    CHECK(IsWingNumber(c_widMax - 1));
    CHECK_FALSE(IsWingNumber(c_widMax));
    CHECK_FALSE(IsWingNumber(NA - 1));
  }

  TEST_CASE("ship numbers")
  {
    CHECK(CFSShip::GetShipFromID(NA) == NULL);
    CHECK(CFSShip::GetShipFromID(c_cShipsMax) == NULL);
    CHECK(CFSShip::GetShipFromID(32767) == NULL);
  }

  TEST_CASE("a server's address has to match in full")
  {
    CHECK(IsSameServerAddress("10.0.0.4", "10.0.0.4"));
    CHECK(IsSameServerAddress("10.0.0.4", "10.0.0.4 ; the big one"));
    CHECK(IsSameServerAddress("10.0.0.4", "10.0.0.4:2303"));
    CHECK_FALSE(IsSameServerAddress("10.0.0.4", "10.0.0.42"));
    CHECK_FALSE(IsSameServerAddress("10.0.0.42", "10.0.0.4"));
    CHECK_FALSE(IsSameServerAddress("10.0", "10.0.0.4"));
    CHECK_FALSE(IsSameServerAddress("", "10.0.0.4"));
  }

  TEST_CASE("places for parts")
  {
    CHECK(IsPartPlace(ET_Shield, 0));
    CHECK_FALSE(IsPartPlace(ET_Shield, 1));
    CHECK(IsPartPlace(ET_Weapon, c_maxMountedWeapons - 1));
    CHECK_FALSE(IsPartPlace(ET_Weapon, c_maxMountedWeapons));
    CHECK(IsPartPlace(ET_Shield, -1)); // the hold
    CHECK(IsPartPlace(NA, -c_maxCargo)); // where any type matches
    CHECK_FALSE(IsPartPlace(ET_Shield, c_mountNA));
    CHECK_FALSE(IsPartPlace(NA, 0));
    CHECK_FALSE(IsPartPlace(ET_MAX, 0));
  }

  TEST_CASE("kinds of chat")
  {
    CHECK(IsChatTarget(CHAT_EVERYONE));
    CHECK(IsChatTarget(CHAT_NOSELECTION));
    CHECK_FALSE(IsChatTarget(CHAT_MAX));
    CHECK_FALSE(IsChatTarget(-1));
  }

  TEST_CASE("a text for a web form stays in its own field")
  {
    CHECK(EscapeFormField("") == "");
    CHECK(EscapeFormField("Abc-1_2.3~") == "Abc-1_2.3~");
    CHECK(EscapeFormField("a&b=c d%+") == "a%26b%3Dc%20d%25%2B");
    CHECK(EscapeFormField("\xE9\r\n") == "%E9%0D%0A");
  }

  TEST_CASE("game settings that can't be right")
  {
    MissionParams mp;
    CHECK(mp.Invalid() == NULL);

    mp.mmMapType = c_mmMax;
    CHECK(mp.Invalid() != NULL);
    mp.Reset();
    mp.nPlayerSectorAsteroids = -1;
    CHECK(mp.Invalid() != NULL);
    mp.Reset();
    mp.dtGameLength = -1.0f;
    CHECK(mp.Invalid() != NULL);
    mp.Reset();
    mp.fHe3Density = std::numeric_limits<float>::quiet_NaN();
    CHECK(mp.Invalid() != NULL);
    mp.Reset();
    mp.dtGameLength = 360.0f * 60.0f; // the longest choice there is
    CHECK(mp.Invalid() == NULL);
  }

  TEST_CASE("a size in a map file has to fit in the rest of the file")
  {
    CHECK(IsIGCDataSize(0, 0));
    CHECK(IsIGCDataSize(100, 100));
    CHECK_FALSE(IsIGCDataSize(101, 100));
    CHECK_FALSE(IsIGCDataSize(-1, 100));
    CHECK_FALSE(IsIGCDataSize(std::numeric_limits<int>::min(), 100));
    CHECK_FALSE(IsIGCDataSize(std::numeric_limits<int>::max(), 100));
    CHECK_FALSE(IsIGCDataSize(0, -4)); // the file ends before its size does
  }
}
