// Reports.h
// Aggregates statistics for the Reports window. Pure computation over the
// store, reusing the custom array, linear search and merge sort.
#pragma once

#include "ChatStore.h"
#include "DynamicArray.h"

#include <string>

namespace mcs {

struct ConversationReport {
    std::string peer;
    std::size_t total = 0;
    std::size_t sent = 0;
    std::size_t received = 0;
    std::size_t edited = 0;
    std::int64_t first = 0;
    std::int64_t last = 0;
};

struct WordCount {
    std::string word;
    std::size_t count = 0;
};

struct UserReport {
    std::string user;
    std::size_t totalMessages = 0;
    std::size_t sent = 0;
    std::size_t received = 0;
    std::size_t edited = 0;
    std::size_t activeConversations = 0;
    double avgLength = 0.0;
    std::size_t longest = 0;
    std::size_t hourHistogram[24] = {};
    DynamicArray<ConversationReport> conversations;  // sorted by latest activity
    DynamicArray<WordCount> topWords;                // top 10
    AlgoStats sortStats;
};

UserReport buildReport(const ChatStore& store, const std::string& me);

} // namespace mcs
