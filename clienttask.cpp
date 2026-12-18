#include "clienttask.h"
#include "chatprotocol.h"

#include <QAbstractSocket>
#include <QDateTime>
#include <QHostAddress>
#include <QJsonValue>
#include <QMutexLocker>
#include <QTcpSocket>

namespace {
enum StopReason {
    StopNone = 0,
    StopByClient,       // 客户端主动 logout / 关闭窗口
    StopByTimeout,      // 心跳超时，被服务器踢下线
    StopByProtocol,     // 协议错误
    StopByServer        // 服务器停止监听
};
}

ClientTask::ClientTask(qintptr socketDescriptor, QObject *parent)
    : QObject(parent)
    , m_socketDescriptor(socketDescriptor)
{
    setAutoDelete(false);   // 生命周期由 ChatHub 统一管理，避免线程池里 delete 掉仍被引用的对象
}

ClientTask::~ClientTask() = default;

void ClientTask::run()
{
    QTcpSocket socket;
    if (!socket.setSocketDescriptor(m_socketDescriptor)) {
        emit logMessage(QStringLiteral("[异常] 套接字初始化失败（fd=%1）").arg(m_socketDescriptor));
        emit finished(this);
        return;
    }
    socket.setSocketOption(QAbstractSocket::LowDelayOption, 1);

    m_peerInfo = QStringLiteral("%1:%2")
                     .arg(socket.peerAddress().toString())
                     .arg(socket.peerPort());
    touch();
    emit logMessage(QStringLiteral("[连接] %1 已接入").arg(m_peerInfo));

    QByteArray buffer;
    bool remoteClosed = false;

    while (m_stop.loadRelaxed() == 0) {
        flushOutbox(&socket);
        if (socket.state() != QAbstractSocket::ConnectedState) {
            remoteClosed = true;
            break;
        }

        if (socket.waitForReadyRead(100)) {
            buffer.append(socket.readAll());
            touch();

            if (buffer.size() > ChatProtocol::MaxLineSize) {
                emit logMessage(QStringLiteral("[异常] %1 发送的数据超长，连接已关闭").arg(m_peerInfo));
                m_stop.storeRelaxed(1);
                break;
            }

            int index = -1;
            while ((index = buffer.indexOf('\n')) >= 0 && m_stop.loadRelaxed() == 0) {
                const QByteArray line = buffer.left(index).trimmed();
                buffer.remove(0, index + 1);
                if (!line.isEmpty())
                    processLine(line);
            }
        } else if (socket.state() != QAbstractSocket::ConnectedState) {
            remoteClosed = true;
            break;
        }
    }

    // 收尾：尽量把还在队列里的数据发完，再关闭连接
    flushOutbox(&socket);
    socket.waitForBytesWritten(200);
    if (socket.state() == QAbstractSocket::ConnectedState)
        socket.disconnectFromHost();
    socket.abort();

    const int reason = m_stop.loadRelaxed();
    QString reasonText = QStringLiteral("连接中断");
    if (reason == StopByClient)
        reasonText = QStringLiteral("客户端主动退出");
    else if (reason == StopByTimeout)
        reasonText = QStringLiteral("心跳超时，服务器主动断开");
    else if (reason == StopByProtocol)
        reasonText = QStringLiteral("协议错误，服务器主动断开");
    else if (reason == StopByServer)
        reasonText = QStringLiteral("服务器停止监听");
    else if (remoteClosed)
        reasonText = QStringLiteral("对端异常断开（进程被结束或网络中断）");

    emit logMessage(QStringLiteral("[断开] %1 —— %2").arg(m_peerInfo, reasonText));
    emit finished(this);
}

void ClientTask::processLine(const QByteArray &line)
{
    QJsonObject obj;
    QString error;
    if (!ChatProtocol::decodeLine(line, obj, &error)) {
        postMessage(ChatProtocol::errorMessage(QStringLiteral("JSON 解析失败：%1").arg(error)));
        return;
    }

    const QString type = obj.value(QStringLiteral("type")).toString();

    if (type == QLatin1String("login")) {
        if (isLoggedIn())
            return;
        const QString name = obj.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty() || name.size() > 16) {
            postMessage(ChatProtocol::errorMessage(QStringLiteral("昵称长度需为 1~16 个字符")));
            return;
        }
        emit loginRequested(this, name);
        return;
    }

    if (!isLoggedIn()) {
        postMessage(ChatProtocol::errorMessage(QStringLiteral("请先登录")));
        return;
    }

    if (type == QLatin1String("chat")) {
        const QString text = obj.value(QStringLiteral("text")).toString().trimmed();
        if (!text.isEmpty())
            emit chatReceived(this, text.left(1000));
    } else if (type == QLatin1String("private")) {
        const QString to = obj.value(QStringLiteral("to")).toString().trimmed();
        const QString text = obj.value(QStringLiteral("text")).toString().trimmed();
        if (!to.isEmpty() && !text.isEmpty())
            emit privateReceived(this, to, text.left(1000));
    } else if (type == QLatin1String("logout")) {
        requestStop(StopByClient);
        emit logoutRequested(this);
    } else if (type == QLatin1String("pong")) {
        // 心跳应答，touch() 已在读到数据时刷新
    }
}

void ClientTask::flushOutbox(QTcpSocket *socket)
{
    QMutexLocker locker(&m_mutex);
    while (!m_outbox.isEmpty() && socket->state() == QAbstractSocket::ConnectedState)
        socket->write(m_outbox.dequeue());
    if (m_droppedCount > 0) {
        const int dropped = m_droppedCount;
        m_droppedCount = 0;
        locker.unlock();
        emit logMessage(QStringLiteral("[警告] %1 接收过慢，丢弃 %2 条消息")
                            .arg(m_peerInfo)
                            .arg(dropped));
    }
}

void ClientTask::postMessage(const QJsonObject &message)
{
    const QByteArray data = ChatProtocol::encode(message);
    QMutexLocker locker(&m_mutex);
    if (m_outbox.size() >= 2000) {          // 保护服务器内存，防止慢客户端把队列撑爆
        ++m_droppedCount;
        return;
    }
    m_outbox.enqueue(data);
}

void ClientTask::requestStop(int reason)
{
    m_stop.storeRelaxed(reason > 0 ? reason : 1);
}

void ClientTask::setLoggedIn(const QString &userName)
{
    QMutexLocker locker(&m_mutex);
    m_userName = userName;
    m_loggedIn.storeRelaxed(userName.isEmpty() ? 0 : 1);
}

void ClientTask::touch()
{
    m_lastActive.storeRelaxed(QDateTime::currentMSecsSinceEpoch());
}

QString ClientTask::userName() const
{
    QMutexLocker locker(&m_mutex);
    return m_userName;
}

QString ClientTask::peerInfo() const
{
    return m_peerInfo;
}

bool ClientTask::isLoggedIn() const
{
    return m_loggedIn.loadRelaxed() != 0;
}