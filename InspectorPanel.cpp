#include "InspectorPanel.h"

#include "app/MessengerApp.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

namespace mcs {

namespace {
QLabel* section(const QString& text) {
    auto* l = new QLabel(text.toUpper());
    l->setObjectName("sectionTitle");
    return l;
}
QString clip(const std::string& s, int n) {
    QString q = QString::fromStdString(s);
    q.replace('\n', ' ');
    return q.size() > n ? q.left(n - 1) + QStringLiteral("…") : q;
}
} // namespace

InspectorPanel::InspectorPanel(MessengerApp* app, QWidget* parent) : QWidget(parent), app_(app) {
    setMinimumWidth(320);
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(12, 10, 12, 10);
    v->setSpacing(6);

    // ---- linked list ----
    listTitle_ = section("Doubly linked list");
    v->addWidget(listTitle_);
    listStats_ = new QLabel;
    listStats_->setProperty("muted", true);
    v->addWidget(listStats_);
    chain_ = new QLabel;
    chain_->setWordWrap(true);
    chain_->setTextFormat(Qt::RichText);
    chain_->setStyleSheet("font-family: Consolas, monospace; font-size: 9pt; background:#0b1437; border:1px solid #26346e; border-radius:8px; padding:8px;");
    v->addWidget(chain_);

    auto* walk = new QHBoxLayout;
    headBtn_ = new QPushButton("⇤ Head");
    prevBtn_ = new QPushButton("◀ prev");
    nextBtn_ = new QPushButton("next ▶");
    tailBtn_ = new QPushButton("Tail ⇥");
    for (QPushButton* b : {headBtn_, prevBtn_, nextBtn_, tailBtn_}) walk->addWidget(b);
    v->addLayout(walk);
    headBtn_->setToolTip("Jump to the first node (head pointer)");
    prevBtn_->setToolTip("Follow the node's prev pointer");
    nextBtn_->setToolTip("Follow the node's next pointer");
    tailBtn_->setToolTip("Jump to the last node (tail pointer)");

    nodeView_ = new QLabel;
    nodeView_->setWordWrap(true);
    nodeView_->setTextFormat(Qt::RichText);
    nodeView_->setStyleSheet("background:#16225a; border-radius:8px; padding:8px;");
    v->addWidget(nodeView_);

    connect(headBtn_, &QPushButton::clicked, this, [this] {
        if (Conversation* c = app_->conversationWith(peer_); c && c->messages().head()) {
            cursor_ = c->messages().head()->data->id();
            refresh();
            emit walkedTo(cursor_);
        }
    });
    connect(tailBtn_, &QPushButton::clicked, this, [this] {
        if (Conversation* c = app_->conversationWith(peer_); c && c->messages().tail()) {
            cursor_ = c->messages().tail()->data->id();
            refresh();
            emit walkedTo(cursor_);
        }
    });
    connect(prevBtn_, &QPushButton::clicked, this, [this] { step(false); });
    connect(nextBtn_, &QPushButton::clicked, this, [this] { step(true); });

    // ---- stack ----
    v->addSpacing(8);
    stackTitle_ = section("Undo stack (top first)");
    v->addWidget(stackTitle_);
    stack_ = new QListWidget;
    stack_->setObjectName("plainList");
    stack_->setMaximumHeight(130);
    stack_->setStyleSheet("font-family: Consolas, monospace; font-size: 9pt;");
    v->addWidget(stack_);

    // ---- log ----
    v->addSpacing(8);
    v->addWidget(section("Operation log"));
    log_ = new QListWidget;
    log_->setObjectName("plainList");
    log_->setWordWrap(true);
    log_->setStyleSheet("font-family: Consolas, monospace; font-size: 8.5pt;");
    v->addWidget(log_, 1);

    connect(app_, &MessengerApp::undoStackChanged, this, &InspectorPanel::refreshStack);
    connect(app_, &MessengerApp::operationLogged, this, &InspectorPanel::appendLog);
    for (const QString& l : app_->operationLog()) log_->addItem(l);
    refresh();
}

void InspectorPanel::setPeer(const QString& peer) {
    if (peer != peer_) cursor_ = 0;
    peer_ = peer;
    refresh();
}

void InspectorPanel::setCursor(quint64 messageId) {
    cursor_ = messageId;
    refresh();
}

void InspectorPanel::step(bool forward) {
    Conversation* c = app_->conversationWith(peer_);
    if (!c) return;
    Node<MessagePtr>* n = cursor_ ? c->findNode(cursor_) : nullptr;
    if (!n) n = forward ? c->messages().head() : c->messages().tail();
    else n = forward ? n->next : n->prev;
    if (!n) return;
    cursor_ = n->data->id();
    refresh();
    emit walkedTo(cursor_);
}

void InspectorPanel::refresh() {
    refreshStack();
    Conversation* c = peer_.isEmpty() ? nullptr : app_->conversationWith(peer_);
    if (!c) {
        listTitle_->setText("DOUBLY LINKED LIST");
        listStats_->setText("Open a conversation to inspect its history.");
        chain_->setText("head → NULL");
        nodeView_->setText("");
        for (QPushButton* b : {headBtn_, prevBtn_, nextBtn_, tailBtn_}) b->setEnabled(false);
        return;
    }
    const auto& list = c->messages();
    listTitle_->setText("DOUBLY LINKED LIST · CHAT WITH " + peer_);
    listStats_->setText(QString("size = %1    head = %2    tail = %3")
                            .arg(list.size())
                            .arg(list.head() ? "#" + QString::number(list.head()->data->id()) : "NULL")
                            .arg(list.tail() ? "#" + QString::number(list.tail()->data->id()) : "NULL"));

    if (cursor_ && !c->findNode(cursor_)) cursor_ = 0;

    // Chain view: first 3 and last 3 nodes, the cursor node highlighted.
    QStringList parts;
    auto cell = [&](Node<MessagePtr>* n) {
        const bool cur = n->data->id() == cursor_;
        return QString("<span style='%1'>[#%2]</span>")
            .arg(cur ? "color:#0b1437; background:#ffc94d; font-weight:bold;" : "color:#a8b8ff;")
            .arg(n->data->id());
    };
    const std::size_t n = list.size();
    std::size_t i = 0;
    for (Node<MessagePtr>* node = list.head(); node; node = node->next, ++i) {
        const bool edge = i < 3 || i + 3 >= n;
        const bool isCursor = node->data->id() == cursor_;
        if (edge || isCursor) parts << cell(node);
        else if (parts.isEmpty() || parts.last() != "…") parts << QStringLiteral("…");
    }
    chain_->setText(n == 0 ? "head → NULL ← tail"
                           : "NULL ← " + parts.join(" ⇄ ") + " → NULL");

    Node<MessagePtr>* curNode = cursor_ ? c->findNode(cursor_) : nullptr;
    headBtn_->setEnabled(n > 0);
    tailBtn_->setEnabled(n > 0);
    prevBtn_->setEnabled(n > 0 && (!curNode || curNode->prev));
    nextBtn_->setEnabled(n > 0 && (!curNode || curNode->next));
    if (curNode) {
        const Message& m = *curNode->data;
        nodeView_->setText(QString("<b>Node #%1</b> &nbsp; <span style='color:#8f9bc7'>%2 → %3, %4</span><br>"
                                   "\"%5\"<br><span style='color:#8f9bc7'>prev = %6 &nbsp;&nbsp; next = %7</span>")
                               .arg(m.id())
                               .arg(QString::fromStdString(m.sender()), QString::fromStdString(m.recipient()),
                                    QString::fromStdString(formatTime(m.timestamp(), "%d %b %H:%M")),
                                    clip(m.content(), 90).toHtmlEscaped())
                               .arg(curNode->prev ? "#" + QString::number(curNode->prev->data->id()) : "NULL")
                               .arg(curNode->next ? "#" + QString::number(curNode->next->data->id()) : "NULL"));
    } else {
        nodeView_->setText("<span style='color:#8f9bc7'>Use the buttons to walk the list, or click a message.</span>");
    }
}

void InspectorPanel::refreshStack() {
    stack_->clear();
    const QStringList lines = app_->undoStackLines();
    stackTitle_->setText(QString("UNDO STACK (TOP FIRST) · %1/%2").arg(lines.size()).arg(app_->undoCapacity()));
    if (lines.isEmpty()) {
        stack_->addItem("(empty)");
        return;
    }
    for (int i = 0; i < lines.size(); ++i) stack_->addItem((i == 0 ? "top ▸ " : "      ") + lines[i]);
}

void InspectorPanel::appendLog(const QString& line) {
    log_->insertItem(0, line);
    while (log_->count() > 200) delete log_->takeItem(log_->count() - 1);
}

} // namespace mcs
