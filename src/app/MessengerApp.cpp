#include <iostream>
#include "MessengerApp.h"

#include "core/FileHandler.h"
#include "net/ChatServer.h"
#include "net/NetworkHandler.h"
#include "net/Protocol.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QProcessEnvironment>

using namespace std;

namespace mcs {

using namespace proto;

namespace {
filesystem::path fsPath(const QString& p) { return filesystem::path(p.toStdWString()); }
constexpr int kReconnectMs = 3000;
constexpr char kSep = '\x1f';  // separates contacts inside one cache metadata value
} // namespace

MessengerApp::MessengerApp(QObject* parent) : QObject(parent), net_(new NetworkHandler(this)) {
    connect(net_, &NetworkHandler::connected, this, &MessengerApp::onConnected);
    connect(net_, &NetworkHandler::disconnected, this, &MessengerApp::onDisconnected);
    connect(net_, &NetworkHandler::connectFailed, this, &MessengerApp::onConnectFailed);
    connect(net_, &NetworkHandler::packetReceived, this, &MessengerApp::onPacket);

    reconnectTimer_.setSingleShot(true);
    connect(&reconnectTimer_, &QTimer::timeout, this, [this] {
        if (state_ == ConnState::Reconnecting || state_ == ConnState::Offline) net_->connectTo(host_, port_);
    });

    cacheTimer_.setSingleShot(true);
    cacheTimer_.setInterval(800);
    connect(&cacheTimer_, &QTimer::timeout, this, &MessengerApp::saveCache);

    typingOffTimer_.setSingleShot(true);
    typingOffTimer_.setInterval(3000);
    connect(&typingOffTimer_, &QTimer::timeout, this, [this] {
        if (!typingPeer_.isEmpty()) net_->send({{"t", Typing}, {"to", typingPeer_}, {"on", false}});
        typingPeer_.clear();
        lastTypingSent_ = 0;
    });

    typingExpiry_.setInterval(1000);
    connect(&typingExpiry_, &QTimer::timeout, this, [this] {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        bool changed = false;
        for (Contact& c : contacts_) {
            if (c.typing && typingUntil_.value(c.id) < now) { c.typing = false; changed = true; }
        }
        if (changed) emit contactsChanged();
    });
    typingExpiry_.start();
}

MessengerApp::~MessengerApp() {
    if (!me_.isEmpty()) saveCache();
    // Tear the socket down while our members still exist (it would otherwise
    // be destroyed later as a child and call back into a half-destroyed object).
    net_->disconnect(this);
    delete net_;
    net_ = nullptr;
    if (server_) {
        server_->stop();
        delete server_;
        server_ = nullptr;
    }
}

QString MessengerApp::dataDir() {
    const QString env = QProcessEnvironment::systemEnvironment().value("MCS_DATA_DIR");
    const QString dir = env.isEmpty() ? QCoreApplication::applicationDirPath() + "/data" : env;
    QDir().mkpath(dir);
    return dir;
}

// ---------------------------------------------------------------- session

void MessengerApp::login(const QString& host, quint16 port, const QString& user,
                         const QString& password, bool hostServer) {
    me_ = user.trimmed().toUpper();
    password_ = password;
    port_ = port;
    everWelcomed_ = false;
    autoReconnect_ = true;
    reconnectAttempts_ = 0;

    if (hostServer) {
        stopServer();
        server_ = new ChatServer(dataDir(), this);
        connect(server_, &ChatServer::log, this, [this](const QString& l) { logOp("[server] " + l); });
        QString err;
        if (!server_->start(port, &err)) {
            stopServer();
            emit loginFailed("Could not start the server on port " + QString::number(port) + ": " + err +
                                 "\nIs another copy already hosting on this port?",
                             false);
            return;
        }
        host_ = "127.0.0.1";
    } else {
        stopServer();
        host_ = host.trimmed();
    }
    setState(ConnState::Connecting, "Connecting to " + host_ + ":" + QString::number(port_) + "...");
    net_->connectTo(host_, port_);
}

void MessengerApp::logout() {
    reconnectTimer_.stop();
    if (!me_.isEmpty()) saveCache();
    state_ = ConnState::LoggedOut;  // set before disconnecting so no reconnect is attempted
    net_->disconnectFromServer();
    stopServer();
    store_.clear();
    undo_.clear();
    contacts_.clear();
    pendingSends_.clear();
    pendingEdits_.clear();
    pendingDeletes_.clear();
    me_.clear();
    myName_.clear();
    password_.clear();
    activePeer_.clear();
    everWelcomed_ = false;
    setState(ConnState::LoggedOut, "Logged out");
}

void MessengerApp::stopServer() {
    if (!server_) return;
    server_->stop();
    server_->deleteLater();
    server_ = nullptr;
}

QString MessengerApp::connectionLabel() const {
    switch (state_) {
    case ConnState::Online:
        return isHosting() ? QString("Hosting on port %1 - connected").arg(port_)
                           : QString("Connected to %1:%2").arg(host_).arg(port_);
    case ConnState::Connecting: return "Connecting...";
    case ConnState::Reconnecting: return "Reconnecting...";
    case ConnState::Offline: return "Offline - showing saved history";
    case ConnState::LoggedOut: return "Logged out";
    }
    return {};
}

QStringList MessengerApp::hostAddresses() const { return ChatServer::localAddresses(); }

void MessengerApp::setState(ConnState s, const QString& text) {
    state_ = s;
    emit stateChanged(s, text);
}

void MessengerApp::onConnected() {
    net_->send({{"t", Hello}, {"user", me_}, {"pass", password_}, {"v", kProtocolVersion}});
}

void MessengerApp::onConnectFailed(const QString& reason) {
    if (!everWelcomed_ && state_ == ConnState::Connecting) {
        emit loginFailed(reason, true);
        setState(ConnState::LoggedOut, reason);
        return;
    }
    if (state_ == ConnState::Reconnecting || state_ == ConnState::Offline) {
        ++reconnectAttempts_;
        const int delay = qMin(kReconnectMs * qMax(1, reconnectAttempts_ / 3), 15000);
        reconnectTimer_.start(delay);
        setState(state_, QString("Server unreachable - retrying in %1 s").arg(delay / 1000));
    }
}

void MessengerApp::onDisconnected(const QString& reason) {
    if (state_ == ConnState::LoggedOut || me_.isEmpty()) return;
    for (Contact& c : contacts_) { c.online = false; c.typing = false; }
    emit contactsChanged();
    if (!autoReconnect_) return;
    if (!everWelcomed_) {
        emit loginFailed(reason, true);
        setState(ConnState::LoggedOut, reason);
        return;
    }
    emit notice(reason + " Trying to reconnect...", true);
    setState(ConnState::Reconnecting, reason + " Reconnecting...");
    reconnectTimer_.start(kReconnectMs);
}

bool MessengerApp::hasCacheFor(const QString& user) const {
    return QFile::exists(dataDir() + "/cache_" + user.trimmed().toUpper() + ".dat");
}

bool MessengerApp::openOffline(QString* error) {
    if (!loadCache(me_, password_, error)) return false;
    everWelcomed_ = true;  // from now on, failures mean "keep retrying"
    setState(ConnState::Offline, "Offline - showing saved history. Retrying the server...");
    emit loginSucceeded();
    reconnectTimer_.start(kReconnectMs);
    return true;
}

// ---------------------------------------------------------------- packets

void MessengerApp::onPacket(const QJsonObject& p) {
    const QString t = p.value("t").toString();
    if (t == Welcome) handleWelcome(p);
    else if (t == NewMessage) handleNewMessage(p, false);
    else if (t == Restored) handleNewMessage(p, true);
    else if (t == Edited) handleEdited(p);
    else if (t == Deleted) handleDeleted(p);
    else if (t == Status) handleStatus(p);
    else if (t == Error) handleError(p);
    else if (t == Presence) {
        const QString u = p.value("user").toString();
        const bool on = p.value("online").toBool();
        for (Contact& c : contacts_)
            if (c.id == u) { c.online = on; if (!on) c.typing = false; }
        emit contactsChanged();
        emit notice(nameOf(u) + (on ? " is online" : " went offline"), false);
    } else if (t == TypingFrom) {
        const QString from = p.value("from").toString();
        const bool on = p.value("on").toBool();
        typingUntil_[from] = QDateTime::currentMSecsSinceEpoch() + 5000;
        for (Contact& c : contacts_)
            if (c.id == from) c.typing = on;
        emit contactsChanged();
    } else if (t == AuthFail) {
        const QString why = p.value("text").toString();
        autoReconnect_ = false;
        reconnectTimer_.stop();
        if (!everWelcomed_) {
            state_ = ConnState::LoggedOut;  // set first so the disconnect below is ignored
            net_->disconnectFromServer();
            emit loginFailed(why, false);
            setState(ConnState::LoggedOut, why);
        } else {
            state_ = ConnState::Offline;
            net_->disconnectFromServer();
            setState(ConnState::Offline, "Server rejected the login: " + why);
        }
    } else if (t == Kicked) {
        autoReconnect_ = false;
        reconnectTimer_.stop();
        const QString why = p.value("text").toString();
        state_ = ConnState::Offline;
        net_->disconnectFromServer();
        setState(ConnState::Offline, why);
        emit sessionEnded(why);
    }
}

void MessengerApp::handleWelcome(const QJsonObject& p) {
    me_ = p.value("user").toString();
    myName_ = p.value("name").toString();
    reconnectAttempts_ = 0;

    contacts_.clear();
    for (const QJsonValue& v : p.value("users").toArray()) {
        const QJsonObject o = v.toObject();
        if (o.value("id").toString() == me_) continue;
        contacts_.append({o.value("id").toString(), o.value("name").toString(), o.value("online").toBool(), false});
    }

    // The server copy is authoritative: rebuild the local mirror from it.
    QHash<QString, int> unread;
    for (size_t i = 0; i < store_.conversationCount(); ++i) {
        Conversation* c = store_.conversationAt(i);
        unread[QString::fromStdString(c->key())] = c->unread;
    }
    store_.clear();
    int bad = 0;
    for (const QJsonValue& v : p.value("messages").toArray()) {
        MessagePtr m = messageFromJson(v.toObject());
        if (!m || !store_.addMessage(move(m))) ++bad;
    }
    ensureContactConversations();
    for (size_t i = 0; i < store_.conversationCount(); ++i) {
        Conversation* c = store_.conversationAt(i);
        c->unread = unread.value(QString::fromStdString(c->key()), 0);
    }

    logOp(QString("Loaded %1 messages from server into %2 linked lists%3")
              .arg(store_.totalMessages()).arg(store_.conversationCount())
              .arg(bad ? QString(" (%1 invalid skipped)").arg(bad) : QString()));

    const bool first = !everWelcomed_;
    everWelcomed_ = true;
    setState(ConnState::Online, connectionLabel());
    saveCache();
    if (first) emit loginSucceeded();
    else emit notice("Reconnected to the server.", false);
    emit contactsChanged();
    emit conversationsChanged();
    if (!activePeer_.isEmpty()) {
        emit messagesChanged(activePeer_, 0);
        sendReadReceipt(activePeer_);
    }
}

void MessengerApp::handleNewMessage(const QJsonObject& p, bool restored) {
    QString why;
    MessagePtr m = messageFromJson(p.value("msg").toObject(), &why);
    if (!m) { logOp("Rejected invalid message from server: " + why); return; }
    const quint64 id = m->id();
    const QString peer = peerOf(*m);
    const bool mine = m->isOwnedBy(me_.toStdString());
    const QString preview = QString::fromStdString(m->content()).left(80);

    Conversation& conv = store_.getOrCreate(m->sender(), m->recipient());
    if (!conv.add(move(m))) return;  // duplicate (already have it)
    const size_t scanned = conv.lastScan();
    logOp(QString("DLL.insertSorted #%1 into chat with %2: walked back %3 node(s)%4")
              .arg(id).arg(peer).arg(scanned)
              .arg(scanned == 0 ? " -> O(1) tail append" : " -> restored into the middle"));

    const QString tempId = p.value("tempId").toString();
    if (mine && !tempId.isEmpty() && pendingSends_.contains(tempId)) {
        pendingSends_.remove(tempId);
        UndoAction a;
        a.type = UndoType::Send;
        a.messageId = id;
        a.peer = peer.toStdString();
        pushUndo(a);
    }

    if (!mine && !restored) {
        if (peer == activePeer_ && windowActive_) sendReadReceipt(peer);
        else {
            ++conv.unread;
            emit incomingMessage(peer, preview);
        }
    }
    scheduleCacheSave();
    emit messagesChanged(peer, id);
    emit conversationsChanged();
}

void MessengerApp::handleEdited(const QJsonObject& p) {
    const quint64 id = p.value("id").toString().toULongLong();
    Conversation* c = nullptr;
    Message* m = store_.findMessage(id, &c);
    if (!m) return;
    const size_t scanned = c->lastScan();
    m->setContent(p.value("content").toString().toStdString(), 0);
    m->setEditedAt(p.value("editedAt").toString().toLongLong());
    logOp(QString("Edit #%1: located by linear scan from tail (%2 node(s) visited)").arg(id).arg(scanned));
    if (pendingEdits_.contains(id)) pushUndo(pendingEdits_.take(id));
    scheduleCacheSave();
    emit messagesChanged(peerOf(*m), id);
    emit conversationsChanged();
}

void MessengerApp::handleDeleted(const QJsonObject& p) {
    const quint64 id = p.value("id").toString().toULongLong();
    Conversation* c = nullptr;
    Message* m = store_.findMessage(id, &c);
    if (!m) return;
    const QString peer = peerOf(*m);
    MessagePtr removed = c->remove(id);
    logOp(QString("DLL.removeNode #%1 from chat with %2: prev/next relinked, %3 node(s) left")
              .arg(id).arg(peer).arg(c->size()));
    if (pendingDeletes_.contains(id)) pushUndo(pendingDeletes_.take(id));
    scheduleCacheSave();
    emit messagesChanged(peer, 0);
    emit conversationsChanged();
}

void MessengerApp::handleStatus(const QJsonObject& p) {
    const auto status = static_cast<DeliveryStatus>(p.value("status").toInt());
    QString peer;
    for (const QJsonValue& v : p.value("ids").toArray()) {
        if (Message* m = store_.findMessage(v.toString().toULongLong())) {
            m->setStatus(status);
            peer = peerOf(*m);
        }
    }
    if (!peer.isEmpty()) {
        scheduleCacheSave();
        emit messagesChanged(peer, 0);
    }
}

void MessengerApp::handleError(const QJsonObject& p) {
    const QString text = p.value("text").toString();
    const QString ref = p.value("ref").toString();
    if (!ref.isEmpty()) {
        pendingSends_.remove(ref);
        pendingEdits_.remove(ref.toULongLong());
        pendingDeletes_.remove(ref.toULongLong());
    }
    emit notice(text, true);
}

// ---------------------------------------------------------------- data access

MessengerApp::Contact MessengerApp::contact(const QString& id) const {
    for (const Contact& c : contacts_)
        if (c.id == id) return c;
    return {id, id, false, false};
}

QString MessengerApp::nameOf(const QString& id) const {
    if (id == me_) return myName_.isEmpty() ? me_ : myName_;
    const Contact c = contact(id);
    return c.name.isEmpty() ? id : c.name;
}

Conversation* MessengerApp::conversationWith(const QString& peer) const {
    return store_.find(me_.toStdString(), peer.toStdString());
}

QString MessengerApp::peerOf(const Message& m) const {
    return QString::fromStdString(m.isOwnedBy(me_.toStdString()) ? m.recipient() : m.sender());
}

void MessengerApp::ensureContactConversations() {
    for (const Contact& c : contacts_) store_.getOrCreate(me_.toStdString(), c.id.toStdString());
}

QStringList MessengerApp::sortedPeers(ConversationSort by) {
    DynamicArray<Conversation*> arr = store_.conversationsFor(me_.toStdString());
    const AlgoStats st = ChatStore::sortConversations(arr, by, me_.toStdString());
    static const char* names[] = {"latest activity", "name", "message count"};
    logOp(QString("mergeSort %1 conversations by %2: %3 comparisons")
              .arg(arr.size()).arg(names[static_cast<int>(by)]).arg(st.comparisons));
    QStringList out;
    for (Conversation* c : arr) out << QString::fromStdString(c->other(me_.toStdString()));
    return out;
}

// ---------------------------------------------------------------- actions

bool MessengerApp::sendMessage(const QString& peer, const QString& text, QString* error) {
    if (!isOnline()) { if (error) *error = "You are offline. Messages can be sent once the connection is back."; return false; }
    string why;
    if (!Message::validateContent(text.toStdString(), &why)) { if (error) *error = QString::fromStdString(why); return false; }
    if (peer.isEmpty() || peer == me_) { if (error) *error = "Pick a conversation first."; return false; }
    const QString tempId = QString("t%1").arg(++tempCounter_);
    pendingSends_.insert(tempId, peer);
    if (!net_->send({{"t", Send}, {"tempId", tempId}, {"to", peer}, {"content", text}})) {
        pendingSends_.remove(tempId);
        if (error) *error = "Could not send: not connected.";
        return false;
    }
    if (typingPeer_ == peer) { typingOffTimer_.stop(); typingPeer_.clear(); lastTypingSent_ = 0; }
    return true;
}

bool MessengerApp::editMessage(quint64 id, const QString& text, QString* error) {
    if (!isOnline()) { if (error) *error = "You are offline."; return false; }
    Message* m = store_.findMessage(id);
    if (!m) { if (error) *error = "That message no longer exists."; return false; }
    if (!m->isOwnedBy(me_.toStdString())) { if (error) *error = "You can only edit your own messages."; return false; }
    string why;
    if (!Message::validateContent(text.toStdString(), &why)) { if (error) *error = QString::fromStdString(why); return false; }
    if (text.toStdString() == m->content()) { if (error) *error = "No changes to save."; return false; }
    UndoAction a;
    a.type = UndoType::Edit;
    a.messageId = id;
    a.peer = peerOf(*m).toStdString();
    a.previousContent = m->content();
    a.previousEditedAt = m->editedAt();
    pendingEdits_.insert(id, a);
    net_->send({{"t", Edit}, {"id", QString::number(id)}, {"content", text}});
    return true;
}

bool MessengerApp::deleteMessage(quint64 id, QString* error) {
    if (!isOnline()) { if (error) *error = "You are offline."; return false; }
    Message* m = store_.findMessage(id);
    if (!m) { if (error) *error = "That message no longer exists."; return false; }
    if (!m->isOwnedBy(me_.toStdString())) { if (error) *error = "You can only delete your own messages."; return false; }
    UndoAction a;
    a.type = UndoType::Delete;
    a.messageId = id;
    a.peer = peerOf(*m).toStdString();
    a.snapshot = shared_ptr<const Message>(m->clone());  // polymorphic deep copy
    pendingDeletes_.insert(id, a);
    net_->send({{"t", Delete}, {"id", QString::number(id)}});
    return true;
}

QString MessengerApp::undoPreview() const {
    if (undo_.empty()) return {};
    const UndoAction& a = undo_.peek();
    return QString("Undo %1 (%2)").arg(QString::fromStdString(a.typeName()).toLower(),
                                      QString::fromStdString(a.inverseName()));
}

bool MessengerApp::undo(QString* done, QString* error) {
    if (undo_.empty()) { if (error) *error = "Nothing to undo."; return false; }
    if (!isOnline()) { if (error) *error = "Undo needs a connection to the server."; return false; }
    UndoAction a = undo_.pop();
    logOp(QString("Stack.pop -> %1 (stack size now %2)").arg(QString::fromStdString(a.describe())).arg(undo_.size()));
    emit undoStackChanged();
    const QString idStr = QString::number(a.messageId);

    switch (a.type) {
    case UndoType::Send:
        if (!store_.findMessage(a.messageId)) { if (error) *error = "That message is already gone."; return false; }
        net_->send({{"t", Delete}, {"id", idStr}});
        if (done) *done = "Retracted your message.";
        break;
    case UndoType::Edit:
        if (!store_.findMessage(a.messageId)) { if (error) *error = "That message was deleted, so the edit cannot be undone."; return false; }
        net_->send({{"t", Edit}, {"id", idStr}, {"content", QString::fromStdString(a.previousContent)},
                    {"editedAt", QString::number(a.previousEditedAt)}});
        if (done) *done = "Restored the previous text.";
        break;
    case UndoType::Delete:
        if (!a.snapshot) { if (error) *error = "No copy of that message was kept."; return false; }
        net_->send({{"t", Restore}, {"msg", messageToJson(*a.snapshot)}});
        if (done) *done = "Restored the deleted message.";
        break;
    }
    return true;
}

void MessengerApp::pushUndo(UndoAction a) {
    const QString d = QString::fromStdString(a.describe());
    undo_.push(move(a));
    logOp(QString("Stack.push %1 (size %2/%3)").arg(d).arg(undo_.size()).arg(undo_.capacity()));
    emit undoStackChanged();
}

QStringList MessengerApp::undoStackLines() const {
    QStringList out;
    undo_.forEachFromTop([&](const UndoAction& a) { out << QString::fromStdString(a.describe()); });
    return out;
}

void MessengerApp::setActivePeer(const QString& peer) {
    activePeer_ = peer;
    if (Conversation* c = conversationWith(peer)) {
        if (c->unread) { c->unread = 0; emit conversationsChanged(); }
    }
    sendReadReceipt(peer);
}

void MessengerApp::setWindowActive(bool active) {
    windowActive_ = active;
    if (active && !activePeer_.isEmpty()) setActivePeer(activePeer_);
}

void MessengerApp::sendReadReceipt(const QString& peer) {
    if (!isOnline() || peer.isEmpty()) return;
    Conversation* c = conversationWith(peer);
    if (!c) return;
    // Walk backwards to the newest message the peer sent that is not yet read.
    const string p = peer.toStdString();
    for (Node<MessagePtr>* n = c->messages().tail(); n; n = n->prev) {
        if (n->data->sender() == p) {
            if (n->data->status() != DeliveryStatus::Read)
                net_->send({{"t", ReadUpTo}, {"peer", peer}, {"upTo", QString::number(n->data->id())}});
            break;
        }
    }
}

void MessengerApp::notifyTyping(const QString& peer) {
    if (!isOnline() || peer.isEmpty()) return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (typingPeer_ != peer || now - lastTypingSent_ > 2500) {
        net_->send({{"t", Typing}, {"to", peer}, {"on", true}});
        lastTypingSent_ = now;
        typingPeer_ = peer;
    }
    typingOffTimer_.start();
}

DynamicArray<SearchHit> MessengerApp::search(const QString& query, SearchField field, const QString& peerOrAll) {
    AlgoStats st;
    DynamicArray<SearchHit> hits;
    if (!peerOrAll.isEmpty()) {
        if (Conversation* c = conversationWith(peerOrAll)) {
            DynamicArray<const Message*> r = c->search(query.toStdString(), field, &st);
            for (const Message* m : r) hits.push({m, c});
        }
    } else {
        hits = store_.searchAll(me_.toStdString(), query.toStdString(), field, &st);
    }
    logOp(QString("linearSearch %1 \"%2\" in %3: scanned %4 node(s), %5 hit(s)")
              .arg(QString(field == SearchField::Keyword ? "keyword" : "sender"), query,
                   peerOrAll.isEmpty() ? QString("all chats") : "chat with " + peerOrAll)
              .arg(st.scanned).arg(hits.size()));
    return hits;
}

bool MessengerApp::exportConversation(const QString& peer, const QString& path, QString* error) {
    Conversation* c = conversationWith(peer);
    if (!c) { if (error) *error = "No conversation selected."; return false; }
    string err;
    if (!FileHandler::exportConversation(fsPath(path), *c, me_.toStdString(), &err)) {
        if (error) *error = QString::fromStdString(err);
        return false;
    }
    logOp(QString("Exported %1 messages (forward traversal) to %2").arg(c->size()).arg(path));
    return true;
}

void MessengerApp::logOp(const QString& line) {
    if (line == lastOp_) return;  // the list re-sorts on every refresh; log each distinct result once
    lastOp_ = line;
    const QString stamped = QDateTime::currentDateTime().toString("HH:mm:ss  ") + line;
    opLog_.prepend(stamped);
    while (opLog_.size() > 200) opLog_.removeLast();
    emit operationLogged(stamped);
}

// ---------------------------------------------------------------- local cache

void MessengerApp::scheduleCacheSave() { cacheTimer_.start(); }

void MessengerApp::saveCache() {
    if (me_.isEmpty() || !everWelcomed_ || state_ == ConnState::Offline) return;
    DynamicArray<KeyValue> meta;
    const QString salt = ChatServer::makeSalt();
    meta.push({"user", me_.toStdString()});
    meta.push({"name", myName_.toStdString()});
    meta.push({"salt", salt.toStdString()});
    meta.push({"hash", ChatServer::hashPassword(salt, password_).toStdString()});
    string contacts;
    for (const Contact& c : contacts_) {
        if (!contacts.empty()) contacts += kSep;
        contacts += c.id.toStdString() + "=" + c.name.toStdString();
    }
    meta.push({"contacts", contacts});
    string err;
    if (!FileHandler::saveStore(fsPath(dataDir() + "/cache_" + me_ + ".dat"), store_, meta, &err))
        logOp("Cache save failed: " + QString::fromStdString(err));
}

bool MessengerApp::loadCache(const QString& user, const QString& password, QString* error) {
    ChatStore tmp;
    DynamicArray<KeyValue> meta;
    LoadReport rep;
    string err;
    const QString path = dataDir() + "/cache_" + user + ".dat";
    if (!FileHandler::loadStore(fsPath(path), tmp, &meta, &rep, &err)) {
        if (error) *error = "No saved history for " + user + " on this computer.";
        return false;
    }
    const QString salt = QString::fromStdString(FileHandler::metaValue(meta, "salt"));
    const QString hash = QString::fromStdString(FileHandler::metaValue(meta, "hash"));
    if (hash.isEmpty() || ChatServer::hashPassword(salt, password) != hash) {
        if (error) *error = "Wrong password for the saved history.";
        return false;
    }
    store_.clear();
    // Move every message across (re-validating through the normal add path).
    for (size_t i = 0; i < tmp.conversationCount(); ++i)
        tmp.conversationAt(i)->messages().forEach([&](const MessagePtr& m) { store_.addMessage(m->clone()); });

    myName_ = QString::fromStdString(FileHandler::metaValue(meta, "name"));
    contacts_.clear();
    const QString all = QString::fromStdString(FileHandler::metaValue(meta, "contacts"));
    for (const QString& entry : all.split(QChar(kSep), Qt::SkipEmptyParts)) {
        const int eq = entry.indexOf('=');
        if (eq > 0) contacts_.append({entry.left(eq), entry.mid(eq + 1), false, false});
    }
    ensureContactConversations();
    logOp(QString("Loaded %1 cached messages from %2 (%3 bad lines skipped)").arg(rep.loaded).arg(path).arg(rep.skipped));
    return true;
}

} // namespace mcs
