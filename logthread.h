#ifndef LOGTHREAD_H
#define LOGTHREAD_H

#include <QMutex>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QWaitCondition>

/*
 * LogThread —— Qt 多线程的第一种写法：继承 QThread 并重写 run()。
 *
 * 主线程只负责 appendLine()（加锁入队，立即返回，不阻塞界面），
 * 真正的文件写入全部发生在 run() 所在的线程里。
 * 队列空时用 QWaitCondition 休眠，而不是死循环空转，节省 CPU。
 */
class LogThread : public QThread
{
    Q_OBJECT
public:
    explicit LogThread(QObject *parent = nullptr);
    ~LogThread() override;

    void appendLine(const QString &line);
    void stop();

protected:
    void run() override;

private:
    QMutex m_mutex;
    QWaitCondition m_hasPending;
    QStringList m_pending;
    bool m_running = true;
};

#endif // LOGTHREAD_H