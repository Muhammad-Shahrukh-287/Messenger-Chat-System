#include "ChatServer.h"

#include "Protocol.h"
#include "core/FileHandler.h"

#include <QCryptographicHash>
#include <QDir>
#include <QHostAddress>
#include <QJsonArray>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QTcpSocket>

namespace mcs {

using namespace proto;

namespace {
std::filesystem::path fsPath(const QString& p) { return std::filesystem::path(p.toStdWString()); }

struct SeedUser { const char* id; const char* name; };
// Prototype accounts. Password for each is "pass" + the number, e.g. USER101 / pass101.
const SeedUser kSeedUsers[] = {
    {"USER101", "Mansoor Rehman"},
    {"USER102", "Muhammad Shahrukh"},
    {"USER103", "Abdullah Amir"},
    {"USER104", "Sheryaar Ahmad"},
    {"USER105", "Ameer Abdullah"},
    {"USER106", "Sultan Ali Babar"},
};
} // namespace

ChatServer::ChatServer(const QString& dataDir, QObject* parent)
    : QObject(parent), dataDir_(dataDir) {
    connect(&server_, &QTcpServer::newConnection, this, &ChatServer::onNewConnection);
    saveTimer_.setSingleShot(true);
    saveTimer_.setInterval(400);  // batch bursts of changes into one disk write
    connect(&saveTimer_, &QTimer::timeout, this, &ChatServer::saveNow);
}

ChatServer::~ChatServer() {
    stop();
}

QString ChatServer::hashPassword(const QString& salt, const QString& password) {
    return QString::fromLatin1(
        QCryptographicHash::hash((salt + ":" + password).toUtf8(), QCryptographicHash::Sha256).toHex());
}

QString ChatServer::makeSalt() {
    QByteArray b(16, Qt::Uninitialized);
    for (char& c : b) c = static_cast<char>(QRandomGenerator::global()->bounded(256));
    return QString::fromLatin1(b.toHex());
}

QStringList ChatServer::localAddresses() {
    QStringList out;
    for (const QNetworkInterface& iface : QNetworkInterface::allInterfaces()) {
        const auto flags = iface.flags();
        if (!(flags & QNetworkInterface::IsUp) || !(flags & QNetworkInterface::IsRunning) ||
            (flags & QNetworkInterface::IsLoopBack))
            continue;
        for (const QNetworkAddressEntry& e : iface.addressEntries()) {
            const QHostAddress a = e.ip();
            if (a.protocol() == QAbstractSocket::IPv4Protocol && !a.isLoopback() && !a.isLinkLocal())
                out << a.toString();
        }
    }
    out.removeDuplicates();
    return out;
}

bool ChatServer::start(quint16 port, QString* error) {
    loadOrSeed();
    if (!server_.listen(QHostAddress::AnyIPv4, port)) {
        if (error) *error = server_.errorString();
        emit log("Could not listen on port " + QString::number(port) + ": " + server_.errorString());
        return false;
    }
    emit log(QString("Server listening on port %1 (%2 users, %3 stored messages)")
                 .arg(server_.serverPort()).arg(users_.size()).arg(store_.totalMessages()));
    const QStringList ips = localAddresses();
    if (!ips.isEmpty()) emit log("Other computers can connect to: " + ips.join(", "));
    return true;
}

void ChatServer::stop() {
    if (saveTimer_.isActive() || dirty_) saveNow();
    for (Session* s : std::as_const(sessions_)) {
        s->socket->disconnect(this);
        s->socket->abort();
        s->socket->deleteLater();
        delete s;
    }
    sessions_.clear();
    online_.clear();
    if (server_.isListening()) server_.close();
}

void ChatServer::loadOrSeed() {
    if (users_.size()) return;  // already loaded
    QDir().mkpath(dataDir_);
    const QString usersPath = dataDir_ + "/users.dat";
    const QString storePath = dataDir_ + "/server_store.dat";

    std::string err;
    if (!FileHandler::loadUsers(fsPath(usersPath), users_, &err) || users_.empty()) {
        users_.clear();
        for (const SeedUser& su : kSeedUsers) {
            const QString salt = makeSalt();
            const QString pass = "pass" + QString::fromLatin1(su.id).mid(4);
            users_.push(User(su.id, su.name, ss(salt), ss(hashPassword(salt, pass))));
        }
        FileHandler::saveUsers(fsPath(usersPath), users_, &err);
        emit log("Created default prototype accounts in " + usersPath);
    }

    LoadReport rep;
    if (FileHandler::loadStore(fsPath(storePath), store_, nullptr, &rep, &err)) {
        emit log(QString("Loaded %1 messages from disk%2").arg(rep.loaded)
                     .arg(rep.skipped ? QString(" (%1 bad lines skipped)").arg(rep.skipped) : QString()));
    } else {
        emit log("No saved chat history yet; starting fresh.");
    }
}

void ChatServer::scheduleSave() {
    dirty_ = true;
    saveTimer_.start();
}

void ChatServer::saveNow() {
    if (!dirty_) return;
    std::string err;
    DynamicArray<KeyValue> meta;
    meta.push({"saved_at", std::to_string(nowMs())});
    if (FileHandler::saveStore(fsPath(dataDir_ + "/server_store.dat"), store_, meta, &err))
        dirty_ = false;
    else
        emit log("Save failed: " + QString::fromStdString(err));
}

User* ChatServer::findUser(const std::string& id) {
    long i = linearSearch(users_, [&](const User& u) { return u.id() == id; });
    return i < 0 ? nullptr : &users_[static_cast<std::size_t>(i)];
}

void ChatServer::onNewConnection() {
    while (QTcpSocket* sock = server_.nextPendingConnection()) {
        auto* s = new Session;
        s->socket = sock;
        sessions_.insert(sock, s);
        connect(sock, &QTcpSocket::readyRead, this, [this, sock] { onReadyRead(sock); });
        connect(sock, &QTcpSocket::disconnected, this, [this, sock] { onDisconnected(sock); });
        emit log("Connection from " + sock->peerAddress().toString());
    }
}

void ChatServer::onReadyRead(QTcpSocket* sock) {
    Session* s = sessions_.value(sock);
    if (!s) return;
    s->buffer.append(sock->readAll());
    int nl;
    while ((nl = s->buffer.indexOf('\n')) >= 0) {
        QByteArray line = s->buffer.left(nl);
        s->buffer.remove(0, nl + 1);
        if (line.trimmed().isEmpty()) continue;
        QJsonObject p;
        if (!decode(line, p)) {
            sendError(*s, "Malformed packet ignored.");
            continue;
        }
        handlePacket(*s, p);
        if (!sessions_.contains(sock)) return;  // session was dropped while handling
    }
    if (s->buffer.size() > kMaxLineBytes) {
        emit log("Dropping " + sock->peerAddress().toString() + ": packet too large");
        sock->abort();
    }
}

void ChatServer::onDisconnected(QTcpSocket* sock) {
    Session* s = sessions_.take(sock);
    if (!s) return;
    if (!s->user.isEmpty() && online_.value(s->user) == sock) {
        online_.remove(s->user);
        if (User* u = findUser(ss(s->user))) u->setOnline(false);
        broadcastPresence(s->user, false);
        emit log(s->user + " went offline");
    }
    delete s;
    sock->deleteLater();
}

void ChatServer::sendTo(QTcpSocket* s, const QJsonObject& p) {
    if (s && s->state() == QAbstractSocket::ConnectedState) s->write(encode(p));
}

void ChatServer::sendToUser(const QString& user, const QJsonObject& p) {
    sendTo(online_.value(user), p);
}

void ChatServer::sendError(Session& s, const QString& text, const QJsonValue& ref) {
    QJsonObject e{{"t", Error}, {"text", text}};
    if (!ref.isUndefined() && !ref.isNull()) e["ref"] = ref;
    sendTo(s.socket, e);
}

void ChatServer::broadcastPresence(const QString& user, bool online) {
    QJsonObject p{{"t", Presence}, {"user", user}, {"online", online}};
    for (auto it = online_.cbegin(); it != online_.cend(); ++it)
        if (it.key() != user) sendTo(it.value(), p);
}

void ChatServer::handlePacket(Session& s, const QJsonObject& p) {
    const QString t = p.value("t").toString();
    if (t == Ping) { sendTo(s.socket, {{"t", Pong}}); return; }
    if (t == Hello) { handleHello(s, p); return; }
    if (s.user.isEmpty()) { sendError(s, "Please log in first."); return; }
    if (t == Send) handleSend(s, p);
    else if (t == Edit) handleEdit(s, p);
    else if (t == Delete) handleDelete(s, p);
    else if (t == Restore) handleRestore(s, p);
    else if (t == Typing) handleTyping(s, p);
    else if (t == ReadUpTo) handleRead(s, p);
    else sendError(s, "Unknown packet type: " + t);
}

void ChatServer::handleHello(Session& s, const QJsonObject& p) {
    const QString userId = p.value("user").toString().trimmed().toUpper();
    const QString pass = p.value("pass").toString();
    User* u = User::isValidId(ss(userId)) ? findUser(ss(userId)) : nullptr;
    if (!u || hashPassword(QString::fromStdString(u->salt()), pass) != QString::fromStdString(u->passwordHash())) {
        sendTo(s.socket, {{"t", AuthFail}, {"text", "Invalid user ID or password."}});
        emit log("Failed login attempt for '" + userId + "'");
        return;
    }
    if (p.value("v").toInt() != kProtocolVersion) {
        sendTo(s.socket, {{"t", AuthFail}, {"text", "Client and server versions do not match."}});
        return;
    }

    // Only one live session per account: the newer login wins.
    if (QTcpSocket* old = online_.value(userId); old && old != s.socket) {
        sendTo(old, {{"t", Kicked}, {"text", "You logged in from another window or computer."}});
        old->flush();
        if (Session* os = sessions_.value(old)) os->user.clear();
        old->disconnectFromHost();
    }
    s.user = userId;
    online_.insert(userId, s.socket);
    u->setOnline(true);

    // Anything sent while this user was offline is now delivered.
    QHash<QString, QJsonArray> deliveredBySender;
    DynamicArray<Conversation*> convs = store_.conversationsFor(ss(userId));
    for (Conversation* c : convs) {
        c->messages().forEach([&](const MessagePtr& m) {
            if (m->recipient() == u->id() && m->status() == DeliveryStatus::Sent) {
                m->setStatus(DeliveryStatus::Delivered);
                deliveredBySender[qs(m->sender())].append(QString::number(m->id()));
            }
        });
    }
    if (!deliveredBySender.isEmpty()) scheduleSave();

    QJsonArray users;
    for (const User& x : users_)
        users.append(QJsonObject{{"id", qs(x.id())}, {"name", qs(x.displayName())},
                                 {"online", online_.contains(qs(x.id()))}});
    QJsonArray msgs;
    for (Conversation* c : convs)
        c->messages().forEach([&](const MessagePtr& m) { msgs.append(messageToJson(*m)); });

    sendTo(s.socket, {{"t", Welcome}, {"user", userId}, {"name", qs(u->displayName())},
                      {"users", users}, {"messages", msgs}, {"nextId", QString::number(store_.nextId())}});
    broadcastPresence(userId, true);
    for (auto it = deliveredBySender.cbegin(); it != deliveredBySender.cend(); ++it)
        sendToUser(it.key(), {{"t", Status}, {"ids", it.value()}, {"status", int(DeliveryStatus::Delivered)}});
    emit log(userId + " logged in from " + s.socket->peerAddress().toString());
}

void ChatServer::handleSend(Session& s, const QJsonObject& p) {
    const QString to = p.value("to").toString();
    const std::string text = ss(p.value("content").toString());
    const QJsonValue tempId = p.value("tempId");
    std::string why;
    if (!findUser(ss(to)) || to == s.user) { sendError(s, "Unknown recipient.", tempId); return; }
    if (!Message::validateContent(text, &why)) { sendError(s, QString::fromStdString(why), tempId); return; }

    const std::uint64_t id = store_.allocateId();
    MessagePtr m = std::make_unique<TextMessage>(id, ss(s.user), ss(to), text, nowMs());
    if (online_.contains(to)) m->setStatus(DeliveryStatus::Delivered);
    const QJsonObject mj = messageToJson(*m);
    store_.addMessage(std::move(m));
    scheduleSave();

    sendTo(s.socket, {{"t", NewMessage}, {"msg", mj}, {"tempId", tempId}});
    sendToUser(to, {{"t", NewMessage}, {"msg", mj}});
}

void ChatServer::handleEdit(Session& s, const QJsonObject& p) {
    const QJsonValue ref = p.value("id");
    const std::uint64_t id = ref.toString().toULongLong();
    Message* m = store_.findMessage(id);
    if (!m) { sendError(s, "That message no longer exists.", ref); return; }
    if (!m->isOwnedBy(ss(s.user))) { sendError(s, "You can only edit your own messages.", ref); return; }
    std::string why;
    if (!m->setContent(ss(p.value("content").toString()), nowMs(), &why)) {
        sendError(s, QString::fromStdString(why), ref);
        return;
    }
    // Undo of an edit can ask to clear the "edited" marker it had before.
    if (p.contains("editedAt")) m->setEditedAt(p.value("editedAt").toString().toLongLong());
    scheduleSave();
    QJsonObject out{{"t", Edited}, {"id", ref}, {"content", qs(m->content())},
                    {"editedAt", QString::number(m->editedAt())}};
    sendToUser(qs(m->sender()), out);
    sendToUser(qs(m->recipient()), out);
}

void ChatServer::handleDelete(Session& s, const QJsonObject& p) {
    const QJsonValue ref = p.value("id");
    const std::uint64_t id = ref.toString().toULongLong();
    Message* m = store_.findMessage(id);
    if (!m) { sendError(s, "That message no longer exists.", ref); return; }
    if (!m->isOwnedBy(ss(s.user))) { sendError(s, "You can only delete your own messages.", ref); return; }
    const QString recipient = qs(m->recipient());
    store_.removeMessage(id);
    scheduleSave();
    QJsonObject out{{"t", Deleted}, {"id", ref}};
    sendTo(s.socket, out);
    sendToUser(recipient, out);
}

void ChatServer::handleRestore(Session& s, const QJsonObject& p) {
    QString why;
    MessagePtr m = messageFromJson(p.value("msg").toObject(), &why);
    if (!m) { sendError(s, "Cannot restore: " + why); return; }
    const QJsonValue ref = QString::number(m->id());
    if (!m->isOwnedBy(ss(s.user))) { sendError(s, "You can only restore your own messages.", ref); return; }
    if (!findUser(m->recipient())) { sendError(s, "Unknown recipient.", ref); return; }
    if (m->id() >= store_.nextId()) { sendError(s, "Invalid message ID.", ref); return; }
    if (store_.findMessage(m->id())) { sendError(s, "Message already exists.", ref); return; }
    const QJsonObject mj = messageToJson(*m);
    const QString recipient = qs(m->recipient());
    store_.addMessage(std::move(m));
    scheduleSave();
    QJsonObject out{{"t", Restored}, {"msg", mj}};
    sendTo(s.socket, out);
    sendToUser(recipient, out);
}

void ChatServer::handleTyping(Session& s, const QJsonObject& p) {
    const QString to = p.value("to").toString();
    if (to == s.user) return;
    sendToUser(to, {{"t", TypingFrom}, {"from", s.user}, {"on", p.value("on").toBool()}});
}

void ChatServer::handleRead(Session& s, const QJsonObject& p) {
    const QString peer = p.value("peer").toString();
    const std::uint64_t upTo = p.value("upTo").toString().toULongLong();
    Conversation* c = store_.find(ss(s.user), ss(peer));
    if (!c) return;
    QJsonArray ids;
    const std::string peerId = ss(peer);
    c->messages().forEach([&](const MessagePtr& m) {
        if (m->sender() == peerId && m->id() <= upTo && m->status() != DeliveryStatus::Read) {
            m->setStatus(DeliveryStatus::Read);
            ids.append(QString::number(m->id()));
        }
    });
    if (ids.isEmpty()) return;
    scheduleSave();
    sendToUser(peer, {{"t", Status}, {"ids", ids}, {"status", int(DeliveryStatus::Read)}});
}

} // namespace mcs
