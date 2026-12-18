#include "serverwindow.h"
#include "chathub.h"
#include "chatserver.h"
#include "chatprotocol.h"
#include "heartbeatworker.h"
#include "logthread.h"

#include <QCloseEvent>
#include <QDateTime>
#include <QHBoxLayout>
#include <QIntValidator>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QStyle>
#include <QThread>
#include <QVBoxLayout>

namespace {
const char *kStyleSheet = R"(
QWidget#root { background: #f4f6fb; }
QLabel { color: #1f2733; }
QSplitter::handle { background: transparent; }
QSplitter::handle:horizontal { width: 10px; }
QLabel#title { font-size: 18px; font-weight: 600; color: #1f2733; }
QLabel#statusOff { color: #8a94a6; font-size: 13px; }
QLabel#statusOn  { color: #16a34a; font-size: 13px; font-weight: 600; }
QLabel#hint { color: #8a94a6; font-size: 12px; }
QFrame#card { background: #ffffff; border: 1px solid #e3e8f0; border-radius: 10px; }
QLineEdit { background: #ffffff; border: 1px solid #d7dee9; border-radius: 6px;
            padding: 5px 8px; color: #1f2733; }
QLineEdit:focus { border: 1px solid #2d7ff9; }
QPushButton { background: #ffffff; border: 1px solid #d7dee9; border-radius: 6px;
              padding: 6px 14px; color: #1f2733; }
QPushButton:hover { border-color: #2d7ff9; color: #2d7ff9; }
QPushButton#primary { background: #2d7ff9; border: 1px solid #2d7ff9; color: #ffffff; }
QPushButton#primary:hover { background: #1c6fe8; }
QPushButton#danger { background: #ef4444; border: 1px solid #ef4444; color: #ffffff; }
QPushButton#danger:hover { background: #dc2626; }
QListWidget { background: #ffffff; border: none; color: #1f2733; }
QListWidget::item { padding: 6px 4px; border-radius: 6px; }
QListWidget::item:selected { background: #e8f1ff; color: #1652b8; }
QPlainTextEdit { background: #ffffff; border: none; color: #2b3440;
                 font-family: "Consolas", "Microsoft YaHei UI"; font-size: 12px; }
)";
}

ServerWindow::ServerWindow(QWidget *parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("root"));
    setWindowTitle(QStringLiteral("聊天室服务器 - ChatRoom Server"));
    resize(900, 600);
    setStyleSheet(QString::fromUtf8(kStyleSheet));

    m_hub = new ChatHub(this);
    m_server = new ChatServer(m_hub, this);
    m_logThread = new LogThread(this);
    m_logThread->start();

    // 第二种线程写法：QObject + moveToThread
    m_heartbeatThread = new QThread(this);
    m_heartbeatThread->setObjectName(QStringLiteral("HeartbeatThread"));
    m_heartbeat = new HeartbeatWorker(m_hub);
    m_heartbeat->moveToThread(m_heartbeatThread);
    connect(m_heartbeatThread, &QThread::started, m_heartbeat, &HeartbeatWorker::start);
    connect(m_heartbeatThread, &QThread::finished, m_heartbeat, &QObject::deleteLater);
    m_heartbeatThread->start();

    buildUi();

    connect(m_server, &ChatServer::logRequested, this, &ServerWindow::appendLog);
    connect(m_hub, &ChatHub::logRequested, this, &ServerWindow::appendLog);
    connect(m_hub, &ChatHub::userListChanged, this, &ServerWindow::updateUserList);
    connect(m_hub, &ChatHub::statsChanged, this, &ServerWindow::updateStats);

    appendLog(QStringLiteral("[系统] 就绪，点击“启动服务器”开始监听"));
    m_statusLabel->setText(QStringLiteral("● 未启动"));
    m_statusLabel->setObjectName(QStringLiteral("statusOff"));
}

ServerWindow::~ServerWindow()
{
    m_hub->stopAll(4);
    m_server->stopListen();

    if (m_heartbeatThread && m_heartbeatThread->isRunning()) {
        QMetaObject::invokeMethod(m_heartbeat, "stop", Qt::BlockingQueuedConnection);
        m_heartbeatThread->quit();
        m_heartbeatThread->wait(2000);
    }
    m_logThread->stop();
    m_logThread->wait(2000);
}

void ServerWindow::buildUi()
{
    auto *title = new QLabel(QStringLiteral("多用户聊天室 · 服务器"), this);
    title->setObjectName(QStringLiteral("title"));

    m_statusLabel = new QLabel(QStringLiteral("● 未启动"), this);
    m_statusLabel->setObjectName(QStringLiteral("statusOff"));

    auto *header = new QHBoxLayout;
    header->addWidget(title);
    header->addSpacing(12);
    header->addWidget(m_statusLabel);
    header->addStretch();

    auto *portLabel = new QLabel(QStringLiteral("监听端口"), this);
    m_portEdit = new QLineEdit(QString::number(ChatProtocol::DefaultPort), this);
    m_portEdit->setFixedWidth(90);
    m_portEdit->setValidator(new QIntValidator(1024, 65535, this));
    m_portEdit->setAlignment(Qt::AlignCenter);

    m_toggleButton = new QPushButton(QStringLiteral("启动服务器"), this);
    m_toggleButton->setObjectName(QStringLiteral("primary"));
    m_toggleButton->setFixedWidth(120);
    connect(m_toggleButton, &QPushButton::clicked, this, &ServerWindow::toggleServer);

    m_statsLabel = new QLabel(QStringLiteral("连接 0 · 在线 0"), this);
    m_statsLabel->setObjectName(QStringLiteral("hint"));

    auto *toolbar = new QHBoxLayout;
    toolbar->addWidget(portLabel);
    toolbar->addWidget(m_portEdit);
    toolbar->addWidget(m_toggleButton);
    toolbar->addSpacing(12);
    toolbar->addWidget(m_statsLabel);
    toolbar->addStretch();

    m_userCountLabel = new QLabel(QStringLiteral("在线用户 (0)"), this);
    m_userCountLabel->setObjectName(QStringLiteral("hint"));

    m_userList = new QListWidget(this);
    m_userList->setMinimumWidth(180);

    auto *userCard = new QWidget(this);
    userCard->setObjectName(QStringLiteral("card"));
    auto *userLayout = new QVBoxLayout(userCard);
    userLayout->setContentsMargins(12, 12, 12, 12);
    userLayout->setSpacing(8);
    userLayout->addWidget(m_userCountLabel);
    userLayout->addWidget(m_userList, 1);

    auto *logTitle = new QLabel(QStringLiteral("服务器日志"), this);
    logTitle->setObjectName(QStringLiteral("hint"));

    m_logView = new QPlainTextEdit(this);
    m_logView->setReadOnly(true);
    m_logView->setMaximumBlockCount(2000);

    auto *clearButton = new QPushButton(QStringLiteral("清空"), this);
    clearButton->setFixedWidth(70);
    connect(clearButton, &QPushButton::clicked, this, &ServerWindow::clearLog);

    auto *logHeader = new QHBoxLayout;
    logHeader->addWidget(logTitle);
    logHeader->addStretch();
    logHeader->addWidget(clearButton);

    auto *logCard = new QWidget(this);
    logCard->setObjectName(QStringLiteral("card"));
    auto *logLayout = new QVBoxLayout(logCard);
    logLayout->setContentsMargins(12, 12, 12, 12);
    logLayout->setSpacing(8);
    logLayout->addLayout(logHeader);
    logLayout->addWidget(m_logView, 1);

    auto *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->addWidget(userCard);
    splitter->addWidget(logCard);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes({220, 640});

    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(18, 16, 18, 16);
    root->setSpacing(12);
    root->addLayout(header);
    root->addLayout(toolbar);
    root->addWidget(splitter, 1);
}

void ServerWindow::toggleServer()
{
    if (!m_running) {
        bool ok = false;
        const int port = m_portEdit->text().toInt(&ok);
        if (!ok || port < 1024 || port > 65535) {
            QMessageBox::warning(this, QStringLiteral("端口无效"),
                                 QStringLiteral("请输入 1024~65535 之间的端口号。"));
            return;
        }
        QString error;
        if (!m_server->startListen(static_cast<quint16>(port), &error)) {
            QMessageBox::critical(this, QStringLiteral("启动失败"),
                                  QStringLiteral("端口 %1 监听失败：%2").arg(port).arg(error));
            return;
        }
        setRunningState(true);
    } else {
        m_hub->stopAll(4);
        m_server->stopListen();
        setRunningState(false);
        updateUserList(QStringList());
        updateStats(0, 0);
    }
}

void ServerWindow::setRunningState(bool running)
{
    m_running = running;
    m_portEdit->setEnabled(!running);
    m_toggleButton->setText(running ? QStringLiteral("停止服务器")
                                    : QStringLiteral("启动服务器"));
    m_toggleButton->setObjectName(running ? QStringLiteral("danger")
                                          : QStringLiteral("primary"));
    m_toggleButton->style()->unpolish(m_toggleButton);
    m_toggleButton->style()->polish(m_toggleButton);

    if (running) {
        m_statusLabel->setText(QStringLiteral("● 运行中   0.0.0.0:%1").arg(m_portEdit->text()));
        m_statusLabel->setObjectName(QStringLiteral("statusOn"));
    } else {
        m_statusLabel->setText(QStringLiteral("● 已停止"));
        m_statusLabel->setObjectName(QStringLiteral("statusOff"));
    }
    m_statusLabel->style()->unpolish(m_statusLabel);
    m_statusLabel->style()->polish(m_statusLabel);
}

void ServerWindow::appendLog(const QString &text)
{
    const QString line = QStringLiteral("[%1] %2")
                             .arg(QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss")), text);
    m_logView->appendPlainText(line);
    m_logThread->appendLine(line);
}

void ServerWindow::updateUserList(const QStringList &users)
{
    m_userList->clear();
    for (int i = 0; i < users.size(); ++i)
        m_userList->addItem(QStringLiteral("%1. %2").arg(i + 1).arg(users.at(i)));
    m_userCountLabel->setText(QStringLiteral("在线用户 (%1)").arg(users.size()));
}

void ServerWindow::updateStats(int connections, int users)
{
    m_statsLabel->setText(QStringLiteral("连接 %1 · 在线 %2 · 线程 %3")
                              .arg(connections)
                              .arg(users)
                              .arg(m_server->activeThreads()));
}

void ServerWindow::clearLog()
{
    m_logView->clear();
}

void ServerWindow::closeEvent(QCloseEvent *event)
{
    m_hub->stopAll(4);
    m_server->stopListen();
    event->accept();
}