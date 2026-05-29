#include "operatedb.h"
#include "server.h"

#include <QApplication>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    operateDB::getInstance().connect();

    Server::getinstance();
    //w.show();
    return a.exec();
}
