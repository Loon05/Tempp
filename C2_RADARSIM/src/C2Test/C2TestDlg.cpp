#include "C2TestDlg.h"
#include "ast/Time128.h"
#include "ast/Util.h"
#include <cstdio>

BEGIN_MESSAGE_MAP(C2TestDlg, CDialogEx)
    ON_BN_CLICKED(IDC_START, &C2TestDlg::OnBnClickedStart)
    ON_BN_CLICKED(IDC_SEND, &C2TestDlg::OnBnClickedSend)
    ON_BN_CLICKED(IDC_CLEAR, &C2TestDlg::OnBnClickedClear)
    ON_BN_CLICKED(IDC_PING, &C2TestDlg::OnBnClickedPing)
    ON_BN_CLICKED(IDC_CHECK1, &C2TestDlg::OnBnClickedCheckViewStr)
    ON_BN_CLICKED(IDC_RADIO1, &C2TestDlg::OnBnClickedRadioMode)
    ON_BN_CLICKED(IDC_RADIO2, &C2TestDlg::OnBnClickedRadioMode)
    ON_WM_TIMER()
END_MESSAGE_MAP()

C2TestDlg::C2TestDlg(CWnd* pParent)
    : CDialogEx(IDD_C2TEST_DIALOG, pParent),
      m_session(this),
      m_fsm(false),
      m_timerId(0) {}

void C2TestDlg::DoDataExchange(CDataExchange* pDX) {
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_ADDR1, m_ipLoc);
    DDX_Control(pDX, IDC_ADDR2, m_ipRmt);
    DDX_Control(pDX, IDC_COMBO1, m_comboMsg);
    DDX_Control(pDX, IDC_LIST_SEND, m_listSend);
    DDX_Control(pDX, IDC_LIST_RECV, m_listRecv);
    DDX_Control(pDX, IDC_LIST_TRACKS, m_listTracks);
}

BOOL C2TestDlg::OnInitDialog() {
    CDialogEx::OnInitDialog();

    // Populate CAT 061 message types in combo box (exact 10 types)
    m_comboMsg.ResetContent();
    m_comboMsg.AddString(_T("0. REQ_CONNECT (0x11)"));
    m_comboMsg.AddString(_T("1. REQ_DISCONN (0x12)"));
    m_comboMsg.AddString(_T("2. ACK_CONNECT (0x13)"));
    m_comboMsg.AddString(_T("3. REJ_CONNECT (0x14)"));
    m_comboMsg.AddString(_T("4. ACK_DISCONN (0x15)"));
    m_comboMsg.AddString(_T("5. DEF_SERVICE (0x21)"));
    m_comboMsg.AddString(_T("6. TER_SERVICE (0x25)"));
    m_comboMsg.AddString(_T("7. ACK_SERVICE (0x26)"));
    m_comboMsg.AddString(_T("8. REJ_SERVICE (0x27)"));
    m_comboMsg.AddString(_T("9. ACK_TERSERV (0x2E)"));
    m_comboMsg.SetCurSel(0);

    // Initialize Receive list control columns
    m_listRecv.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_listRecv.InsertColumn(0, _T("Remote IP"), LVCFMT_LEFT, 95);
    m_listRecv.InsertColumn(1, _T("Rmt.Port"), LVCFMT_CENTER, 60);
    m_listRecv.InsertColumn(2, _T("Len"), LVCFMT_RIGHT, 45);
    m_listRecv.InsertColumn(3, _T("Data Block / Decoded Summary"), LVCFMT_LEFT, 440);

    // Initialize Tracks list control columns
    m_listTracks.SetExtendedStyle(LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    m_listTracks.InsertColumn(0, _T("Trk #"), LVCFMT_CENTER, 50);
    m_listTracks.InsertColumn(1, _T("Lat (deg)"), LVCFMT_RIGHT, 85);
    m_listTracks.InsertColumn(2, _T("Lon (deg)"), LVCFMT_RIGHT, 85);
    m_listTracks.InsertColumn(3, _T("Alt (m)"), LVCFMT_RIGHT, 60);
    m_listTracks.InsertColumn(4, _T("Speed (m/s)"), LVCFMT_RIGHT, 75);
    m_listTracks.InsertColumn(5, _T("Hdg (deg)"), LVCFMT_RIGHT, 70);
    m_listTracks.InsertColumn(6, _T("Status"), LVCFMT_CENTER, 70);
    m_listTracks.InsertColumn(7, _T("Time (UTC/Loc)"), LVCFMT_CENTER, 85);

    // Load config from TestInfo.bin
    m_local.LoadFile();
    LoadConfigToUi();
    UpdateUiState();

    return TRUE;
}

void C2TestDlg::OnCancel() {
    SaveUiToConfig();
    m_local.SaveFile();
    if (m_session.IsOpen()) {
        m_session.Close();
    }
    if (m_timerId != 0) {
        KillTimer(m_timerId);
        m_timerId = 0;
    }
    CDialogEx::OnCancel();
}

void C2TestDlg::LoadConfigToUi() {
    SetDlgItemInt(IDC_EDIT0, m_local.m_LocUid, FALSE);
    SetDlgItemInt(IDC_EDIT1, m_local.m_LocPort, FALSE);
    SetDlgItemInt(IDC_EDIT2, m_local.m_RmtPort, FALSE);

    m_ipLoc.SetAddress(m_local.m_LocAddr[0], m_local.m_LocAddr[1], m_local.m_LocAddr[2], m_local.m_LocAddr[3]);
    m_ipRmt.SetAddress(m_local.m_RmtAddr[0], m_local.m_RmtAddr[1], m_local.m_RmtAddr[2], m_local.m_RmtAddr[3]);

    bool isServer = (m_local.m_ModeApp & 0x10) != 0;
    CheckRadioButton(IDC_RADIO1, IDC_RADIO2, isServer ? IDC_RADIO2 : IDC_RADIO1);
    m_fsm = ast::SessionFsm(isServer);

    CheckDlgButton(IDC_CHECK1, m_local.m_ViewStr ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(IDC_CHECK_KEEPALIVE, m_local.m_AutoKeepAlive ? BST_CHECKED : BST_UNCHECKED);
    CheckDlgButton(IDC_CHECK_AUTOREPLY, m_local.m_AutoReply ? BST_CHECKED : BST_UNCHECKED);

    CString strScale;
    strScale.Format(_T("%.1f"), m_local.m_TimeScale);
    SetDlgItemText(IDC_EDIT_TIMESCALE, strScale);
}

void C2TestDlg::SaveUiToConfig() {
    m_local.m_LocUid = static_cast<uint8_t>(GetDlgItemInt(IDC_EDIT0, nullptr, FALSE));
    m_local.m_LocPort = static_cast<uint16_t>(GetDlgItemInt(IDC_EDIT1, nullptr, FALSE));
    m_local.m_RmtPort = static_cast<uint16_t>(GetDlgItemInt(IDC_EDIT2, nullptr, FALSE));

    m_ipLoc.GetAddress(m_local.m_LocAddr[0], m_local.m_LocAddr[1], m_local.m_LocAddr[2], m_local.m_LocAddr[3]);
    m_ipRmt.GetAddress(m_local.m_RmtAddr[0], m_local.m_RmtAddr[1], m_local.m_RmtAddr[2], m_local.m_RmtAddr[3]);

    bool isServer = (IsDlgButtonChecked(IDC_RADIO2) == BST_CHECKED);
    if (isServer) m_local.m_ModeApp |= 0x10;
    else          m_local.m_ModeApp &= ~0x10;

    m_local.m_ViewStr = (IsDlgButtonChecked(IDC_CHECK1) == BST_CHECKED) ? 1 : 0;
    m_local.m_AutoKeepAlive = (IsDlgButtonChecked(IDC_CHECK_KEEPALIVE) == BST_CHECKED);
    m_local.m_AutoReply = (IsDlgButtonChecked(IDC_CHECK_AUTOREPLY) == BST_CHECKED);

    CString strScale;
    GetDlgItemText(IDC_EDIT_TIMESCALE, strScale);
    double scale = _ttof(strScale);
    if (scale > 0.0) m_local.m_TimeScale = scale;
    m_fsm.SetTimeScale(m_local.m_TimeScale);
}

void C2TestDlg::UpdateUiState() {
    bool isRunning = m_session.IsOpen();
    GetDlgItem(IDC_EDIT0)->EnableWindow(!isRunning);
    GetDlgItem(IDC_EDIT1)->EnableWindow(!isRunning);
    m_ipLoc.EnableWindow(!isRunning);
    GetDlgItem(IDC_RADIO1)->EnableWindow(!isRunning);
    GetDlgItem(IDC_RADIO2)->EnableWindow(!isRunning);

    SetDlgItemText(IDC_START, isRunning ? _T("Stop!") : _T("Start"));
    GetDlgItem(IDC_SEND)->EnableWindow(TRUE);

    CString strSess(ast::GetSessionStateName(m_fsm.GetSessionState()));
    CString strSvc(ast::GetServiceStateName(m_fsm.GetServiceState()));

    CString strStatus;
    strStatus.Format(_T("Status: %s | Session: %s | Service: %s"),
                     isRunning ? _T("RUNNING") : _T("STOPPED"),
                     strSess.GetString(),
                     strSvc.GetString());
    SetDlgItemText(IDC_STATIC_STATUS, strStatus);
}

void C2TestDlg::OnBnClickedRadioMode() {
    bool isServer = (IsDlgButtonChecked(IDC_RADIO2) == BST_CHECKED);
    m_fsm = ast::SessionFsm(isServer);
    UpdateUiState();
}

void C2TestDlg::OnBnClickedCheckViewStr() {
    m_local.m_ViewStr = (IsDlgButtonChecked(IDC_CHECK1) == BST_CHECKED) ? 1 : 0;
}

void C2TestDlg::OnBnClickedStart() {
    SaveUiToConfig();

    if (m_session.IsOpen()) {
        m_session.Close();
        if (m_timerId != 0) {
            KillTimer(m_timerId);
            m_timerId = 0;
        }
        m_local.m_ModeApp &= ~0x01; // Stopped
        m_fsm.Reset();

        // Restore request port 8000 if it was switched to a dynamic session port
        if (m_local.m_RmtPort >= 8001 && m_local.m_RmtPort <= 8010) {
            m_local.m_RmtPort = ast::PUR_REQUEST_PORT;
            SetDlgItemInt(IDC_EDIT2, m_local.m_RmtPort, FALSE);
        }
    } else {
        CString strLocIp;
        strLocIp.Format(_T("%u.%u.%u.%u"), m_local.m_LocAddr[0], m_local.m_LocAddr[1], m_local.m_LocAddr[2], m_local.m_LocAddr[3]);

        if (!m_session.Open(m_local.m_LocPort, strLocIp)) {
            CString strErr;
            strErr.Format(_T("Failed to bind UDP socket on %s:%u. Port might be occupied."), strLocIp.GetString(), m_local.m_LocPort);
            AfxMessageBox(strErr, MB_ICONERROR);
            return;
        }

        m_local.m_ModeApp |= 0x01; // Running
        m_timerId = SetTimer(1, 1000, nullptr); // 1-second background timer
    }
    UpdateUiState();
}

void C2TestDlg::OnBnClickedSend() {
    // If socket is not started yet, automatically start it so user is never blocked
    if (!m_session.IsOpen()) {
        OnBnClickedStart();
        if (!m_session.IsOpen()) return;
    }

    SaveUiToConfig();
    int sel = m_comboMsg.GetCurSel();
    if (sel < 0 || sel >= 10) return;

    // When manually sending REQ_CONNECT from UI, ensure target port is request port 8000
    if (sel == 0) {
        if (m_local.m_RmtPort >= 8001 && m_local.m_RmtPort <= 8010) {
            m_local.m_RmtPort = ast::PUR_REQUEST_PORT;
            SetDlgItemInt(IDC_EDIT2, m_local.m_RmtPort, FALSE);
        }
    }

    SYSTEMTIME st;
    GetLocalTime(&st);
    uint32_t t128 = ast::HmsToTime128(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);

    uint8_t buf[64];
    uint8_t code = (sel == 5 || sel == 6) ? ast::SID_TRACK : 1; // Default code
    size_t len = ast::Encode061ByIndex(sel, code, m_local.m_LocUid, t128, buf, sizeof(buf));
    if (len == 0) return;

    CString strRmtIp;
    strRmtIp.Format(_T("%u.%u.%u.%u"), m_local.m_RmtAddr[0], m_local.m_RmtAddr[1], m_local.m_RmtAddr[2], m_local.m_RmtAddr[3]);

    if (m_session.SendMsg(buf, static_cast<int>(len), strRmtIp, m_local.m_RmtPort)) {
        CString strHex(ast::FormatHex(buf, len, 48).c_str());
        CString logStr;
        logStr.Format(_T("TX -> %s:%u [%d B] %s"), strRmtIp.GetString(), m_local.m_RmtPort, static_cast<int>(len), strHex.GetString());
        AppendSendLog(logStr);

        // Update FSM if this was a client request
        if (sel == 0) {
            if (m_fsm.GetSessionState() != ast::SESS_ST_OPEN) {
                m_fsm.UserRequestConnect(m_local.m_LocUid);
            }
        } else if (sel == 1) {
            m_fsm.UserRequestDisconnect();
        } else if (sel == 5) {
            m_fsm.UserRequestService(ast::SID_TRACK);
        } else if (sel == 6) {
            m_fsm.UserTerminateService(ast::SID_TRACK);
        }

        UpdateUiState();
    } else {
        AfxMessageBox(_T("Send failed! Check IP and Port."), MB_ICONWARNING);
    }
}

void C2TestDlg::OnBnClickedClear() {
    m_listSend.ResetContent();
    m_listRecv.DeleteAllItems();
    m_listTracks.DeleteAllItems();
    m_activeTracks.clear();
}

void C2TestDlg::OnBnClickedPing() {
    SaveUiToConfig();
    CString strRmtIp;
    strRmtIp.Format(_T("%u.%u.%u.%u"), m_local.m_RmtAddr[0], m_local.m_RmtAddr[1], m_local.m_RmtAddr[2], m_local.m_RmtAddr[3]);
    CString cmd;
    cmd.Format(_T("/c ping %s -t"), strRmtIp.GetString());
    ShellExecute(nullptr, _T("open"), _T("cmd.exe"), cmd, nullptr, SW_SHOW);
}

void C2TestDlg::AppendSendLog(const CString& strText) {
    if (m_listSend.GetCount() >= 10) {
        m_listSend.DeleteString(0);
    }
    m_listSend.AddString(strText);
}

void C2TestDlg::AppendRecvLog(const CString& strIp, UINT nPort, int nLen, const CString& strData) {
    if (m_listRecv.GetItemCount() >= 1024) {
        m_listRecv.DeleteItem(0);
    }

    int idx = m_listRecv.GetItemCount();
    m_listRecv.InsertItem(idx, strIp);

    CString strPort, strLen;
    strPort.Format(_T("%u"), nPort);
    strLen.Format(_T("%d"), nLen);

    m_listRecv.SetItemText(idx, 1, strPort);
    m_listRecv.SetItemText(idx, 2, strLen);
    m_listRecv.SetItemText(idx, 3, strData);
    m_listRecv.EnsureVisible(idx, FALSE);
}

void C2TestDlg::UpdateTrackTable(const ast::TrackRec& rec) {
    if (rec.tse) {
        // Termination
        m_activeTracks.erase(rec.trackNo);
        for (int i = 0; i < m_listTracks.GetItemCount(); ++i) {
            uint16_t no = static_cast<uint16_t>(_ttoi(m_listTracks.GetItemText(i, 0)));
            if (no == rec.trackNo) {
                m_listTracks.DeleteItem(i);
                break;
            }
        }
        return;
    }

    m_activeTracks[rec.trackNo] = rec;

    int itemIdx = -1;
    for (int i = 0; i < m_listTracks.GetItemCount(); ++i) {
        uint16_t no = static_cast<uint16_t>(_ttoi(m_listTracks.GetItemText(i, 0)));
        if (no == rec.trackNo) {
            itemIdx = i;
            break;
        }
    }

    if (itemIdx < 0) {
        itemIdx = m_listTracks.GetItemCount();
        CString strNo;
        strNo.Format(_T("%u"), rec.trackNo);
        m_listTracks.InsertItem(itemIdx, strNo);
    }

    CString sLat, sLon, sAlt, sSpd, sHdg, sStat, sTime;
    sLat.Format(_T("%.4f"), rec.latDeg);
    sLon.Format(_T("%.4f"), rec.lonDeg);
    sAlt.Format(_T("%.0f"), rec.hasAlt ? rec.altM : 0.0);
    sSpd.Format(_T("%.1f"), rec.hasVel ? rec.speedMs : 0.0);
    sHdg.Format(_T("%.1f"), rec.hasVel ? rec.headingDeg : 0.0);
    sStat = rec.tsb ? _T("NEW") : _T("UPD");
    sTime = CString(ast::FormatTime128(rec.time128).c_str());

    m_listTracks.SetItemText(itemIdx, 1, sLat);
    m_listTracks.SetItemText(itemIdx, 2, sLon);
    m_listTracks.SetItemText(itemIdx, 3, sAlt);
    m_listTracks.SetItemText(itemIdx, 4, sSpd);
    m_listTracks.SetItemText(itemIdx, 5, sHdg);
    m_listTracks.SetItemText(itemIdx, 6, sStat);
    m_listTracks.SetItemText(itemIdx, 7, sTime);
}

void C2TestDlg::ProcSessData(const CString& strFromAddr, UINT nFromPort, const uint8_t* pBuff, int nLen) {
    if (!pBuff || nLen < 3) return;

    uint8_t cat = pBuff[0];
    CString summary;

    if (cat == ast::CAT_061) {
        ast::Msg061 msg;
        if (ast::Decode061(pBuff, nLen, msg) == ast::DS_OK) {
            summary = CString(ast::Summarize061(msg).c_str());

            if (msg.type == ast::MSG_ACK_CONNECT) {
                // Rule C-11 and Doc [5] §2.1: ACK_CONNECT arrives from session port!
                // Update remote port to the session port!
                m_local.m_RmtPort = static_cast<uint16_t>(nFromPort);
                SetDlgItemInt(IDC_EDIT2, m_local.m_RmtPort, FALSE);
                m_fsm.OnRecvAckConnect(static_cast<uint8_t>(nFromPort - ast::PUR_SESSION_PORT_BASE));
            } else if (msg.type == ast::MSG_REJ_CONNECT) {
                m_fsm.OnRecvRejConnect(msg.connCode);
                if (m_local.m_RmtPort >= 8001 && m_local.m_RmtPort <= 8010) {
                    m_local.m_RmtPort = ast::PUR_REQUEST_PORT;
                    SetDlgItemInt(IDC_EDIT2, m_local.m_RmtPort, FALSE);
                }
            } else if (msg.type == ast::MSG_ACK_SERVICE) {
                m_fsm.OnRecvAckService(msg.sid);
            } else if (msg.type == ast::MSG_REJ_SERVICE) {
                m_fsm.OnRecvRejService(msg.sid, msg.svcCode);
            } else if (msg.type == ast::MSG_ACK_TERSERV) {
                m_fsm.OnRecvAckTerServ(msg.sid);
            } else if (msg.type == ast::MSG_ACK_DISCONN) {
                m_fsm.OnRecvAckDisconn();
                if (m_local.m_RmtPort >= 8001 && m_local.m_RmtPort <= 8010) {
                    m_local.m_RmtPort = ast::PUR_REQUEST_PORT;
                    SetDlgItemInt(IDC_EDIT2, m_local.m_RmtPort, FALSE);
                }
            } else if (msg.type == ast::MSG_REQ_CONNECT) {
                // Server mode auto reply
                if (m_local.m_AutoReply) {
                    uint8_t repBuf[32];
                    SYSTEMTIME st; GetLocalTime(&st);
                    uint32_t t128 = ast::HmsToTime128(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
                    size_t repLen = ast::Encode061ByIndex(2, 0, msg.uid, t128, repBuf, sizeof(repBuf));
                    m_session.SendMsg(repBuf, static_cast<int>(repLen), strFromAddr, nFromPort);
                }
            } else if (msg.type == ast::MSG_DEF_SERVICE) {
                if (m_local.m_AutoReply) {
                    uint8_t repBuf[32];
                    SYSTEMTIME st; GetLocalTime(&st);
                    uint32_t t128 = ast::HmsToTime128(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
                    size_t repLen = ast::Encode061ByIndex(7, ast::SID_TRACK, msg.uid, t128, repBuf, sizeof(repBuf));
                    m_session.SendMsg(repBuf, static_cast<int>(repLen), strFromAddr, nFromPort);
                }
            }
        }
    } else if (cat == ast::CAT_062) {
        std::vector<ast::TrackRec> tracks;
        if (ast::Decode062(pBuff, nLen, tracks) == ast::DS_OK) {
            CString strTrk;
            strTrk.Format(_T("CAT062 Track Block: %u tracks"), static_cast<UINT>(tracks.size()));
            summary = strTrk;
            for (size_t i = 0; i < tracks.size(); ++i) {
                UpdateTrackTable(tracks[i]);
            }
        }
    } else if (cat == ast::CAT_063) {
        ast::Msg063Status stat;
        if (ast::Decode063(pBuff, nLen, stat) == ast::DS_OK) {
            summary = CString(ast::Summarize063(stat).c_str());
        }
    }

    CString strData;
    if (m_local.m_ViewStr) {
        strData = CString(ast::FormatAscii(pBuff, nLen).c_str());
    } else {
        strData = CString(ast::FormatHex(pBuff, nLen, 48).c_str());
    }

    if (!summary.IsEmpty()) {
        strData = summary + _T(" | ") + strData;
    }

    AppendRecvLog(strFromAddr, nFromPort, nLen, strData);
    UpdateUiState();
}

void C2TestDlg::OnTimer(UINT_PTR nIDEvent) {
    if (nIDEvent != 1) return;

    auto actions = m_fsm.OnTimerTick(1.0);
    for (size_t i = 0; i < actions.size(); ++i) {
        if (actions[i].type == ast::ACTION_SEND_REQ_CONNECT && m_local.m_AutoKeepAlive && m_session.IsOpen()) {
            // Auto keep-alive
            SYSTEMTIME st; GetLocalTime(&st);
            uint32_t t128 = ast::HmsToTime128(st.wHour, st.wMinute, st.wSecond, st.wMilliseconds);
            uint8_t buf[32];
            size_t len = ast::Encode061ByIndex(0, 0, m_local.m_LocUid, t128, buf, sizeof(buf));
            CString strRmtIp;
            strRmtIp.Format(_T("%u.%u.%u.%u"), m_local.m_RmtAddr[0], m_local.m_RmtAddr[1], m_local.m_RmtAddr[2], m_local.m_RmtAddr[3]);
            m_session.SendMsg(buf, static_cast<int>(len), strRmtIp, m_local.m_RmtPort);

            CString logStr;
            logStr.Format(_T("TX Keep-alive -> %s:%u"), strRmtIp.GetString(), m_local.m_RmtPort);
            AppendSendLog(logStr);
        } else if (actions[i].type == ast::ACTION_CLOSE_SESSION) {
            if (m_local.m_RmtPort >= 8001 && m_local.m_RmtPort <= 8010) {
                m_local.m_RmtPort = ast::PUR_REQUEST_PORT;
                SetDlgItemInt(IDC_EDIT2, m_local.m_RmtPort, FALSE);
            }
        }
    }
    UpdateUiState();
}
