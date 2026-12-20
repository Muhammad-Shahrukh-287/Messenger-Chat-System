// Integration test: a real ChatServer and several real clients (MessengerApp)
// talking over TCP on localhost. Covers login, messaging, ownership checks,
// receipts, edit/delete/undo, persistence, reconnect and offline cache.

#include "app/MessengerApp.h"
#include "net/ChatServer.h"
#include "net/NetworkHandler.h"
#include "net/Protocol.h"

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

using namespace mcs;

class NetworkTest : public QObject {
    Q_OBJECT

private:
    QTemporaryDir dir_;
    quint16 port_ = 0;

    static bool login(MessengerApp& app, quint16 port, const char* user, const char* pass) {
        app.login("127.0.0.1", port, user, pass, false);
        return QTest::qWaitFor([&] { return app.isOnline(); }, 5000);
    }

private slots:
    void initTestCase() {
        QVERIFY(dir_.isValid());
        qputenv("MCS_DATA_DIR", dir_.path().toUtf8());
    }

    void fullConversationFlow() {
        auto* server = new ChatServer(dir_.path());
        QVERIFY(server->start(0));
        port_ = server->port();

        MessengerApp a, b, wrong;

        // --- authentication ---
        QSignalSpy failSpy(&wrong, &MessengerApp::loginFailed);
        wrong.login("127.0.0.1", port_, "USER103", "nope", false);
        QTRY_COMPARE_WITH_TIMEOUT(failSpy.count(), 1, 5000);
        QCOMPARE(failSpy.at(0).at(1).toBool(), false);  // not a connection problem

        QVERIFY(login(a, port_, "USER101", "pass101"));
        QCOMPARE(a.myName(), QString("Mansoor Rehman"));
        QCOMPARE(a.contacts().size(), 5);
        QVERIFY(login(b, port_, "USER102", "pass102"));
        QTRY_VERIFY_WITH_TIMEOUT(a.contact("USER102").online, 3000);

        // --- send + receive ---
        QString err;
        QVERIFY(a.sendMessage("USER102", "Assalam o Alaikum", &err));
        QTRY_VERIFY_WITH_TIMEOUT(b.conversationWith("USER101") && b.conversationWith("USER101")->size() == 1, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(a.canUndo(), 3000);  // SEND pushed once the server confirmed it
        const quint64 id = b.conversationWith("USER101")->lastMessage()->id();
        QCOMPARE(QString::fromStdString(b.conversationWith("USER101")->lastMessage()->content()), QString("Assalam o Alaikum"));
        QVERIFY(a.conversationWith("USER102")->lastMessage()->status() >= DeliveryStatus::Delivered);
        QVERIFY(!a.sendMessage("USER102", "   ", &err));  // validation

        // --- read receipt ---
        b.setActivePeer("USER101");
        QTRY_COMPARE_WITH_TIMEOUT(int(a.store().findMessage(id)->status()), int(DeliveryStatus::Read), 3000);

        // --- ownership: client refuses, and the server refuses too ---
        QVERIFY(!b.editMessage(id, "hacked", &err));
        QVERIFY(!b.deleteMessage(id, &err));
        {
            NetworkHandler raw;
            QSignalSpy pkts(&raw, &NetworkHandler::packetReceived);
            raw.connectTo("127.0.0.1", port_);
            QVERIFY(QTest::qWaitFor([&] { return raw.isConnected(); }, 3000));
            raw.send({{"t", proto::Hello}, {"user", "USER103"}, {"pass", "pass103"}, {"v", proto::kProtocolVersion}});
            QTRY_VERIFY_WITH_TIMEOUT(pkts.count() >= 1, 3000);
            raw.send({{"t", proto::Delete}, {"id", QString::number(id)}});
            QTRY_VERIFY_WITH_TIMEOUT(
                [&] {
                    for (const auto& args : pkts)
                        if (args.at(0).toJsonObject().value("t").toString() == proto::Error) return true;
                    return false;
                }(),
                3000);
            raw.disconnectFromServer();
        }
        QVERIFY(a.store().findMessage(id));  // still there

        // --- edit, then undo the edit ---
        QVERIFY(a.editMessage(id, "Assalam o Alaikum!", &err));
        QTRY_VERIFY_WITH_TIMEOUT(b.store().findMessage(id)->content() == "Assalam o Alaikum!", 3000);
        QVERIFY(b.store().findMessage(id)->isEdited());
        QTRY_COMPARE_WITH_TIMEOUT(a.undoStackLines().size(), 2, 3000);
        QString done;
        QVERIFY(a.undo(&done, &err));
        QTRY_VERIFY_WITH_TIMEOUT(b.store().findMessage(id)->content() == "Assalam o Alaikum", 3000);
        QVERIFY(!b.store().findMessage(id)->isEdited());

        // --- delete, then undo the delete (restored with the same id) ---
        QVERIFY(a.deleteMessage(id, &err));
        QTRY_VERIFY_WITH_TIMEOUT(!b.store().findMessage(id), 3000);
        QTRY_COMPARE_WITH_TIMEOUT(a.undoStackLines().size(), 2, 3000);
        QVERIFY(a.undo(&done, &err));
        QTRY_VERIFY_WITH_TIMEOUT(b.store().findMessage(id) != nullptr, 3000);

        // --- undo the original send (retract) ---
        QCOMPARE(a.undoStackLines().size(), 1);
        QVERIFY(a.undo(&done, &err));
        QTRY_VERIFY_WITH_TIMEOUT(!b.store().findMessage(id), 3000);
        QVERIFY(!a.canUndo());

        // --- a few more messages for persistence / search / sort ---
        QVERIFY(b.sendMessage("USER101", "Walaikum Assalam", &err));
        QTRY_COMPARE_WITH_TIMEOUT(int(a.store().totalMessages()), 1, 3000);
        QTest::qWait(30);  // make sure the next message gets a later timestamp
        QVERIFY(a.sendMessage("USER103", "Hi Abdullah", &err));
        QTRY_COMPARE_WITH_TIMEOUT(int(a.store().totalMessages()), 2, 3000);
        QCOMPARE(int(a.search("assalam", SearchField::Keyword, QString()).size()), 1);
        QCOMPARE(a.sortedPeers(ConversationSort::LatestActivity).first(), QString("USER103"));

        // --- reconnect: server goes away and comes back on the same port ---
        server->stop();
        delete server;
        QTRY_VERIFY_WITH_TIMEOUT(a.state() == MessengerApp::ConnState::Reconnecting, 5000);
        QVERIFY(!a.sendMessage("USER102", "while down", &err));
        ChatServer server2(dir_.path());
        QVERIFY(server2.start(port_));
        QCOMPARE(int(server2.messageCount()), 2);  // loaded from disk
        QTRY_VERIFY_WITH_TIMEOUT(a.isOnline(), 10000);
        QTRY_VERIFY_WITH_TIMEOUT(b.isOnline(), 10000);
        QCOMPARE(int(a.store().totalMessages()), 2);

        // --- one session per account: a second login kicks the first ---
        MessengerApp a2;
        QSignalSpy kicked(&a, &MessengerApp::sessionEnded);
        QVERIFY(login(a2, port_, "USER101", "pass101"));
        QTRY_COMPARE_WITH_TIMEOUT(kicked.count(), 1, 3000);
        QVERIFY(a.state() == MessengerApp::ConnState::Offline);
        a2.logout();
        b.logout();
        server2.stop();
    }

    void offlineCache() {
        // Nothing is listening on port_ now; the cache written during the last test should open.
        MessengerApp c;
        QSignalSpy fail(&c, &MessengerApp::loginFailed);
        c.login("127.0.0.1", port_, "USER101", "pass101", false);
        QTRY_COMPARE_WITH_TIMEOUT(fail.count(), 1, 8000);
        QCOMPARE(fail.at(0).at(1).toBool(), true);  // connection problem
        QVERIFY(c.hasCacheFor("USER101"));
        QString err;
        QVERIFY(c.openOffline(&err));
        QCOMPARE(c.state(), MessengerApp::ConnState::Offline);
        QCOMPARE(int(c.store().totalMessages()), 2);
        QCOMPARE(c.contacts().size(), 5);
        QVERIFY(!c.sendMessage("USER102", "x", &err));  // read-only offline

        MessengerApp bad;
        QSignalSpy fail2(&bad, &MessengerApp::loginFailed);
        bad.login("127.0.0.1", port_, "USER101", "wrong", false);
        QTRY_COMPARE_WITH_TIMEOUT(fail2.count(), 1, 8000);
        QVERIFY(!bad.openOffline(&err));  // wrong password cannot open the cache
        c.logout();
    }
};

QTEST_GUILESS_MAIN(NetworkTest)
#include "test_network.moc"
