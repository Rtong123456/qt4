#include "logthread.h"

#include <QDateTime>
#include <QFile>
#include <QMutexLocker>
#include <QTextStream>

LogThread::LogThread(QObject *parent)
    : QThread(parent)
{
    setObjectName(QStringLiteral("ServerLogThread"));
}

LogThread::~LogThread()
{
    stop();
    wait(2000);
}

void LogThread::appendLine(const QString &line)
{
    QMutexLocker locker(&m_mutex);
    if (m_pending.size() > 5000)        // 防止磁盘写不动时无限堆积
        m_pending.removeFirst();
    m_pending.append(line);
    m_hasPending.wakeOne();
}

void LogThread::stop()
{
    QMutexLocker locker(&m_mutex);
    m_running = false;
    m_hasPending.wakeAll();
}

void LogThread::run()
{
    QFile file(QStringLiteral("server.log"));
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;

    QTextStream stream(&file);
    stream << QStringLiteral("\n===== 服务器启动 %1 =====\n")
                  .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss")));
    stream.flush();

    for (;;) {
        QString line;
        {
            QMutexLocker locker(&m_mutex);
            if (m_pending.isEmpty()) {
                if (!m_running)
                    break;
                m_hasPending.wait(&m_mutex, 500);
                if (m_pending.isEmpty()) {
                    if (!m_running)
                        break;
                    continue;
                }
            }
            line = m_pending.takeFirst();
        }
        stream << line << '\n';
        stream.flush();
    }

    file.close();
}