#ifndef _SAVEDMATCHES_H_
#define _SAVEDMATCHES_H_

#include "matchsave.h"
#include "matchview.h"
#include "matchlist.h"
#include "matchfind.h"
#include "matchnote.h"
#include "matchdelete.h"
#include <functional>
#include <map>
#include <memory>
#include <set>
#include "resultsrules.h"

namespace SavedMatches
{
    constexpr bool enabled = c_bSaveMatches && c_bMatchRecord && c_bMatchResults;
    constexpr bool listEnabled = enabled && c_bOpenMatch && c_bMatchList;
    constexpr bool removeEnabled = listEnabled && c_bRemoveMatch;

    constexpr bool notesEnabled = listEnabled && c_bFindMatches && c_bMatchNote;

    inline std::string UtcNow()
    {
        SYSTEMTIME time;
        GetSystemTime(&time);
        if (time.wYear < 2000 || time.wYear > 9999)
            return {};
        char utc[18];
        sprintf_s(utc, "%04d%02d%02d%02d%02d%02d%03d", time.wYear, time.wMonth, time.wDay,
            time.wHour, time.wMinute, time.wSecond, time.wMilliseconds);
        return utc;
    }

    inline bool Directory(const std::string& path)
    {
        DWORD attrs = GetFileAttributesA(path.c_str());
        return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) &&
            !(attrs & FILE_ATTRIBUTE_REPARSE_POINT);
    }

    inline bool PrepareFolder(std::string& folder, bool create = true)
    {
        wchar_t module[MAX_PATH];
        DWORD length = GetModuleFileNameW(NULL, module, MAX_PATH);
        if (!length || length >= MAX_PATH)
            return false;
        // The narrow path must still point at the actual executable directory.
        const std::string base = GetExecutablePath();
        const std::wstring full(module);
        wchar_t wide[MAX_PATH];
        if (!MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, base.c_str(), -1, wide, MAX_PATH) ||
            full.substr(0, full.find_last_of(L'\\')) != wide)
            return false;
        folder = base + "\\Matches";
        if (folder.size() + 1 + 30 >= MAX_PATH || folder.compare(1, 2, ":\\") != 0 ||
            !((folder[0] >= 'A' && folder[0] <= 'Z') || (folder[0] >= 'a' && folder[0] <= 'z')) ||
            folder.find_first_of(":/", 2) != std::string::npos)
            return false;

        // Check each parent before creating anything.
        for (size_t end = folder.find('\\', 3); end != std::string::npos; end = folder.find('\\', end + 1)) {
            if (folder[end - 1] == '\\' || folder[end - 1] == '.' || folder[end - 1] == ' ' ||
                !Directory(folder.substr(0, end)))
                return false;
        }
        if (!create && GetFileAttributesA(folder.c_str()) == INVALID_FILE_ATTRIBUTES) {
            if (GetLastError() != ERROR_FILE_NOT_FOUND)
                return false;
            folder.clear();
            return true;
        }
        if (create && !CreateDirectoryA(folder.c_str(), NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
            return false;
        return Directory(folder);
    }

    struct FileInfo {
        std::string leaf;
        BY_HANDLE_FILE_INFORMATION info = {};
        size_t fingerprint = 0;
    };

    struct Summary : FileInfo {
        std::string map, outcome, length, note;
        int pilots = 0;
    };

    inline int SplitNote(const std::string& leaf)
    {
        std::string utc;
        int serial;
        bool star;
        if (leaf.size() != 33 || !SplitMatchLeaf(leaf.substr(0, 21) + ".hrm", utc, serial, star))
            return -1;
        return NoteRevision(leaf.substr(21));
    }

    // Bad data can be skipped. A failed open or short read leaves the count uncertain.
    inline bool ReadData(HANDLE file, std::string& data, FileInfo& row, DWORD limit, bool& complete)
    {
        auto& info = row.info;
        if (GetFileType(file) != FILE_TYPE_DISK || !GetFileInformationByHandle(file, &info)) {
            complete = false;
            return false;
        }
        if ((info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE)) ||
            info.nNumberOfLinks != 1 || info.nFileSizeHigh || !info.nFileSizeLow || info.nFileSizeLow > limit)
            return false;

        data.assign(info.nFileSizeLow, '\0');
        DWORD count;
        char extra;
        if (!ReadFile(file, &data[0], info.nFileSizeLow, &count, NULL) || count != info.nFileSizeLow ||
            !ReadFile(file, &extra, 1, &count, NULL) || count != 0) {
            complete = false;
            return false;
        }
        row.fingerprint = std::hash<std::string>()(data);
        return true;
    }

    inline bool LoadData(const std::string& leaf, std::string& data, FileInfo& row, DWORD limit, bool& complete)
    {
        std::string folder;
        if (!PrepareFolder(folder, false) || folder.empty() || folder.size() + 1 + leaf.size() >= MAX_PATH) {
            complete = false;
            return false;
        }
        HANDLE file = CreateFileA((folder + "\\" + leaf).c_str(), GENERIC_READ, FILE_SHARE_READ, NULL,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (file == INVALID_HANDLE_VALUE) {
            complete = false;
            return false;
        }
        std::unique_ptr<void, decltype(&CloseHandle)> handle(file, CloseHandle);
        bool valid = ReadData(file, data, row, limit, complete);
        if (!CloseHandle(handle.release())) {
            complete = false;
            return false;
        }
        return valid;
    }

    inline bool Load(const std::string& leaf, SavedMatch& match, Summary& row, bool& complete,
        std::string* shown = nullptr)
    {
        std::string utc, data;
        int serial;
        bool starred;
        if (!enabled || !c_bOpenMatch || !SplitMatchLeaf(leaf, utc, serial, starred)) {
            complete = false;
            return false;
        }
        if (!LoadData(leaf, data, row, c_matchBytes, complete) || !ReadMatch(data, match))
            return false;
        if (shown)
            shown->swap(data);
        return true;
    }

    inline bool Load(const std::string& leaf, SavedMatch& match)
    {
        Summary row;
        bool complete = true;
        return Load(leaf, match, row, complete);
    }

    inline bool SameFile(const FileInfo& row, const FileInfo& current)
    {
        const auto& a = row.info;
        const auto& b = current.info;
        if (a.dwVolumeSerialNumber != b.dwVolumeSerialNumber ||
            a.nFileIndexHigh != b.nFileIndexHigh || a.nFileIndexLow != b.nFileIndexLow ||
            (!b.nFileIndexHigh && !b.nFileIndexLow) || a.nFileSizeLow != b.nFileSizeLow ||
            CompareFileTime(&a.ftCreationTime, &b.ftCreationTime) ||
            CompareFileTime(&a.ftLastWriteTime, &b.ftLastWriteTime) || row.fingerprint != current.fingerprint)
            return false;

        return true;
    }

    inline bool CheckedFile(HANDLE file, const FileInfo& row, bool note = false, const std::string* shown = nullptr)
    {
        FileInfo current;
        bool complete = true;
        std::string data, line;
        SavedMatch match;
        if (!ReadData(file, data, current, note ? c_noteLimit + 14 : c_matchBytes, complete) ||
            !SameFile(row, current) || (shown && data != *shown) ||
            !(note ? ReadMatchNote(data, line) : ReadMatch(data, match)))
            return false;

        // A case-insensitive open must not turn a renamed file into a match.
        wchar_t path[MAX_PATH + 4];
        DWORD length = GetFinalPathNameByHandleW(file, path, MAX_PATH + 4, FILE_NAME_NORMALIZED);
        if (!length || length >= MAX_PATH + 4)
            return false;
        const std::wstring full(path);
        if (full.substr(full.find_last_of(L'\\') + 1) != std::wstring(row.leaf.begin(), row.leaf.end()))
            return false;
        return true;
    }

    inline bool RemoveScore(const FileInfo& row, const std::string* confirmed)
    {
        std::string utc, folder;
        int serial;
        bool starred;
        if (!listEnabled || !SplitMatchLeaf(row.leaf, utc, serial, starred) ||
            (confirmed ? !removeEnabled : starred) ||
            !PrepareFolder(folder, false) || folder.empty())
            return false;
        HANDLE file = CreateFileA((folder + "\\" + row.leaf).c_str(), GENERIC_READ | DELETE, 0, NULL,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        std::unique_ptr<void, decltype(&CloseHandle)> handle(file, CloseHandle);
        if (!CheckedFile(file, row, false, confirmed))
            return false;
        const std::string other = folder + "\\" + MatchLeaf(utc, serial, !starred);
        if (GetFileAttributesA(other.c_str()) != INVALID_FILE_ATTRIBUTES || GetLastError() != ERROR_FILE_NOT_FOUND)
            return false;
        FILE_DISPOSITION_INFO disposition = { TRUE };
        return SetFileInformationByHandle(file, FileDispositionInfo, &disposition, sizeof(disposition)) &&
            CloseHandle(handle.release());
    }

    inline bool RemoveNotes(const std::string& key, const std::vector<FileInfo>& notes)
    {
        for (const auto& note : notes) {
            std::string folder;
            if (!c_bMatchNote || SplitNote(note.leaf) < 1 || note.leaf.substr(0, 21) != key ||
                !PrepareFolder(folder, false) || folder.empty())
                return false;
            HANDLE file = CreateFileA((folder + "\\" + note.leaf).c_str(), GENERIC_READ | DELETE, 0, NULL,
                OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
            if (file == INVALID_HANDLE_VALUE)
                return false;
            std::unique_ptr<void, decltype(&CloseHandle)> handle(file, CloseHandle);
            FILE_DISPOSITION_INFO disposition = { TRUE };
            if (!CheckedFile(file, note, true) ||
                !SetFileInformationByHandle(file, FileDispositionInfo, &disposition, sizeof(disposition)) ||
                !CloseHandle(handle.release()))
                return false;
        }
        return true;
    }

    struct Listing {
        bool complete = false;
        std::map<std::string, Summary> rows;
        std::vector<std::string> keys;
        std::string warning;
        unsigned long long bytes = 0;
    };

    // A clock correction can put the last save outside the newest hundred.
    inline std::string& LastSave()
    {
        static std::string leaf;
        return leaf;
    }

    // Matches that lost their star since the game started. They stay until the next start, so a wrong click can be taken back.
    inline std::set<std::string>& Unstarred()
    {
        static std::set<std::string> keys;
        return keys;
    }

    inline bool SetStar(const std::string& leaf, bool star, std::string& changed)
    {
        std::string utc, folder;
        int serial;
        bool wasStar;
        SavedMatch match;
        Summary row;
        bool complete = true;
        if (!listEnabled || !c_bFindMatches || !SplitMatchLeaf(leaf, utc, serial, wasStar) || star == wasStar ||
            !Load(leaf, match, row, complete) || !PrepareFolder(folder, false) || folder.empty())
            return false;
        row.leaf = leaf;
        HANDLE file = CreateFileA((folder + "\\" + leaf).c_str(), GENERIC_READ | DELETE, 0, NULL,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (file == INVALID_HANDLE_VALUE)
            return false;
        std::unique_ptr<void, decltype(&CloseHandle)> handle(file, CloseHandle);
        if (!CheckedFile(file, row))
            return false;

        // Rename the handle we checked. Never replace an existing copy.
        const std::string name = MatchLeaf(utc, serial, star);
        const DWORD size = sizeof(FILE_RENAME_INFO) + MAX_PATH * sizeof(wchar_t);
        std::unique_ptr<BYTE[]> buffer(new BYTE[size]());
        auto rename = reinterpret_cast<FILE_RENAME_INFO*>(buffer.get());
        int length = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, (folder + "\\" + name).c_str(),
            -1, rename->FileName, MAX_PATH);
        if (!length)
            return false;
        rename->ReplaceIfExists = FALSE;
        rename->FileNameLength = (length - 1) * sizeof(wchar_t);
        if (!SetFileInformationByHandle(file, FileRenameInfo, rename, size))
            return false;
        if (LastSave() == leaf)
            LastSave() = name;
        if (star)
            Unstarred().erase(name.substr(0, 21));
        else
            Unstarred().insert(name.substr(0, 21));
        changed = name;
        return true;
    }

    // Keep even unreadable revisions reserved. Only checked files can be removed.
    using Revisions = std::map<int, bool>;
    using NoteNames = std::map<std::string, Revisions>;

    inline bool FindNames(std::map<std::string, std::string>& names, NoteNames& notes, int& skipped,
        bool reserveOnly = false)
    {
        std::string folder;
        if (!PrepareFolder(folder, false))
            return false;
        if (folder.empty())
            return true;
        wchar_t pattern[MAX_PATH];
        if (!MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, (folder + "\\*").c_str(), -1, pattern, MAX_PATH))
            return false;
        WIN32_FIND_DATAW entry;
        HANDLE search = FindFirstFileW(pattern, &entry);
        if (search == INVALID_HANDLE_VALUE)
            return GetLastError() == ERROR_FILE_NOT_FOUND;
        std::unique_ptr<void, decltype(&FindClose)> handle(search, FindClose);
        int count = 0;
        bool complete = true;
        do {
            const std::wstring wide(entry.cFileName);
            if (wide == L"." || wide == L"..")
                continue;
            if (++count > 4096)
                return false;
            // Do not let a Windows code page substitute characters in a foreign name.
            if (wide.find_first_not_of(L"0123456789-.starhmpnoe") != std::wstring::npos) {
                ++skipped;
                continue;
            }
            std::string leaf;
            for (wchar_t c : wide)
                leaf += (char)c;
            std::string utc;
            int serial;
            bool star;
            const bool unsafe = (entry.dwFileAttributes &
                (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DEVICE)) != 0;
            if (!unsafe && leaf.size() == 29 && leaf.substr(25) == ".tmp" &&
                SplitMatchLeaf(leaf.substr(0, 25), utc, serial, star))
                continue;
            if (!unsafe && leaf.size() == 37 && leaf.substr(33) == ".tmp" && SplitNote(leaf.substr(0, 33)) > 0)
                continue;
            const int revision = SplitNote(leaf);
            if (revision > 0) {
                notes[leaf.substr(0, 21)][revision] = !unsafe;
                continue;
            }
            if (!SplitMatchLeaf(leaf, utc, serial, star)) {
                ++skipped;
                continue;
            }
            if (reserveOnly)
                continue;
            // Reserve even unsafe keys. Neither copy of a duplicate can be trusted.
            auto added = names.emplace(leaf.substr(0, 21), leaf);
            auto& name = added.first->second;
            if (!added.second) {
                complete = false;
                if (!name.empty())
                    ++skipped;
            }
            if (!added.second || unsafe) {
                name.clear();
                ++skipped;
            }
        } while (FindNextFileW(search, &entry));
        if (GetLastError() != ERROR_NO_MORE_FILES)
            complete = false;
        return FindClose(handle.release()) && complete;
    }

    inline void ReadNotes(const std::string& key, const Revisions& revisions, std::string& current,
        std::vector<FileInfo>& valid, int& skipped, bool& complete)
    {
        for (const auto& pair : revisions) {
            FileInfo note;
            note.leaf = key + NoteSuffix(pair.first);
            std::string data;
            if (!pair.second || SplitNote(note.leaf) != pair.first ||
                !LoadData(note.leaf, data, note, c_noteLimit + 14, complete) || !ReadMatchNote(data, current)) {
                ++skipped;
                continue;
            }
            valid.push_back(std::move(note));
        }
    }

    inline bool RemoveConfirmed(const FileInfo& row, const std::string& shown, std::string& status)
    {
        const std::string key = row.leaf.substr(0, 21);
        std::map<std::string, std::string> names;
        NoteNames notes;
        int skipped = 0;
        if (!removeEnabled || !FindNames(names, notes, skipped) || names[key] != row.leaf)
            return false;

        std::vector<FileInfo> valid;
        std::string current;
        bool complete = true;
        if (c_bMatchNote)
            ReadNotes(key, notes[key], current, valid, skipped, complete);
        if (!complete || !RemoveScore(row, &shown))
            return false;

        status = RemoveNotes(key, valid) ? "Match deleted" : "Match deleted. Could not remove notes";
        return true;
    }

    inline Listing Scan(MatchFilter filter = MatchFilter::All, const std::string& query = {},
        const std::string& unstarred = {})
    {
        Listing list;
        if (!listEnabled)
            return list;
        int skipped = 0;
        std::map<std::string, std::string> names;
        NoteNames notes;
        std::map<std::string, std::vector<FileInfo>> valid;
        bool complete = FindNames(names, notes, skipped);
        std::vector<MatchItem> items;
        std::vector<Summary> rows;
        std::vector<bool> fits;
        for (const auto& pair : names) {
            if (pair.second.empty())
                continue;
            Summary row;
            SavedMatch match;
            if (!Load(pair.second, match, row, complete)) {
                ++skipped;
                continue;
            }
            row.leaf = pair.second;
            auto found = notes.find(pair.first);
            if (found != notes.end()) {
                if (c_bMatchNote)
                    ReadNotes(pair.first, found->second, row.note, valid[pair.first], skipped, complete);
                notes.erase(found);
            }
            row.map = match.map;
            row.pilots = (int)match.pilots.size();
            row.outcome = MatchOutcome(match.result);
            row.length = match.seconds < 0 ? "-" : MatchCaption(match).substr(match.map.size() + 2);
            items.push_back({ pair.first, row.leaf.size() == 30 });
            fits.push_back(MatchFits(match, items.back().star, filter, query));
            rows.push_back(std::move(row));
        }

        for (const auto& orphan : notes)
            skipped += (int)orphan.second.size();
        list.complete = complete;
        list.warning = SkippedMatches(skipped);
        if (!complete)
            list.warning += list.warning.empty() ? "List incomplete" : ". List incomplete";
        // Retention always sees every validated file, including hidden rows.
        for (int i : ExpiredMatches(items, complete)) {
            if (rows[i].leaf == LastSave())
                continue;
            if (Unstarred().count(items[i].key)) {
                if (rows[i].leaf == unstarred)
                    list.warning = "Older than the latest 100: goes at the next start of the game" +
                        (list.warning.empty() ? std::string() : ". " + list.warning);
                continue;
            }
            if (!RemoveScore(rows[i], nullptr)) {
                list.warning += list.warning.empty() ? "Could not remove old match" : ". Could not remove old match";
                break;
            }
            if (!RemoveNotes(items[i].key, valid[items[i].key]))
                list.warning += list.warning.empty() ? "Could not remove old notes" : ". Could not remove old notes";
            rows[i].leaf.clear();
        }
        for (int i : NewestMatches(items)) {
            if (!rows[i].leaf.empty()) {
                list.bytes += rows[i].info.nFileSizeLow;
                list.rows.emplace(items[i].key, std::move(rows[i]));
                if (fits[i])
                    list.keys.push_back(items[i].key);
            }
        }
        return list;
    }

    inline bool Missing(const std::string& path, bool& failed)
    {
        if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES)
            return false;
        failed = GetLastError() != ERROR_FILE_NOT_FOUND;
        return !failed;
    }

    inline bool Collision(DWORD error)
    {
        return error == ERROR_FILE_EXISTS || error == ERROR_ALREADY_EXISTS;
    }

    // Never replaces a file. A virus scanner or a backup can hold a new file for a moment, so a refusal is tried again for up to 0.2 seconds.
    inline bool MoveNew(const std::string& from, const std::string& to)
    {
        for (int tries = 0; ; ++tries) {
            if (MoveFileExA(from.c_str(), to.c_str(), MOVEFILE_WRITE_THROUGH))
                return true;
            const DWORD error = GetLastError();
            if (tries == 10 || (error != ERROR_ACCESS_DENIED && error != ERROR_SHARING_VIOLATION))
                return false;
            Sleep(20);
        }
    }

    inline bool WriteTemp(HANDLE file, const std::string& data)
    {
        DWORD written = 0;
        bool ok = WriteFile(file, data.data(), (DWORD)data.size(), &written, NULL) &&
            written == data.size() && FlushFileBuffers(file);
        if (!CloseHandle(file))
            ok = false;
        return ok;
    }

    inline bool SaveNote(const Summary& row, const std::string& line, std::string& status)
    {
        status = "Could not save note";
        std::string utc, folder;
        int serial;
        bool starred;
        const std::string data = WriteMatchNote(line);
        if (!notesEnabled || data.empty() || !SplitMatchLeaf(row.leaf, utc, serial, starred) ||
            !PrepareFolder(folder, false) || folder.empty() || folder.size() + 1 + 37 >= MAX_PATH)
            return false;

        // Hold this score until publication so it cannot expire or change under the draft.
        HANDLE score = CreateFileA((folder + "\\" + row.leaf).c_str(), GENERIC_READ, 0, NULL,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (score == INVALID_HANDLE_VALUE)
            return false;
        std::unique_ptr<void, decltype(&CloseHandle)> handle(score, CloseHandle);
        if (!CheckedFile(score, row))
            return false;

        const std::string key = row.leaf.substr(0, 21);
        std::map<std::string, std::string> names;
        NoteNames notes;
        int skipped = 0;
        if (!FindNames(names, notes, skipped) || names[key] != row.leaf)
            return false;
        const auto& revisions = notes[key];
        const int next = revisions.empty() ? 1 : revisions.rbegin()->first + 1;
        std::vector<FileInfo> valid;
        std::string current;
        bool complete = true;
        ReadNotes(key, revisions, current, valid, skipped, complete);
        if (!complete)
            return false;

        // A crash can leave a half-written note behind. Its number stays taken, and the next one is used.
        std::string path, temp;
        HANDLE file = INVALID_HANDLE_VALUE;
        for (int number = next; file == INVALID_HANDLE_VALUE; ++number) {
            const std::string suffix = NoteSuffix(number);
            if (suffix.empty()) {
                status = "No note revisions left";
                return false;
            }
            path = folder + "\\" + key + suffix;
            temp = path + ".tmp";
            file = CreateFileA(temp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
            if (file == INVALID_HANDLE_VALUE && !Collision(GetLastError()))
                return false;
        }
        if (!WriteTemp(file, data) || !MoveNew(temp, path)) {
            DeleteFileA(temp.c_str());
            return false;
        }
        status = RemoveNotes(key, valid) ? "Note saved" : "Saved. Could not remove old notes";
        return true;
    }

    inline bool Store(const SavedMatch& match, const std::string& utc, std::string& leaf, std::string& warning)
    {
        warning.clear();
        leaf.clear();
        if (!enabled || MatchLeaf(utc, 0, false).empty())
            return false;
        const std::string data = WriteMatch(CleanMatch(match));
        std::string folder;
        if (data.empty() || !PrepareFolder(folder))
            return false;

        for (int slot = 0; slot < 1000; ++slot) {
            const std::string name = MatchLeaf(utc, slot, false);
            const std::string path = folder + "\\" + name;
            const std::string star = folder + "\\" + MatchLeaf(utc, slot, true);
            const std::string temp = path + ".tmp";
            bool failed = false;
            if (!Missing(path, failed) || !Missing(star, failed) || !Missing(temp, failed)) {
                if (failed)
                    return false;
                continue;
            }

            HANDLE file = CreateFileA(temp.c_str(), GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
            if (file == INVALID_HANDLE_VALUE) {
                if (Collision(GetLastError()))
                    continue;
                return false;
            }
            std::map<std::string, std::string> names;
            NoteNames notes;
            int skipped = 0;
            const bool scanned = FindNames(names, notes, skipped, true);
            if (!scanned || notes.count(name.substr(0, 21))) {
                if (!CloseHandle(file) || !DeleteFileA(temp.c_str()) || !scanned)
                    return false;
                continue;
            }
            bool ok = WriteTemp(file, data);

            // Another writer may have finished this slot before we got the temp.
            bool retry = false;
            if (ok) {
                if (!Missing(star, failed))
                    retry = !failed;
                else if (MoveNew(temp, path)) {
                    leaf = name;
                    if (listEnabled) {
                        LastSave() = name;
                        warning = Scan().warning;
                    }
                    return true;
                } else
                    retry = Collision(GetLastError());
            }
            if (!DeleteFileA(temp.c_str()) || !retry)
                return false;
        }
        return false;
    }
}

#endif
