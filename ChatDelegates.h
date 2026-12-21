// ChatDelegates.h
// Custom painting for chat bubbles and the conversation list.
#pragma once

#include <QStyledItemDelegate>

class QListView;

namespace mcs {

namespace roles {
enum : int {
    Kind = Qt::UserRole + 1,  // 0 = message, 1 = day separator
    MsgId,
    SenderName,
    Content,
    TimeText,
    Mine,
    Edited,
    Status,
    Highlight,
    SenderId,
    // conversation list
    PeerId,
    PeerName,
    Preview,
    Unread,
    Online,
    Typing,
};
}

class MessageDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    explicit MessageDelegate(QListView* view);
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override;
    QSize sizeHint(const QStyleOptionViewItem& opt, const QModelIndex& idx) const override;

private:
    struct Layout {
        QRect bubble, text, footer, name;
    };
    Layout layoutFor(const QStyleOptionViewItem& opt, const QModelIndex& idx, int top) const;
    int viewWidth() const;
    QListView* view_;
};

class ConversationDelegate : public QStyledItemDelegate {
    Q_OBJECT
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override;
    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override { return {260, 66}; }
};

// Shared helper: draws a round avatar with initials and an optional presence dot.
void paintAvatar(QPainter* p, const QRect& r, const QString& id, const QString& name, int presence /*-1 none, 0 off, 1 on*/);
QString initialsOf(const QString& name, const QString& id);

} // namespace mcs
