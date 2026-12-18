#ifndef CLIENTTASK_H
#define CLIENTTASK_H

#include <QAtomicInteger>
#include <QByteArray>
#include <QJsonObject>
#include <QMutex>
#include <QObject>
#include <QQueue>
#include <QRunnable>
#include <QString>

class QTcpSocket;

/*
 * ClientTask —— 一个客户端连接对应一个任务，运行在 QThreadPool 的工作线程中。
 *
 * 线程归属说明：
 *   - ClientTask 对象本身在服务器主线程创建（new），但其 run() 由线程池线程执行；
 *   - QTcpSocket 在 run() 内部创建，因此从属于线程池线程，只能在 run() 中读写；
 *   - 其它线程想给它发数据，只能调用线程安全的 postMessage()（加锁 + 队列），
 *     由 run() 循环自己把队列里的数据写进 socket，绝不跨线程直接操作 socket；
 *   - 需要通知主线程的（登录、发消息、退出、断开），一律通过信号发出，
 *     由主线程的 ChatHub 以队列连接方式接收。
 */
class ClientTask : public QObject, public QRunnable
{
    Q_OBJECT
public:
    explicit ClientTask(qintptr socketDescriptor, QObject *parent = nullptr);
    ~ClientTask() override;

    void run() override;                            // 在线程池线程中执行

    // 以下函数线程安全，允许主线程 / 心跳线程调用
    void postMessage(const QJsonObject &message);
    void requestStop(int reason = 0);
    void setLoggedIn(const QString &userName);
    void touch();                                   // 刷新“最后活动时间”

    QString userName() const;
    QString peerInfo() const;
    bool isLoggedIn() const;
    qint64 lastActiveMs() const { return m_lastActive.loadRelaxed(); }

signals:
    void loginRequested(ClientTask *task, const QString &name);
    void chatReceived(ClientTask *task, const QString &text);
    void privateReceived(ClientTask *task, const QString &to, const QString &text);
    void logoutRequested(ClientTask *task);
    void logMessage(const QString &text);
    void finished(ClientTask *task);

private:
    void processLine(const QByteArray &line);
    void flushOutbox(QTcpSocket *socket);

    const qintptr m_socketDescriptor;
    QAtomicInteger<int> m_stop;
    QAtomicInteger<int> m_loggedIn;
    QAtomicInteger<qint64> m_lastActive;

    mutable QMutex m_mutex;                         // 保护 m_outbox / m_userName
    QQueue<QByteArray> m_outbox;
    QString m_userName;
    QString m_peerInfo;
    int m_droppedCount = 0;                         // 发送队列满时丢弃的条数
};

#endif // CLIENTTASK_H