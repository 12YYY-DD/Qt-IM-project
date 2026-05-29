#ifndef RESHANDLER_H
#define RESHANDLER_H

#include "protocol.h"



class ResHandler
{
public:
    PDU* pdu;
    void regist();
    void login();
    void finduser();
    void onlineuser();
    void flushfriend();
    void addfriend();
    void delfriend();
    void chat();
    void addfriendresend();
    void addfriendagree();
    void createmkdir();
    void flushfile();
    void delfile();
    void rename();
    void uploadfileinit();
    void uploadfilefinish();
    void uploadfileerror();
    ResHandler();
};

#endif // RESHANDLER_H
