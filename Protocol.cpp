#include "Protocol.h"

#include "core/User.h"

#include <QJsonDocument>
#include <QJsonParseError>

namespace mcs::proto {

QByteArray encode(const QJsonObject& packet) {
    QByteArray b = QJsonDocument(packet).toJson(QJsonDocument::Compact);
    b.append('\n');
    return b;
}

bool decode(const QByteArray& line, QJsonObject& out) {
    QJsonParseError err;
    QJsonDocument doc = QJsonDocument::fromJson(line, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) return false;
    out = doc.object();
    return out.value("t").isString();
}

QJsonObject messageToJson(const Message& m) {
    QJsonObject o;
    o["id"] = QString::number(m.id());
    o["kind"] = static_cast<int>(m.kind());
    o["from"] = qs(m.sender());
    o["to"] = qs(m.recipient());
    o["text"] = qs(m.content());
    o["ts"] = QString::number(m.timestamp());
    o["edited"] = QString::number(m.editedAt());
    o["status"] = static_cast<int>(m.status());
    return o;
}

MessagePtr messageFromJson(const QJsonObject& o, QString* error) {
    auto fail = [&](const QString& why) -> MessagePtr {
        if (error) *error = why;
        return nullptr;
    };
    bool ok1 = false, ok2 = false, ok3 = false;
    const quint64 id = o.value("id").toString().toULongLong(&ok1);
    const qint64 ts = o.value("ts").toString().toLongLong(&ok2);
    const qint64 edited = o.value("edited").toString("0").toLongLong(&ok3);
    if (!ok1 || id == 0) return fail("bad id");
    if (!ok2 || ts <= 0) return fail("bad timestamp");
    if (!ok3 || edited < 0) return fail("bad edit time");
    const int kind = o.value("kind").toInt(0);
    const int status = o.value("status").toInt(0);
    if (kind < 0 || kind > 1) return fail("bad kind");
    if (status < 0 || status > 2) return fail("bad status");
    const std::string from = ss(o.value("from").toString());
    const std::string to = ss(o.value("to").toString());
    const std::string text = ss(o.value("text").toString());
    if (!User::isValidId(from) || !User::isValidId(to) || from == to) return fail("bad participants");
    std::string why;
    if (!Message::validateContent(text, &why)) return fail(QString::fromStdString(why));
    MessagePtr m = makeMessage(static_cast<MessageKind>(kind), id, from, to, text, ts);
    m->setEditedAt(edited);
    m->forceStatus(static_cast<DeliveryStatus>(status));
    return m;
}

} // namespace mcs::proto
