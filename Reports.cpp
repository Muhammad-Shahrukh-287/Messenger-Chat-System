#include "Reports.h"

#include <ctime>

namespace mcs {

namespace {
bool isStopWord(const std::string& w) {
    static const char* stop[] = {"the", "and", "you", "are", "for", "was", "but", "not", "with",
                                 "this", "that", "have", "has", "had", "its", "it's", "can",
                                 "will", "your", "what", "how", "who", "all", "our", "out",
                                 "get", "got", "just", "from", "they", "them", "his", "her",
                                 "she", "him", "did", "does", "too", "yes", "any"};
    for (const char* s : stop)
        if (w == s) return true;
    return false;
}

void countWords(const std::string& text, DynamicArray<WordCount>& counts) {
    std::string cur;
    auto flush = [&]() {
        if (cur.size() >= 3 && !isStopWord(cur)) {
            long i = linearSearch(counts, [&](const WordCount& wc) { return wc.word == cur; });
            if (i < 0) counts.push({cur, 1});
            else ++counts[static_cast<std::size_t>(i)].count;
        }
        cur.clear();
    };
    for (char c : text) {
        unsigned char u = static_cast<unsigned char>(c);
        bool wordChar = (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') ||
                        c == '\'' || u >= 0x80;
        if (wordChar) cur += (u >= 'A' && u <= 'Z') ? static_cast<char>(u + 32) : c;
        else flush();
    }
    flush();
}
} // namespace

UserReport buildReport(const ChatStore& store, const std::string& me) {
    UserReport r;
    r.user = me;
    std::size_t totalChars = 0;
    DynamicArray<WordCount> words;

    DynamicArray<Conversation*> convs = store.conversationsFor(me);
    r.sortStats = ChatStore::sortConversations(convs, ConversationSort::LatestActivity, me);

    for (Conversation* c : convs) {
        ConversationReport cr;
        cr.peer = c->other(me);
        c->messages().forEach([&](const MessagePtr& m) {
            ++cr.total;
            if (m->isOwnedBy(me)) ++cr.sent; else ++cr.received;
            if (m->isEdited()) ++cr.edited;
            if (!cr.first || m->timestamp() < cr.first) cr.first = m->timestamp();
            if (m->timestamp() > cr.last) cr.last = m->timestamp();

            totalChars += m->content().size();
            if (m->content().size() > r.longest) r.longest = m->content().size();
            std::time_t t = static_cast<std::time_t>(m->timestamp() / 1000);
            std::tm tmv{};
#ifdef _WIN32
            localtime_s(&tmv, &t);
#else
            localtime_r(&t, &tmv);
#endif
            if (tmv.tm_hour >= 0 && tmv.tm_hour < 24) ++r.hourHistogram[tmv.tm_hour];
            countWords(m->content(), words);
        });
        if (cr.total) ++r.activeConversations;
        r.totalMessages += cr.total;
        r.sent += cr.sent;
        r.received += cr.received;
        r.edited += cr.edited;
        r.conversations.push(cr);
    }
    r.avgLength = r.totalMessages ? static_cast<double>(totalChars) / r.totalMessages : 0.0;

    mergeSort(words, [](const WordCount& a, const WordCount& b) {
        if (a.count != b.count) return a.count > b.count;
        return a.word < b.word;
    });
    for (std::size_t i = 0; i < words.size() && i < 10; ++i) r.topWords.push(words[i]);
    return r;
}

} // namespace mcs
