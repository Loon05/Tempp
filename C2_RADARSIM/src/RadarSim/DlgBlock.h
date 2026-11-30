#pragma once
// DlgBlock.h - CDlgBlock: hien thi goi tin nhan/gui (hex) tu lnk::PacketLog - modeless.
// Cot: Thoi gian | Dir | IP:Port | Cat | Hex.
#include "Resource.h"
#include "link/LinkLog.h"

class CDlgBlock : public CDialogEx
{
public:
    CDlgBlock(lnk::PacketLog* packets, CWnd* pParent = nullptr);
    enum { IDD = IDD_BLOCK_DIALOG };

    void Refresh();

protected:
    virtual void DoDataExchange(CDataExchange* pDX) override;
    virtual BOOL OnInitDialog() override;
    virtual void OnCancel() override;
    afx_msg void OnTimer(UINT_PTR nIDEvent);
    afx_msg void OnDestroy();
    DECLARE_MESSAGE_MAP()

private:
    CListCtrl        m_list;
    lnk::PacketLog*  m_packets;
    uint64_t         m_shown = 0;      // so ban ghi da hien (theo TotalAdded)
};
