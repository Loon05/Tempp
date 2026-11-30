# RadarSim - Mo phong tram radar (MFC)

Phan mem mo phong tram radar C2 theo **brief kiem tra** (giao thuc UDP, CAT-61).
Xay dung tren skeleton `C2/Common` + `C2/RadarSim`, test-first.

## Giao thuc ket noi C2 - Radar (theo brief)

Trinh tu (Center dung user port **10100**, Radar listen **10000 - 1 cong duy nhat**, demux theo IP):

1. Center gui "Yeu cau ket noi" (ConnectReq, payload version u16)
   - Radar kiem tra **AllowedIPs** -> "Chap nhan ket noi" + **phien ban** (ConnectAck) hoac "Tu choi" (ConnectNak, reason 1 = IP).
   - ConnectReq lap lai 60s = "cong van song"; Radar thieu 180s -> dong phien.
2. Center gui "Yeu cau dich vu" (ServiceReq: 1 = Quy dao, 2 = Diem dau)
   - Radar tra "Chap thuan dich vu" (ServiceAck) -> bat dau gui du lieu.
3. Du lieu muc tieu **CAT-61**: moi **0.5s** 1 goi **1..20** ban ghi;
   Them/Xoa gui **ngay chu ky ke**; cung muc giua 2 lan gui >= **10s** (6 vong/phut);
   quy dao mo phong chuyen dong; **ra khoa vung gioi han -> tu xoa (gui Del)**.
4. Radar gui "Trang thai ra da" (RadarStatus) moi **60s**.
5. Ket thuc 2 pha: "Ket thuc dich vu" <-> Ack, roi "Yeu cau ngat ket noi" <-> Ack -> dong phien.

11 thong bao Control (CAT-251): `ConnectReq/Ack/Nak, ServiceReq/Ack/Nak, RadarStatus,
EndService/Ack, DisconnectReq/Ack` - xem `Common/Control.h`.

## Chuc nang <-> code

| # | Yeu cau | Noi hien thuc |
|---|---|---|
| 1 | Listen UDP 10000 mot cong, demux theo IP center | `CC_Listen` (`CSession.cpp`) |
| 2 | Whitelist **IP** Trung tam | `C2_Local::IsAllowedIP` + `CDlgLinks` |
| 3 | ConnectAck kem **phien ban** | `Dispatch` -> `ConnectAck(u16 version)` |
| 4 | Yeu cau/Chap thuan **dich vu** (quy dao/diem dau) | `Dispatch` -> `ServiceReq/Ack` |
| 5 | Goi 0.5s, 1..20 ban ghi, New/Xoa ngay, cung muc >=10s | `TickData` + `CC_Track::Pick` |
| 6 | Mo phong chuyen dong; ra vung -> **tu xoa** | `Run` (Advance 10s) + `CheckBounds` |
| 7 | RadarStatus 60s; timeout 180s dong phien | `Run` -> `SendStatus`/`Reap` |
| 8 | Ket thuc 2 pha co ACK | `Dispatch` -> `EndService*`, `Disconnect*` |
| 9 | Do hoa PPI quet xoay (yeu cau bo sung truoc do) | `RadarView.cpp` (`CRadarView`) |
| 10 | Giao dien 1 cua so 4 vung + dialog mo rong | `MainDlg`, `DlgLinks/Sess/Block/Track` |

## Giao dien (theo anh brief)

- Vung **Khai bao IP** (trai-tren): listen port, version, AllowedIPs, vung gioi han.
- Vung **Thong tin he thong** (giua-tren) + nut: `Cau hinh IP...`, `Thong bao phien...`, `Goi tin Hex...`
- Vung **Radar PPI** (phai-tren): radar quet xoay, blip quyzao, auto range.
- Vung **Bang phien** (trai-duoi): IP, User port, Dich vu, Phien ban, Init time.
- Vung **Bang du lieu muc tieu** (phai-duoi): TN, Position, Hdg-Spd, Alti, Type, Iden, TQ + Them/Sua/Xoa.

Dialog mo rong: `CDlgLinks` (cau hinh IP - ap dung ngay), `CDlgSess` (thong bao phien),
`CDlgBlock` (goi tin hex), `CDlgTrack` (thong tin quyzao).

## File theo bang thiet ke module (brief)

| Nhom | File | Class |
|---|---|---|
| Du lieu | `CBlock.h` | `C2_Block` |
| | `CTrack.h` | `C2_Track` |
| | `CLocal.h` | `C2_Local` |
| | `CDefine.h` | hang so, `CC_Events`, WM_C2_* |
| | `Asterix.h` | ma/giai ma CAT-61 |
| Ket noi | `CSession.h/.cpp` | `C2_Session`, `CC_Session`, `CC_Listen` |
| | `CSocket.h` | `C2_Socket` |
| Giao dien | `MainDlg` | cua so chinh |
| | `DlgLinks` | cau hinh IP |
| | `Dl gSess` | thong bao phien |
| | `DlgTrack` | thong tin/danh sach quyzao |
| | `DlgBlock` | goi tin nhan/gui |

## Build

- **Toolset `v140` (VS2015)** - dung yeu cau: mo duoc bang VS2015 va VS2019 (can component
  "C++ v140 toolset" neu chua cai).
- May nay (VS2019 tai `D:\VSS\VSS2019`): build thuong:
  `"D:\VSS\VSS2019\MSBuild\Current\Bin\MSBuild.exe" RadarSim.sln /p:Configuration=Debug /p:Platform=x64`
  - **v140 da cai** (cache `D:\VSS\Packages2026`) -> build v140 that, khong can override.
  - Test compile bang chinh cl v140: `tests\_cl140.bat` -> `tp_v140.exe` + `core_v140.exe` (ca hai PASSED).
- Ket qua: `C2\bin\Debug\RadarSim.exe`.

Ghi ky thuat da lam: afxwin TRUOC winsock2 (SDK 10.0.19041 -> C1189 neu dao);
`_WIN32_WINNT=0x0601`; `/utf-8`; `RadarSim.rc` co `#pragma code_page(65001)`;
`CSession.cpp` khong dung PCH.

## Test

```bash
export PATH="/c/msys64/ucrt64/bin:$PATH"      # g++ mingw ucrt64

# 1. Loi ASTERIX CAT-61 + lich gui (Common)
cd Common && g++ -std=c++17 Test_Core.cpp -o t1.exe && ./t1.exe

# 2. Giao thuc phien (12 kiem thu, ~40s, timeout override de test nhanh)
cd RadarSim/tests
g++ -std=c++17 -I../../Common -I.. test_protocol.cpp ../CSession.cpp -o tp.exe -lws2_32 -lpthread
./tp.exe        # -> ALL PROTOCOL TESTS PASSED
```

**E2E voi app that:** chay `bin\Debug\RadarSim.exe`, them quyzao (automation `add2.ps1`),
roi `./fake_center.exe` (user port 10100): ConnectAck v1 -> ServiceAck -> CAT-61 -> EndServiceAck -> DisconnectAck.

Automation UI (PowerShell): `add2.ps1` (BM_CLICK + WM_COMMAND IDOK), `enum.ps1`,
`shot3.ps1` (Alt trick + PhysicalScreen capture), `rect.ps1` (kiem window rect).

## Cau hinh `radar.ini` (dat ben .exe)

Xem file mau: SAC/SIC, Center/Range PPI, **Bound\*** (vung gioi han - tu xoa),
**AllowedIPs** (whitelist IP, ap dung ngay), StatusSec=60, TimeoutSec=180.
