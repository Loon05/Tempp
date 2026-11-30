# B3 - C2Center (MFC dialog, project mới) thiết kế chốt

Vị trí: `src\C2Center\`, project `C2Center.vcxproj` (MFC tĩnh, v140, Win32, /MT, như RadarSim), thêm vào `C2_RADARSIM.sln`
(GUID mới, Debug/Release Win32). OutDir `$(SolutionDir)bin\$(Platform)\$(Configuration)\`.
Chỉ dùng `lnk::C2Hub` + `link/*.h` (KHÔNG tự mở socket, KHÔNG tự giải mã Asterix). Hub đã có thread riêng.

## Cửa sổ chính `CMainDlg` (IDD_C2CENTER_DIALOG)
Bố cục 1100x640 DLU:
- Trái trên: `CListCtrl IDC_LIST_RADAR` (danh sách radar) + nút `IDC_BTN_ADD/EDIT/DEL/TOGGLE` + `IDC_BTN_START` (Bật/Tắt hub) + `IDC_BTN_CFG` (mở INI bằng notepad).
- Trái dưới: `CListCtrl IDC_LIST_TRACK` (bảng track hợp nhất) + `IDC_ST_COUNT`.
- Phải: `CCenterView IDC_MAP` (PPI/bản đồ GDI double-buffer) cao ~420, dưới là `CEdit IDC_ED_INFO` (thông tin hub) +
  nút `IDC_BTN_PKTS`, `IDC_BTN_EVENTS` mở 2 dialog modeless.
- Dialog phụ: `CDlgRadar` (Name/Ip/Port/Enabled/LocalPort), `CDlgLog` (tab? 1 dialog 2 list: sự kiện + gói hex; nút Xóa log).

## Cột
- Radar: Bật | Tên | IP:Port | Trạng thái | SIC | Track | Offset(ms) | RTT(ms) | Quality | Late | Dup | Gap | ClockStep
- Track: Radar | TN | Lat | Lon | Alt | Hdg/Spd | Giờ radar (raw, HH:MM:SS.mmm) | Giờ hiệu chỉnh (HH:MM:SS.mmm) | Q | Epoch
  (giờ radar = rawRadarTime*MS_PER_TICK mod ngày; giờ hiệu chỉnh = correctedTimeMs quy về giờ địa phương hiện tại)

## Dữ liệu & luồng
- `C2Hub m_hub;` `SetClock(&SystemClock())`; `LoadIni(exe_dir\c2center.ini)`; nếu không có file -> tạo 3 radar mặc định 127.0.0.1:8000/8100/8200 (Enabled=1) rồi SaveIni.
- `Start()` khi mở app (nếu INI có radar enabled); nút Bật/Tắt gọi Start/Stop.
- Timer 500 ms: `Links()`, `Merged(nowMs, 60000)` (nowMs = SystemClock().Now().wallTicks*MS_PER_TICK), Events()/Packets() snapshot.
  UI TUYỆT ĐỐI không gọi gì từ thread mạng; chỉ đọc snapshot trong timer (LinkLib thread-safe). PostMessage không bắt buộc.
- Thêm/sửa/xóa/bật tắt radar -> gọi hub + `SaveIni`. Enable/Disable gọi `SetEnabled`.
- `OnDestroy`: KillTimer; `m_hub.Stop()` (ngắt sạch); hủy dialog con; không đọc snapshot sau Stop.
- Màu mỗi radar: palette 8 màu theo linkId; PPI vẽ vòng khoảng cách + 4 hướng, mỗi track 1 blip + nhãn `TN`, track ngoại suy
  (MergedTrack.extrapolated) vẽ hình thoi rỗng. Tâm/range: đọc từ INI `[View] CenterLat CenterLon RangeKm` (0 = auto-fit như RadarView cũ).
- Đóng cửa sổ: dừng hub sạch (Stop) rồi mới destroy.

## c2center.ini
```
[Center]
Uid=2
BindIp=0.0.0.0
TimeScale=1
[Radar1]
Name=Radar-1
Ip=127.0.0.1
Port=8000
Enabled=1
[View]
CenterLat=21.0285
CenterLon=105.8542
RangeKm=0
```
`C2Hub::LoadIni/SaveIni` lo phần [Center]/[RadarN]; [View] đọc riêng bằng GetPrivateProfileInt.

## Kiểm thử B4 (script) + tự kiểm
- Tiêu đề cửa sổ cố định: `C2Center - Trung tâm C2` để PowerShell tìm HWND.
- Nút có ID cố định để gửi `WM_COMMAND` từ script (bật/tắt radar đang chọn = IDC_BTN_TOGGLE; chọn dòng đầu bằng LVM_SETITEMSTATE).
- **status.txt**: mỗi 1 s ghi đè `c2center_status.txt` cạnh exe, mỗi link 1 dòng:
  `link=<id> name=<ten> state=<0..4> ip=<ip:port> sic=<n> tracks=<n> offsetMs=<n> rttMs=<n> q=<0..2> late= dup= gap= clockStep=` + dòng cuối `TOTAL tracks=<n> links=<n> packets=<n>`. Dùng cho script nghiệm thu (không OCR).
- Không dùng hộp thoại modal lúc khởi động (chỉ MessageBox khi Start fail).
