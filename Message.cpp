#include "Message.h"

#include <chrono>
#include <ctime>

namespace mcs {

Message::Message(std::uint64_t id, std::string sender, std::string recipient,
                 std::string content, std::int64_t timestampMs)
    : id_(id), sender_(std::move(sender)), recipient_(std::move(recipient)),
      content_(std::move(content)), timestamp_(timestampMs) {}

std::string Message::trim(const std::string& s) {
    const char* ws = " \t\r\n\f\v";
    std::size_t b = s.find_first_not_of(ws);
    if (b == std::string::npos) return {};
    std::size_t e = s.find_last_not_of(ws);
    return s.substr(b, e - b + 1);
}

bool Message::validateContent(const std::string& text, std::string* error) {
    if (trim(text).empty()) {
        if (error) *error = "Message cannot be empty.";
        return false;
    }
    if (text.size() > kMaxLength) {
        if (error) *error = "Message is too long (max " + std::to_string(kMaxLength) + " characters).";
        return false;
    }
    return true;
}

bool Message::setContent(const std::string& text, std::int64_t editTimeMs, std::string* error) {
    if (!editable()) {
        if (error) *error = "This message cannot be edited.";
        return false;
    }
    if (!validateContent(text, error)) return false;
    content_ = text;
    editedAt_ = editTimeMs;
    return true;
}

std::string Message::timeLabel() const { return formatTime(timestamp_); }

std::string TextMessage::display() const {
    std::string s = "[" + timeLabel() + "] " + sender() + ": " + content();
    if (isEdited()) s += "  (edited)";
    return s;
}

std::unique_ptr<Message> TextMessage::clone() const {
    return std::make_unique<TextMessage>(*this);
}

std::string SystemMessage::display() const {
    return "-- " + content() + " (" + timeLabel() + ") --";
}

std::unique_ptr<Message> SystemMessage::clone() const {
    return std::make_unique<SystemMessage>(*this);
}

MessagePtr makeMessage(MessageKind kind, std::uint64_t id, const std::string& sender,
                       const std::string& recipient, const std::string& content,
                       std::int64_t timestampMs) {
    if (kind == MessageKind::System)
        return std::make_unique<SystemMessage>(id, sender, recipient, content, timestampMs);
    return std::make_unique<TextMessage>(id, sender, recipient, content, timestampMs);
}

std::int64_t nowMs() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

std::string formatTime(std::int64_t ms, const char* fmt) {
    std::time_t t = static_cast<std::time_t>(ms / 1000);
    std::tm tmv{};
#ifdef _WIN32
    localtime_s(&tmv, &t);
#else
    localtime_r(&t, &tmv);
#endif
    char buf[64];
    std::strftime(buf, sizeof buf, fmt, &tmv);
    return buf;
}

} // namespace mcs
