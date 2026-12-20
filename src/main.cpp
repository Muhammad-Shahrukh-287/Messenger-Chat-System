// main.cpp - desktop client (can also host the server in-process).
//
// Optional command line (handy for demos with two windows on one PC):
//   --user USER101 --password pass101 --host            host and log in
//   --user USER102 --password pass102 --join 127.0.0.1  join a host
//   --port 5050  --auto   (log in immediately)
//   --snapshot out.png [--snapshot-delay 2500] [--snapshot-reports reports.png] [--quit-after-snapshot]

#include <iostream>
#include "app/MessengerApp.h"
#include "gui/LoginDialog.h"
#include "gui/MainWindow.h"
#include "gui/ReportsDialog.h"
#include "gui/Theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QPalette>
#include <QPointer>
#include <QStyleFactory>
#include <QTimer>

#include <functional>

using namespace std;

using namespace mcs;

int main(int argc, char* argv[]) {
    QApplication a(argc, argv);
    QApplication::setOrganizationName("SZABIST-BSAI");
    QApplication::setApplicationName("MessengerChatSystem");
    QApplication::setApplicationDisplayName("Messenger Chat System");
    QApplication::setQuitOnLastWindowClosed(false);
    QApplication::setStyle(QStyleFactory::create("Fusion"));

    QPalette pal;
    pal.setColor(QPalette::Window, theme::Bg);
    pal.setColor(QPalette::WindowText, theme::Text);
    pal.setColor(QPalette::Base, theme::Bg);
    pal.setColor(QPalette::AlternateBase, theme::Panel);
    pal.setColor(QPalette::Text, theme::Text);
    pal.setColor(QPalette::Button, theme::Panel2);
    pal.setColor(QPalette::ButtonText, theme::Text);
    pal.setColor(QPalette::Highlight, theme::AccentDark);
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::ToolTipBase, theme::Panel2);
    pal.setColor(QPalette::ToolTipText, theme::Text);
    pal.setColor(QPalette::PlaceholderText, theme::Muted);
    QApplication::setPalette(pal);
    a.setStyleSheet(theme::styleSheet());

    QCommandLineParser cli;
    cli.addHelpOption();
    QCommandLineOption userOpt("user", "Prototype user ID.", "id");
    QCommandLineOption passOpt("password", "Password.", "password");
    QCommandLineOption hostOpt("host", "Host the server on this PC.");
    QCommandLineOption joinOpt("join", "Join the server at this IP address.", "ip");
    QCommandLineOption portOpt("port", "TCP port.", "port", "5050");
    QCommandLineOption autoOpt("auto", "Log in immediately.");
    QCommandLineOption snapOpt("snapshot", "Save a PNG of the main window after logging in.", "file");
    QCommandLineOption snapRepOpt("snapshot-reports", "Also save a PNG of the Reports window.", "file");
    QCommandLineOption snapDelayOpt("snapshot-delay", "Milliseconds to wait before the snapshot.", "ms", "2500");
    QCommandLineOption snapQuitOpt("quit-after-snapshot", "Exit after taking the snapshot.");
    QCommandLineOption peerOpt("open", "Open the conversation with this user after login.", "id");
    cli.addOptions({userOpt, passOpt, hostOpt, joinOpt, portOpt, autoOpt, snapOpt, snapRepOpt, snapDelayOpt, snapQuitOpt, peerOpt});
    cli.process(a);

    MessengerApp app;
    QPointer<MainWindow> window;
    bool firstLogin = true;

    function<void()> showLogin;
    showLogin = [&]() {
        LoginDialog dlg(&app);
        if (firstLogin) {
            const bool join = cli.isSet(joinOpt);
            if (cli.isSet(userOpt) || cli.isSet(joinOpt) || cli.isSet(hostOpt))
                dlg.prefill(cli.value(userOpt), cli.value(passOpt), !join, cli.value(joinOpt), cli.value(portOpt).toInt());
            if (cli.isSet(autoOpt)) QTimer::singleShot(0, &dlg, &LoginDialog::submit);
        }
        const bool wasFirst = firstLogin;
        firstLogin = false;
        if (dlg.exec() != QDialog::Accepted) {
            QApplication::quit();
            return;
        }
        window = new MainWindow(&app);
        window->setAttribute(Qt::WA_DeleteOnClose);
        QObject::connect(window, &MainWindow::logoutRequested, &a, [&]() {
            app.logout();
            if (window) {
                window->hide();
                window->deleteLater();
            }
            QTimer::singleShot(0, &a, [&] { showLogin(); });
        });
        QObject::connect(window, &MainWindow::quitRequested, &a, [&]() {
            app.logout();
            QApplication::quit();
        });
        window->show();
        if (wasFirst && cli.isSet(peerOpt)) window->openConversation(cli.value(peerOpt).toUpper());

        if (wasFirst && cli.isSet(snapOpt)) {
            QTimer::singleShot(cli.value(snapDelayOpt).toInt(), &a, [&]() {
                if (window) window->grab().save(cli.value(snapOpt));
                if (cli.isSet(snapRepOpt) && window) {
                    auto* rep = new ReportsDialog(&app, window);
                    rep->show();
                    QTimer::singleShot(600, &a, [&, rep]() {
                        rep->grab().save(cli.value(snapRepOpt));
                        rep->deleteLater();
                        if (cli.isSet(snapQuitOpt)) { app.logout(); QApplication::quit(); }
                    });
                } else if (cli.isSet(snapQuitOpt)) {
                    app.logout();
                    QApplication::quit();
                }
            });
        }
    };

    QTimer::singleShot(0, &a, [&] { showLogin(); });
    return a.exec();
}
