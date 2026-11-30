# PROMPT TIẾP QUẢN: C2_RADARSIM

Bạn tiếp quản project C++/MFC tại `D:\ClaudeCode\C2_RADARSIM`. Trả lời người dùng bằng tiếng Việt, ngắn gọn, tiết kiệm token. Đọc theo thứ tự: `.crew\STATE.md`, `docs\SPEC.md`, rồi `src\LinkLib\include\link\*.h`. Chỉ đọc thêm khi cần.

## 1. Mục tiêu (lời người dùng)
Hợp nhất `D:\C2_Skeleton\RadarSim` (lớp radar phát hiện) và `D:\C2_Skeleton\C2` (lớp C2) thành 1 repo C2_RADARSIM, giao tiếp qua giao thức đã thể hiện trong repo, **nhiều máy Radar với 1 máy chủ C2 (C2_center)**. Sau đó trình bày pipeline giúp hiểu code, cách vẽ giao diện MFC, giao thức UDP/TCP trong bài, cơ chế vận hành.

## 2. Người dùng đã chốt
- Chuẩn chung: ASTERIX CAT-061/062/063 của repo C2 (không dùng CAT-251/CAT-61 riêng của RadarSim).
- 100% UDP; TCP chỉ giải thích trong tài liệu (cả 2 repo gốc không có code TCP).
- Đồng bộ thời gian: mỗi gói mang giờ local máy radar; C2 ước lượng độ lệch từng radar, sắp theo giờ đã hiệu chỉnh, không bỏ sót gói vì lệch giờ (SPEC §8). Phải giải thích trong phần cơ chế vận hành.
- Build bằng tool VS2015 (v140) để nhiều máy tương thích.
- Dừng sau bước 1. Việc người dùng giao prompt này cho bạn là để làm tiếp từ mục 5.

## 3. Quyết định của điều phối viên (kỹ thuật, có thể xem lại nếu có bằng chứng)
- `D:\C2_Skeleton` chỉ đọc; không đổi AsterixLib và khuôn dạng gói.
- Radar = server: cổng yêu cầu 8000 (cấu hình được), cổng phiên base+1..base+10; ACK_CONNECT gửi từ cổng phiên, REJ từ cổng yêu cầu. C2Center = client nhiều liên kết, mỗi radar 1 socket + 1 thread.
- Bảng track khóa (linkId, TN). UID mặc định 1..4, cấu hình được. TSE gửi 2 lần. Track không cập nhật 45 s bị dọn; phiên timeout 180 s; keep-alive 60 s.
- REQ_CONNECT trên cổng phiên cũng được trả ACK (để có mẫu 2 chiều). Các giới hạn đồng bộ giờ đã chấp nhận: SPEC §8.6.
- LinkLib tự làm timer, không dùng `SessionFsm` của AsterixLib.
- Test do một vai viết, code production do vai khác viết; không nới assert để xanh.

## 4. Hiện trạng
- `src\AsterixLib` (gốc C2) <- `src\LinkLib` (không MFC: PurServer, C2Client, C2Hub, TrackStore, ClockSync, TrackHistory, Merge) <- `src\LinkTests`.
- `src\RadarSim` (MFC gốc) build được nhưng **vẫn dùng giao thức cũ**, chưa nối LinkLib. **Chưa có C2Center.** Hai phần mềm chưa nói chuyện được với nhau.
- `src\C2Test`, `src\TestScr`: bản gốc, giữ làm công cụ đối chứng. `docs\ref\`: tài liệu tham chiếu, `C2Center_khung\*.h` là khung cũ chỉ để tham khảo.
- 7 vcxproj dùng `build\Common.props` (v140, SDK tự dò, _WIN32_WINNT=0x0601, Unicode, MFC tĩnh). Không dùng /std:c++17; chỉ C++14 đúng tập VS2015 (lưu ý aggregate-init struct có NSDMI lỗi trên v140).
- Đã đo: LinkTests 138/138 ở 10/10 lượt (Debug x5, Release x5), log `build\logs\repeat_summary.txt`. AsterixTests Debug 14/14; Release exit 0.
- **Chưa kiểm:** build toàn sln sau lần sửa test cuối; nhiều máy thật (mới loopback); tải nặng; mở sln bằng IDE VS2015; nghiệm thu độc lập; đấu chéo với C2Test/TestScr gốc.
- Project không có git.

Lệnh (Windows, v140 có sẵn dù một báo cáo cũ nói không):
```
"D:\VSS\VSS2019\MSBuild\Current\Bin\MSBuild.exe" C2_RADARSIM.sln -p:Configuration=Release -p:Platform=Win32 -m
bin\Win32\Debug\LinkTests.exe [--list | bộ lọc, vd NET_ CS_ SRV-06]
bash build/run_suite_v140.sh      # chốt; bash build/run_repeat_v140.sh 5  # lặp
```

## 5. Việc cần làm, theo thứ tự
**B1. Trả nợ LinkLib** (test trước): (a) Stats cộng theo linkId trong khi LoadIni đánh số lại id từ 1 nên số liệu cũ lẫn sang link mới; (b) AddRadar bị chặn trong lúc Stop(); (c) ghi vào SPEC và `C2Client.h`: IClock phải sống lâu hơn client/server/hub dùng nó. Rồi build toàn sln.

**B2. RadarSim dùng LinkLib:** giữ giao diện (MainDlg, DlgTrack, DlgSess, DlgLinks, DlgBlock, RadarView); thay CSession/CC_Listen/Asterix.h/Control.h bằng PurServer + TrackStore. `time128` là giờ local lúc **tính vị trí**, không phải lúc gửi. Giữ chuyển động, tự xóa khi ra vùng, tối đa 300 track. TN 1..4095; `iden` không có chỗ trong CAT-062 nên chỉ hiện cục bộ; lat/lon bước ~2,4 m. `radar.ini`: StationId(SIC), SAC, cổng base, UID cho phép, bind IP, TimeScale.

**B3. C2Center (MFC dialog, project mới, thêm vào sln):** danh sách radar (thêm/sửa/xóa/bật/tắt, lưu INI, hiện trạng thái, IP:cổng, SIC, số track, offset, RTT, quality, late, dup, gap, clockStep); bảng track hợp nhất (giờ radar gốc + giờ hiệu chỉnh); màn PPI/bản đồ vẽ GDI double-buffer, mỗi radar một màu, track ngoại suy về cùng thời điểm; cửa sổ log gói hex và sự kiện. Thread mạng chỉ PostMessage/snapshot, không đụng UI. Đóng cửa sổ phải dừng hub sạch.

**B4. Nghiệm thu độc lập (v140):** toàn sln Debug+Release 0 lỗi; LinkTests, AsterixTests; chạy thật >=3 RadarSim.exe (base 8000/8100/8200, thư mục riêng) + 1 C2Center.exe: kết nối, NEW/UPD/DEL, tắt/bật lại 1 radar, đổi lệch giờ (dùng cấu hình/clock giả lập, KHÔNG đổi giờ hệ thống); đấu chéo RadarSim với C2Test gốc và C2Center với TestScr gốc; chụp màn hình. Kiểm exe Release không cần VC++ Redistributable (dumpbin /dependents).

**B5. `docs\HUONG_DAN.md`** (giọng giảng dạy, mỗi ý trỏ file:hàm thật, có sơ đồ): pipeline hệ thống; cấu trúc code; cách vẽ giao diện MFC (.rc, resource.h, DDX, message map, PostMessage, GDI double-buffer, CListCtrl); UDP trong bài (socket, cổng, bắt tay, keep-alive, timeout, retry; cấu trúc byte CAT-061/062/063 với ví dụ hex) và so sánh TCP; cơ chế vận hành gồm mục **đồng bộ thời gian**: vì sao sắp giờ thô sai (lệch +5 s và -3 s = 8 s, ~2 km ở 250 m/s), công thức `offset = T - (t0+t3)/2` kèm ví dụ số, chèn gói muộn, qua nửa đêm/nhảy giờ/tombstone, giới hạn (không lấy lại gói UDP đã mất; sai số tới rtt/2); triển khai nhiều máy (IP, INI, tường lửa UDP); trường dữ liệu RadarSim bị mất so với bản cũ. Tham khảo được `D:\C2_Skeleton\RadarSim\docs\HOC_MFC_VA_GIAO_THUC_RADARSIM.md` (giao thức trong đó là bản cũ).

**B6.** Thêm dòng C2_RADARSIM vào bảng project của `D:\ClaudeCode\CLAUDE.md`; cập nhật `.crew\STATE.md`.

## 6. Ràng buộc
Không cài package, không git push, không sửa tường lửa hay giờ hệ thống (hướng dẫn người dùng tự làm); ghi trong `D:\ClaudeCode\C2_RADARSIM` (trừ B6). Hỏi người dùng trước khi đổi khuôn dạng gói, AsterixLib, thêm dependency hoặc xóa dữ liệu. Test phải đỏ trước khi viết code; test chập chờn phải tìm nguyên nhân. Báo số đo thật, nói rõ phần chưa kiểm. Việc chạy lâu để nền có log và dòng ALLDONE/FAIL. Cập nhật STATE.md sau mỗi bước (<=120 dòng).
**Xong khi:** B1–B5 đạt và có bằng chứng chạy >=3 RadarSim + 1 C2Center. Riêng thử nhiều máy thật cần người dùng thực hiện; ghi hướng dẫn và nêu là chưa kiểm.
