// ChatStore.h
// Owns every Conversation. Used by the server (authoritative copy) and by each
// client (local mirror + offline cache).
#pragma once

#include "Conversation.h"
#include "DynamicArray.h"

#include <string>

namespace mcs {

enum class ConversationSort { LatestActivity, Name, MessageCount };

struct SearchHit {
    const Message* message = nullptr;
    const Conversation* conversation = nullptr;
};

class ChatStore {
public:
    ChatStore() = default;
    ~ChatStore() { clear(); }
    ChatStore(const ChatStore&) = delete;
    ChatStore& operator=(const ChatStore&) = delete;

    Conversation* find(const std::string& a, const std::string& b) const;
    Conversation& getOrCreate(const std::string& a, const std::string& b);

    // Look a message up anywhere (linear over conversations, then over nodes).
    Message* findMessage(std::uint64_t id, Conversation** where = nullptr) const;

    // Adds into the right conversation. Returns false on a duplicate ID.
    bool addMessage(MessagePtr m);
    MessagePtr removeMessage(std::uint64_t id);

    std::uint64_t allocateId() { return nextId_++; }
    void noteId(std::uint64_t id) { if (id >= nextId_) nextId_ = id + 1; }
    std::uint64_t nextId() const { return nextId_; }

    std::size_t conversationCount() const { return convs_.size(); }
    Conversation* conversationAt(std::size_t i) const { return convs_[i]; }
    DynamicArray<Conversation*> conversationsFor(const std::string& user) const;
    std::size_t totalMessages() const;

    // Merge sort over an array of conversation pointers.
    static AlgoStats sortConversations(DynamicArray<Conversation*>& arr, ConversationSort by,
                                       const std::string& me);

    // Linear search across every conversation the user takes part in.
    DynamicArray<SearchHit> searchAll(const std::string& user, const std::string& query,
                                      SearchField field, AlgoStats* stats = nullptr) const;

    void clear();

private:
    DynamicArray<Conversation*> convs_;
    std::uint64_t nextId_ = 1;
};

} // namespace mcs
