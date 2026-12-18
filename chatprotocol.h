#ifndef CHATPROTOCOL_H
#define CHATPROTOCOL_H

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>

/*
 * 聊天室通讯协议（服务器与客户端共用）
 *
 * 采用“一行一个 JSON 对象”的文本协议，以 '\n' 作为消息边界，
 * 一次 write 可以包含多条消息，一条消息也可能被拆成多个 TCP 报文，
 * 接收端必须先把数据放进缓冲区，再按 '\n' 逐行切分，从而解决 TCP 粘包/拆包。
 *
 * 客户端 -> 服务器：
 *   {"type":"login","name":"Alice"}
 *   {"type":"chat","text":"大家好"}
 *   {"type":"private","to":"Bob","text":"你好"}
 *   {"type":"logout"}
 *   {"type":"pong"}
 *
 * 服务器 -> 客户端：
 *   {"type":"login_ok","name":"Alice"}
 *   {"type":"login_fail","reason":"昵称已被占用"}
 *   {"type":"chat","from":"Alice","text":"大家好","time":"20:31:02"}
 *   {"type":"private","from":"Bob","to":"Alice","text":"你好","time":"20:31:05"}
 *   {"type":"system","text":"Alice 加入了聊天室","time":"20:31:02"}
 *   {"type":"userlist","users":["Alice","Bob"]}
 *   {"type":"error","text":"目标用户不存在"}
 *   {"type":"ping"}
 */
namespace ChatProtocol {

const quint16 DefaultPort = 8888;
const int MaxLineSize = 64 * 1024;      // 单行消息上限，超过则视为非法数据并断开

QByteArray encode(const QJsonObject &object);
bool decodeLine(const QByteArray &line, QJsonObject &object, QString *error = nullptr);

QString timeStamp();                    // "20:31:02"
QJsonObject systemMessage(const QString &text);
QJsonObject userListMessage(const QStringList &users);
QJsonObject errorMessage(const QString &text);
QJsonObject pingMessage();

} // namespace ChatProtocol

#endif // CHATPROTOCOL_H