#ifndef HEARTBEATWORKER_H
#define HEARTBEATWORKER_H

#include <QObject>

class ChatHub;
class QTimer;

/*
 * HeartbeatWorker —— Qt 多线程的第二种写法：QObject + moveToThread。
 *
 * 这个类没有任何代码在构造函数里跑业务：moveToThread() 之后，
 * 它的 start() 槽会在新线程的事件循环里执行，QTimer 也就在新线程里创建，
 * 于是定时器回调 onTick() 全程运行在心跳线程，不会抢占界面线程。
 * 事件循环的存在也让它能随时通过队列连接接收主线程发来的信号。
 */
class HeartbeatWorker : public QObject
{
    Q_OBJECT
public:
    explicit HeartbeatWorker(ChatHub *hub, QObject *parent = nullptr);

    void setIntervalMs(int intervalMs) { m_intervalMs = intervalMs; }

public slots:
    void start();          // 工作线程中调用：创建定时器
    void stop();           // 工作线程中调用：停止定时器

private slots:
    void onTick();

private:
    ChatHub *m_hub;
    QTimer *m_timer = nullptr;
    int m_intervalMs = 15000;
};

#endif // HEARTBEATWORKER_H