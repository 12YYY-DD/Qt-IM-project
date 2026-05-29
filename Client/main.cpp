#include "client.h"
#include "index.h"

#include <QApplication>

struct ABC{
    int a,b,c[];
};

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);//初始化
    Client::getinstance().show();//调用对象创建展示窗口
    return a.exec();//循环事件
}
