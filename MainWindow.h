// MainWindow.h
#pragma once

#include "app/MessengerApp.h"

#include <QMainWindow>

class QAction;
class QComboBox;
class QDockWidget;
class QLabel;
class QLineEdit;
class QListView;
class QListWidget;
class QPushButton;
class QStandardItemModel;
class QTimer;

namespace mcs {

class AvatarWidget;
class InspectorPanel;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(MessengerApp* app, QWidget* parent = nullptr);

    void openConversation(const QString& peer);
    void showReports();

signals:
    void logoutRequested();
    void quitRequested();

protected:
    void changeEvent(QEvent* e) override;
    void closeEvent(QCloseEvent* e) override;
    bool eventFilter(QObject* obj, QEvent* e) override;
    void resizeEvent(QResizeEvent* e) override;

private:
    void buildUi();
    void buildMenus();

    void refreshProfile();
    void refreshConversations();
    void refreshChat(quint64 focusId);
    void refreshHeader();
    void refreshActions();
    void onStateChanged(MessengerApp::ConnState s, const QString& text);

    void onSend();
    void startEdit();
    void startEditOf(quint64 id);
    void cancelEdit();
    void onDelete();
    void onUndo();
    void onExport();
    void runSearch();
    void jumpToMessage(quint64 id);
    void showContextMenu(const QPoint& pos);
    void showToast(const QString& text, bool error = false);
    void positionToast();

    quint64 selectedMessageId() const;
    bool selectedIsMine() const;

    MessengerApp* app_;
    QString activePeer_;
    quint64 editingId_ = 0;
    quint64 highlightId_ = 0;
    bool syncingSelection_ = false;
    QHash<quint64, int> rowOf_;

    // sidebar
    AvatarWidget* myAvatar_;
    QLabel* myName_;
    QLabel* myStatus_;
    QLineEdit* searchEdit_;
    QComboBox* searchField_;
    QComboBox* searchScope_;
    QLabel* searchSummary_;
    QListWidget* searchResults_;
    QComboBox* sortCombo_;
    QListView* convList_;
    QStandardItemModel* convModel_;

    // chat
    QWidget* chatPane_;
    AvatarWidget* peerAvatar_;
    QLabel* peerName_;
    QLabel* peerStatus_;
    QLabel* banner_;
    QListView* chatView_;
    QStandardItemModel* chatModel_;
    QLabel* emptyHint_;
    QLabel* editBar_;
    QLineEdit* composer_;
    QPushButton* sendBtn_;
    QPushButton* editBtn_;
    QPushButton* deleteBtn_;
    QPushButton* undoBtn_;
    QPushButton* exportBtn_;
    QPushButton* reportsBtn_;
    QLabel* toast_;
    QTimer* toastTimer_;
    QTimer* searchTimer_;

    // status bar
    QLabel* connDot_;
    QLabel* connText_;
    QLabel* hostInfo_;

    QDockWidget* inspectorDock_;
    InspectorPanel* inspector_;
    QAction* undoAct_;
    QAction* editAct_;
    QAction* deleteAct_;
};

} // namespace mcs
