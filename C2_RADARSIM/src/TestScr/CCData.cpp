#include "CCData.h"
#include "ast/AsterixConsts.h"

CC_Data::CC_Data() {}

CC_Data::~CC_Data() {
    Clear();
}

void CC_Data::Clear() {
    for (size_t i = 0; i < m_queue.size(); ++i) {
        delete m_queue[i];
    }
    m_queue.clear();
}

void CC_Data::PushTail(C2_Data* pData) {
    if (!pData) return;
    if (m_queue.size() >= ast::MAX_DATA_QUEUE) {
        // Drop oldest to avoid memory blowup
        C2_Data* pOld = m_queue.front();
        m_queue.pop_front();
        delete pOld;
    }
    m_queue.push_back(pData);
}

C2_Data* CC_Data::PopHead() {
    if (m_queue.empty()) return nullptr;
    C2_Data* pData = m_queue.front();
    m_queue.pop_front();
    return pData;
}
