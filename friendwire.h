#pragma once
#include "chatwire.h"

namespace FriendWire {
enum Type : unsigned {
    List = 300, Search, Apply, Decide, Remove, State, Result, Ping, Pong
};

inline PDU *packet(Type type, const QJsonObject &data = {})
{
    return ChatWire::packet(static_cast<ChatWire::Type>(type), data);
}
}
