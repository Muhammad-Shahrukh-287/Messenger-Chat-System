#include "Conversation.h"

namespace mcs {

std::string toLower(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        if (c >= 'A' && c <= 'Z') c = static_cast<char>(c + 32);
    return r;
}

bool containsIgnoreCase(const std::string& haystack, const std::string& lowerNeedle) {
    if (lowerNeedle.empty()) return true;
    return toLower(haystack).find(lowerNeedle) != std::string::npos;
}

Conversation::Conversation(const std::string& a, const std::string& b) {
    if (a < b) { a_ = a; b_ = b; } else { a_ = b; b_ = a; }
    key_ = a_ + "|" + b_;
}

std::string Conversation::makeKey(const std::string& a, const std::string& b) {
    return a < b ? a + "|" + b : b + "|" + a;
}

Node<MessagePtr>* Conversation::add(MessagePtr m) {
    if (!m) return nullptr;
    if (findNode(m->id())) return nullptr;
    return list_.insertSorted(std::move(m), [](const MessagePtr& x, const MessagePtr& y) {
        return x->id() < y->id();
    });
}

Node<MessagePtr>* Conversation::findNode(std::uint64_t id) const {
    // Recent messages are the ones edited/deleted most, so scan from the tail.
    return list_.findLast([id](const MessagePtr& m) { return m->id() == id; });
}

Message* Conversation::find(std::uint64_t id) const {
    Node<MessagePtr>* n = findNode(id);
    return n ? n->data.get() : nullptr;
}

MessagePtr Conversation::remove(std::uint64_t id) {
    Node<MessagePtr>* n = findNode(id);
    if (!n) return nullptr;
    return list_.removeNode(n);
}

std::int64_t Conversation::lastActivity() const {
    const Message* m = lastMessage();
    return m ? m->timestamp() : 0;
}

DynamicArray<const Message*> Conversation::search(const std::string& query, SearchField field,
                                                  AlgoStats* stats) const {
    DynamicArray<const Message*> hits;
    const std::string q = toLower(Message::trim(query));
    for (Node<MessagePtr>* n = list_.head(); n; n = n->next) {
        if (stats) ++stats->scanned;
        const Message& m = *n->data;
        bool match = field == SearchField::Keyword ? containsIgnoreCase(m.content(), q)
                                                   : containsIgnoreCase(m.sender(), q);
        if (match) hits.push(&m);
    }
    return hits;
}

} // namespace mcs
