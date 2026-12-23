// InspectorPanel.h
// "Under the hood" panel: shows the current conversation's linked list,
// lets you walk it node by node with prev/next, shows the undo stack and a
// live log of every data-structure operation with its cost.
#pragma once

#include <QWidget>

class QLabel;
class QListWidget;
class QPushButton;

namespace mcs {

class MessengerApp;

class InspectorPanel : public QWidget {
    Q_OBJECT
public:
    explicit InspectorPanel(MessengerApp* app, QWidget* parent = nullptr);

    void setPeer(const QString& peer);
    void setCursor(quint64 messageId);  // start the walk from this message
    void refresh();

signals:
    void walkedTo(quint64 messageId);

private:
    void step(bool forward);
    void refreshStack();
    void appendLog(const QString& line);

    MessengerApp* app_;
    QString peer_;
    quint64 cursor_ = 0;

    QLabel* listTitle_;
    QLabel* listStats_;
    QLabel* chain_;
    QLabel* nodeView_;
    QPushButton* prevBtn_;
    QPushButton* nextBtn_;
    QPushButton* headBtn_;
    QPushButton* tailBtn_;
    QLabel* stackTitle_;
    QListWidget* stack_;
    QListWidget* log_;
};

} // namespace mcs
