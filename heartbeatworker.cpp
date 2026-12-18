#include "heartbeatworker.h"
#include "chathub.h"

#include <QTimer>

HeartbeatWorker::HeartbeatWorker(ChatHub *hub, QObject *parent)
    : QObject(parent)
    , m_hub(hub)
{
}

void HeartbeatWorker::start()
{
    if (m_timer)
        return;
    // 定时器必须在工作线程里 new，才能归属该线程的事件循环
    m_timer = new QTimer(this);
    connect(m_timer, &QTimer::timeout, this, &HeartbeatWorker::onTick);
    m_timer->start(m_intervalMs);
}

void HeartbeatWorker::stop()
{
    if (!m_timer)
        return;
    m_timer->stop();
    m_timer->deleteLater();
    m_timer = nullptr;
}

void HeartbeatWorker::onTick()
{
    // processHeartbeat() 内部全部加锁，可以安全地在心跳线程调用；
    // 它触发的界面更新通过队列连接回到主线程。
    if (m_hub)
        m_hub->processHeartbeat();
}