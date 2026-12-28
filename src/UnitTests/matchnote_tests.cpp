// The private note kept with a saved match (src/Inc/matchnote.h).
#include "doctest/doctest.h"
#include "matchnote.h"

namespace
{

void CheckBadNote(const std::string& text)
{
    std::string note = "Keep this";
    CHECK_FALSE(ReadMatchNote(text, note));
    CHECK(note == "Keep this");
}

}

TEST_SUITE_BEGIN("Match note");

TEST_CASE("The note reads back as written")
{
    const std::string text = "HRNOTE 1\nWait for scout 2\nEND\n";
    CHECK(WriteMatchNote("Wait for scout 2") == text);
    std::string note;
    CHECK(ReadMatchNote(text, note));
    CHECK(note == "Wait for scout 2");
}

TEST_CASE("An empty note still has a header and end line unless notes are off")
{
    const std::string text = "HRNOTE 1\n\nEND\n";
    CHECK(WriteMatchNote("") == text);
    std::string note = "Old note";
    CHECK(ReadMatchNote(text, note));
    CHECK(note.empty());
    CHECK(WriteMatchNote("Wait", false).empty());
    CHECK(WriteMatchNote("", false).empty());
}

TEST_CASE("A note holds 240 printable bytes")
{
    CHECK(c_noteLimit == 240);
    std::string full;
    for (int i = 0; i < 240; ++i)
        full += static_cast<char>(32 + i % 95);
    const std::string text = "HRNOTE 1\n" + full + "\nEND\n";
    CHECK(WriteMatchNote(full) == text);
    std::string note;
    CHECK(ReadMatchNote(text, note));
    CHECK(note == full);
    CHECK(WriteMatchNote(full + "x").empty());
    CheckBadNote("HRNOTE 1\n" + full + "x\nEND\n");
}

TEST_CASE("A note rejects control bytes and bytes above 126")
{
    for (int ch : { 9, 0, 10, 13, 31, 127, 128 })
    {
        const std::string bad = std::string("a") + static_cast<char>(ch) + "b";
        CHECK(WriteMatchNote(bad).empty());
        CheckBadNote("HRNOTE 1\n" + bad + "\nEND\n");
        std::string note = "a";
        CHECK_FALSE(EditMatchNote(note, ch));
        CHECK(note == "a");
    }
}

TEST_CASE("Only version 1 with LF lines and nothing after the last LF reads")
{
    CheckBadNote("HRNOTE 2\nWait\nEND\n");
    CheckBadNote("HRNOTE 1\r\nWait\r\nEND\r\n");
    CheckBadNote("HRNOTE 1\nWait\nEND");
    CheckBadNote("HRNOTE 1\nWait\nEND\nx");
    CheckBadNote("HRNOTE 1\nWait\nEND\n" + std::string(1, '\0'));
}

TEST_CASE("Typing and Backspace return true only when the note changes")
{
    std::string note;
    CHECK_FALSE(EditMatchNote(note, 8));
    CHECK(note.empty());
    CHECK(EditMatchNote(note, 32));
    CHECK(note == " ");
    CHECK(EditMatchNote(note, 126));
    CHECK(note == " ~");

    const std::string prefix(239, 'a');
    note = prefix;
    CHECK(EditMatchNote(note, 'b'));
    CHECK(note == prefix + "b");
    CHECK_FALSE(EditMatchNote(note, 'c'));
    CHECK(note == prefix + "b");
    CHECK(EditMatchNote(note, 8));
    CHECK(note == prefix);
}

TEST_CASE("The revision takes six digits between the dots")
{
    CHECK(NoteSuffix(1) == ".000001.note");
    CHECK(NoteSuffix(999999) == ".999999.note");
    CHECK(NoteRevision(".000001.note") == 1);
    CHECK(NoteRevision(".999999.note") == 999999);
    CHECK(NoteSuffix(0).empty());
    CHECK(NoteSuffix(1000000).empty());
}

TEST_CASE("Bad note suffixes give -1")
{
    CHECK(NoteRevision(".000000.note") == -1);
    CHECK(NoteRevision(".00001.note") == -1);
    CHECK(NoteRevision(".0000001.note") == -1);
    CHECK(NoteRevision(".+00001.note") == -1);
    CHECK(NoteRevision(".-00001.note") == -1);
    CHECK(NoteRevision(".000/01.note") == -1);
    CHECK(NoteRevision(".000001.notex") == -1);
    CHECK(NoteRevision(".000001.Note") == -1);
}

TEST_SUITE_END();
