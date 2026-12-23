// Message.h
// Abstract Message base class and its concrete kinds.
// OOP in one place: encapsulation (private data + validated setters),
// inheritance (TextMessage / SystemMessage derive from Message),
// polymorphism (virtual display/type/clone) and abstraction (pure virtuals).
#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace mcs {

enum class MessageKind : int { Text = 0, System = 1 };

// Delivery lifecycle shown as ticks in the GUI.
enum class DeliveryStatus : int { Sent = 0, Delivered = 1, Read = 2 };

class Message {
public:
    static constexpr std::size_t kMaxLength = 2000;

    Message(std::uint64_t id, std::string sender, std::string recipient,
            std::string content, std::int64_t timestampMs);
    virtual ~Message() = default;

    // ---- polymorphic interface ----
    virtual MessageKind kind() const = 0;
    virtual std::string display() const = 0;           // one-line rendering
    virtual std::unique_ptr<Message> clone() const = 0; // deep copy (used by undo)
    virtual bool editable() const { return true; }

    // ---- read access ----
    std::uint64_t id() const { return id_; }
    const std::string& sender() const { return sender_; }
    const std::string& recipient() const { return recipient_; }
    const std::string& content() const { return content_; }
    std::int64_t timestamp() const { return timestamp_; }
    std::int64_t editedAt() const { return editedAt_; }
    bool isEdited() const { return editedAt_ != 0; }
    DeliveryStatus status() const { return status_; }
    bool isOwnedBy(const std::string& userId) const { return sender_ == userId; }
    bool involves(const std::string& userId) const { return sender_ == userId || recipient_ == userId; }

    // ---- controlled mutation ----
    // Returns false (and leaves the message untouched) if the text is invalid.
    bool setContent(const std::string& text, std::int64_t editTimeMs, std::string* error = nullptr);
    void setStatus(DeliveryStatus s) { if (static_cast<int>(s) > static_cast<int>(status_)) status_ = s; }
    void forceStatus(DeliveryStatus s) { status_ = s; }
    void setEditedAt(std::int64_t t) { editedAt_ = t; }
    void setId(std::uint64_t id) { id_ = id; }

    // Shared validation: non-blank and not longer than kMaxLength bytes.
    static bool validateContent(const std::string& text, std::string* error = nullptr);
    static std::string trim(const std::string& s);

protected:
    std::string timeLabel() const;

private:
    std::uint64_t id_;
    std::string sender_;
    std::string recipient_;
    std::string content_;
    std::int64_t timestamp_;
    std::int64_t editedAt_ = 0;
    DeliveryStatus status_ = DeliveryStatus::Sent;
};

class TextMessage final : public Message {
public:
    using Message::Message;
    MessageKind kind() const override { return MessageKind::Text; }
    std::string display() const override;
    std::unique_ptr<Message> clone() const override;
};

// Notices such as "conversation exported"; not editable by anyone.
class SystemMessage final : public Message {
public:
    using Message::Message;
    MessageKind kind() const override { return MessageKind::System; }
    std::string display() const override;
    std::unique_ptr<Message> clone() const override;
    bool editable() const override { return false; }
};

using MessagePtr = std::unique_ptr<Message>;

// Factory used by file loading and networking.
MessagePtr makeMessage(MessageKind kind, std::uint64_t id, const std::string& sender,
                       const std::string& recipient, const std::string& content,
                       std::int64_t timestampMs);

std::int64_t nowMs();
std::string formatTime(std::int64_t ms, const char* fmt = "%H:%M");

} // namespace mcs
