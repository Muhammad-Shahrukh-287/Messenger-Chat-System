// NetworkHandler.h
// Client side of the TCP link: connects, frames JSON lines, and detects a dead
// link with a ping/pong heartbeat (a pulled cable does not always raise an error).
#pragma once

#include <QJsonObject>
#include <QObject>
#include <QTcpSocket>
#include <QTimer>

namespace mcs {

class NetworkHandler : public QObject {
    Q_OBJECT
public:
    explicit NetworkHandler(QObject* parent = nullptr);
    ~NetworkHandler() override;

    void connectTo(const QString& host, quint16 port);
    void disconnectFromServer();
    bool isConnected() const { return socket_.state() == QAbstractSocket::ConnectedState; }
    bool send(const QJsonObject& packet);
    QString peer() const { return host_ + ":" + QString::number(port_); }

signals:
    void connected();
    void disconnected(const QString& reason);
    void connectFailed(const QString& reason);
    void packetReceived(const QJsonObject& packet);

private:
    void onReadyRead();
    void onHeartbeat();

    QTcpSocket socket_;
    QByteArray buffer_;
    QTimer connectTimeout_;
    QTimer heartbeat_;
    qint64 lastHeard_ = 0;
    QString host_;
    quint16 port_ = 0;
    bool wasConnected_ = false;
    bool userClosing_ = false;
};

} // namespace mcs
