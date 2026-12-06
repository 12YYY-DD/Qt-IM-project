#pragma once
#include "protocol.h"

class ResHandler
{
public:
    void regist(const PDU *packet);
    void login(const PDU *packet);
    void onlineuser(const PDU *packet);
};
