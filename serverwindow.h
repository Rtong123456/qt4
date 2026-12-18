#ifndef SERVERWINDOW_H
#define SERVERWINDOW_H

#include <QWidget>

class ChatHub;
class ChatServer;
class HeartbeatWorker;
class LogThread;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QThread;

class ServerWindow : public QWidget
{
    Q_OBJECT
public:
    explicit ServerWindow(QWidget *parent = nullptr);
    ~ServerWindow() override;

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void toggleServer();
    void appendLog(const QString &text);
    void updateUserList(const QStringList &users);
    void updateStats(int connections, int users);
    void clearLog();

private:
    void buildUi();
    void setRunningState(bool running);

    ChatHub *m_hub = nullptr;
    ChatServer *m_server = nullptr;
    LogThread *m_logThread = nullptr;
    HeartbeatWorker *m_heartbeat = nullptr;
    QThread *m_heartbeatThread = nullptr;

    QLineEdit *m_portEdit = nullptr;
    QPushButton *m_toggleButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QLabel *m_userCountLabel = nullptr;
    QLabel *m_statsLabel = nullptr;
    QListWidget *m_userList = nullptr;
    QPlainTextEdit *m_logView = nullptr;
    bool m_running = false;
};

#endif // SERVERWINDOW_H