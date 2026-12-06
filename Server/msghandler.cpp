#include "msghandler.h"
#include "operatedb.h"
#include "mytcpserver.h"
#include "fileservice.h"

namespace {
QString field(const char *data)
{
    return QString::fromUtf8(QByteArray(data, 32).split('\0').first());
}
}

PDU *Msghandler::regist()
{
    const auto name = field(pdu->caData);
    const auto password = field(pdu->caData + 32);
    const bool ok = FileService::validName(name) && name == name.trimmed() && !password.isEmpty()
                    && operateDB::getInstance().handleRegist(name, password);
    PDU *reply = mkPDU();
    reply->uiType = ENUM_MSG_TYPE_REGIST_RESPOND;
    memcpy(reply->caData, &ok, sizeof(ok));
    return reply;
}

PDU *Msghandler::login(QString &name)
{
    QString account;
    const bool valid = operateDB::getInstance().handleLogin(field(pdu->caData), field(pdu->caData+32), account);
    const bool active = valid && MyTcpServer::getInstance().isOnline(account);
    const bool ok = valid && !active;
    PDU *reply = mkPDU();
    reply->uiType = ENUM_MSG_TYPE_LOGIN_RESPOND;
    memcpy(reply->caData, &ok, sizeof(ok));
    if (ok) {
        name = account;
        const auto canonical = name.toUtf8();
        memcpy(reply->caData + 1, canonical.constData(), qMin<qsizetype>(32, canonical.size()));
        FileService::ensureHome(name);
    }
    reply->caData[33] = active;
    return reply;
}
