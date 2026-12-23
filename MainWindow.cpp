#include "MainWindow.h"

#include "ChatDelegates.h"
#include "InspectorPanel.h"
#include "ReportsDialog.h"
#include "Theme.h"

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDockWidget>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollBar>
#include <QSplitter>
#include <QStandardItemModel>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>
#include <QVBoxLayout>

namespace mcs {

// Small round avatar with initials.
class AvatarWidget : public QWidget {
public:
    explicit AvatarWidget(int size, QWidget* parent = nullptr) : QWidget(parent) { setFixedSize(size, size); }
    void set(const QString& id, const QString& name, int presence) {
        id_ = id; name_ = name; presence_ = presence;
        update();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        if (id_.isEmpty()) return;
        QPainter p(this);
        paintAvatar(&p, rect().adjusted(1, 1, -1, -1), id_, name_, presence_);
    }

private:
    QString id_, name_;
    int presence_ = -1;
};

namespace {
QString shortTime(std::int64_t ms) {
    if (!ms) return {};
    const QDateTime t = QDateTime::fromMSecsSinceEpoch(ms);
    const QDate today = QDate::currentDate();
    if (t.date() == today) return t.toString("HH:mm");
    if (t.date() == today.addDays(-1)) return "Yesterday";
    if (t.date().year() == today.year()) return t.toString("d MMM");
    return t.toString("d MMM yyyy");
}

QString dayLabel(std::int64_t ms) {
    const QDate d = QDateTime::fromMSecsSinceEpoch(ms).date();
    const QDate today = QDate::currentDate();
    if (d == today) return "Today";
    if (d == today.addDays(-1)) return "Yesterday";
    return d.toString("dddd, d MMMM yyyy");
}

QString q(const std::string& s) { return QString::fromStdString(s); }
} // namespace

MainWindow::MainWindow(MessengerApp* app, QWidget* parent) : QMainWindow(parent), app_(app) {
    setWindowTitle(QString("Messenger Chat System - %1 (%2)").arg(app_->myName(), app_->me()));
    resize(1320, 800);
    buildUi();
    buildMenus();

    connect(app_, &MessengerApp::conversationsChanged, this, &MainWindow::refreshConversations);
    connect(app_, &MessengerApp::contactsChanged, this, [this] {
        refreshConversations();
        refreshHeader();
    });
    connect(app_, &MessengerApp::messagesChanged, this, [this](const QString& peer, quint64 focus) {
        if (peer == activePeer_) refreshChat(focus);
        inspector_->refresh();
    });
    connect(app_, &MessengerApp::undoStackChanged, this, &MainWindow::refreshActions);
    connect(app_, &MessengerApp::stateChanged, this, &MainWindow::onStateChanged);
    connect(app_, &MessengerApp::notice, this, [this](const QString& t, bool err) { showToast(t, err); });
    connect(app_, &MessengerApp::incomingMessage, this, [this](const QString& peer, const QString& preview) {
        if (!isActiveWindow()) QApplication::alert(this);
        if (peer != activePeer_) showToast(app_->nameOf(peer) + ": " + preview);
    });
    connect(app_, &MessengerApp::sessionEnded, this, [this](const QString& why) {
        QMessageBox::information(this, "Session ended", why + "\n\nThis window is now read-only. Log out and back in to continue here.");
    });

    refreshProfile();
    refreshConversations();
    onStateChanged(app_->state(), app_->connectionLabel());

    // Open the most recent conversation (first in the sorted list).
    if (convModel_->rowCount() > 0) openConversation(convModel_->item(0)->data(roles::PeerId).toString());
    refreshActions();
}

// ------------------------------------------------------------------ UI

void MainWindow::buildUi() {
    auto* central = new QWidget;
    central->setObjectName("centralRoot");
    setCentralWidget(central);
    auto* rootLay = new QHBoxLayout(central);
    rootLay->setContentsMargins(0, 0, 0, 0);
    rootLay->setSpacing(0);
    auto* split = new QSplitter(Qt::Horizontal);
    split->setChildrenCollapsible(false);
    rootLay->addWidget(split);

    // ================= sidebar =================
    auto* sidebar = new QWidget;
    sidebar->setObjectName("sidebar");
    sidebar->setMinimumWidth(300);
    sidebar->setMaximumWidth(420);
    auto* sv = new QVBoxLayout(sidebar);
    sv->setContentsMargins(0, 0, 0, 0);
    sv->setSpacing(0);

    auto* profile = new QWidget;
    profile->setObjectName("profileHeader");
    auto* ph = new QHBoxLayout(profile);
    ph->setContentsMargins(14, 12, 14, 12);
    myAvatar_ = new AvatarWidget(44);
    ph->addWidget(myAvatar_);
    auto* pv = new QVBoxLayout;
    pv->setSpacing(1);
    myName_ = new QLabel;
    myName_->setObjectName("myName");
    myStatus_ = new QLabel;
    myStatus_->setProperty("muted", true);
    pv->addWidget(myName_);
    pv->addWidget(myStatus_);
    ph->addLayout(pv, 1);
    sv->addWidget(profile);

    auto* tools = new QWidget;
    auto* tv = new QVBoxLayout(tools);
    tv->setContentsMargins(12, 12, 12, 6);
    tv->setSpacing(6);
    searchEdit_ = new QLineEdit;
    searchEdit_->setPlaceholderText("\U0001F50D  Search messages  (Ctrl+F)");
    searchEdit_->setClearButtonEnabled(true);
    tv->addWidget(searchEdit_);
    auto* sr = new QHBoxLayout;
    searchField_ = new QComboBox;
    searchField_->addItems({"By keyword", "By sender"});
    searchScope_ = new QComboBox;
    searchScope_->addItems({"All chats", "This chat"});
    sr->addWidget(searchField_);
    sr->addWidget(searchScope_);
    tv->addLayout(sr);
    searchSummary_ = new QLabel;
    searchSummary_->setProperty("muted", true);
    searchSummary_->hide();
    tv->addWidget(searchSummary_);
    searchResults_ = new QListWidget;
    searchResults_->setObjectName("plainList");
    searchResults_->setWordWrap(true);
    searchResults_->setMaximumHeight(220);
    searchResults_->hide();
    tv->addWidget(searchResults_);

    auto* sortRow = new QHBoxLayout;
    auto* chatsLbl = new QLabel("CHATS");
    chatsLbl->setObjectName("sectionTitle");
    sortRow->addWidget(chatsLbl);
    sortRow->addStretch();
    auto* sortLbl = new QLabel("Sort:");
    sortLbl->setProperty("muted", true);
    sortRow->addWidget(sortLbl);
    sortCombo_ = new QComboBox;
    sortCombo_->addItems({"Latest activity", "Name", "Message count"});
    sortCombo_->setToolTip("Conversations are ordered with merge sort");
    sortRow->addWidget(sortCombo_);
    tv->addSpacing(4);
    tv->addLayout(sortRow);
    sv->addWidget(tools);

    convList_ = new QListView;
    convModel_ = new QStandardItemModel(this);
    convList_->setModel(convModel_);
    convList_->setItemDelegate(new ConversationDelegate(convList_));
    convList_->setMouseTracking(true);
    convList_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    convList_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    sv->addWidget(convList_, 1);
    split->addWidget(sidebar);

    // ================= chat pane =================
    chatPane_ = new QWidget;
    auto* cv = new QVBoxLayout(chatPane_);
    cv->setContentsMargins(0, 0, 0, 0);
    cv->setSpacing(0);

    auto* header = new QWidget;
    header->setObjectName("chatHeader");
    auto* hh = new QHBoxLayout(header);
    hh->setContentsMargins(16, 10, 16, 10);
    peerAvatar_ = new AvatarWidget(40);
    hh->addWidget(peerAvatar_);
    auto* hv = new QVBoxLayout;
    hv->setSpacing(1);
    peerName_ = new QLabel("Select a conversation");
    peerName_->setObjectName("peerName");
    peerStatus_ = new QLabel;
    peerStatus_->setProperty("muted", true);
    hv->addWidget(peerName_);
    hv->addWidget(peerStatus_);
    hh->addLayout(hv, 1);
    reportsBtn_ = new QPushButton("\U0001F4CA  Reports");
    exportBtn_ = new QPushButton("\U0001F4BE  Save chat");
    auto* inspectBtn = new QPushButton("\U0001F9EC  DSA Inspector");
    hh->addWidget(exportBtn_);
    hh->addWidget(reportsBtn_);
    hh->addWidget(inspectBtn);
    cv->addWidget(header);

    banner_ = new QLabel;
    banner_->setObjectName("banner");
    banner_->hide();
    cv->addWidget(banner_);

    chatView_ = new QListView;
    chatModel_ = new QStandardItemModel(this);
    chatView_->setModel(chatModel_);
    chatView_->setItemDelegate(new MessageDelegate(chatView_));
    chatView_->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
    chatView_->verticalScrollBar()->setSingleStep(18);
    chatView_->setResizeMode(QListView::Adjust);
    chatView_->setUniformItemSizes(false);
    chatView_->setSelectionMode(QAbstractItemView::SingleSelection);
    chatView_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    chatView_->setContextMenuPolicy(Qt::CustomContextMenu);
    chatView_->setSpacing(0);
    chatView_->installEventFilter(this);
    cv->addWidget(chatView_, 1);

    emptyHint_ = new QLabel(chatView_);
    emptyHint_->setAlignment(Qt::AlignCenter);
    emptyHint_->setProperty("muted", true);
    emptyHint_->hide();

    auto* composer = new QWidget;
    composer->setObjectName("composer");
    auto* comp = new QVBoxLayout(composer);
    comp->setContentsMargins(14, 10, 14, 10);
    comp->setSpacing(8);
    editBar_ = new QLabel("✏  Editing message  ·  Enter to save  ·  Esc to cancel");
    editBar_->setObjectName("editBar");
    editBar_->hide();
    comp->addWidget(editBar_);
    auto* inRow = new QHBoxLayout;
    composer_ = new QLineEdit;
    composer_->setPlaceholderText("Type a message...   (↑ edits your last message)");
    composer_->setMaxLength(int(Message::kMaxLength));
    composer_->setMinimumHeight(40);
    composer_->installEventFilter(this);
    sendBtn_ = new QPushButton("Send  ➤");
    sendBtn_->setObjectName("primary");
    sendBtn_->setMinimumHeight(40);
    sendBtn_->setMinimumWidth(100);
    inRow->addWidget(composer_, 1);
    inRow->addWidget(sendBtn_);
    comp->addLayout(inRow);
    auto* actRow = new QHBoxLayout;
    editBtn_ = new QPushButton("✏  Edit");
    deleteBtn_ = new QPushButton("\U0001F5D1  Delete");
    undoBtn_ = new QPushButton("↶  Undo");
    for (QPushButton* b : {editBtn_, deleteBtn_, undoBtn_}) actRow->addWidget(b);
    actRow->addStretch();
    auto* hint = new QLabel("Select one of your messages to edit or delete it");
    hint->setProperty("muted", true);
    actRow->addWidget(hint);
    comp->addLayout(actRow);
    cv->addWidget(composer);
    split->addWidget(chatPane_);
    split->setStretchFactor(1, 1);
    split->setSizes({320, 900});

    toast_ = new QLabel(chatPane_);
    toast_->setObjectName("toast");
    toast_->hide();
    toastTimer_ = new QTimer(this);
    toastTimer_->setSingleShot(true);
    connect(toastTimer_, &QTimer::timeout, toast_, &QLabel::hide);

    // ================= inspector dock =================
    inspector_ = new InspectorPanel(app_);
    inspectorDock_ = new QDockWidget("DSA Inspector", this);
    inspectorDock_->setObjectName("inspectorDock");
    inspectorDock_->setWidget(inspector_);
    inspectorDock_->setFeatures(QDockWidget::DockWidgetClosable | QDockWidget::DockWidgetMovable |
                                QDockWidget::DockWidgetFloatable);
    addDockWidget(Qt::RightDockWidgetArea, inspectorDock_);
    resizeDocks({inspectorDock_}, {360}, Qt::Horizontal);

    // ================= status bar =================
    connDot_ = new QLabel("●");
    connText_ = new QLabel;
    hostInfo_ = new QLabel;
    hostInfo_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statusBar()->addWidget(connDot_);
    statusBar()->addWidget(connText_, 1);
    statusBar()->addPermanentWidget(hostInfo_);

    // ================= wiring =================
    connect(convList_->selectionModel(), &QItemSelectionModel::currentChanged, this,
            [this](const QModelIndex& cur) {
                if (syncingSelection_ || !cur.isValid()) return;
                // Deferred: opening rebuilds this list, which must not happen inside its own selection signal.
                const QString peer = cur.data(roles::PeerId).toString();
                QTimer::singleShot(0, this, [this, peer] { openConversation(peer); });
            });
    connect(sortCombo_, &QComboBox::currentIndexChanged, this, &MainWindow::refreshConversations);
    connect(chatView_->selectionModel(), &QItemSelectionModel::selectionChanged, this, [this] {
        refreshActions();
        if (quint64 id = selectedMessageId()) inspector_->setCursor(id);
    });
    connect(chatView_, &QListView::customContextMenuRequested, this, &MainWindow::showContextMenu);
    connect(chatView_, &QListView::doubleClicked, this, [this] { if (selectedIsMine()) startEdit(); });
    connect(sendBtn_, &QPushButton::clicked, this, &MainWindow::onSend);
    connect(composer_, &QLineEdit::returnPressed, this, &MainWindow::onSend);
    connect(composer_, &QLineEdit::textEdited, this, [this] {
        if (!editingId_) app_->notifyTyping(activePeer_);
    });
    connect(editBtn_, &QPushButton::clicked, this, &MainWindow::startEdit);
    connect(deleteBtn_, &QPushButton::clicked, this, &MainWindow::onDelete);
    connect(undoBtn_, &QPushButton::clicked, this, &MainWindow::onUndo);
    connect(exportBtn_, &QPushButton::clicked, this, &MainWindow::onExport);
    connect(reportsBtn_, &QPushButton::clicked, this, &MainWindow::showReports);
    connect(inspectBtn, &QPushButton::clicked, this, [this] { inspectorDock_->setVisible(!inspectorDock_->isVisible()); });
    connect(inspector_, &InspectorPanel::walkedTo, this, &MainWindow::jumpToMessage);

    searchTimer_ = new QTimer(this);
    searchTimer_->setSingleShot(true);
    searchTimer_->setInterval(250);
    connect(searchTimer_, &QTimer::timeout, this, &MainWindow::runSearch);
    connect(searchEdit_, &QLineEdit::textChanged, searchTimer_, qOverload<>(&QTimer::start));
    connect(searchField_, &QComboBox::currentIndexChanged, this, &MainWindow::runSearch);
    connect(searchScope_, &QComboBox::currentIndexChanged, this, &MainWindow::runSearch);
    connect(searchResults_, &QListWidget::itemClicked, this, [this](QListWidgetItem* it) {
        openConversation(it->data(roles::PeerId).toString());
        jumpToMessage(it->data(roles::MsgId).toULongLong());
    });
}

void MainWindow::buildMenus() {
    QMenu* file = menuBar()->addMenu("&File");
    file->addAction("Save chat as text...", QKeySequence::Save, this, &MainWindow::onExport);
    file->addSeparator();
    file->addAction("Log out", this, [this] { emit logoutRequested(); });
    file->addAction("Exit", QKeySequence::Quit, this, [this] { emit quitRequested(); });

    QMenu* edit = menuBar()->addMenu("&Edit");
    undoAct_ = edit->addAction("Undo", QKeySequence::Undo, this, &MainWindow::onUndo);
    editAct_ = edit->addAction("Edit message", QKeySequence(Qt::Key_F2), this, &MainWindow::startEdit);
    deleteAct_ = edit->addAction("Delete message", QKeySequence::Delete, this, &MainWindow::onDelete);
    deleteAct_->setShortcutContext(Qt::WidgetWithChildrenShortcut);
    chatView_->addAction(deleteAct_);
    edit->addSeparator();
    edit->addAction("Find...", QKeySequence::Find, this, [this] { searchEdit_->setFocus(); searchEdit_->selectAll(); });

    QMenu* view = menuBar()->addMenu("&View");
    view->addAction("Reports...", QKeySequence(Qt::CTRL | Qt::Key_R), this, &MainWindow::showReports);
    QAction* insp = inspectorDock_->toggleViewAction();
    insp->setText("DSA Inspector");
    insp->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_I));
    view->addAction(insp);

    QMenu* help = menuBar()->addMenu("&Help");
    help->addAction("Connection info", this, [this] {
        QString t = "<b>Status:</b> " + app_->connectionLabel().toHtmlEscaped();
        if (app_->isHosting())
            t += "<br><br>This PC is the server. On the other computer choose <b>Join a host</b> and enter:<br><b>" +
                 app_->hostAddresses().join("</b> or <b>") + "</b>, port <b>" + QString::number(app_->port()) + "</b>" +
                 "<br><br>If it cannot connect, allow the app through Windows Defender Firewall (Private networks).";
        t += "<br><br>Data folder:<br><code>" + MessengerApp::dataDir().toHtmlEscaped() + "</code>";
        QMessageBox::information(this, "Connection info", t);
    });
    help->addAction("About", this, [this] {
        QMessageBox::about(this, "About",
                           "<h3>Messenger Chat System</h3>"
                           "DSA (Lab) project, BS-AI (3B), SZABIST Islamabad.<br><br>"
                           "C++17, Qt Widgets and Qt Network (TCP).<br>"
                           "Hand-written doubly linked list, stack and dynamic array; "
                           "linear search and merge sort.");
    });
}

// ------------------------------------------------------------------ refresh

void MainWindow::refreshProfile() {
    myAvatar_->set(app_->me(), app_->myName(), app_->isOnline() ? 1 : 0);
    myName_->setText(app_->myName());
    myStatus_->setText(app_->me() + (app_->isHosting() ? "  ·  hosting" : ""));
}

void MainWindow::refreshConversations() {
    const QStringList peers = app_->sortedPeers(static_cast<ConversationSort>(sortCombo_->currentIndex()));
    syncingSelection_ = true;
    convModel_->clear();
    const std::string me = app_->me().toStdString();
    int selectRow = -1;
    for (const QString& peer : peers) {
        const MessengerApp::Contact c = app_->contact(peer);
        Conversation* conv = app_->conversationWith(peer);
        auto* it = new QStandardItem;
        it->setData(peer, roles::PeerId);
        it->setData(c.name, roles::PeerName);
        it->setData(c.online, roles::Online);
        it->setData(c.typing, roles::Typing);
        QString preview = "No messages yet";
        qint64 last = 0;
        if (conv && conv->lastMessage()) {
            const Message* m = conv->lastMessage();
            preview = (m->isOwnedBy(me) ? "You: " : "") + q(m->content()).replace('\n', ' ');
            last = m->timestamp();
        }
        it->setData(preview, roles::Preview);
        it->setData(shortTime(last), roles::TimeText);
        it->setData(conv ? conv->unread : 0, roles::Unread);
        it->setToolTip(c.name + " (" + peer + ")");
        convModel_->appendRow(it);
        if (peer == activePeer_) selectRow = convModel_->rowCount() - 1;
    }
    if (selectRow >= 0) convList_->setCurrentIndex(convModel_->index(selectRow, 0));
    syncingSelection_ = false;
}

void MainWindow::refreshHeader() {
    if (activePeer_.isEmpty()) {
        peerName_->setText("Select a conversation");
        peerStatus_->clear();
        peerAvatar_->set({}, {}, -1);
        return;
    }
    const MessengerApp::Contact c = app_->contact(activePeer_);
    peerAvatar_->set(c.id, c.name, c.online ? 1 : 0);
    peerName_->setText(c.name + "   <span style='color:#8f9bc7; font-size:9pt; font-weight:400'>" + c.id + "</span>");
    peerName_->setTextFormat(Qt::RichText);
    if (c.typing) peerStatus_->setText("<span style='color:#3ddc97'>typing…</span>");
    else if (!app_->isOnline()) peerStatus_->setText("status unknown (you are offline)");
    else peerStatus_->setText(c.online ? "<span style='color:#3ddc97'>● online</span>" : "offline");
}

void MainWindow::refreshChat(quint64 focusId) {
    Conversation* conv = activePeer_.isEmpty() ? nullptr : app_->conversationWith(activePeer_);
    QScrollBar* sb = chatView_->verticalScrollBar();
    const bool atBottom = sb->value() >= sb->maximum() - 8;
    const quint64 keepSelected = selectedMessageId();

    chatModel_->clear();
    rowOf_.clear();
    const std::string me = app_->me().toStdString();
    bool focusIsMine = false;
    if (conv) {
        QString lastDay;
        // Forward traversal of the doubly linked list: head -> next -> ... -> tail.
        for (Node<MessagePtr>* n = conv->messages().head(); n; n = n->next) {
            const Message& m = *n->data;
            const QString day = dayLabel(m.timestamp());
            if (day != lastDay) {
                auto* sep = new QStandardItem(day);
                sep->setData(1, roles::Kind);
                sep->setFlags(Qt::ItemIsEnabled);
                chatModel_->appendRow(sep);
                lastDay = day;
            }
            auto* it = new QStandardItem;
            it->setData(0, roles::Kind);
            it->setData(QVariant::fromValue<qulonglong>(m.id()), roles::MsgId);
            it->setData(q(m.sender()), roles::SenderId);
            it->setData(app_->nameOf(q(m.sender())), roles::SenderName);
            it->setData(q(m.content()), roles::Content);
            it->setData(QDateTime::fromMSecsSinceEpoch(m.timestamp()).toString("HH:mm"), roles::TimeText);
            it->setData(m.isOwnedBy(me), roles::Mine);
            it->setData(m.isEdited(), roles::Edited);
            it->setData(static_cast<int>(m.status()), roles::Status);
            it->setData(m.id() == highlightId_, roles::Highlight);
            it->setToolTip(QString("#%1  ·  %2 → %3  ·  %4%5")
                               .arg(m.id()).arg(q(m.sender()), q(m.recipient()),
                                                QDateTime::fromMSecsSinceEpoch(m.timestamp()).toString("d MMM yyyy HH:mm:ss"),
                                                m.isEdited() ? "  ·  edited " + QDateTime::fromMSecsSinceEpoch(m.editedAt()).toString("HH:mm") : QString()));
            chatModel_->appendRow(it);
            rowOf_.insert(m.id(), chatModel_->rowCount() - 1);
            if (m.id() == focusId) focusIsMine = m.isOwnedBy(me);
        }
    }

    const bool empty = !conv || conv->size() == 0;
    emptyHint_->setText(activePeer_.isEmpty() ? "Pick a conversation on the left"
                                              : "No messages with " + app_->nameOf(activePeer_) + " yet.\nSay hello! \U0001F44B");
    emptyHint_->setVisible(empty);
    emptyHint_->resize(chatView_->viewport()->size());

    if (keepSelected && rowOf_.contains(keepSelected))
        chatView_->setCurrentIndex(chatModel_->index(rowOf_.value(keepSelected), 0));

    if (focusId && rowOf_.contains(focusId) && (focusIsMine || atBottom)) chatView_->scrollToBottom();
    else if (!focusId && atBottom) chatView_->scrollToBottom();
    refreshActions();
}

void MainWindow::refreshActions() {
    const bool online = app_->isOnline();
    const bool mine = selectedIsMine();
    editBtn_->setEnabled(online && mine);
    deleteBtn_->setEnabled(online && mine);
    editAct_->setEnabled(online && mine);
    deleteAct_->setEnabled(online && mine);
    const bool canUndo = online && app_->canUndo();
    undoBtn_->setEnabled(canUndo);
    undoAct_->setEnabled(canUndo);
    undoBtn_->setToolTip(app_->canUndo() ? app_->undoPreview() + "  (Ctrl+Z)" : "Nothing to undo");
    undoAct_->setText(app_->canUndo() ? app_->undoPreview() : "Undo");
    const bool hasPeer = !activePeer_.isEmpty();
    composer_->setEnabled(online && hasPeer);
    sendBtn_->setEnabled(online && hasPeer);
    exportBtn_->setEnabled(hasPeer);
}

void MainWindow::onStateChanged(MessengerApp::ConnState s, const QString& text) {
    QString color = "#ffc94d";
    if (s == MessengerApp::ConnState::Online) color = "#3ddc97";
    else if (s == MessengerApp::ConnState::Offline || s == MessengerApp::ConnState::LoggedOut) color = "#ff6b6b";
    connDot_->setStyleSheet("color:" + color + "; font-size: 12pt; padding-left: 6px;");
    connText_->setText(text);
    if (app_->isHosting()) {
        const QStringList ips = app_->hostAddresses();
        hostInfo_->setText("Others join at: " + (ips.isEmpty() ? QString("this PC only") : ips.join(", ")) +
                           "  port " + QString::number(app_->port()) + "  ");
    } else {
        hostInfo_->clear();
    }
    if (s == MessengerApp::ConnState::Online) {
        banner_->hide();
    } else {
        banner_->setText("⚠  " + text);
        banner_->show();
    }
    if (s != MessengerApp::ConnState::Online && editingId_) cancelEdit();
    refreshProfile();
    refreshHeader();
    refreshActions();
}

// ------------------------------------------------------------------ actions

void MainWindow::openConversation(const QString& peer) {
    if (peer.isEmpty()) return;
    if (editingId_) cancelEdit();
    const bool changed = peer != activePeer_;
    activePeer_ = peer;
    app_->setActivePeer(peer);
    highlightId_ = 0;
    if (changed) {
        chatModel_->clear();  // so refreshChat treats us as "at bottom"
        composer_->clear();
    }
    refreshHeader();
    refreshChat(0);
    chatView_->scrollToBottom();
    inspector_->setPeer(peer);
    refreshConversations();
    composer_->setFocus();
}

void MainWindow::onSend() {
    const QString text = composer_->text();
    QString err;
    if (editingId_) {
        const quint64 id = editingId_;
        if (app_->editMessage(id, text, &err)) cancelEdit();
        else showToast(err, true);
        return;
    }
    if (Message::trim(text.toStdString()).empty()) return;
    if (app_->sendMessage(activePeer_, text, &err)) composer_->clear();
    else showToast(err, true);
}

quint64 MainWindow::selectedMessageId() const {
    const QModelIndex idx = chatView_->currentIndex();
    if (!idx.isValid() || !chatView_->selectionModel()->isSelected(idx) || idx.data(roles::Kind).toInt() != 0) return 0;
    return idx.data(roles::MsgId).toULongLong();
}

bool MainWindow::selectedIsMine() const {
    const QModelIndex idx = chatView_->currentIndex();
    return selectedMessageId() && idx.data(roles::Mine).toBool();
}

void MainWindow::startEdit() {
    if (!selectedIsMine()) {
        showToast("Select one of your own messages first.", true);
        return;
    }
    startEditOf(selectedMessageId());
}

void MainWindow::startEditOf(quint64 id) {
    Message* m = app_->store().findMessage(id);
    if (!m || !app_->isOnline()) return;
    editingId_ = id;
    editBar_->setText(QString("✏  Editing message #%1  ·  Enter to save  ·  Esc to cancel").arg(id));
    editBar_->show();
    composer_->setText(q(m->content()));
    composer_->selectAll();
    composer_->setFocus();
    sendBtn_->setText("Save  ✓");
}

void MainWindow::cancelEdit() {
    editingId_ = 0;
    editBar_->hide();
    composer_->clear();
    sendBtn_->setText("Send  ➤");
}

void MainWindow::onDelete() {
    if (!selectedIsMine()) {
        showToast("Select one of your own messages first.", true);
        return;
    }
    QString err;
    if (app_->deleteMessage(selectedMessageId(), &err)) showToast("Message deleted  ·  Ctrl+Z to undo");
    else showToast(err, true);
}

void MainWindow::onUndo() {
    QString done, err;
    if (app_->undo(&done, &err)) showToast("↶  " + done);
    else showToast(err, true);
    refreshActions();
}

void MainWindow::onExport() {
    if (activePeer_.isEmpty()) return;
    const QString suggested = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) +
                              QString("/chat_%1_%2_%3.txt").arg(app_->me(), activePeer_,
                                                                 QDate::currentDate().toString("yyyyMMdd"));
    const QString path = QFileDialog::getSaveFileName(this, "Save chat", suggested, "Text files (*.txt)");
    if (path.isEmpty()) return;
    QString err;
    if (app_->exportConversation(activePeer_, path, &err)) showToast("Saved to " + path);
    else showToast(err, true);
}

void MainWindow::showReports() {
    ReportsDialog dlg(app_, this);
    dlg.exec();
}

void MainWindow::runSearch() {
    const QString query = searchEdit_->text().trimmed();
    searchResults_->clear();
    if (query.isEmpty()) {
        searchResults_->hide();
        searchSummary_->hide();
        return;
    }
    const bool bySender = searchField_->currentIndex() == 1;
    QString effective = query;
    if (bySender && !QRegularExpression("^(?i)user\\d*$").match(query).hasMatch() && !query.at(0).isDigit()) {
        // Allow searching by a person's name: map it to their user ID.
        const QString lq = query.toLower();
        if (QString("me").startsWith(lq) || QString("you").startsWith(lq) || app_->myName().toLower().contains(lq))
            effective = app_->me();
        else
            for (const auto& c : app_->contacts())
                if (c.name.toLower().contains(lq)) { effective = c.id; break; }
    }
    const QString scopePeer = searchScope_->currentIndex() == 1 ? activePeer_ : QString();
    if (searchScope_->currentIndex() == 1 && activePeer_.isEmpty()) {
        searchSummary_->setText("Open a chat to search inside it.");
        searchSummary_->show();
        searchResults_->hide();
        return;
    }
    const DynamicArray<SearchHit> hits =
        app_->search(effective, bySender ? SearchField::Sender : SearchField::Keyword, scopePeer);

    const std::string me = app_->me().toStdString();
    for (std::size_t i = hits.size(); i-- > 0;) {  // newest first
        const Message& m = *hits[i].message;
        const QString peer = q(hits[i].conversation->other(me));
        QString snippet = q(m.content()).replace('\n', ' ');
        if (snippet.size() > 90) snippet = snippet.left(88) + "…";
        auto* it = new QListWidgetItem(QString("%1  →  %2   ·  %3\n%4")
                                           .arg(app_->nameOf(q(m.sender())), app_->nameOf(q(m.recipient())),
                                                shortTime(m.timestamp()), snippet));
        it->setData(roles::PeerId, peer);
        it->setData(roles::MsgId, QVariant::fromValue<qulonglong>(m.id()));
        searchResults_->addItem(it);
    }
    searchSummary_->setText(QString("%1 result%2%3")
                                .arg(hits.size()).arg(QString(hits.size() == 1 ? "" : "s"))
                                .arg(effective != query ? "  for " + effective : QString()));
    searchSummary_->show();
    searchResults_->setVisible(hits.size() > 0);
}

void MainWindow::jumpToMessage(quint64 id) {
    if (!rowOf_.contains(id)) {
        // Message lives in another conversation: find and open it.
        Conversation* c = nullptr;
        if (!app_->store().findMessage(id, &c) || !c) return;
        openConversation(q(c->other(app_->me().toStdString())));
        if (!rowOf_.contains(id)) return;
    }
    const quint64 prevHighlight = highlightId_;
    highlightId_ = id;
    if (prevHighlight && rowOf_.contains(prevHighlight))
        chatModel_->item(rowOf_.value(prevHighlight))->setData(false, roles::Highlight);
    const QModelIndex idx = chatModel_->index(rowOf_.value(id), 0);
    chatModel_->itemFromIndex(idx)->setData(true, roles::Highlight);
    chatView_->setCurrentIndex(idx);
    chatView_->scrollTo(idx, QAbstractItemView::PositionAtCenter);
    QTimer::singleShot(2500, this, [this, id] {
        if (highlightId_ != id) return;
        highlightId_ = 0;
        if (rowOf_.contains(id)) chatModel_->item(rowOf_.value(id))->setData(false, roles::Highlight);
    });
}

void MainWindow::showContextMenu(const QPoint& pos) {
    const QModelIndex idx = chatView_->indexAt(pos);
    if (!idx.isValid() || idx.data(roles::Kind).toInt() != 0) return;
    chatView_->setCurrentIndex(idx);
    const quint64 id = idx.data(roles::MsgId).toULongLong();
    const bool mine = idx.data(roles::Mine).toBool();
    QMenu menu(this);
    QAction* copy = menu.addAction("Copy text");
    QAction* edit = menu.addAction("Edit");
    QAction* del = menu.addAction("Delete");
    QAction* info = menu.addAction("Message info");
    edit->setEnabled(mine && app_->isOnline());
    del->setEnabled(mine && app_->isOnline());
    QAction* chosen = menu.exec(chatView_->viewport()->mapToGlobal(pos));
    if (chosen == copy) QApplication::clipboard()->setText(idx.data(roles::Content).toString());
    else if (chosen == edit) startEditOf(id);
    else if (chosen == del) onDelete();
    else if (chosen == info) {
        Message* m = app_->store().findMessage(id);
        if (!m) return;
        static const char* st[] = {"Sent ✓", "Delivered ✓✓", "Read ✓✓ (blue)"};
        QMessageBox::information(
            this, "Message info",
            QString("<b>ID:</b> %1<br><b>From:</b> %2 (%3)<br><b>To:</b> %4 (%5)<br><b>Sent:</b> %6<br>%7"
                    "<b>Status:</b> %8<br><b>Length:</b> %9 characters<br><b>Type:</b> %10")
                .arg(m->id())
                .arg(app_->nameOf(q(m->sender())), q(m->sender()), app_->nameOf(q(m->recipient())), q(m->recipient()),
                     QDateTime::fromMSecsSinceEpoch(m->timestamp()).toString("dddd d MMMM yyyy, HH:mm:ss"),
                     m->isEdited() ? "<b>Edited:</b> " + QDateTime::fromMSecsSinceEpoch(m->editedAt()).toString("d MMM HH:mm:ss") + "<br>" : QString(),
                     QString::fromUtf8(st[static_cast<int>(m->status())]))
                .arg(m->content().size())
                .arg(QString(m->kind() == MessageKind::Text ? "TextMessage" : "SystemMessage")));
    }
}

void MainWindow::showToast(const QString& text, bool error) {
    toast_->setText(text);
    toast_->setStyleSheet(error ? "border-color:#ff6b6b; color:#ffd6dd;" : "");
    toast_->adjustSize();
    toast_->setMaximumWidth(chatPane_->width() - 40);
    positionToast();
    toast_->show();
    toast_->raise();
    toastTimer_->start(error ? 4000 : 2600);
    statusBar()->showMessage(text, 4000);
}

void MainWindow::positionToast() {
    const QPoint bottom = chatView_->mapTo(chatPane_, QPoint(chatView_->width() / 2, chatView_->height()));
    toast_->move(bottom.x() - toast_->width() / 2, bottom.y() - toast_->height() - 14);
}

// ------------------------------------------------------------------ events

void MainWindow::changeEvent(QEvent* e) {
    if (e->type() == QEvent::ActivationChange) app_->setWindowActive(isActiveWindow());
    QMainWindow::changeEvent(e);
}

void MainWindow::closeEvent(QCloseEvent* e) {
    e->accept();
    emit quitRequested();
}

void MainWindow::resizeEvent(QResizeEvent* e) {
    QMainWindow::resizeEvent(e);
    emptyHint_->resize(chatView_->viewport()->size());
    if (toast_->isVisible()) positionToast();
}

bool MainWindow::eventFilter(QObject* obj, QEvent* e) {
    // With an empty composer, let Ctrl+Z reach the message Undo instead of the text box's own undo.
    if (obj == composer_ && e->type() == QEvent::ShortcutOverride &&
        static_cast<QKeyEvent*>(e)->matches(QKeySequence::Undo) && composer_->text().isEmpty()) {
        e->ignore();
        return true;
    }
    if (obj == composer_ && e->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(e);
        if (ke->key() == Qt::Key_Escape && editingId_) {
            cancelEdit();
            return true;
        }
        if (ke->key() == Qt::Key_Up && composer_->text().isEmpty() && !editingId_) {
            // Edit my most recent message: walk the list backwards from the tail.
            if (Conversation* c = app_->conversationWith(activePeer_)) {
                const std::string me = app_->me().toStdString();
                for (Node<MessagePtr>* n = c->messages().tail(); n; n = n->prev) {
                    if (n->data->isOwnedBy(me)) {
                        if (rowOf_.contains(n->data->id()))
                            chatView_->setCurrentIndex(chatModel_->index(rowOf_.value(n->data->id()), 0));
                        startEditOf(n->data->id());
                        break;
                    }
                }
            }
            return true;
        }
    }
    if (obj == chatView_ && e->type() == QEvent::Resize) {
        emptyHint_->resize(chatView_->viewport()->size());
    }
    return QMainWindow::eventFilter(obj, e);
}

} // namespace mcs
