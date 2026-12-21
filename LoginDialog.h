// LoginDialog.h
#pragma once

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;

namespace mcs {

class MessengerApp;

class LoginDialog : public QDialog {
    Q_OBJECT
public:
    explicit LoginDialog(MessengerApp* app, QWidget* parent = nullptr);

    // Pre-fill from the command line (used for quick demos and testing).
    void prefill(const QString& user, const QString& pass, bool host, const QString& ip, int port);
    void submit();

private:
    void setHostMode(bool host);
    void setBusy(bool busy);
    void onLoginFailed(const QString& reason, bool connectionProblem);
    void saveSettings();

    MessengerApp* app_;
    QComboBox* user_;
    QLineEdit* pass_;
    QPushButton* hostBtn_;
    QPushButton* joinBtn_;
    QLineEdit* ip_;
    QSpinBox* port_;
    QLabel* modeHint_;
    QLabel* error_;
    QPushButton* loginBtn_;
    bool host_ = true;
};

} // namespace mcs
