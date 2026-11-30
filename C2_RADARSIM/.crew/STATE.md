# Trạng thái tác vụ
**Mục tiêu:** hợp nhất D:\C2_Skeleton\{RadarSim,C2} (chỉ đọc) thành C2_RADARSIM: nhiều RadarSim <-> 1 C2Center; kèm tài liệu pipeline/MFC/UDP.
**Đặc tả:** docs\SPEC.md (§8 đồng bộ giờ, CLI-15 IClock).
**Test:** src\LinkTests (140), src\ProbeCenter (B2), build\b4_radars.ps1 (B4), build\audit_mechanism.ps1 (cơ chế).
**Lựa chọn người dùng:** CAT-061/062/063; 100% UDP; build v140; giờ radar trong I062/070 + C2 ước lượng lệch; run_in_one.bat cho 1 máy.
**Kiến trúc:** AsterixLib <- LinkLib (PurServer/C2Client/C2Hub/TrackTable/History/ClockSync/Merge) <- RadarSim, C2Center, LinkTests/ProbeCenter; C2Test/TestScr đối chứng.

## Đã xong (30/11)
- **B1:** ResetStats khi LoadIni; AddRadar không chặn Stop (<500 ms); SPEC CLI-15 + IClock. LinkTests 140/140.
- **B2:** RadarSim dùng PurServer+TrackStore; time128 lúc tính vị trí; SeedTracks; UI DlgLinks/Sess/Block mới; ProjectReference LinkLib/AsterixLib. B2 PASS: STREAMING 111 ms, PEAK 4, RX062 16, DEL 14.008 s (final_b2.txt).
- **B3:** C2Center (9 project trong sln), 1000x480 DLU, radar list/track/PPI/log/status.txt; sửa đảo thứ tự radar list + chọn sẵn dòng 0.
- **B4:** build sln -t:Rebuild -m Debug+Release **0 W/0 E** (final_Debug/Release.log, final_parallel_*.log); LinkTests **140/140** Debug (73,3 s) + Release (72,7 s); AsterixTests Debug/Release 0 failure; 3 RadarSim + C2Center: 3 link state=3, track 3+3+0, offset 0/+5000/−3008, q=2, 233 gói, tắt/bật + đóng WM_CLOSE đạt; ảnh b4_c2center.png, b4_radarsim.png (1205x678, 4 dòng track), b4_toggle_off.png; C2Center<->TestScr gốc state=3, 3 track (b4_testscr.png); dumpbin chỉ DLL hệ thống.
- **run_in_one.bat:** 1 radar -> 4 track; 3 radar -> 12 track, cả 3 STREAMING (clean_run_test.txt, scale1_status.txt, run_in_one3_status.txt).
- **B5:** docs\HUONG_DAN.md (9 mục + 9.3 CHƯA KIỂM + 9.4 số đo + 9.5 sửa sau soát).
- **B6:** dòng C2_RADARSIM trong D:\ClaudeCode\CLAUDE.md (nêu .md + .html).
- **HUONG_DAN.html:** 10 section, 4 ảnh base64, 0 http/fetch, TOC 25/25; Edge headless 1400x1000 (html_shot.png).

## Debug cơ chế (30/11 cuối) — 5 sửa + bằng chứng
- Nhịp mô phỏng 10 s -> **5 s** (khớp TrackUpdatePeriodSec): ở TimeScale=1, 20 s cho **dup=0, gap=0** (trước đây tăng vô ích); TimeScale>1 vẫn gap do time128 là giây thật (hiện tượng test nhanh).
- Bảng track C2Center sửa thứ tự; status.txt ghi qua .tmp + MoveFileEx; lat kẹp ±89.9 + chặn chia 0; kiểm bounds TRƯỚC khi SyncStore.
- Audit runtime **10/10 PASS**: timeout 10.109 ms, reconnect 1.009 ms (offset +5000), DEL qua nút Xoá 1.899 ms, đóng C2Center 229 ms, phiên RadarSim 0,0,0, đóng RadarSim 221 ms, cổng 8000/8100/8200 sạch, 0 radar enabled không mở link (audit_report.txt).
- Soát tĩnh: không deadlock/UAF; còn hạn chế ghi dưới.

## Gói sạch trước khi nén
- Tổng **20 MB**: src 967K, docs 1,2M, .crew 28K, build 568K (script + 24 file bằng chứng), bin 18M (chỉ 7 exe Release), run_in_one.bat, sln.
- Đã xoá: obj, bin/Win32/Debug, .vs, run_demo, build\run, PDB/ILK/IOBJ/IPDB, log rời ở gốc, file rác `nul`, buildlogsb*.log, RadarSim.vcxproj.user.
- Không còn process RadarSim/C2Center/C2Test/MSBuild/LinkTests.

## Chưa kiểm / nợ
- RadarSim <-> C2Test gốc: CHƯA kiểm (automation không điền được ô nhập của C2Test cũ; C2Center<->TestScr đã đạt). Cần bấm tay.
- Nhiều máy thật, tường lửa UDP, tải nặng 300 track x 3 radar, mở sln bằng IDE VS2015: chưa kiểm.
- Giới hạn giao thức: 20 record/block, 1 block/s -> N track có chu kỳ max(5, ceil(N/20)) s (300 track ≈ 15 s); C2 ngoại suy 60 s.
- "Sửa radar" trong C2Center = Remove+Add nên linkId/màu/history đổi; DlgLinks RadarSim chỉ áp dụng sau khởi động lại (dialog đã ghi).
- build\b4_accept.sh chưa chạy end-to-end (các thành phần đã chạy riêng, đạt).
- src\RadarSim\Common\Test_Core.cpp cũ (không trong vcxproj) còn tham chiếu Asterix.h/Control.h — rác, không ảnh hưởng build.
- Số lần hỏi người dùng: 1/3. Leo thang model: không (workhorse-2 free cho B3).
**Thiết kế:** .crew\B2_RADARSIM_DESIGN.md, B3_C2CENTER_DESIGN.md, B4_ACCEPTANCE_PLAN.md; bằng chứng build\logs\.
