#ifndef CLIENTWINDOW_H
#define CLIENTWINDOW_H

#include <QJsonObject>
#include <QWidget>

class QTcpSocket;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QTextEdit;

class ClientWindow : public QWidget
{
    Q_OBJECT
public:
    explicit ClientWindow(QWidget *parent = nullptr);
    ~ClientWindow() override;

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private slots:
    void connectToServer();
    void disconnectFromServer();
    void sendMessage();
    void onConnected();
    void onDisconnected();
    void onSocketError();
    void onReadyRead();

private:
    void buildUi();
    void handleMessage(const QJsonObject &message);
    void appendBlock(const QString &html, bool center);
    void appendSystem(const QString &text);
    void appendChat(const QString &from, const QString &text, const QString &time, bool self);
    void appendPrivate(const QString &from, const QString &to, const QString &text,
                       const QString &time, bool self);
    void updateUserList(const QStringList &users);
    void setConnectedState(bool connected);
    void setStatus(const QString &text, int level);   // 0=普通 1=正常 2=异常

    QTcpSocket *m_socket = nullptr;
    QByteArray m_buffer;
    bool m_loggedIn = false;
    bool m_awaitingConnection = false;      // 是否正处于“连接中”，用于区分连接失败与掉线

    QLineEdit *m_nameEdit = nullptr;
    QLineEdit *m_hostEdit = nullptr;
    QLineEdit *m_portEdit = nullptr;
    QPushButton *m_connectButton = nullptr;
    QLabel *m_statusLabel = nullptr;
    QTextEdit *m_chatView = nullptr;
    QListWidget *m_userList = nullptr;
    QComboBox *m_targetBox = nullptr;
    QTextEdit *m_inputEdit = nullptr;
    QPushButton *m_sendButton = nullptr;
    QLabel *m_userCountLabel = nullptr;
};

#endif // CLIENTWINDOW_H