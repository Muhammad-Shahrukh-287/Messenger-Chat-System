#include "ChatDelegates.h"

#include "Theme.h"

#include <QApplication>
#include <QListView>
#include <QPainter>
#include <QPainterPath>
#include <QTextLayout>

#include <cmath>

namespace mcs {

namespace {
constexpr int kSide = 16;
constexpr int kVGap = 3;
constexpr int kPadH = 12;
constexpr int kPadV = 7;
constexpr int kSeparatorH = 36;

QFont bodyFont() {
    QFont f = QApplication::font();
    f.setPointSizeF(10.5);
    return f;
}
QFont smallFont() {
    QFont f = QApplication::font();
    f.setPointSizeF(8);
    return f;
}

// Lays text out with wrapping at word boundaries, or anywhere for very long
// words, so the same code both measures and paints (no overflow surprises).
QSizeF layoutText(QTextLayout& layout, qreal width) {
    QTextOption opt;
    opt.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(opt);
    layout.beginLayout();
    qreal y = 0, maxW = 0;
    while (true) {
        QTextLine line = layout.createLine();
        if (!line.isValid()) break;
        line.setLineWidth(width);
        line.setPosition(QPointF(0, y));
        y += line.height();
        maxW = qMax(maxW, line.naturalTextWidth());
    }
    layout.endLayout();
    return {std::ceil(maxW), std::ceil(y)};
}

QString footerText(const QModelIndex& idx) {
    QString f = idx.data(roles::TimeText).toString();
    if (idx.data(roles::Edited).toBool()) f = "edited  " + f;
    return f;
}

QString ticks(int status) { return status == 0 ? QStringLiteral("✓") : QStringLiteral("✓✓"); }
} // namespace

QString initialsOf(const QString& name, const QString& id) {
    QString out;
    for (const QString& part : name.split(' ', Qt::SkipEmptyParts)) {
        out += part.at(0).toUpper();
        if (out.size() == 2) break;
    }
    return out.isEmpty() ? id.right(2) : out;
}

void paintAvatar(QPainter* p, const QRect& r, const QString& id, const QString& name, int presence) {
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(Qt::NoPen);
    p->setBrush(theme::avatarColor(id));
    p->drawEllipse(r);
    QFont f = QApplication::font();
    f.setBold(true);
    f.setPixelSize(qMax(10, r.height() * 2 / 5));
    p->setFont(f);
    p->setPen(Qt::white);
    p->drawText(r, Qt::AlignCenter, initialsOf(name, id));
    if (presence >= 0) {
        const int d = qMax(10, r.width() / 4);
        QRect dot(r.right() - d + 2, r.bottom() - d + 2, d, d);
        p->setBrush(presence ? theme::Green : QColor("#5d6894"));
        p->setPen(QPen(theme::Panel, 2));
        p->drawEllipse(dot);
    }
    p->restore();
}

// ------------------------------------------------------------ MessageDelegate

MessageDelegate::MessageDelegate(QListView* view) : QStyledItemDelegate(view), view_(view) {}

int MessageDelegate::viewWidth() const {
    return view_ ? view_->viewport()->width() : 600;
}

MessageDelegate::Layout MessageDelegate::layoutFor(const QStyleOptionViewItem&, const QModelIndex& idx, int top) const {
    Layout L;
    const int vw = viewWidth();
    const int maxBubble = qMax(160, qMin(620, int(vw * 0.70)));
    const int maxText = maxBubble - 2 * kPadH;

    QTextLayout tl(idx.data(roles::Content).toString(), bodyFont());
    const QSizeF ts = layoutText(tl, maxText);

    const QFontMetrics sm(smallFont());
    const bool mine = idx.data(roles::Mine).toBool();
    const int footerW = sm.horizontalAdvance(footerText(idx)) + (mine ? sm.horizontalAdvance("  ✓✓") + 4 : 0);
    const int footerH = sm.height();

    const int innerW = qMax(int(ts.width()), footerW);
    const int bw = innerW + 2 * kPadH;
    const int bh = kPadV + int(ts.height()) + 2 + footerH + kPadV - 2;
    const int x = mine ? vw - kSide - bw : kSide;

    L.bubble = QRect(x, top + kVGap, bw, bh);
    L.text = QRect(x + kPadH, top + kVGap + kPadV, innerW, int(ts.height()));
    L.footer = QRect(x + kPadH, L.text.bottom() + 2, innerW, footerH);
    return L;
}

QSize MessageDelegate::sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& idx) const {
    if (idx.data(roles::Kind).toInt() == 1) return {viewWidth(), kSeparatorH};
    const Layout L = layoutFor(opt, idx, 0);
    return {viewWidth(), L.bubble.height() + 2 * kVGap};
}

void MessageDelegate::paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const {
    p->save();
    p->setRenderHint(QPainter::Antialiasing);

    if (idx.data(roles::Kind).toInt() == 1) {
        // Day separator pill.
        const QString label = idx.data(Qt::DisplayRole).toString();
        QFont f = smallFont();
        f.setBold(true);
        p->setFont(f);
        const QFontMetrics fm(f);
        const int w = fm.horizontalAdvance(label) + 24;
        QRect pill(opt.rect.center().x() - w / 2, opt.rect.top() + 8, w, 20);
        p->setPen(Qt::NoPen);
        p->setBrush(theme::Panel2);
        p->drawRoundedRect(pill, 10, 10);
        p->setPen(theme::Muted);
        p->drawText(pill, Qt::AlignCenter, label);
        p->restore();
        return;
    }

    const bool mine = idx.data(roles::Mine).toBool();
    const bool selected = opt.state & QStyle::State_Selected;
    const bool highlight = idx.data(roles::Highlight).toBool();
    Layout L = layoutFor(opt, idx, opt.rect.top());

    QColor fill = mine ? theme::Mine : theme::Theirs;
    if (highlight) fill = QColor("#7a5a12");
    QPainterPath path;
    path.addRoundedRect(L.bubble, 14, 14);
    p->fillPath(path, fill);
    if (selected) {
        p->setPen(QPen(theme::Amber, 2));
        p->setBrush(Qt::NoBrush);
        p->drawPath(path);
    }

    // Body text
    QTextLayout tl(idx.data(roles::Content).toString(), bodyFont());
    layoutText(tl, L.text.width() + 1);
    p->setPen(theme::Text);
    tl.draw(p, L.text.topLeft());

    // Footer: "edited 12:30  ✓✓"
    p->setFont(smallFont());
    const QColor footColor = mine ? QColor("#c9d3ff") : theme::Muted;
    const QFontMetrics sm(smallFont());
    QString foot = footerText(idx);
    if (mine) {
        const int status = idx.data(roles::Status).toInt();
        const QString tk = ticks(status);
        const int tkW = sm.horizontalAdvance(tk);
        QRect tkRect(L.footer.right() - tkW, L.footer.top(), tkW, L.footer.height());
        p->setPen(status == 2 ? theme::ReadTick : footColor);
        p->drawText(tkRect, Qt::AlignRight | Qt::AlignVCenter, tk);
        p->setPen(footColor);
        p->drawText(L.footer.adjusted(0, 0, -tkW - 6, 0), Qt::AlignRight | Qt::AlignVCenter, foot);
    } else {
        p->setPen(footColor);
        p->drawText(L.footer, Qt::AlignRight | Qt::AlignVCenter, foot);
    }
    p->restore();
}

// ------------------------------------------------------------ ConversationDelegate

void ConversationDelegate::paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const {
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    const QRect r = opt.rect.adjusted(6, 2, -6, -2);
    const bool selected = opt.state & QStyle::State_Selected;
    const bool hover = opt.state & QStyle::State_MouseOver;
    if (selected || hover) {
        p->setPen(Qt::NoPen);
        p->setBrush(selected ? QColor("#26357a") : QColor("#1a2557"));
        p->drawRoundedRect(r, 10, 10);
    }

    const QString id = idx.data(roles::PeerId).toString();
    const QString name = idx.data(roles::PeerName).toString();
    const bool online = idx.data(roles::Online).toBool();
    const bool typing = idx.data(roles::Typing).toBool();
    const int unread = idx.data(roles::Unread).toInt();

    QRect av(r.left() + 8, r.center().y() - 21, 42, 42);
    paintAvatar(p, av, id, name, online ? 1 : 0);

    const int textLeft = av.right() + 12;
    const QString time = idx.data(roles::TimeText).toString();
    QFont small = QApplication::font();
    small.setPointSizeF(8);
    const QFontMetrics smf(small);
    const int timeW = smf.horizontalAdvance(time);

    QFont nameFont = QApplication::font();
    nameFont.setBold(true);
    p->setFont(nameFont);
    p->setPen(theme::Text);
    QRect nameRect(textLeft, r.top() + 11, r.right() - textLeft - timeW - 14, 20);
    p->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                QFontMetrics(nameFont).elidedText(name, Qt::ElideRight, nameRect.width()));

    p->setFont(small);
    p->setPen(unread ? theme::Accent : theme::Muted);
    p->drawText(QRect(r.right() - timeW - 10, r.top() + 11, timeW, 20), Qt::AlignRight | Qt::AlignVCenter, time);

    QFont prevFont = QApplication::font();
    prevFont.setPointSizeF(9);
    prevFont.setItalic(typing);
    p->setFont(prevFont);
    p->setPen(typing ? theme::Green : theme::Muted);
    const int badgeW = unread ? 24 : 0;
    QRect prevRect(textLeft, r.top() + 33, r.right() - textLeft - badgeW - 14, 18);
    const QString preview = typing ? QStringLiteral("typing…") : idx.data(roles::Preview).toString();
    p->drawText(prevRect, Qt::AlignLeft | Qt::AlignVCenter,
                QFontMetrics(prevFont).elidedText(preview, Qt::ElideRight, prevRect.width()));

    if (unread) {
        const QString n = unread > 99 ? "99+" : QString::number(unread);
        QFont bf = small;
        bf.setBold(true);
        p->setFont(bf);
        const int w = qMax(20, QFontMetrics(bf).horizontalAdvance(n) + 10);
        QRect badge(r.right() - w - 10, r.top() + 33, w, 18);
        p->setPen(Qt::NoPen);
        p->setBrush(theme::AccentDark);
        p->drawRoundedRect(badge, 9, 9);
        p->setPen(Qt::white);
        p->drawText(badge, Qt::AlignCenter, n);
    }
    p->restore();
}

} // namespace mcs
