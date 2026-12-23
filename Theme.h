// Theme.h
// Colours and the Qt style sheet. Navy palette to match the project slides.
#pragma once

#include <QColor>
#include <QString>

namespace mcs::theme {

inline const QColor Bg("#0b1437");
inline const QColor Panel("#111c44");
inline const QColor Panel2("#16225a");
inline const QColor Line("#26346e");
inline const QColor Text("#e8ecff");
inline const QColor Muted("#8f9bc7");
inline const QColor Accent("#6c8cff");
inline const QColor AccentDark("#4c6ef5");
inline const QColor Mine("#4561e8");
inline const QColor Theirs("#1d2a62");
inline const QColor Green("#3ddc97");
inline const QColor Red("#ff6b6b");
inline const QColor Amber("#ffc94d");
inline const QColor ReadTick("#7fe0ff");

// Stable avatar colour per user id.
inline QColor avatarColor(const QString& id) {
    static const char* palette[] = {"#7c5cff", "#ff7a59", "#22b8cf", "#f06595", "#51cf66", "#fab005", "#4dabf7"};
    uint h = 0;
    for (QChar c : id) h = h * 31 + c.unicode();
    return QColor(palette[h % 7]);
}

inline QString styleSheet() {
    return R"QSS(
* { font-family: "Segoe UI", "Inter", sans-serif; font-size: 10pt; color: #e8ecff; }
QMainWindow, QDialog, QWidget#centralRoot { background: #0b1437; }
QWidget#sidebar { background: #111c44; border-right: 1px solid #26346e; }
QWidget#chatHeader, QWidget#profileHeader { background: #111c44; border-bottom: 1px solid #26346e; }
QWidget#composer { background: #111c44; border-top: 1px solid #26346e; }
QWidget#loginBrand { background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #1a2a7a, stop:1 #0b1437); }
QLabel#muted, QLabel[muted="true"] { color: #8f9bc7; }
QLabel#title { font-size: 20pt; font-weight: 700; }
QLabel#subtitle { color: #8fa6ff; font-size: 11pt; font-weight: 600; }
QLabel#peerName { font-size: 12pt; font-weight: 600; }
QLabel#myName { font-size: 11pt; font-weight: 600; }
QLabel#error { color: #ff6b6b; }
QLabel#banner { background: #5a1f33; color: #ffd6dd; padding: 6px 12px; border-bottom: 1px solid #ff6b6b; }
QLabel#editBar { background: #16225a; color: #ffc94d; padding: 5px 10px; border-radius: 6px; }
QLabel#toast { background: rgba(20, 30, 80, 235); color: #e8ecff; padding: 8px 16px; border-radius: 14px; border: 1px solid #3a4ba0; }
QLabel#sectionTitle { color: #8fa6ff; font-weight: 700; font-size: 9pt; letter-spacing: 1px; }
QLineEdit, QSpinBox, QComboBox, QPlainTextEdit {
    background: #0b1437; border: 1px solid #26346e; border-radius: 8px; padding: 6px 10px; selection-background-color: #4c6ef5;
}
QLineEdit:focus, QSpinBox:focus, QComboBox:focus { border: 1px solid #6c8cff; }
QLineEdit:disabled, QSpinBox:disabled { color: #5d6894; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView { background: #16225a; border: 1px solid #26346e; selection-background-color: #4c6ef5; }
QPushButton {
    background: #1d2a62; border: 1px solid #2f3f85; border-radius: 8px; padding: 7px 14px;
}
QPushButton:hover { background: #26357a; }
QPushButton:pressed { background: #18235a; }
QPushButton:disabled { color: #5d6894; background: #141d4a; border-color: #1f2a5e; }
QPushButton#primary { background: #4c6ef5; border: 1px solid #6c8cff; font-weight: 600; }
QPushButton#primary:hover { background: #5b7cff; }
QPushButton#primary:disabled { background: #2a3a85; color: #8f9bc7; }
QPushButton#toggle { background: #0b1437; }
QPushButton#toggle:checked { background: #4c6ef5; border-color: #6c8cff; font-weight: 600; }
QListView, QListWidget, QTableWidget { background: transparent; border: none; outline: none; }
QListWidget#plainList { background: #0b1437; border: 1px solid #26346e; border-radius: 8px; }
QListWidget#plainList::item { padding: 3px 6px; }
QListWidget#plainList::item:selected { background: #26357a; }
QTableWidget { gridline-color: #26346e; }
QHeaderView::section { background: #16225a; color: #8fa6ff; border: none; padding: 6px; font-weight: 600; }
QTableWidget::item { padding: 4px; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar::handle:vertical { background: #2f3f85; border-radius: 4px; min-height: 30px; }
QScrollBar::handle:vertical:hover { background: #4c6ef5; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0; }
QScrollBar:horizontal { height: 0; }
QMenuBar { background: #0b1437; border-bottom: 1px solid #26346e; }
QMenuBar::item:selected { background: #1d2a62; }
QMenu { background: #16225a; border: 1px solid #26346e; padding: 4px; }
QMenu::item { padding: 6px 22px; border-radius: 4px; }
QMenu::item:selected { background: #4c6ef5; }
QMenu::item:disabled { color: #5d6894; }
QStatusBar { background: #0b1437; border-top: 1px solid #26346e; color: #8f9bc7; }
QDockWidget { titlebar-close-icon: none; }
QDockWidget::title { background: #111c44; padding: 8px; border-bottom: 1px solid #26346e; font-weight: 600; }
QSplitter::handle { background: #26346e; width: 1px; }
QToolTip { background: #16225a; color: #e8ecff; border: 1px solid #3a4ba0; padding: 4px; }
QTabWidget::pane { border: 1px solid #26346e; border-radius: 8px; }
QTabBar::tab { background: #111c44; padding: 8px 16px; border-top-left-radius: 6px; border-top-right-radius: 6px; }
QTabBar::tab:selected { background: #4c6ef5; }
QFrame#card { background: #16225a; border: 1px solid #26346e; border-radius: 12px; }
QLabel#cardValue { font-size: 20pt; font-weight: 700; color: #ffffff; }
QLabel#cardLabel { color: #8f9bc7; }
QMessageBox { background: #111c44; }
)QSS";
}

} // namespace mcs::theme
