// server_main.cpp - optional headless server (no window).
// Usage: messenger_server [--port 5050] [--data <folder>]
// The desktop app can also host the server itself ("Host on this PC"); this
// executable is for running the server on a PC where nobody is chatting.

#include "net/ChatServer.h"
#include "net/Protocol.h"

#include <QCommandLineParser>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QTextStream>

#include <csignal>

int main(int argc, char* argv[]) {
    QCoreApplication a(argc, argv);
    QCoreApplication::setApplicationName("messenger_server");

    QCommandLineParser cli;
    cli.setApplicationDescription("Messenger Chat System - headless TCP server");
    cli.addHelpOption();
    QCommandLineOption portOpt("port", "TCP port to listen on.", "port", QString::number(mcs::proto::kDefaultPort));
    QCommandLineOption dataOpt("data", "Folder for users.dat and server_store.dat.", "folder",
                               QCoreApplication::applicationDirPath() + "/data");
    cli.addOptions({portOpt, dataOpt});
    cli.process(a);

    QTextStream out(stdout);
    mcs::ChatServer server(QDir(cli.value(dataOpt)).absolutePath());
    QObject::connect(&server, &mcs::ChatServer::log, [&out](const QString& line) {
        out << QDateTime::currentDateTime().toString("HH:mm:ss  ") << line << Qt::endl;
    });

    bool ok = false;
    const int port = cli.value(portOpt).toInt(&ok);
    if (!ok || port < 1 || port > 65535) {
        out << "Invalid port." << Qt::endl;
        return 2;
    }
    QString err;
    if (!server.start(static_cast<quint16>(port), &err)) return 1;
    out << "Press Ctrl+C to stop. History is saved after every change." << Qt::endl;

    std::signal(SIGINT, [](int) { QCoreApplication::quit(); });
    std::signal(SIGTERM, [](int) { QCoreApplication::quit(); });
    const int rc = a.exec();
    server.stop();
    return rc;
}
