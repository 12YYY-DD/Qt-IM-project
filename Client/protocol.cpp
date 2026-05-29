#include "protocol.h"
#include "stdlib.h"
#include<cstring>

PDU *mkPDU(uint uiMsgLen)//数据封装准备工作
{
    uint uiTotalLen=sizeof(PDU)+uiMsgLen;//整个PDU需要的内存大小包括结构体和消息长度
    PDU* pdu=(PDU*)malloc(uiTotalLen);//创建内存
    if(pdu==NULL)//没有分配到直接退出
    {
        exit(1);
    }
    memset(pdu,0,uiTotalLen);//分配的内存全部清零
    pdu->uiTotalLen=uiTotalLen;//初始化结构体成员
    pdu->uiMsgLen=uiMsgLen;
    return pdu;
}
