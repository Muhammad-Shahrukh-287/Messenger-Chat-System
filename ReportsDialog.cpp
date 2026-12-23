#include "ReportsDialog.h"

#include "Theme.h"
#include "app/MessengerApp.h"

#include <QDialogButtonBox>
#include <QFrame>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPainter>
#include <QTableWidget>
#include <QVBoxLayout>

namespace mcs {

namespace {

// Bar chart of messages per hour of day.
class HourChart : public QWidget {
public:
    explicit HourChart(const std::size_t* hist, QWidget* parent = nullptr) : QWidget(parent) {
        for (int i = 0; i < 24; ++i) h_[i] = hist[i];
        setMinimumHeight(170);
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        std::size_t mx = 1;
        int peak = 0;
        for (int i = 0; i < 24; ++i)
            if (h_[i] > mx) { mx = h_[i]; peak = i; }
        const QRect area = rect().adjusted(8, 8, -8, -24);
        const qreal slot = area.width() / 24.0;
        QFont f = font();
        f.setPointSizeF(7.5);
        p.setFont(f);
        for (int i = 0; i < 24; ++i) {
            const qreal bh = h_[i] ? qMax<qreal>(3, area.height() * qreal(h_[i]) / qreal(mx)) : 0;
            QRectF bar(area.left() + i * slot + slot * 0.18, area.bottom() - bh, slot * 0.64, bh);
            p.setPen(Qt::NoPen);
            p.setBrush(h_[i] && i == peak ? theme::Amber : theme::Accent);
            p.drawRoundedRect(bar, 3, 3);
            if (i % 3 == 0) {
                p.setPen(theme::Muted);
                p.drawText(QRectF(area.left() + i * slot - 6, area.bottom() + 4, slot + 12, 16), Qt::AlignCenter,
                           QString("%1").arg(i, 2, 10, QChar('0')));
            }
        }
        p.setPen(QPen(theme::Line, 1));
        p.drawLine(area.bottomLeft(), area.bottomRight());
    }

private:
    std::size_t h_[24] = {};
};

QFrame* card(const QString& value, const QString& label) {
    auto* f = new QFrame;
    f->setObjectName("card");
    auto* v = new QVBoxLayout(f);
    v->setContentsMargins(16, 12, 16, 12);
    auto* val = new QLabel(value);
    val->setObjectName("cardValue");
    auto* lab = new QLabel(label);
    lab->setObjectName("cardLabel");
    v->addWidget(val);
    v->addWidget(lab);
    return f;
}

QLabel* heading(const QString& t) {
    auto* l = new QLabel(t.toUpper());
    l->setObjectName("sectionTitle");
    return l;
}

QString when(std::int64_t ms) {
    return ms ? QString::fromStdString(formatTime(ms, "%d %b %Y  %H:%M")) : QString("-");
}

} // namespace

ReportsDialog::ReportsDialog(MessengerApp* app, QWidget* parent) : QDialog(parent) {
    setWindowTitle("Reports - " + app->nameOf(app->me()));
    resize(900, 780);
    const UserReport r = app->report();

    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(20, 18, 20, 14);
    v->setSpacing(10);

    auto* title = new QLabel("Activity report");
    title->setObjectName("title");
    v->addWidget(title);
    auto* sub = new QLabel(QString("%1 (%2)  ·  generated %3")
                               .arg(app->nameOf(app->me()), app->me(),
                                    QString::fromStdString(formatTime(nowMs(), "%d %b %Y %H:%M"))));
    sub->setProperty("muted", true);
    v->addWidget(sub);

    auto* cards = new QGridLayout;
    cards->setSpacing(10);
    cards->addWidget(card(QString::number(r.totalMessages), "Total messages"), 0, 0);
    cards->addWidget(card(QString::number(r.sent), "Sent by you"), 0, 1);
    cards->addWidget(card(QString::number(r.received), "Received"), 0, 2);
    cards->addWidget(card(QString::number(r.activeConversations), "Active conversations"), 1, 0);
    cards->addWidget(card(QString::number(r.edited), "Edited messages"), 1, 1);
    cards->addWidget(card(QString::number(r.avgLength, 'f', 1), "Avg. length (chars)"), 1, 2);
    v->addLayout(cards);

    v->addWidget(heading("Conversations  (merge-sorted by latest activity)"));
    auto* table = new QTableWidget(int(r.conversations.size()), 6);
    table->setHorizontalHeaderLabels({"Contact", "Messages", "Sent", "Received", "First message", "Latest message"});
    table->verticalHeader()->hide();
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int c = 1; c < 6; ++c) table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::ResizeToContents);
    for (std::size_t i = 0; i < r.conversations.size(); ++i) {
        const ConversationReport& cr = r.conversations[i];
        const QString peer = QString::fromStdString(cr.peer);
        const QStringList cells = {app->nameOf(peer) + "  (" + peer + ")", QString::number(cr.total),
                                   QString::number(cr.sent), QString::number(cr.received), when(cr.first), when(cr.last)};
        for (int c = 0; c < cells.size(); ++c) {
            auto* it = new QTableWidgetItem(cells[c]);
            if (c > 0 && c < 4) it->setTextAlignment(Qt::AlignCenter);
            table->setItem(int(i), c, it);
        }
    }
    table->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    table->setMinimumHeight(qMin(330, table->horizontalHeader()->sizeHint().height() +
                                          table->rowCount() * table->verticalHeader()->defaultSectionSize() + 8));
    v->addWidget(table, 1);
    auto* sortNote = new QLabel(QString("Merge sort needed %1 comparisons for %2 conversations.")
                                    .arg(r.sortStats.comparisons).arg(r.conversations.size()));
    sortNote->setProperty("muted", true);
    v->addWidget(sortNote);

    auto* bottom = new QHBoxLayout;
    auto* left = new QVBoxLayout;
    left->addWidget(heading("Messages by hour of day"));
    left->addWidget(new HourChart(r.hourHistogram));
    bottom->addLayout(left, 3);

    auto* right = new QVBoxLayout;
    right->addWidget(heading("Most used words"));
    QString words;
    for (std::size_t i = 0; i < r.topWords.size(); ++i)
        words += QString("%1.  %2  <span style='color:#8f9bc7'>×%3</span><br>")
                     .arg(i + 1).arg(QString::fromStdString(r.topWords[i].word).toHtmlEscaped()).arg(r.topWords[i].count);
    auto* wl = new QLabel(words.isEmpty() ? QString("<span style='color:#8f9bc7'>No messages yet.</span>") : words);
    wl->setTextFormat(Qt::RichText);
    wl->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    right->addWidget(wl, 1);
    bottom->addLayout(right, 2);
    v->addLayout(bottom);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    v->addWidget(buttons);
}

} // namespace mcs
