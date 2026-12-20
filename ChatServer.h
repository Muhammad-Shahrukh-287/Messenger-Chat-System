// ChatServer.h
// The hosting computer runs this. It accepts TCP clients, checks logins,
// assigns message IDs and timestamps, enforces ownership for edit/delete,
// forwards packets to the right recipient and saves everything to disk.
#pragma once

#include "core/ChatStore.h"
#include "core/DynamicArray.h"
#include "core/User.h"

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTcpServer>
#include <QTimer>

class QTcpSocket;

namespace mcs {

class ChatServer : public QObject {
    Q_OBJECT
public:
    explicit ChatServer(const QString& dataDir, QObject* parent = nullptr);
    ~ChatServer() override;

    bool start(quint16 port, QString* error = nullptr);
    void stop();
    bool isListening() const { return server_.isListening(); }
    quint16 port() const { return server_.serverPort(); }
    int onlineCount() const { return online_.size(); }
    std::size_t messageCount() const { return store_.totalMessages(); }

    // Non-loopback IPv4 addresses of this PC (shown so the other PC knows what to type).
    static QStringList localAddresses();
    static QString hashPassword(const QString& salt, const QString& password);
    static QString makeSalt();

signals:
    void log(const QString& line);

private:
    struct Session {
        QTcpSocket* socket = nullptr;
        QByteArray buffer;
        QString user;  // empty until the hello packet succeeds
    };

    void onNewConnection();
    void onReadyRead(QTcpSocket* s);
    void onDisconnected(QTcpSocket* s);

    void handlePacket(Session& s, const QJsonObject& p);
    void handleHello(Session& s, const QJsonObject& p);
    void handleSend(Session& s, const QJsonObject& p);
    void handleEdit(Session& s, const QJsonObject& p);
    void handleDelete(Session& s, const QJsonObject& p);
    void handleRestore(Session& s, const QJsonObject& p);
    void handleTyping(Session& s, const QJsonObject& p);
    void handleRead(Session& s, const QJsonObject& p);

    void sendTo(QTcpSocket* s, const QJsonObject& p);
    void sendToUser(const QString& user, const QJsonObject& p);
    void sendError(Session& s, const QString& text, const QJsonValue& ref = {});
    void broadcastPresence(const QString& user, bool online);

    User* findUser(const std::string& id);
    void loadOrSeed();
    void scheduleSave();
    void saveNow();

    QString dataDir_;
    QTcpServer server_;
    QHash<QTcpSocket*, Session*> sessions_;
    QHash<QString, QTcpSocket*> online_;   // user id -> its live socket
    ChatStore store_;
    DynamicArray<User> users_;
    QTimer saveTimer_;
    bool dirty_ = false;
};

} // namespace mcs
