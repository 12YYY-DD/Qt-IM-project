#pragma once
#include "protocol.h"
#include <QString>

class Msghandler
{
public:
    const PDU *pdu = nullptr;
    PDU *regist();
    PDU *login(QString &name);
};
