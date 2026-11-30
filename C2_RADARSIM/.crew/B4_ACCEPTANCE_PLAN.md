# B4 - Nghiệm thu độc lập (kịch bản chốt)

Điều kiện: B2/B3 xong. Người dùng đã cho phép chạy exe/GUI trong project. Không đổi giờ hệ thống, không sửa tường lửa.

## 1. Build
- `MSBuild C2_RADARSIM.sln -t:Rebuild -p:Configuration=Debug -p:Platform=Win32 -m` và Release: 0 Error; ghi số Warning.
- Kiểm tra mọi project dùng v140 (grep PlatformToolset trong log/build).

## 2. Test tự động
- `bin\Win32\Debug\LinkTests.exe` và Release: 140/140.
- `AsterixTests.exe` Debug + Release: 14/14 (hoặc exit 0).
- `bin\Win32\Debug\ProbeCenter.exe` là harness B2 (đã xanh ở B2).

## 3. Chạy thật 3 RadarSim + 1 C2Center (scale 20 cho nhanh, KHÔNG đổi giờ hệ thống)
Thư mục `build\run\b4\r1,r2,r3,c2`; copy exe Release (và Debug nếu cần).
- r1: SAC=1 SIC=11 RequestPort=8000, CenterLat=21.03 CenterLon=105.85, SeedTracks=3, ClockOffsetSec=0, Scale=20.
- r2: SAC=1 SIC=12 RequestPort=8100, CenterLat=20.90 CenterLon=106.10, SeedTracks=3, ClockOffsetSec=+5.
- r3: SAC=1 SIC=13 RequestPort=8200, CenterLat=21.20 CenterLon=105.60, SeedTracks=3, ClockOffsetSec=-3,
      bounds nhỏ quanh tâm r3 (vd ±0.0005) để sau 1 nhịp 10 s track bay ra -> TSE (DEL).
- c2center.ini: Uid=2 BindIp=0.0.0.0 TimeScale=20 + 3 radar 127.0.0.1:8000/8100/8200.
- Chờ ~18 s, đọc `c2center_status.txt`: 3 link state=4 (STREAMING); tracks 3+3+0 (r3 đã DEL) hoặc 3 trong 10 s đầu;
  offset r2 ≈ +5000 ms, r3 ≈ -3000 ms (quality=2), r1 ≈ 0; rtt > 0; packets tăng.
- Chụp màn hình C2Center (PowerShell CopyFromScreen theo cửa sổ) -> `build\logs\b4_c2center.png`.
- Tắt/bật radar 1: gửi `WM_COMMAND` IDC_BTN_TOGGLE (dòng 0 chọn sẵn) -> status: link 1 IDLE, tracks link1=0, 2 link còn STREAMING;
  gửi lần 2 -> STREAMING lại. Chụp ảnh trước/sau.
- Đổi lệch giờ: kill r2, sửa ClockOffsetSec=-3, chạy lại; với scale 20 timeout 9 s -> link 2 CONNECTING rồi STREAMING, offset ≈ -3000, clockStep tăng.
- Đóng C2Center bằng WM_CLOSE: process thoát < 5 s, không còn socket (netstat), 3 radar thấy 0 phiên trong ~2 s (scale 20).

## 4. Đấu chéo
- RadarSim (8000) <-> `C2Test.exe` gốc: mở C2Test, đặt Remote IP 127.0.0.1, Remote Port 8000, Local UID 2, bấm Start rồi Send REQ_CONNECT
  (WM_SETTEXT các IDC_EDIT0/2, WM_COMMAND IDC_START/IDC_SEND). Chụp màn hình C2Test thấy CAT-062/track. Nếu UI không tự DEF_SERVICE, bấm combo DEF_SERVICE + Send.
- `C2Center.exe` <-> `TestScr.exe` gốc: chạy TestScr (nghe 8000), INI c2center chỉ 1 radar 127.0.0.1:8000; chờ STREAMING, chụp màn hình.
- Ghi rõ nếu phần nào chỉ làm được thủ công.

## 5. Release không cần VC++ Redist
- `dumpbin /dependents bin\Win32\Release\RadarSim.exe|C2Center.exe|LinkTests.exe` không có MSVCP140*/VCRUNTIME140*/MFC140*.

## 6. Bằng chứng
- Log: b4_build_{debug,release}.log, b4_linktests_{debug,release}.txt, b4_c2center_status.txt, b4_probe.txt.
- Ảnh: b4_c2center.png, b4_c2test.png, b4_testscr.png, b4_toggle_off.png.
- Mọi process do test tạo phải bị kill; ghi `ALLDONE`/`FAIL` cuối log.
