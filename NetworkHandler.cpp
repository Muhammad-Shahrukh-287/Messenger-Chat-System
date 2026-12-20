#include "NetworkHandler.h"

#include "Protocol.h"

#include <QDateTime>

namespace mcs {

using namespace proto;

namespace {
constexpr int kConnectTimeoutMs = 5000;
constexpr int kHeartbeatMs = 10000;
constexpr int kDeadAfterMs = 35000;
} // namespace

NetworkHandler::NetworkHandler(QObject* parent) : QObject(parent) {
    socket_.setSocketOption(QAbstractSocket::LowDelayOption, 1);
    socket_.setSocketOption(QAbstractSocket::KeepAliveOption, 1);

    connectTimeout_.setSingleShot(true);
    connect(&connectTimeout_, &QTimer::timeout, this, [this] {
        if (socket_.state() != QAbstractSocket::ConnectedState) {
            socket_.abort();
            emit connectFailed("Connection timed out. Check the IP address, the port, and that the "
                               "host computer allows the app through its firewall.");
        }
    });

    heartbeat_.setInterval(kHeartbeatMs);
    connect(&heartbeat_, &QTimer::timeout, this, &NetworkHandler::onHeartbeat);

    connect(&socket_, &QTcpSocket::connected, this, [this] {
        connectTimeout_.stop();
        wasConnected_ = true;
        lastHeard_ = QDateTime::currentMSecsSinceEpoch();
        heartbeat_.start();
        emit connected();
    });
    connect(&socket_, &QTcpSocket::readyRead, this, &NetworkHandler::onReadyRead);
    connect(&socket_, &QTcpSocket::disconnected, this, [this] {
        heartbeat_.stop();
        buffer_.clear();
        if (wasConnected_) {
            wasConnected_ = false;
            emit disconnected(userClosing_ ? QString("Logged out.") : QString("Lost connection to the server."));
        }
    });
    connect(&socket_, &QAbstractSocket::errorOccurred, this, [this](QAbstractSocket::SocketError) {
        if (!wasConnected_ && !userClosing_) {
            connectTimeout_.stop();
            emit connectFailed(socket_.errorString());
        }
    });
}

NetworkHandler::~NetworkHandler() {
    // The socket emits disconnected() from its own destructor, after our timers
    // are already gone. Cut the connections first so nothing fires mid-teardown.
    socket_.disconnect(this);
    disconnect(this, nullptr, nullptr, nullptr);
    socket_.abort();
}

void NetworkHandler::connectTo(const QString& host, quint16 port) {
    host_ = host.trimmed();
    port_ = port;
    userClosing_ = false;
    wasConnected_ = false;
    buffer_.clear();
    socket_.abort();
    connectTimeout_.start(kConnectTimeoutMs);
    socket_.connectToHost(host_, port_);
}

void NetworkHandler::disconnectFromServer() {
    userClosing_ = true;
    connectTimeout_.stop();
    heartbeat_.stop();
    if (socket_.state() == QAbstractSocket::ConnectedState) {
        socket_.flush();
        socket_.disconnectFromHost();
    } else {
        socket_.abort();
    }
}

bool NetworkHandler::send(const QJsonObject& packet) {
    if (!isConnected()) return false;
    return socket_.write(encode(packet)) > 0;
}

void NetworkHandler::onReadyRead() {
    lastHeard_ = QDateTime::currentMSecsSinceEpoch();
    buffer_.append(socket_.readAll());
    int nl;
    while ((nl = buffer_.indexOf('\n')) >= 0) {
        QByteArray line = buffer_.left(nl);
        buffer_.remove(0, nl + 1);
        QJsonObject p;
        if (!decode(line, p)) continue;  // ignore garbage rather than crash
        if (p.value("t").toString() == Pong) continue;
        emit packetReceived(p);
        if (!isConnected()) return;
    }
    // The welcome packet carries the whole history, so allow it to be large;
    // only guard against a runaway stream with no newline at all.
    if (buffer_.size() > 64 * 1024 * 1024) socket_.abort();
}

void NetworkHandler::onHeartbeat() {
    if (QDateTime::currentMSecsSinceEpoch() - lastHeard_ > kDeadAfterMs) {
        socket_.abort();  // triggers disconnected()
        return;
    }
    send({{"t", Ping}});
}

} // namespace mcs
