# B2 - RadarSim dùng LinkLib (thiết kế chốt)

Mục tiêu: giữ GUI (MainDlg, DlgTrack, DlgSess, DlgLinks, DlgBlock, RadarView), bỏ CSession/CC_Listen/Asterix.h/Control.h,
dùng `lnk::PurServer` + `lnk::TrackStore`. Không đổi giao thức, không đổi AsterixLib.

## File
- Xóa khỏi project + đĩa: `CSession.h/.cpp`, `Common/Asterix.h`, `Common/Control.h` (không project nào khác dùng).
- Mới `Common/RadarTrack.h`: `struct RadarTrack { tn, lat, lon, hdg, spd, altM, type, iden, tq; }` + `advance(RadarTrack&, double dt)` (cùng công thức cũ),
  `const double kLsbDeg` không cần (LinkLib tự lượng tử CAT-062).
- `CLocal.h`: cấu hình radar.ini mới (xem dưới), bỏ whitelist IP/timeout cũ (PurServer tự lo), giữ bounds + PPI + thống kê.
- `MainDlg`: sở hữu `CC_Track m_tracks`, `lnk::TrackStore m_store`, `lnk::PurServer m_server`, `lnk::EventLog m_events(500)`, `lnk::PacketLog m_packets(5000)`.
- `DlgSess`: đọc `lnk::EventLog` (Snapshot + TotalAdded), cột Thời gian | Link | Thông báo.
- `DlgBlock`: đọc `lnk::PacketLog`, cột Thời gian | Dir | IP:Port | Cat | Hex.
- `DlgLinks`: sửa BindIp, RequestPort, AllowedUids, TimeScale (áp dụng sau khởi động lại); hiện SAC/SIC read-only.

## Đồng bộ dữ liệu UI -> store (1 chiều, mỗi 1 s + sau mỗi thao tác)
- Mọi thay đổi vị trí (chuyển động 10 s, thêm, sửa) phải đặt `time128 = SystemClock().Now().wallTicks % TICKS_PER_DAY` **lúc tính vị trí** rồi
  `Upsert` vào store với `hasTime=true`. (Không lấy giờ lúc gửi.)
- Xóa (nút Xóa hoặc ra ngoài vùng): đánh dấu deleted, `store.Remove(tn)` ngay (PurServer tự gửi TSE 2 lần). Sau 40 s thì bỏ khỏi CC_Track.
- Thêm/sửa: TN 1..4095 (`NextTn`), iden chỉ hiện cục bộ (CAT-062 không mang), type 0..15, tq 0..15.
- Tối đa 300 track (C2_MAX_TRACK), bounds như cũ.

## radar.ini (đọc lúc khởi động)
```
[Radar]
SAC=1
SIC=2                 ; StationId
Name=Radar-1
BindIp=0.0.0.0        ; "" = INADDR_ANY
RequestPort=8000      ; cong yeu cau; cong phien = +1..+10
AllowedUids=1,2,3,4
TimeScale=1
TrackUpdatePeriodSec=5
ClockOffsetSec=0      ; chi mo phong lech gio (khong doi gio he thong)
SeedTracks=0          ; tao san N track demo quanh CenterLat/CenterLon
CenterLat=21.0285
CenterLon=105.8542
RangeKm=0             ; 0 = auto
BoundLatMin=5
BoundLatMax=26
BoundLonMin=102
BoundLonMax=112
```
Tương thích ngược: nếu thiếu `RequestPort` đọc `[Net] ListenPort` cũ; `MaxSessions` cũ bỏ qua.

## Khởi động / dừng
- `PurConfig` từ ini; `clock` = đồng hồ bọc cộng `ClockOffsetSec` (chỉ để mô phỏng lệch giờ; mặc định 0).
- Start fail -> MessageBox lỗi + hiện LastError() trong vùng thông tin.
- `OnDestroy`: KillTimer, `m_server.Stop()` TRƯỚC khi hủy dialog con; không PostMessage sau khi Stop.
- Timer 500 ms: RefreshTracks/RefreshSessions/RefreshInfo; timer 1 s: đồng bộ store + bounds + motion (10 s) + GC deleted.

## Hiển thị
- Bảng phiên từ `PurServer::Sessions()`: ID | Cổng phiên | UID | Client IP:port | Dịch vụ (Quỹ đạo/—) | Idle (s).
- Thông tin hệ thống: SAC/SIC, station name, bind:requestPort, số phiên, số track/300, TimeScale, PurStats (rx/tx/rej/062 blocks/063).
- Khai báo IP: bind IP, cổng yêu cầu + dải cổng phiên, UID cho phép, SAC/SIC, vùng giới hạn.
- RadarView giữ nguyên, chỉ đổi kiểu track.
