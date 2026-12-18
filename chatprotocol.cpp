#include "chatprotocol.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>

namespace ChatProtocol {

QByteArray encode(const QJsonObject &object)
{
    QByteArray line = QJsonDocument(object).toJson(QJsonDocument::Compact);
    line.append('\n');
    return line;
}

bool decodeLine(const QByteArray &line, QJsonObject &object, QString *error)
{
    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(line, &parseError);
    if (parseError.error != QJsonParseError::NoError) {
        if (error)
            *error = parseError.errorString();
        return false;
    }
    if (!doc.isObject()) {
        if (error)
            *error = QStringLiteral("消息不是 JSON 对象");
        return false;
    }
    object = doc.object();
    return true;
}

QString timeStamp()
{
    return QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
}

QJsonObject systemMessage(const QString &text)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("system"));
    obj.insert(QStringLiteral("text"), text);
    obj.insert(QStringLiteral("time"), timeStamp());
    return obj;
}

QJsonObject userListMessage(const QStringList &users)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("userlist"));
    obj.insert(QStringLiteral("users"), QJsonArray::fromStringList(users));
    return obj;
}

QJsonObject errorMessage(const QString &text)
{
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("error"));
    obj.insert(QStringLiteral("text"), text);
    return obj;
}

QJsonObject pingMessage()
{
    QJsonObject obj;
    obj.insert(QStringLiteral("type"), QStringLiteral("ping"));
    return obj;
}

} // namespace ChatProtocol