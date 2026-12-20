// Conversation.h
// One chat between two users. Its history lives in a DoublyLinkedList kept in
// message-ID order (IDs are assigned by the server, so ID order = send order).
#pragma once

#include "DoublyLinkedList.h"
#include "DynamicArray.h"
#include "Message.h"

#include <string>

namespace mcs {

enum class SearchField { Keyword, Sender };

class Conversation {
public:
    Conversation(const std::string& a, const std::string& b);

    static std::string makeKey(const std::string& a, const std::string& b);

    const std::string& key() const { return key_; }
    const std::string& userA() const { return a_; }
    const std::string& userB() const { return b_; }
    bool includes(const std::string& u) const { return u == a_ || u == b_; }
    const std::string& other(const std::string& me) const { return me == a_ ? b_ : a_; }

    // Insert keeping ID order. Returns nullptr if the ID already exists (duplicate).
    Node<MessagePtr>* add(MessagePtr m);
    Node<MessagePtr>* findNode(std::uint64_t id) const;
    Message* find(std::uint64_t id) const;
    MessagePtr remove(std::uint64_t id);

    const DoublyLinkedList<MessagePtr>& messages() const { return list_; }
    std::size_t size() const { return list_.size(); }
    std::size_t lastScan() const { return list_.lastScanCount(); }

    const Message* lastMessage() const { return list_.tail() ? list_.tail()->data.get() : nullptr; }
    std::int64_t lastActivity() const;

    // Linear search by traversing the list head -> tail.
    DynamicArray<const Message*> search(const std::string& query, SearchField field,
                                        AlgoStats* stats = nullptr) const;

    int unread = 0;  // client side only

private:
    std::string a_, b_, key_;
    DoublyLinkedList<MessagePtr> list_;
};

std::string toLower(const std::string& s);
bool containsIgnoreCase(const std::string& haystack, const std::string& lowerNeedle);

} // namespace mcs
