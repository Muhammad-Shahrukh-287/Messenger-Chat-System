#include "LoginDialog.h"

#include "app/MessengerApp.h"
#include "net/Protocol.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSettings>
#include <QSpinBox>
#include <QVBoxLayout>

namespace mcs {

LoginDialog::LoginDialog(MessengerApp* app, QWidget* parent) : QDialog(parent), app_(app) {
    setWindowTitle("Messenger Chat System - Login");
    setMinimumSize(820, 500);

    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- left: branding ----
    auto* brand = new QWidget;
    brand->setObjectName("loginBrand");
    brand->setFixedWidth(360);
    auto* bl = new QVBoxLayout(brand);
    bl->setContentsMargins(36, 40, 36, 32);
    auto* tag = new QLabel("DSA (LAB) PROJECT");
    tag->setObjectName("subtitle");
    auto* title = new QLabel("Messenger\nChat System");
    title->setObjectName("title");
    auto* sub = new QLabel("C++  ·  Qt  ·  Data Structures");
    sub->setObjectName("subtitle");
    auto* features = new QLabel(
        "•  Real-time chat over your local network (TCP)\n"
        "•  Chat history in a hand-written doubly linked list\n"
        "•  Undo send / edit / delete with a stack\n"
        "•  Linear search and merge-sorted conversations\n"
        "•  Read receipts, typing and online status\n"
        "•  Saved to disk, viewable offline");
    features->setProperty("muted", true);
    features->setWordWrap(true);
    bl->addWidget(tag);
    bl->addSpacing(10);
    bl->addWidget(title);
    bl->addSpacing(6);
    bl->addWidget(sub);
    bl->addSpacing(26);
    bl->addWidget(features);
    bl->addStretch();
    auto* foot = new QLabel("BS-AI (3B)  ·  SZABIST Islamabad");
    foot->setProperty("muted", true);
    bl->addWidget(foot);
    root->addWidget(brand);

    // ---- right: form ----
    auto* form = new QWidget;
    auto* fl = new QVBoxLayout(form);
    fl->setContentsMargins(40, 40, 40, 32);
    auto* h = new QLabel("Sign in");
    h->setObjectName("title");
    fl->addWidget(h);
    auto* hs = new QLabel("Use one of the prototype accounts.");
    hs->setProperty("muted", true);
    fl->addWidget(hs);
    fl->addSpacing(18);

    auto* grid = new QFormLayout;
    grid->setLabelAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    grid->setHorizontalSpacing(16);
    grid->setVerticalSpacing(12);

    user_ = new QComboBox;
    user_->setEditable(true);
    for (int i = 101; i <= 106; ++i) user_->addItem(QString("USER%1").arg(i));
    user_->lineEdit()->setValidator(new QRegularExpressionValidator(QRegularExpression("[Uu][Ss][Ee][Rr]\\d{3}"), user_));
    grid->addRow("User ID", user_);

    pass_ = new QLineEdit;
    pass_->setEchoMode(QLineEdit::Password);
    pass_->setPlaceholderText("password");
    grid->addRow("Password", pass_);

    auto* modeRow = new QHBoxLayout;
    hostBtn_ = new QPushButton("Host on this PC");
    joinBtn_ = new QPushButton("Join a host");
    for (QPushButton* b : {hostBtn_, joinBtn_}) {
        b->setObjectName("toggle");
        b->setCheckable(true);
        modeRow->addWidget(b);
    }
    auto* group = new QButtonGroup(this);
    group->addButton(hostBtn_);
    group->addButton(joinBtn_);
    group->setExclusive(true);
    grid->addRow("Mode", modeRow);

    ip_ = new QLineEdit;
    ip_->setPlaceholderText("e.g. 192.168.1.20");
    grid->addRow("Server IP", ip_);

    port_ = new QSpinBox;
    port_->setRange(1024, 65535);
    port_->setValue(proto::kDefaultPort);
    grid->addRow("Port", port_);
    fl->addLayout(grid);

    modeHint_ = new QLabel;
    modeHint_->setWordWrap(true);
    modeHint_->setProperty("muted", true);
    modeHint_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    fl->addSpacing(8);
    fl->addWidget(modeHint_);

    error_ = new QLabel;
    error_->setObjectName("error");
    error_->setWordWrap(true);
    fl->addWidget(error_);
    fl->addStretch();

    loginBtn_ = new QPushButton("Log in");
    loginBtn_->setObjectName("primary");
    loginBtn_->setDefault(true);
    loginBtn_->setMinimumHeight(40);
    fl->addWidget(loginBtn_);
    auto* demo = new QLabel("Demo accounts: USER101 … USER106  ·  password: pass101 … pass106");
    demo->setProperty("muted", true);
    demo->setAlignment(Qt::AlignCenter);
    fl->addSpacing(6);
    fl->addWidget(demo);
    root->addWidget(form, 1);

    connect(hostBtn_, &QPushButton::clicked, this, [this] { setHostMode(true); });
    connect(joinBtn_, &QPushButton::clicked, this, [this] { setHostMode(false); });
    connect(loginBtn_, &QPushButton::clicked, this, &LoginDialog::submit);
    connect(pass_, &QLineEdit::returnPressed, this, &LoginDialog::submit);
    connect(app_, &MessengerApp::loginFailed, this, &LoginDialog::onLoginFailed);
    connect(app_, &MessengerApp::loginSucceeded, this, [this] {
        saveSettings();
        setBusy(false);
        accept();
    });
    connect(app_, &MessengerApp::stateChanged, this, [this](MessengerApp::ConnState s, const QString& text) {
        if (s == MessengerApp::ConnState::Connecting) error_->setText("<span style='color:#8f9bc7'>" + text.toHtmlEscaped() + "</span>");
    });

    QSettings st;
    user_->setCurrentText(st.value("login/user", "USER101").toString());
    ip_->setText(st.value("login/ip").toString());
    port_->setValue(st.value("login/port", proto::kDefaultPort).toInt());
    setHostMode(st.value("login/host", true).toBool());
    pass_->setFocus();
}

void LoginDialog::prefill(const QString& user, const QString& pass, bool host, const QString& ip, int port) {
    if (!user.isEmpty()) user_->setCurrentText(user);
    if (!pass.isEmpty()) pass_->setText(pass);
    if (!ip.isEmpty()) ip_->setText(ip);
    if (port > 0) port_->setValue(port);
    setHostMode(host);
}

void LoginDialog::setHostMode(bool host) {
    host_ = host;
    hostBtn_->setChecked(host);
    joinBtn_->setChecked(!host);
    ip_->setEnabled(!host);
    if (host) {
        const QStringList ips = app_->hostAddresses();
        modeHint_->setText(
            "This PC will run the server and you will be logged in on it.<br>"
            "The other computer chooses <b>Join a host</b> and enters: <b>" +
            (ips.isEmpty() ? QString("(no network found - only this PC can connect)") : ips.join("</b> or <b>")) +
            "</b>, port <b>" + QString::number(port_->value()) + "</b>.");
    } else {
        modeHint_->setText("Enter the IP address shown on the computer that chose <b>Host on this PC</b>. "
                           "Both computers must be on the same Wi-Fi or LAN.");
    }
}

void LoginDialog::setBusy(bool busy) {
    loginBtn_->setEnabled(!busy);
    loginBtn_->setText(busy ? "Connecting..." : "Log in");
}

void LoginDialog::submit() {
    error_->clear();
    const QString user = user_->currentText().trimmed().toUpper();
    if (!QRegularExpression("^USER\\d{3}$").match(user).hasMatch()) {
        error_->setText("User ID must look like USER101.");
        return;
    }
    if (pass_->text().isEmpty()) {
        error_->setText("Enter your password.");
        return;
    }
    if (!host_ && ip_->text().trimmed().isEmpty()) {
        error_->setText("Enter the host computer's IP address.");
        return;
    }
    setBusy(true);
    app_->login(ip_->text(), static_cast<quint16>(port_->value()), user, pass_->text(), host_);
}

void LoginDialog::onLoginFailed(const QString& reason, bool connectionProblem) {
    setBusy(false);
    error_->setText(reason);
    if (connectionProblem && app_->hasCacheFor(user_->currentText())) {
        const auto answer = QMessageBox::question(
            this, "Server unreachable",
            reason + "\n\nThis computer has saved chat history for " + user_->currentText().toUpper() +
                ".\nOpen it offline (read-only)? The app will keep trying to reconnect.");
        if (answer == QMessageBox::Yes) {
            QString err;
            if (!app_->openOffline(&err)) error_->setText(err);
        }
    }
}

void LoginDialog::saveSettings() {
    QSettings st;
    st.setValue("login/user", user_->currentText().toUpper());
    st.setValue("login/ip", ip_->text());
    st.setValue("login/port", port_->value());
    st.setValue("login/host", host_);
}

} // namespace mcs
