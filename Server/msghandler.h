#ifndef MSGHANDLER_H
#define MSGHANDLER_H

#include "protocol.h"

#include <QString>



class Msghandler
{
public:
    PDU* pdu;
    Msghandler();
    PDU* regist();
    PDU* login(QString &strName);
    PDU* finduser();
    PDU* onlineuser();
    PDU* flushfriend();
    PDU* addfriend();
    PDU* delfriend();
    PDU* chat();
    PDU* addfriendagree();
    PDU* createfile();
    PDU* flushfile();
    PDU* delfile();
    PDU* rename();
};

#endif // MSGHANDLER_H
