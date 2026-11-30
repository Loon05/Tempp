// Resource.h - ID cho cac dialog cua RadarSim (theo bang thiet ke module cua brief)
#pragma once

// ---- Dialog ----
#define IDD_RADARSIM_DIALOG     100     // MainDlg - chuong trinh chinh
#define IDD_TRACK_DIALOG        101     // CDlgTrack - thong tin quyzao
#define IDD_LINKS_DIALOG        102     // CDlgLinks - cau hinh IP
#define IDD_SESS_DIALOG         103     // CDlgSess  - thong bao phien
#define IDD_BLOCK_DIALOG        104     // CDlgBlock - goi tin nhan/gui

// ---- MainDlg ----
#define IDC_ED_IPINFO           1001    // vung "Khai bao IP"
#define IDC_ED_INFO             1004    // vung "Thong tin he thong"
#define IDC_LIST_SESS           1002    // vung bang phien (Trung tam da ket noi)
#define IDC_LIST_TRACK          1003    // vung bang du lieu muc tieu
#define IDC_BTN_ADD             1011
#define IDC_BTN_EDIT            1012
#define IDC_BTN_DEL             1013
#define IDC_BTN_LINKS           1014
#define IDC_BTN_SESS            1015
#define IDC_BTN_BLOCK           1016
#define IDC_ST_COUNT            1017
#define IDC_RADAR               1006    // CRadarView - do hoa PPI quet xoay

// ---- CDlgTrack ----
#define IDC_ED_TN               1101
#define IDC_ED_LAT              1102
#define IDC_ED_LON              1103
#define IDC_ED_HDG              1104
#define IDC_ED_SPD              1105
#define IDC_ED_ALT              1106
#define IDC_CB_TYPE             1107
#define IDC_ED_IDEN             1108
#define IDC_ED_TQ               1109

// ---- CDlgLinks ----
#define IDC_ED_BINDIP           1200
#define IDC_ED_PORT             1201    // RequestPort
#define IDC_ED_ALLOWED          1202    // (cu, khong dung)
#define IDC_ED_UIDS             1203    // AllowedUids
#define IDC_ED_TIMESCALE        1204
#define IDC_ST_SACSIC           1205

// ---- CDlgSess ----
#define IDC_LIST_EVENT          1301
#define IDC_BTN_CLREVT          1302

// ---- CDlgBlock ----
#define IDC_LIST_HEX            1401

#ifdef APSTUDIO_INVOKED
#ifndef _APS_NEXT_RESOURCE_VALUE
#define _APS_NEXT_RESOURCE_VALUE 130
#endif
#ifndef _APS_NEXT_CONTROL_VALUE
#define _APS_NEXT_CONTROL_VALUE  1500
#endif
#endif
