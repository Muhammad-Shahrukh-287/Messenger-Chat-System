// Protocol.h
// Wire format: one JSON object per line over TCP ("JSON lines").
// Every packet has a "t" (type) field. See README for the full table.
#pragma once

#include "core/Message.h"

#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>

namespace mcs::proto {

constexpr quint16 kDefaultPort = 5050;
constexpr int kMaxLineBytes = 64 * 1024;   // reject anything bigger (validation)
constexpr int kProtocolVersion = 1;

// client -> server
inline const QString Hello = "hello";      // {user, pass, v}
inline const QString Send = "send";        // {tempId, to, content}
inline const QString Edit = "edit";        // {id, content}
inline const QString Delete = "delete";    // {id}
inline const QString Restore = "restore";  // {msg}
inline const QString Typing = "typing";    // {to, on}
inline const QString ReadUpTo = "read";    // {peer, upTo}
inline const QString Ping = "ping";

// server -> client
inline const QString Welcome = "welcome";  // {user, name, users[], messages[]}
inline const QString AuthFail = "auth_fail";
inline const QString Error = "error";      // {text, ref}
inline const QString NewMessage = "msg";   // {msg, tempId?}
inline const QString Edited = "edited";    // {id, content, editedAt}
inline const QString Deleted = "deleted";  // {id}
inline const QString Restored = "restored";// {msg}
inline const QString Presence = "presence";// {user, online}
inline const QString TypingFrom = "typing_from"; // {from, on}
inline const QString Status = "status";    // {ids[], status}
inline const QString Kicked = "kicked";    // {text}
inline const QString Pong = "pong";

QByteArray encode(const QJsonObject& packet);
// Returns false if the line is not a valid JSON object with a string "t".
bool decode(const QByteArray& line, QJsonObject& out);

QJsonObject messageToJson(const Message& m);
// Validates every field; returns nullptr on bad data.
MessagePtr messageFromJson(const QJsonObject& o, QString* error = nullptr);

inline QString qs(const std::string& s) { return QString::fromStdString(s); }
inline std::string ss(const QString& s) { return s.toStdString(); }

} // namespace mcs::proto
