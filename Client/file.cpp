#include "file.h"
#include "protocol.h"
#include "ui_file.h"
#include "client.h"

#include <QDir>
#include "uploader.h"
#include <QFileDialog>
#include <QFileInfo>
#include <QInputDialog>
#include <QMessageBox>
File::File(QWidget *parent) :
    QWidget(parent),
    ui(new Ui::File)
{
    ui->setupUi(this);
    QString rawUserPath = QString("%1/%2").arg(Client::getinstance().m_strRootPath).arg(Client::getinstance().m_strLoginName);
    m_strUserPath = QDir::cleanPath(QDir(rawUserPath).absolutePath());
    m_strCurPath = m_strUserPath;
    m_iUploadFileSize = 0;
    flushFile();
}

File::~File()
{
    delete ui;
}

void File::updateFileList(QList<FileInfo *> pFileList)
{
    foreach(FileInfo* pFileInfo,m_pFileInfoList)
    {
        delete  pFileInfo;
    }
    m_pFileInfoList=pFileList;
    ui->listWidget->clear();
    ui->listWidget->clearSelection();
    ui->listWidget->setCurrentRow(-1);
    foreach(FileInfo* pFileInfo,pFileList)
    {
        QListWidgetItem* pItem=new QListWidgetItem;
        if(pFileInfo->uiType==0)
        {
            pItem->setIcon(QIcon(QPixmap(":/dir.png")));
        }
        else if(pFileInfo->uiType==1)
        {
            pItem->setIcon(QIcon(QPixmap(":/file.png")));
        }
        pItem->setText(pFileInfo->caName);
        qDebug()<<"pFileInfo->caName"<<pFileInfo->caName;
        ui->listWidget->addItem(pItem);
    }
}

void File::flushFile()
{
    PDU* pdu=mkPDU(m_strCurPath.toStdString().size()+1);
    pdu->uiType=ENUM_MSG_TYPE_FLUSHFILE_REQUEST;
    memcpy(pdu->caMsg,m_strCurPath.toStdString().c_str(),m_strCurPath.toStdString().size());
    Client::getinstance().sendMsg(pdu);
}



void File::on_mkDir_PB_clicked()
{
    QString fileName=QInputDialog::getText(this,"新建文件夹","文件夹名：");

    if(fileName.isEmpty()||fileName.toStdString().size()>32)
    {
        QMessageBox::information(this,"提示","文件名非法");
        return;
    }
    PDU* pdu=mkPDU(m_strCurPath.size()+1);
     pdu->uiType=ENUM_MSG_TYPE_CREATEFILE_REQUEST;
    memcpy(pdu->caData,fileName.toStdString().c_str(),32);
    memcpy(pdu->caMsg,m_strCurPath.toStdString().c_str(),m_strCurPath.size()+1);
    Client::getinstance().sendMsg(pdu);
}

void File::on_flush_PB_clicked()
{
    flushFile();
}



void File::on_delfile_PB_clicked()
{
    QListWidgetItem* pItem=ui->listWidget->currentItem();
    if(!pItem)
    {
        return;
    }
    int ret = QMessageBox::question(this,"删除文件",QString("是否删除文件%1").arg(pItem->text()));
    if(ret!=QMessageBox::Yes)
    {
        return;
    }
    QString strPath=QString("%1/%2").arg(m_strCurPath).arg(pItem->text());
    PDU* pdu=mkPDU(strPath.toStdString().size()+1);
    pdu->uiType=ENUM_MSG_TYPE_DELFILE_REQUEST;
    memcpy(pdu->caMsg,strPath.toStdString().c_str(),strPath.toStdString().size()+1);
    foreach(FileInfo* pFileInfo,m_pFileInfoList)
    {
        if(pItem->text()==pFileInfo->caName)
        {
            memcpy(pdu->caData,&pFileInfo->uiType,sizeof(uint));
            qDebug()<<"pFileInfo->uiType"<<pFileInfo->uiType;
        }
    }
    Client::getinstance().sendMsg(pdu);
}

void File::on_rename_PB_clicked()
{
    QListWidgetItem* pItem = ui->listWidget->currentItem();
    if(!pItem)
    {
        return;
    }
    QString oldFileName = pItem->text();
    QString newFileName=QInputDialog::getText(this,"修改文件名","新文件名：");
    if (newFileName.isEmpty() || newFileName.size() > 32)
    {
        QMessageBox::warning(this, "重命名失败","文件名不能超过32");
        return;
    }
    QString oldFilePath = QString("%1/%2").arg(m_strCurPath).arg(oldFileName);
    PDU* pdu=mkPDU(oldFilePath.toStdString().size()+1);
    pdu->uiType=ENUM_MSG_TYPE_RENAME_REQUEST;
    memcpy(pdu->caMsg,oldFilePath.toStdString().c_str(),oldFilePath.toStdString().size()+1);
    memcpy(pdu->caData,oldFileName.toStdString().c_str(),32);
    memcpy(pdu->caData+32,newFileName.toStdString().c_str(),32);
    Client::getinstance().sendMsg(pdu);
}

void File::on_return__PB_clicked()
{
    QString curPath = QDir::cleanPath(m_strCurPath);
    QString userRoot = QDir::cleanPath(m_strUserPath);
    if(curPath == userRoot)
    {
        QMessageBox::information(this, "提示", "已经是用户顶层目录了");
        return;
    }

    QDir dir(curPath);
    if(dir.cdUp())
    {
        QString parentPath = QDir::cleanPath(dir.absolutePath());
        if(parentPath == userRoot || parentPath.startsWith(userRoot + "/"))
        {
            m_strCurPath = parentPath;
            flushFile();
        }
        else
        {
            m_strCurPath = userRoot;
            flushFile();
        }
    }
}

void File::on_listWidget_itemDoubleClicked(QListWidgetItem *item)
{
     foreach(FileInfo* pFileInfo,m_pFileInfoList)
     {
         if(item->text()==pFileInfo->caName&&pFileInfo->uiType!=0)
         {
             return;
         }
     }
     m_strCurPath = QDir::cleanPath(QDir(m_strCurPath).absoluteFilePath(item->text()));
     flushFile();
}

void File::on_upload_PB_clicked()
{
    QString filePath = QFileDialog::getOpenFileName(this, "选择上传文件");
    if(filePath.isEmpty())
    {
        return;
    }

    QFileInfo fileInfo(filePath);
    if(fileInfo.fileName().toUtf8().size() > 31)
    {
        QMessageBox::warning(this, "上传失败", "文件名长度不能超过31字节");
        return;
    }

    m_strUploadFilePath = filePath;
    m_iUploadFileSize = fileInfo.size();

    PDU* pdu = mkPDU(m_strCurPath.toStdString().size() + 1);
    pdu->uiType = ENUM_MSG_TYPE_UPLOADFILE_INIT_REQUEST;
    memcpy(pdu->caData, fileInfo.fileName().toUtf8().constData(), 32);
    memcpy(pdu->caData + 32, &m_iUploadFileSize, sizeof(qint64));
    memcpy(pdu->caMsg, m_strCurPath.toStdString().c_str(), m_strCurPath.toStdString().size() + 1);
    Client::getinstance().sendMsg(pdu);
}

void File::uploadFile()
{
    Uploader *uploader = new Uploader(m_strUploadFilePath, m_strCurPath);
    // connect send signal to socket writer (queued connection)
    connect(uploader, &Uploader::sendPdu, &Client::getinstance(), &Client::sendMsg);
    connect(uploader, &Uploader::uploadError, this, &File::onUploadError);
    connect(uploader, &Uploader::uploadFinished, this, [this]() {
        QString curPath = this->m_strCurPath;
        PDU* refreshPdu = mkPDU(curPath.toStdString().size() + 1);
        refreshPdu->uiType = ENUM_MSG_TYPE_FLUSHFILE_REQUEST;
        memcpy(refreshPdu->caMsg, curPath.toStdString().c_str(), curPath.toStdString().size() + 1);
        Client::getinstance().sendMsg(refreshPdu);
    });

    uploader->start();
}

void File::onUploadError(const QString &err)
{
    qDebug() << "上传错误:" << err;
    QMessageBox::warning(this, "上传错误", err);
}
