#pragma once
#include "stdafx.h"
#include "CData.h"
#include <deque>

class CC_Data {
public:
    CC_Data();
    ~CC_Data();

    void Clear();
    void PushTail(C2_Data* pData);
    C2_Data* PopHead();
    size_t GetCount() const { return m_queue.size(); }

private:
    std::deque<C2_Data*> m_queue;
};
