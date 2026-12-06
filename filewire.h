#pragma once

#include "chatwire.h"

namespace FileWire {
enum Type : unsigned {
    List = 200, MakeDirectory, Remove, Rename, UploadStart, UploadData, UploadFinish,
    DownloadStart, DownloadNext, Cancel, Share,
    Listing, Changed, UploadReady, UploadProgress, Uploaded,
    DownloadReady, DownloadData, DownloadFinished, Shared, Cancelled, Error
};

constexpr qint64 chunkSize = 128 * 1024;

inline PDU *control(Type type, const QJsonObject &data = {})
{
    return ChatWire::packet(static_cast<ChatWire::Type>(type), data);
}

inline PDU *chunk(Type type, const QByteArray &bytes)
{
    auto *packet = mkPDU(uint(bytes.size()));
    packet->uiType = type;
    std::memcpy(packet->caMsg, bytes.constData(), bytes.size());
    return packet;
}
}
