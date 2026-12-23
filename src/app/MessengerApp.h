// MessengerApp.h
// The coordinator between the GUI and everything else: it owns the local
// ChatStore mirror, the undo Stack, the NetworkHandler and (when this PC hosts)
// the ChatServer. The GUI only calls methods here and listens to signals.
#pragma once

#include <iostream>
#include "core/ChatStore.h"
#include "core/Reports.h"
#include "core/Stack.h"
#include "core/UndoAction.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QTimer>

using namespace std;

namespace mcs {

class ChatServer;
class NetworkHandler;

class MessengerApp : public QObject {
    Q_OBJECT
public:
    enum class ConnState { LoggedOut, Connecting, Online, Reconnecting, Offline };

    struct Contact {
        QString id;
        QString name;
        bool online = false;
        bool typing = false;
    };

    explicit MessengerApp(QObject* parent = nullptr);
    ~MessengerApp() override;

    static QString dataDir();

    // ---- session ----
    void login(const QString& host, quint16 port, const QString& user, const QString& password,
               bool hostServer);
    void logout();
    // After a connection failure: open the cached history read-only and keep retrying.
    bool openOffline(QString* error);
    bool hasCacheFor(const QString& user) const;

    QString me() const { return me_; }
    QString myName() const { return myName_; }
    ConnState state() const { return state_; }
    bool isOnline() const { return state_ == ConnState::Online; }
    bool isHosting() const { return server_ != nullptr; }
    QString connectionLabel() const;
    QStringList hostAddresses() const;
    quint16 port() const { return port_; }

    // ---- data access ----
    const ChatStore& store() const { return store_; }
    QList<Contact> contacts() const { return contacts_; }
    Contact contact(const QString& id) const;
    QString nameOf(const QString& id) const;
    Conversation* conversationWith(const QString& peer) const;
    // All contacts, ordered with merge sort.
    QStringList sortedPeers(ConversationSort by);

    // ---- actions (return false + error text when refused) ----
    bool sendMessage(const QString& peer, const QString& text, QString* error);
    bool editMessage(quint64 id, const QString& text, QString* error);
    bool deleteMessage(quint64 id, QString* error);
    bool undo(QString* done, QString* error);
    bool canUndo() const { return !undo_.empty(); }
    QString undoPreview() const;

    void setActivePeer(const QString& peer);
    QString activePeer() const { return activePeer_; }
    void setWindowActive(bool active);
    void notifyTyping(const QString& peer);

    DynamicArray<SearchHit> search(const QString& query, SearchField field, const QString& peerOrAll);
    bool exportConversation(const QString& peer, const QString& path, QString* error);
    UserReport report() const { return buildReport(store_, me_.toStdString()); }

    // ---- DSA inspector ----
    QStringList undoStackLines() const;
    QStringList operationLog() const { return opLog_; }
    size_t undoCapacity() const { return undo_.capacity(); }

signals:
    void loginSucceeded();
    void loginFailed(const QString& reason, bool connectionProblem);
    void stateChanged(MessengerApp::ConnState state, const QString& text);
    void conversationsChanged();
    void messagesChanged(const QString& peer, quint64 focusId);
    void contactsChanged();
    void undoStackChanged();
    void operationLogged(const QString& line);
    void notice(const QString& text, bool isError);
    void incomingMessage(const QString& peer, const QString& preview);
    void sessionEnded(const QString& reason);

private:
    void onConnected();
    void onDisconnected(const QString& reason);
    void onConnectFailed(const QString& reason);
    void onPacket(const QJsonObject& p);

    void handleWelcome(const QJsonObject& p);
    void handleNewMessage(const QJsonObject& p, bool restored);
    void handleEdited(const QJsonObject& p);
    void handleDeleted(const QJsonObject& p);
    void handleStatus(const QJsonObject& p);
    void handleError(const QJsonObject& p);

    void setState(ConnState s, const QString& text);
    void logOp(const QString& line);
    void pushUndo(UndoAction a);
    void sendReadReceipt(const QString& peer);
    void ensureContactConversations();
    QString peerOf(const Message& m) const;

    void saveCache();
    void scheduleCacheSave();
    bool loadCache(const QString& user, const QString& password, QString* error);
    void stopServer();

    NetworkHandler* net_ = nullptr;
    ChatServer* server_ = nullptr;

    ChatStore store_;
    Stack<UndoAction> undo_{50};
    QList<Contact> contacts_;
    QStringList opLog_;
    QString lastOp_;

    QString me_, myName_, password_, host_, activePeer_;
    quint16 port_ = 0;
    ConnState state_ = ConnState::LoggedOut;
    bool everWelcomed_ = false;
    bool windowActive_ = true;
    bool autoReconnect_ = true;

    // Actions wait here until the server confirms them; only then do they go on the undo stack.
    QHash<QString, QString> pendingSends_;       // tempId -> peer
    QHash<quint64, UndoAction> pendingEdits_;    // message id -> record
    QHash<quint64, UndoAction> pendingDeletes_;  // message id -> record
    quint64 tempCounter_ = 0;

    QTimer reconnectTimer_;
    QTimer cacheTimer_;
    QTimer typingOffTimer_;
    QTimer typingExpiry_;
    QHash<QString, qint64> typingUntil_;
    qint64 lastTypingSent_ = 0;
    QString typingPeer_;
    int reconnectAttempts_ = 0;
};

} // namespace mcs
