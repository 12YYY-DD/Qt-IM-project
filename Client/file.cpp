#include "file.h"
#include "client.h"
#include "index.h"
#include "ui_file.h"
#include "../filewire.h"

#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QJsonArray>
#include <QMessageBox>
#include <QProgressDialog>

namespace {
void request(FileWire::Type type, const QJsonObject &data = {})
{
    auto &client = Client::getinstance();
    if (client.authenticated())
        client.sendMsg(FileWire::control(type, data));
    else
        client.notice("连接恢复后才能操作服务器文件。");
}

bool connected()
{
    return Client::getinstance().authenticated();
}
}

File::File(QWidget *parent) : QWidget(parent), ui(new Ui::File),
    progress(new QProgressDialog(this))
{
    ui->setupUi(this);
    progress->setRange(0, 100);
    progress->setMinimumDuration(0);
    progress->setCancelButtonText("取消");
    progress->setAutoClose(false);
    progress->setAutoReset(false);
    connect(progress, &QProgressDialog::canceled, this, &File::cancel);
}

File::~File()
{
    delete ui;
}

QString File::itemPath(const QString &name) const
{
    return currentDirectory.isEmpty() ? name : currentDirectory + '/' + name;
}

void File::requestDirectory(const QString &path)
{
    requestedDirectory = path;
    request(FileWire::List, {{"path",path}});
}

void File::flushFile()
{
    requestDirectory(currentDirectory);
}

void File::on_flush_PB_clicked()
{
    flushFile();
}

void File::on_mkDir_PB_clicked()
{
    const QString name = QInputDialog::getText(this, "新建文件夹", "文件夹名");
    if (!name.isEmpty())
        request(FileWire::MakeDirectory, {{"path",itemPath(name)}});
}

void File::on_delfile_PB_clicked()
{
    auto *item = ui->listWidget->currentItem();
    if (!item)
        return;
    const QString name = item->text();
    const QString path = itemPath(name);
    if (QMessageBox::question(this, "删除", QString("确定删除 %1？").arg(name)) == QMessageBox::Yes)
        request(FileWire::Remove, {{"path",path}});
}

void File::on_rename_PB_clicked()
{
    auto *item = ui->listWidget->currentItem();
    if (!item)
        return;
    const QString previous = item->text();
    const QString path = itemPath(previous);
    const QString name = QInputDialog::getText(this, "重命名", "新名称", QLineEdit::Normal, previous);
    if (!name.isEmpty() && name != previous)
        request(FileWire::Rename, {{"path",path},{"name",name}});
}

void File::on_return__PB_clicked()
{
    if (!currentDirectory.isEmpty())
        requestDirectory(currentDirectory.left(qMax<qsizetype>(0, currentDirectory.lastIndexOf('/'))));
}

void File::on_listWidget_itemDoubleClicked(QListWidgetItem *item)
{
    if (item->data(Qt::UserRole).toBool())
        requestDirectory(itemPath(item->text()));
}

void File::on_upload_PB_clicked()
{
    if (transfer != Transfer::Idle || !connected()) {
        notice("请等待当前传输结束，或重新连接服务端");
        return;
    }
    const QString path = QFileDialog::getOpenFileName(this, "选择上传文件");
    if (!path.isEmpty())
        startUpload(path, currentDirectory, QFileInfo(path).fileName());
}

void File::startUpload(const QString &path, const QString &directory, const QString &name)
{
    if (transfer != Transfer::Idle || !connected())
        return;
    if (name.contains('/') || name.contains('\\')) {
        notice("文件名不能含有路径分隔符");
        return;
    }
    source.setFileName(path);
    if (!source.open(QIODevice::ReadOnly)) {
        notice("无法读取本机文件");
        return;
    }
    transfer = Transfer::Upload;
    uploadDirectory = directory;
    expected = source.size();
    processed = 0;
    hash.reset();
    showProgress("正在上传 " + name);
    request(FileWire::UploadStart, {{"path",directory.isEmpty() ? name : directory+'/'+name},
                                    {"size",QString::number(expected)}});
}

void File::sendUploadBlock()
{
    if (processed == expected) {
        request(FileWire::UploadFinish, {{"hash",QString::fromLatin1(hash.result().toHex())}});
        return;
    }
    const auto data = source.read(qMin(FileWire::chunkSize, expected - processed));
    if (data.isEmpty()) {
        cancel();
        notice("读取本机文件失败");
        return;
    }
    processed += data.size();
    hash.addData(data);
    Client::getinstance().sendMsg(FileWire::chunk(FileWire::UploadData, data));
}

void File::on_download_PB_clicked()
{
    auto *item = ui->listWidget->currentItem();
    if (item && !item->data(Qt::UserRole).toBool())
        startDownload({{"path",itemPath(item->text())}}, item->text());
    else
        notice("请先选择一个文件");
}

void File::downloadShared(const QString &id, const QString &name)
{
    startDownload({{"id",id}}, name);
}

void File::startDownload(const QJsonObject &params, const QString &name)
{
    if (transfer != Transfer::Idle || !connected()) {
        notice("请等待当前传输结束，或重新连接服务端");
        return;
    }
    const QString path = QFileDialog::getSaveFileName(this, "另存为", name);
    if (path.isEmpty() || !connected() || transfer != Transfer::Idle)
        return;
    destination = std::make_unique<QSaveFile>(path);
    if (!destination->open(QIODevice::WriteOnly)) {
        destination.reset();
        notice("无法写入保存位置");
        return;
    }
    expected = processed = 0;
    hash.reset();
    transfer = Transfer::Download;
    showProgress("正在下载 " + name);
    request(FileWire::DownloadStart, params);
}

void File::on_share_PB_clicked()
{
    if (!connected()) {
        notice("连接恢复后才能分享当前文件版本。");
        return;
    }
    auto *item = ui->listWidget->currentItem();
    if (!item || item->data(Qt::UserRole).toBool()) {
        notice("请先选择一个文件");
        return;
    }
    const QString path = itemPath(item->text());
    const auto friends = Index::getinstance().getFriend()->friendNames();
    if (friends.isEmpty()) {
        notice("好友列表为空");
        return;
    }
    bool confirmed = false;
    const QString peer = QInputDialog::getItem(this, "分享文件", "选择一位好友", friends, 0, false, &confirmed);
    if (!confirmed)
        return;
    if (!connected()) {
        notice("连接恢复后才能分享当前文件版本。");
        return;
    }
    const auto epoch = Index::getinstance().getFriend()->activeEpoch(peer);
    if (epoch.isEmpty()) {
        notice("对方暂时不是你的好友。");
        return;
    }
    const auto draft = Client::getinstance().chatCache.enqueue(peer, QFileInfo(path).fileName(), epoch, path);
    if (draft.isEmpty()) {
        notice("无法保存分享任务");
        return;
    }
    request(FileWire::Share, draft);
}

void File::showProgress(const QString &label)
{
    progress->setLabelText(label);
    progress->setValue(0);
    progress->show();
}

void File::reset()
{
    transfer = Transfer::Idle;
    source.close();
    destination.reset();
    progress->reset();
    progress->hide();
}

void File::cancel()
{
    if (transfer == Transfer::Idle || transfer == Transfer::Cancelling)
        return;
    reset();
    if (connected()) {
        transfer = Transfer::Cancelling;
        request(FileWire::Cancel);
    }
}

void File::disconnected()
{
    if (transfer != Transfer::Idle) {
        reset();
        notice("与服务端的连接已断开，文件传输未完成");
    }
}

void File::notice(const QString &message, bool ok)
{
    auto *dialog = new QMessageBox(ok ? QMessageBox::Information : QMessageBox::Warning,
                                   "文件", message, QMessageBox::Ok, this);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
}

void File::handlePacket(const PDU *packet)
{
    using namespace FileWire;
    const unsigned type = packet->uiType;
    const auto data = type == DownloadData ? QJsonObject() : ChatWire::decode(packet);
    switch (type) {
    case Listing:
        if (data.value("path").toString() != requestedDirectory)
            break;
        currentDirectory = requestedDirectory;
        ui->listWidget->clear();
        for (const auto &entry : data.value("entries").toArray()) {
            const auto info = entry.toObject();
            const bool folder = info.value("directory").toBool();
            auto *item = new QListWidgetItem(QIcon(folder ? ":/dir.png" : ":/file.png"),
                                             info.value("name").toString(), ui->listWidget);
            item->setData(Qt::UserRole, folder);
        }
        break;
    case Changed: flushFile(); break;
    case UploadProgress:
        if (transfer == Transfer::Upload && expected)
            progress->setValue(int(100.0 * processed / expected));
        [[fallthrough]];
    case UploadReady:
        if (transfer == Transfer::Upload)
            sendUploadBlock();
        break;
    case Uploaded:
        if (transfer == Transfer::Upload) {
            reset();
            flushFile();
            notice("文件上传完成", true);
        }
        break;
    case DownloadReady:
        if (transfer == Transfer::Download) {
            expected = data.value("size").toString().toLongLong();
            request(DownloadNext);
        }
        break;
    case DownloadData:
        if (transfer == Transfer::Download) {
            const qint64 size = packet->uiMsgLen;
            if (size > expected - processed || destination->write(packet->caMsg,size) != size) {
                cancel();
                notice("下载数据或本机写入失败");
                break;
            }
            hash.addData(QByteArrayView(packet->caMsg,size));
            processed += size;
            progress->setValue(expected ? int(100.0 * processed / expected) : 0);
            request(DownloadNext);
        }
        break;
    case DownloadFinished:
        if (transfer == Transfer::Download) {
            const bool ok = processed == expected &&
                hash.result().toHex() == data.value("hash").toString().toLatin1() && destination->commit();
            reset();
            notice(ok ? "文件下载完成" : "下载校验或保存失败", ok);
        }
        break;
    case Shared: notice("文件已分享，可在聊天记录中查看", true); break;
    case Cancelled:
        if (transfer == Transfer::Cancelling)
            reset();
        break;
    case Error: {
        const auto op = data.value("operation").toInt();
        const bool uploadError = op == UploadStart || op == UploadData || op == UploadFinish;
        if ((uploadError || op == DownloadStart || op == DownloadNext) && transfer == Transfer::Cancelling)
            break;
        if (uploadError && transfer == Transfer::Upload && data.value("conflict").toBool()) {
            const QString file = source.fileName();
            const QString dir = uploadDirectory;
            reset();
            auto *dialog = new QInputDialog(this);
            dialog->setWindowTitle("上传文件已存在");
            dialog->setLabelText("请输入新文件名，或取消上传");
            dialog->setTextValue(QFileInfo(file).fileName());
            dialog->setAttribute(Qt::WA_DeleteOnClose);
            connect(dialog, &QInputDialog::textValueSelected, this, [this,file,dir](const QString &name) {
                if (!name.isEmpty()) startUpload(file,dir,name);
            });
            dialog->QDialog::open();
            break;
        }
        if (uploadError || op == DownloadStart || op == DownloadNext)
            reset();
        if (op == Share) {
            Client::getinstance().chatCache.reject(data.value("token").toString());
            auto *chat = Index::getinstance().getFriend()->getChat();
            if (chat->isVisible())
                chat->refresh(false);
        }
        notice(data.value("reason").toString());
        break;
    }
    }
}
