#include "fileservice.h"
#include "mytcpsocket.h"
#include "server.h"
#include "chatservice.h"
#include "operatedb.h"
#include "../filewire.h"

#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QRegularExpression>
#include <QSqlQuery>
#include <QUuid>

namespace {
QString storageRoot()
{
    return QDir(Server::getinstance().m_strRootPath).absolutePath();
}

QString privateStorage()
{
    return storageRoot() + ".transfers";
}

bool isLink(const QFileInfo &info)
{
    return info.isSymLink() || info.isJunction();
}
}

FileService::FileService(MyTcpSocket &connection) : socket(connection) {}

bool FileService::initialize()
{
    QSqlQuery query;
    return query.exec("CREATE TABLE IF NOT EXISTS im_file_shares ("
                      "message_id BIGINT PRIMARY KEY, snapshot CHAR(36) NOT NULL UNIQUE,"
                      "name VARCHAR(255) NOT NULL, size BIGINT NOT NULL,"
                      "FOREIGN KEY(message_id) REFERENCES im_messages(id)"
                      ") ENGINE=InnoDB DEFAULT CHARSET=utf8mb4");
}

bool FileService::validName(const QString &name)
{
    static const QRegularExpression forbidden(QStringLiteral("[<>:\"/\\\\|?*\\x00-\\x1f]"));
    static const QRegularExpression reserved(
        QStringLiteral("^(CON|PRN|AUX|NUL|COM[1-9¹²³]|LPT[1-9¹²³]) *(\\.|$)"),
        QRegularExpression::CaseInsensitiveOption);
    return !name.isEmpty() && name.size() <= 255 && !name.endsWith('.') && !name.endsWith(' ')
           && !name.contains(forbidden) && !name.contains(reserved);
}

bool FileService::ensureHome(const QString &account)
{
    if (!validName(account))
        return false;
    const QString home = QDir(storageRoot()).filePath(account);
    return !isLink(QFileInfo(home)) && QDir().mkpath(home);
}

QString FileService::resolve(const QString &relative, bool allowNew) const
{
    const QString account = socket.m_strLoginName;
    if (!validName(account))
        return {};
    QString path = QDir(storageRoot()).filePath(account);
    const QFileInfo home(path);
    if (!home.isDir() || isLink(home) ||
        QFileInfo(home.canonicalFilePath()).fileName().compare(account, Qt::CaseInsensitive) != 0)
        return {};
    if (relative.isEmpty())
        return allowNew ? QString() : path;
    const auto parts = relative.split('/');
    for (qsizetype i = 0; i < parts.size(); ++i) {
        if (!validName(parts[i]))
            return {};
        path += '/' + parts[i];
        const QFileInfo info(path);
        const bool last = i == parts.size() - 1;
        if (isLink(info) || (!last && !info.isDir()) || (last && !allowNew && !info.exists()))
            return {};
    }
    return path;
}

void FileService::error(unsigned operation, const QString &reason, const QString &token)
{
    socket.sendMsg(FileWire::control(FileWire::Error, {{"operation",int(operation)},{"reason",reason},{"token",token}}));
}

void FileService::handle(const PDU *packet)
{
    using namespace FileWire;
    if (socket.m_strLoginName.isEmpty()) {
        error(packet->uiType, "请先登录");
        return;
    }
    const auto request = packet->uiType == UploadData ? QJsonObject() : ChatWire::decode(packet);
    switch (packet->uiType) {
    case List: list(request.value("path").toString()); break;
    case MakeDirectory:
    case Remove:
    case Rename: change(packet->uiType, request); break;
    case UploadStart: uploadStart(request); break;
    case UploadData: uploadData(packet); break;
    case UploadFinish: uploadFinish(request); break;
    case DownloadStart: downloadStart(request); break;
    case DownloadNext: downloadNext(); break;
    case Cancel:
        upload.reset();
        download.close();
        socket.sendMsg(control(Cancelled));
        break;
    case Share: share(request); break;
    }
}

void FileService::list(const QString &directory)
{
    const QString path = resolve(directory);
    if (!QFileInfo(path).isDir()) {
        error(FileWire::List, "目录不存在或无权访问");
        return;
    }
    QJsonArray entries;
    const auto files = QDir(path).entryInfoList(QDir::Dirs | QDir::Files | QDir::NoDotAndDotDot,
                                                QDir::DirsFirst | QDir::Name);
    for (const auto &file : files) {
        if (!isLink(file) && validName(file.fileName()))
            entries.append(QJsonObject{{"name",file.fileName()},{"directory",file.isDir()}});
    }
    socket.sendMsg(FileWire::control(FileWire::Listing, {{"path",directory},{"entries",entries}}));
}

void FileService::change(unsigned type, const QJsonObject &request)
{
    using namespace FileWire;
    const QString relative = request.value("path").toString();
    bool ok = false;
    if (!relative.isEmpty()) {
        const QString path = resolve(relative, type == MakeDirectory);
        if (!path.isEmpty()) {
            const QFileInfo info(path);
            if (type == MakeDirectory)
                ok = QDir().mkdir(path);
            else if (type == Remove)
                ok = info.isDir() ? QDir(path).removeRecursively() : QFile::remove(path);
            else {
                const QString name = request.value("name").toString();
                const QString target = info.dir().filePath(name);
                ok = validName(name) && !QFileInfo::exists(target) &&
                     !isLink(QFileInfo(target)) && info.dir().rename(info.fileName(), name);
            }
        }
    }
    if (ok)
        socket.sendMsg(control(Changed));
    else
        error(type, "操作失败。请检查目录、名称和同名文件");
}

void FileService::uploadStart(const QJsonObject &request)
{
    using namespace FileWire;
    if (upload || download.isOpen()) {
        error(UploadStart, "已有文件正在传输");
        return;
    }
    bool sizeOk = false;
    const qint64 size = request.value("size").toString().toLongLong(&sizeOk);
    const QString target = resolve(request.value("path").toString(), true);
    if (target.isEmpty() || !sizeOk || size < 0) {
        error(UploadStart, "上传名称、目录或大小无效");
        return;
    }
    if (QFileInfo::exists(target)) {
        socket.sendMsg(control(Error, {{"operation",int(UploadStart)},{"conflict",true},
                                       {"reason","该目录中已有同名文件"}}));
        return;
    }
    const QString directory = privateStorage() + "/uploads";
    if (isLink(QFileInfo(privateStorage())) || isLink(QFileInfo(directory)) || !QDir().mkpath(directory)) {
        error(UploadStart, "无法建立临时上传目录");
        return;
    }
    auto temporary = std::make_unique<QTemporaryFile>(directory + "/upload-XXXXXX");
    if (!temporary->open()) {
        error(UploadStart, "无法打开临时上传文件");
        return;
    }
    upload = std::move(temporary);
    uploadTarget = target;
    uploadSize = size;
    uploaded = 0;
    uploadHash.reset();
    socket.sendMsg(control(UploadReady));
}

void FileService::uploadData(const PDU *packet)
{
    using namespace FileWire;
    const qint64 size = packet->uiMsgLen;
    if (!upload || size <= 0 || size > chunkSize || size > uploadSize - uploaded ||
        upload->write(packet->caMsg, size) != size) {
        upload.reset();
        error(UploadData, "上传数据或磁盘写入失败");
        return;
    }
    uploadHash.addData(QByteArrayView(packet->caMsg, size));
    uploaded += size;
    socket.sendMsg(control(UploadProgress, {{"size",QString::number(uploaded)}}));
}

void FileService::uploadFinish(const QJsonObject &request)
{
    using namespace FileWire;
    if (!upload || uploaded != uploadSize || uploadHash.result().toHex() != request.value("hash").toString().toLatin1()
        || !upload->flush() || !upload->rename(uploadTarget)) {
        upload.reset();
        error(UploadFinish, "文件校验或保存失败，请检查是否存在同名文件");
        return;
    }
    upload->setAutoRemove(false);
    upload.reset();
    socket.sendMsg(control(Uploaded));
}

void FileService::downloadStart(const QJsonObject &request)
{
    using namespace FileWire;
    if (upload || download.isOpen()) {
        error(DownloadStart, "已有文件正在传输");
        return;
    }
    QString path;
    const QString id = request.value("id").toString();
    if (id.isEmpty()) {
        path = resolve(request.value("path").toString());
    } else {
        QSqlQuery query;
        query.prepare("SELECT f.snapshot,m.sender,m.recipient FROM im_file_shares f JOIN im_messages m ON m.id=f.message_id "
                      "WHERE f.message_id=? AND (m.sender=? OR m.recipient=?)");
        query.addBindValue(id.toLongLong());
        query.addBindValue(socket.m_strLoginName);
        query.addBindValue(socket.m_strLoginName);
        if (query.exec() && query.next()) {
            const QString snapshot = query.value(0).toString();
            const QString owner = socket.m_strLoginName;
            const QString peer = query.value(query.value(1).toString() == owner ? 2 : 1).toString();
            if (!QUuid(snapshot).isNull() && operateDB::getInstance().canAccessConversation(owner, peer))
                path = privateStorage() + "/shared/" + snapshot;
        }
    }
    const QFileInfo info(path);
    download.setFileName(path);
    if (!info.isFile() || isLink(info) || !download.open(QIODevice::ReadOnly)) {
        error(DownloadStart, "文件不存在或无权下载");
        return;
    }
    downloadSize = download.size();
    downloaded = 0;
    downloadHash.reset();
    socket.sendMsg(control(DownloadReady, {{"size",QString::number(downloadSize)}}));
}

void FileService::downloadNext()
{
    using namespace FileWire;
    if (!download.isOpen()) {
        error(DownloadNext, "下载会话已经结束");
        return;
    }
    if (downloaded == downloadSize) {
        download.close();
        socket.sendMsg(control(DownloadFinished, {{"hash",QString::fromLatin1(downloadHash.result().toHex())}}));
        return;
    }
    const QByteArray block = download.read(qMin(chunkSize, downloadSize - downloaded));
    if (block.isEmpty()) {
        download.close();
        error(DownloadNext, "服务端读取文件失败");
        return;
    }
    downloaded += block.size();
    downloadHash.addData(block);
    socket.sendMsg(chunk(DownloadData, block));
}

void FileService::share(const QJsonObject &request)
{
    using namespace FileWire;
    const QString peer = request.value("to").toString();
    const QString token = request.value("token").toString();
    if (QUuid(token).isNull() || peer == socket.m_strLoginName) {
        error(Share, "分享请求无效", token);
        return;
    }
    const auto existing = ChatService::sharedMessage(socket, token);
    if (!existing.isEmpty()) {
        ChatService::deliver(socket, existing);
        socket.sendMsg(control(Shared));
        return;
    }
    if (request.value("receiptOnly").toBool()) {
        error(Share, "未找到已完成的分享。请重新选择要分享的文件。", token);
        return;
    }
    const QFileInfo source(resolve(request.value("path").toString()));
    if (!operateDB::getInstance().canSend(socket.m_strLoginName, peer, request.value("epoch").toString())) {
        error(Share, "对方暂时不是你的好友，或发送时的好友关系已经结束", token);
        return;
    }
    if (!source.isFile()) {
        error(Share, "请选择自己的文件", token);
        return;
    }
    const QString directory = privateStorage() + "/shared";
    if (isLink(QFileInfo(privateStorage())) || isLink(QFileInfo(directory)) || !QDir().mkpath(directory)) {
        error(Share, "无法建立分享存储目录", token);
        return;
    }
    const QString snapshot = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString destination = directory + "/" + snapshot;
    if (!QFile::copy(source.absoluteFilePath(), destination)) {
        error(Share, "无法保存分享时的文件版本", token);
        return;
    }
    const auto row = ChatService::saveShare(socket, peer, token, snapshot, source.fileName(), QFileInfo(destination).size());
    if (row.isEmpty()) {
        QFile::remove(destination);
        error(Share, "无法保存分享记录", token);
        return;
    }
    ChatService::deliver(socket, row);
    socket.sendMsg(control(Shared));
}
