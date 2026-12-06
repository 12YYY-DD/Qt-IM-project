#include "operatedb.h"
#include "chatservice.h"
#include "fileservice.h"
#include "server.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    auto &db = operateDB::getInstance();
    if (!db.connect() || !db.initialize() || !ChatService::initialize() || !FileService::initialize()) {
        qCritical("Could not initialize message and file storage");
        return 1;
    }
    Server::getinstance();
    //w.show();
    return a.exec();
}
