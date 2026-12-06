#pragma once

#include <QJsonDocument>
#include <QJsonObject>
#include <cstring>

// Each executable includes its existing PDU definition before this header.
// Keep the original packet numbers stable for file and friend operations.
namespace ChatWire {
enum Type : unsigned {
    Send = 100, Sync, Received, Read, Message, NextPage, Error, SyncDone, Receipt
};

inline PDU *packet(Type type, const QJsonObject &object = {})
{
    const QByteArray json = QJsonDocument(object).toJson(QJsonDocument::Compact);
    PDU *p = mkPDU(uint(json.size() + 1));
    p->uiType = type;
    std::memcpy(p->caMsg, json.constData(), json.size());
    return p;
}

inline QJsonObject decode(const PDU *p)
{
    qsizetype size = p->uiMsgLen;
    if (size && p->caMsg[size - 1] == 0)
        --size;
    return QJsonDocument::fromJson(QByteArray::fromRawData(p->caMsg, size)).object();
}
}
