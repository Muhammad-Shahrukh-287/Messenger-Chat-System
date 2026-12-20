// FileHandler.h
// Plain C++ file handling (fstream). Data files are tab-separated text so they
// can be opened and inspected in any editor.
//
//   MCS-STORE 1                         <- header + format version
//   K <tab> key <tab> value             <- metadata (e.g. cached login hash)
//   M <tab> id <tab> kind <tab> sender <tab> recipient <tab> ts <tab> editedAt <tab> status <tab> content
//
//   MCS-USERS 1
//   U <tab> id <tab> displayName <tab> salt <tab> hash
//
// Tabs, newlines and backslashes inside values are escaped as \t \n \\ .
#pragma once

#include "ChatStore.h"
#include "DynamicArray.h"
#include "User.h"

#include <filesystem>
#include <string>

namespace mcs {

struct KeyValue {
    std::string key;
    std::string value;
};

struct LoadReport {
    std::size_t loaded = 0;
    std::size_t skipped = 0;  // malformed lines that were ignored
};

class FileHandler {
public:
    // Writes to "<path>.tmp" first and then renames, so a crash mid-write
    // never leaves a half-written history file behind.
    static bool saveStore(const std::filesystem::path& path, const ChatStore& store,
                          const DynamicArray<KeyValue>& meta, std::string* error = nullptr);
    static bool loadStore(const std::filesystem::path& path, ChatStore& store,
                          DynamicArray<KeyValue>* meta, LoadReport* report = nullptr,
                          std::string* error = nullptr);

    static bool saveUsers(const std::filesystem::path& path, const DynamicArray<User>& users,
                          std::string* error = nullptr);
    static bool loadUsers(const std::filesystem::path& path, DynamicArray<User>& users,
                          std::string* error = nullptr);

    // Human-readable transcript ("Save Chat" button).
    static bool exportConversation(const std::filesystem::path& path, const Conversation& conv,
                                   const std::string& me, std::string* error = nullptr);

    static std::string escape(const std::string& s);
    static std::string unescape(const std::string& s);
    static DynamicArray<std::string> splitTabs(const std::string& line);
    static std::string metaValue(const DynamicArray<KeyValue>& meta, const std::string& key);

private:
    static bool commit(const std::filesystem::path& tmp, const std::filesystem::path& path,
                       std::string* error);
};

} // namespace mcs
