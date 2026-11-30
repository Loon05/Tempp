# HƯỚNG DẪN C2_RADARSIM

> Bản trực quan (khuyến nghị cho người mới): **docs/HUONG_DAN.html** — mở bằng trình duyệt, tự chứa, có sơ đồ/ảnh chụp/hex tương tác.
Tài liệu giảng dạy cho người mới vào dự án: đọc xong hiểu hệ thống gồm những gì, chạy thử ra sao,
và tin được những gì / chưa tin được cái gì.

Phạm vi: toàn bộ mã nguồn trong D:\ClaudeCode\C2_RADARSIM (AsterixLib, LinkLib, RadarSim,
C2Center, LinkTests, ProbeCenter). Mốc build: v140 (VS2015 toolset), /MT, MFC tĩnh.

Quy ước đọc tài liệu:
- Mọi khẳng định kỹ thuật đều kèm "đường dẫn: hàm" để bạn mở lại kiểm chứng.
- Chỗ nào tài liệu này KHÔNG kiểm được thì ghi rõ "CHƯA KIỂM" và tập trung ở mục 9.3.
- Số liệu nghiệm thu giữ nguyên như log, không làm tròn.

--------------------------------------------------------------------------------
## 1. TỔNG QUAN
--------------------------------------------------------------------------------

### 1.1 Bài toán

Ta cần một hệ thống mô phỏng trạm radar và trung tâm chỉ huy (C2) nói chuyện với nhau bằng
giao thức ASTERIX CAT-061/062/063 trên UDP, để:
- kiểm thử giao thức mà không cần radar thật,
- kiểm thử phần hiển thị tình huống (PPI) mà không cần dữ liệu thật,
- tái hiện được các lỗi khó: lệch giờ giữa radar và C2, gói đến muộn, radar nhảy giờ, gói mất.

Điểm mấu chốt của dự án: radar và C2 có đồng hồ khác nhau. Bài toán khó nhất không phải vẽ
đường tròn radar, mà là trả lời câu "track này ở đâu tại đúng thời điểm T?" khi hai máy lệch giờ.

### 1.2 Ba tầng, một chiều phụ thuộc

    +-----------------------------------------------------------+
    |  AsterixLib   (mã hoá/giải mã ASTERIX, giữ nguyên, không sửa) |
    +-----------------------------------------------------------+
                  ^                              ^
                  |                              |
    +-----------------------------+   +-------------------------+
    | LinkLib (thuần C++, KHÔNG MFC)|   | LinkTests (140 test)    |
    | PurServer / C2Client / C2Hub |   | AsterixTests            |
    | TrackTable / TrackHistory    |   +-------------------------+
    | ClockSync / Merge / LinkLog  |
    +-----------------------------+
        ^                    ^
        |                    |
    +-----------+     +-------------+     +--------------+
    | RadarSim  |     |  C2Center   |     | ProbeCenter  |
    | (MFC)     |     |  (MFC mới)  |     | (console)    |
    +-----------+     +-------------+     +--------------+

Quy tắc phụ thuộc (kiểm ở src/LinkLib/include/link/*.h):
- LinkLib chỉ đưa ra header trong namespace lnk, không lộ AsterixLib ra ngoài
  (src/LinkLib/include/link/LinkTypes.h: "khong phu thuoc MFC, khong lo AsterixLib ra header cong khai").
- RadarSim và C2Center chỉ gọi LinkLib, không gọi AsterixLib trực tiếp.
- Vì LinkLib không có MFC, nó build được cho cả console (ProbeCenter) và test (LinkTests).

### 1.3 Sơ đồ pipeline: một track đi từ RadarSim tới PPI của C2Center

    RadarSim.exe (máy radar)                                C2Center.exe (máy C2)
    ======================                                 =====================

    [UI thread]                                            [UI thread]
    CDlgTrack (modal)                                      CMainDlg::OnTimer (500 ms)
       | DoModal() IDOK                                        |
       v                                                       | m_hub.Links()
    m_tracks.Add(C2_Track)                                     | m_hub.Merged(nowMs, 60000)
       |  (CC_Track: danh sách quỹ đạo + cờ "bia mộ")          | m_hub.Events() / Packets()
       |                                                       v
    LogicTick() mỗi 1 s                                    CCenterView::SetData + Refresh
       |  - Advance(C2_MOTION_SEC, t128)  (vị trí + time128)     |
       |  - SyncStore(): C2_Track -> lnk::LinkTrack             | OnPaint: memDC -> BitBlt
       v                                                       v
    m_store (ITrackSource, thuộc LinkLib)                  PPI: blip tròn/xoi, nhãn TN, màu theo link

       | PurServer (thread mạng riêng) đọc m_store
       | mỗi TrackUpdatePeriodSec (=5 s, chia timeScale)
       v
    UDP CAT-062  ------>  mạng  ------>  C2Client (thread riêng, 1 socket/link)
                                             |
                                             | ClockSync::Observe(time128, stamp RX)
                                             | TrackTable::Upsert -> TrackHistory::Add
                                             v
                                        C2Hub (bảng hợp nhất khoá (linkId, TN))

Điểm cần nhớ: hai luồng khác nhau, không chia sẻ con trỏ UI.
- RadarSim: UI thread sở hữu m_tracks (CC_Track); PurServer chỉ thấy m_store.
  Cầu nối là SyncStore() chạy trên UI thread (src/RadarSim/MainDlg.cpp: CMainDlg::SyncStore).
- C2Center: C2Hub sở hữu TrackTable; UI thread chỉ gọi hàm snapshot
  (Links(), Merged(), Events().Snapshot()) rồi vẽ.

### 1.4 Trình tự một lần "track mới"

    1. Người dùng bấm Thêm (RadarSim)         CMainDlg::OnAdd
    2. Hộp thoại nhập track                    CDlgTrack::DoModal
    3. Ghi vào danh sách + time128 = NowTime128()   CMainDlg::NowTime128
    4. SyncStore() đẩy sang LinkLib            CMainDlg::SyncStore -> m_store.Upsert
    5. PurServer gửi block CAT-062 kế tiếp      (thread mạng, 5 s/scale)
    6. C2Client nhận, đóng dấu giờ RX           ClockSync::Observe
    7. Vào bảng + lịch sử                      TrackTable::Upsert, TrackHistory::Add
    8. UI C2 đọc snapshot, vẽ PPI               CMainDlg::OnTimer -> CCenterView::Render

### 1.5 Bằng chứng hệ thống đã chạy

- LinkTests: 140/140 test xanh (Debug và Release), theo build/run_suite_v140.sh.
- Kịch bản B2 (một radar, streaming): build\logs\b2_green2.txt ghi
  STREAMING 108 ms, PEAK_TRACKS 4, RX062 12, DEL_MS 8962, Q=TWOWAY.
- Đấu chéo TestScr (bộ phát thật) với C2Center: state=3, 3 track, ảnh build\logs\b4_testscr.png.

Đọc các con số này đúng cách:
- STREAMING 108 ms: từ lúc mở tiến trình tới lúc link vào trạng thái STREAMING.
- DEL_MS 8962: độ trễ đo được của kịch bản (gần 9 s), không phải độ trễ mạng.
- Q=TWOWAY: ClockSync đã có mẫu hai chiều, tức offset đáng tin hơn chế độ một chiều.

--------------------------------------------------------------------------------
## 2. CẤU TRÚC CODE
--------------------------------------------------------------------------------

### 2.1 Cây thư mục

    C2_RADARSIM\
    |   C2_RADARSIM.sln              solution VS (Win32, Debug/Release)
    |   run_in_one.bat               chạy demo 1..3 radar + 1 C2Center
    |   (không có hub_tol.ini trong bản sạch: đây là file tạm do test HUB_03 tạo)
    |
    +--- src\
    |     +--- AsterixLib\           mã hoá/giải mã ASTERIX (giữ nguyên)
    |     +--- LinkLib\              thư viện giao thức, thuần C++, không MFC
    |     |      include\link\      C2Client, C2Hub, ClockSync, LinkLog, LinkTypes,
    |     |                          Merge, PurServer, TrackHistory, TrackStore
    |     |      src\               phần cài đặt
    |     +--- RadarSim\            app MFC: trạm radar giả lập
    |     |      Common\            dữ liệu dùng chung phía radar (RadarTrack.h)
    |     +--- C2Center\            app MFC: trung tâm C2 (mới)
    |     +--- LinkTests\           test giao thức + đồng bộ giờ (140 test)
    |     +--- AsterixTests\        test bộ mã hoá/giải mã
    |     +--- C2Test\              bộ phát/kiểm thử phía C2 (dùng trong đấu chéo)
    |     +--- TestScr\             bộ phát kịch bản (nguồn của ảnh b4_testscr.png)
    |     +--- ProbeCenter\         công cụ console
    |
    +--- build\
    |     logs\                      log build + log nghiệm thu
    |     run_suite_v140.sh          chạy cả chuỗi nghiệm thu
    |     run_repeat_v140.sh         chạy lặp để tìm test chập chờn
    |     b4_accept.sh, b4_gui_lib.ps1, b4_radars.ps1, check_radarsim_b2.sh
    |     Common.props              thuộc tính build dùng chung
    |
    +--- bin\                       đầu ra: Win32\Debug, Win32\Release
    +--- docs\                      SPEC.md + tài liệu này
    +--- obj\                       trung gian build

### 2.2 Vai trò từng project

    Project        Loại        Vai trò
    -------------  ----------  ------------------------------------------------------------
    AsterixLib     static lib  Bộ mã hoá/giải mã ASTERIX. Không sửa trong dự án này.
    LinkLib        static lib  Giao thức: server radar (PurServer), client C2 (C2Client),
                               hub nhiều radar (C2Hub), bảng track (TrackTable), lịch sử
                               (TrackHistory), đồng bộ giờ (ClockSync), hợp nhất (Merge),
                               log vòng (LinkLog). Không MFC, không UI.
    RadarSim       app MFC     Giả lập trạm radar: quản lý quỹ đạo, PPI, bảng phiên, log gói.
    C2Center       app MFC     Trung tâm: nhiều link radar, PPI hợp nhất, bảng track,
                               trạng thái đồng bộ giờ, xuất c2center_status.txt.
    LinkTests      console     Nơi "luật" được kiểm: bắt tay, timeout, retry, gói muộn,
                               tombstone, nhảy giờ, nửa đêm.
    AsterixTests   console     Kiểm bộ mã hoá/giải mã độc lập với mạng.
    ProbeCenter    console     Dò nhanh một radar từ dòng lệnh.
    C2Test         console     Đối tác kiểm thử phía C2 (dùng cho đấu chéo).
    TestScr        console     Phát kịch bản cố định.

### 2.3 Ranh giới quan trọng

1. LinkLib là nơi duy nhất biết ASTERIX. RadarSim chỉ đưa dữ liệu "người" (độ, mét, m/s).
   Bằng chứng: struct RadarTrack trong src/RadarSim/Common/RadarTrack.h chỉ có double/uint8_t/string.
2. LinkLib không biết MFC. Bằng chứng: các header trong src/LinkLib/include/link/ không include
   afxwin/afx. Nhờ vậy LinkTests chạy được không cần desktop.
3. ClockSync là lớp thuần (không thread, không IO): src/LinkLib/include/link/ClockSync.h.
   Nhờ vậy test được bằng cách bơm Stamp giả. Đây là lý do toàn bộ logic giờ nằm ở đây
   chứ không rải trong C2Client.

### 2.4 File cấu hình

    File                 Ai đọc                               Nội dung
    -------------------  ------------------------------------  -----------------------------
    radar.ini            RadarSim, cạnh file .exe              [Radar] SAC, SIC, Name, BindIp,
                         (MainDlg::OnInitDialog dựng đường     RequestPort, AllowedUids,
                         dẫn từ GetModuleFileName)             TimeScale, TrackUpdatePeriodSec,
                                                               ClockOffsetSec, SeedTracks,
                                                               CenterLat/Lon, RangeKm,
                                                               BoundLat/Lat/Lon/Lon
    c2center.ini         C2Center, cạnh file .exe              [Center] Uid, BindIp, TimeScale;
                         (C2Center MainDlg::OnInitDialog)      [RadarN] Name, Ip, Port, Enabled,
                                                               LocalPort (tuỳ chọn); [View]
                                                               CenterLat, CenterLon, RangeKm
    c2center_status.txt  C2Center tự ghi mỗi 1 s               một dòng/link cho script đọc
                         (CMainDlg::WriteStatus, timer số 2)

Chi tiết đọc radar.ini: src/RadarSim/CLocal.h: C2_Local::Load. Có tương thích ngược: thiếu
RequestPort thì đọc [Net] ListenPort, vẫn thiếu thì lấy 8000 (CLocal.h, đoạn "Tuong thich nguoc").
Lưu ý nhỏ: giá trị mặc định khai báo của thành viên là 10000, nhưng Load() luôn ghi đè bằng
RequestPort/[Net]ListenPort/8000 — đừng chỉ nhìn khai báo.

--------------------------------------------------------------------------------
## 3. MFC — NHỮNG CHỖ DỄ SAI
--------------------------------------------------------------------------------

### 3.1 .rc, resource.h, DDX

Mỗi app có một file .rc khai báo hộp thoại; resource.h sinh ra các ID (IDD_..., IDC_...).
Trong code, ID xuất hiện ở hai nơi:

1. Constructor của lớp dialog: gắn lớp với mẫu hộp thoại
       CMainDlg::CMainDlg(CWnd* pParent) : CDialogEx(IDD_RADARSIM_DIALOG, pParent) {}
       (src/RadarSim/MainDlg.cpp)
       CMainDlg::CMainDlg(CWnd* pParent) : CDialogEx(IDD_C2CENTER_DIALOG, pParent) {}
       (src/C2Center/MainDlg.cpp)

2. DoDataExchange: DDX_Control nối biến thành viên với control thật
       DDX_Control(pDX, IDC_LIST_TRACK, m_listTrack);
       DDX_Control(pDX, IDC_LIST_SESS,  m_listSess);
       DDX_Control(pDX, IDC_ED_IPINFO,  m_edIPInfo);
       DDX_Control(pDX, IDC_RADAR,      m_radar);
       (CMainDlg::DoDataExchange, RadarSim)

Vì sao phải có DDX_Control: nếu không, m_radar là một CStatic "rỗng" không gắn HWND, và
PreSubclassWindow của CRadarView sẽ không được gọi — PPI sẽ trắng. Đây là lỗi kinh điển.

### 3.2 Message map

    BEGIN_MESSAGE_MAP(CMainDlg, CDialogEx)
        ON_WM_TIMER()
        ON_WM_DESTROY()
        ON_BN_CLICKED(IDC_BTN_ADD,   &CMainDlg::OnAdd)
        ON_BN_CLICKED(IDC_BTN_LINKS, &CMainDlg::OnLinks)
        ...
    END_MESSAGE_MAP()

Ba loại entry bạn sẽ gặp:
- ON_WM_TIMER / ON_WM_PAINT / ON_WM_DESTROY: thông điệp chuẩn, không có ID.
- ON_BN_CLICKED(IDC_..., &Lop::Ham): nút bấm, có ID.
- ON_WM_ERASEBKGND: chặn xoá nền (RadarView, CCenterView đều khai báo).

Điểm dễ sai: khai báo ON_WM_TIMER nhưng quên SetTimer thì OnTimer không bao giờ chạy; hoặc
SetTimer với ID khác ID kiểm tra trong OnTimer. Trong dự án, ID timer là hằng có tên:
- RadarSim: SetTimer(1, 500) và OnTimer kiểm nIDEvent == 1.
- C2Center: kTimerUi = 1 (500 ms), kTimerStatus = 2 (1000 ms).
- RadarView: kTimerId = 1, kTimerMs = 40.

### 3.3 Timer: ba nhịp khác nhau, đừng trộn

    Nơi                       Chu kỳ   Việc làm
    ------------------------  -------  ------------------------------------------------
    RadarSim CMainDlg         500 ms   ++m_tick500; mỗi 2 nhịp gọi LogicTick() (1 s);
                                       4 hàm Refresh (track, phiên, IP, info)
    RadarSim CRadarView       40 ms    xoay tia quét 90°/s; mỗi 25 nhịp (1 s) Fit()
    C2Center CMainDlg         500 ms   đọc snapshot hub, vẽ lại bảng + PPI
    C2Center CMainDlg        1000 ms   WriteStatus() ghi c2center_status.txt

Vì sao RadarSim tách 500 ms / 1 s: vẽ 2 lần/giây là đủ mượt cho bảng, còn logic vị trí
(Advance) chỉ cần 1 s. Vì sao RadarView 40 ms: 25 fps cho tia quét trông liền mạch; dữ liệu
track chỉ đổi 1 s/lần nên Fit() hạ xuống 1 s để không tốn CPU.

Chú ý: "1 s" ở đây là 1 s theo đồng hồ máy, KHÔNG chia timeScale. timeScale chỉ chia các khoảng
giao thức phía LinkLib (xem 4.5). Đây là chủ ý: tua nhanh giao thức mà không tua nhanh UI.

### 3.4 Thread mạng KHÔNG đụng UI — mẫu "snapshot"

    [thread mạng của LinkLib]                [UI thread]
    đọc/ghi TrackTable (có mutex)   ---->    gọi Links(), Merged(), Tracks(),
    ghi EventLog, PacketLog (mutex)          Events().Snapshot(), Packets().Snapshot()
    KHÔNG biết HWND, KHÔNG gọi CWnd          chỉ đọc bản sao, rồi vẽ

Bằng chứng:
- src/LinkLib/include/link/LinkLog.h: EventLog::Snapshot() const, PacketLog::Snapshot() const
  trả std::vector (bản sao), có mutable std::mutex.
- src/C2Center/DlgLog.cpp (đầu file): "doc snapshot tu C2Hub (thread-safe) tren UI thread;
  khong goi network thread."
- src/C2Center/MainDlg.cpp (đầu file): "Moi thao tac UI chay tren UI thread; chi doc snapshot
  tu C2Hub".
- src/RadarSim/MainDlg.cpp (đầu file): "Mang do lnk::PurServer (LinkLib) lo; UI -> TrackStore
  la 1 chieu."

Lợi ích: không có lock giữa UI và mạng; UI chậm (ví dụ kéo cửa sổ) không làm rớt gói;
thread mạng chết không treo UI.

### 3.5 PostMessage: dự án này CỐ Ý không dùng

Trong các file UI đã đọc (RadarSim/MainDlg.cpp, RadarView.cpp, C2Center/MainDlg.cpp,
CCenterView.cpp, DlgLog.cpp) KHÔNG có lời gọi PostMessage/SendMessage nào để đẩy dữ liệu từ
thread mạng lên UI. (Đã đọc toàn văn 5 file này; chưa grep toàn bộ source — xem 9.3.)

    Tiêu chí              PostMessage từ thread mạng          Snapshot + timer (đang dùng)
    --------------------  ----------------------------------   ---------------------------------
    Độ trễ hiển thị        tức thì (khi có gói)                 tối đa 500 ms
    Số thông điệp         tỉ lệ với số gói (có thể rất nhiều)  cố định 2 lần/giây
    Nguy cơ              HWND chết khi thread còn gửi ->       không có HWND trong thread mạng
                          crash / message rác
    Dữ liệu bị bỏ          không (nếu hàng đợi không tràn)      có (bản sao chỉ là ảnh chụp)
    Test được không       cần message loop                     không cần; test gọi Snapshot()
    Khi đóng cửa sổ       phải chờ thread dừng mới an toàn      chỉ cần Stop() rồi mới Destroy

Với hệ thống này, dữ liệu track vốn đã "cũ" 5 s theo chu kỳ giao thức, nên trễ 500 ms khi hiển
thị là không đáng kể; đổi lại bỏ được toàn bộ lớp nguy hiểm HWND-xuyên-thread.
Nếu cần phản ứng tức thì sau này, cách đúng vẫn là PostMessage một thông điệp "có dữ liệu mới"
(không mang dữ liệu), rồi UI đọc snapshot — không gửi con trỏ.

### 3.6 GDI double-buffer

    void CRadarView::OnPaint()                    (src/RadarSim/RadarView.cpp)
    {
        CPaintDC dc(this);
        CRect rc; GetClientRect(&rc);
        if (rc.IsRectEmpty() || rc.Width() < 40 || rc.Height() < 40) return;

        CDC memDC; CBitmap bmp;
        if (!memDC.CreateCompatibleDC(&dc)) return;
        if (!bmp.CreateCompatibleBitmap(&dc, rc.Width(), rc.Height())) return;
        CBitmap* oldBmp = memDC.SelectObject(&bmp);

        Render(memDC, rc);                                  // vẽ toàn bộ lên bitmap

        dc.BitBlt(0, 0, rc.Width(), rc.Height(), &memDC, 0, 0, SRCCOPY);
        memDC.SelectObject(oldBmp);                         // trả bitmap cũ về DC
    }

CCenterView::OnPaint (src/C2Center/CCenterView.cpp) giống từng dòng — khuôn này được chép có chủ ý.

Bốn chi tiết bắt buộc, sai một cái là nhấp nháy hoặc rò GDI:

1. SelectObject(&bmp) phải lưu oldBmp và trả lại trước khi memDC/bmp bị huỷ.
   Không trả lại -> bitmap còn bị chọn trong DC -> huỷ bitmap thất bại -> rò GDI.
2. Không vẽ trực tiếp lên CPaintDC, nếu không từng nét hiện ra trước mắt.
3. ON_WM_ERASEBKGND được khai báo và Invalidate(FALSE) được dùng (RadarView::OnTimer)
   để không xoá nền trước khi vẽ -> hết nháy.
4. Mọi CPen/CBrush/CFont tạo trong Render phải được chọn ra khỏi DC trước khi destructor chạy.

Chi tiết 4 là chỗ dễ rò nhất. Xem CRadarView::Render:

    for (int i = 0; i < kSeg; ++i) {
        CPen beam(PS_SOLID, 1, RGB(0, grn, 0));
        CPen* prev = g.SelectObject(&beam);
        ... MoveTo/LineTo ...
        g.SelectObject(prev);        // beam ra khỏi DC trước khi hết vòng lặp
    }
    ...
    if (oldF) g.SelectObject(oldF);
    g.SelectObject(oldBr);
    g.SelectObject(oldPen);

CBrush lấy từ stock (GetStockObject(NULL_BRUSH) qua CBrush::FromHandle) KHÔNG được delete —
code ghi chú rõ "stock -> khong delete".

Nội dung vẽ:
- nền FillSolidRect RGB(3, 14, 8),
- 3 vòng cự ly 1/3, 2/3, 1.0 + 4 trục + 2 đường chéo 45°,
- blip: Ellipse bán kính 3 px; track ngoài tầm bị kẹp vào vành, đổi màu xám,
- nhãn số hiệu TN cạnh blip,
- góc dưới trái "Range: ... km", góc trên trái tâm (lat, lon),
- RadarView thêm tia quét: kSweepDegPerSec = 90 (4 s/vòng), vệt kTrailDeg = 60°,
  độ sáng tăng theo bình phương khoảng cách tới tia (grn = 8 + 150*f*f),
- CCenterView khác: màu theo linkId (kPalette 8 màu); track đã ngoại suy vẽ hình thoi rỗng
  thay vì hình tròn — nhìn là biết "vị trí suy ra, không phải đo".

Tâm và tầm (Fit):
- cfgLat_/cfgLon_ khác 0 -> tâm cố định; bằng 0 -> trung bình cộng các track (centroid).
- cfgRange/cfgRangeKm > 0 -> cố định; bằng 0 -> bán kính bao trọn dữ liệu x 1.2, làm tròn
  "đẹp" theo 1/2/5 x 10^k (NiceRange, 37 km -> 50 km).
- RadarView::Fit gọi mỗi 1 s (kFitEveryTicks = 25 lần 40 ms) nên PPI tự "zoom" theo dữ liệu.
- CCenterView::Fit gọi từ Refresh() sau khi MainDlg đặt dữ liệu mới.

Render dùng phép chiếu equirectangular cục bộ (dN = dLat*111320, dE = dLon*111320*cos(lat));
sai số tăng khi tầm rất lớn, nhưng với PPI vài chục km thì không đáng kể. Merge.h dùng
111194.9 m/độ — hai hằng số khác nhau giữa hiển thị và hợp nhất; đây là chủ ý (mục 8).

### 3.7 CListCtrl — bốn mẹo đang dùng

1. Tạo cột một lần trong SetupColumns(), kèm LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES;
   C2Center thêm LVS_EX_DOUBLEBUFFER (giảm nháy khi bảng cập nhật 2 lần/giây).

2. Không DeleteAllItems mỗi nhịp nếu không cần. RadarSim::RefreshTracks so sánh số dòng và
   TN từng dòng trước:
       bool needRebuild = ((int)snap.size() != m_listTrack.GetItemCount());
       if (!needRebuild) for (...) if (GetItemData(i) != snap[i].d.tn) { needRebuild = true; break; }
   Chỉ khi cần mới dựng lại; còn lại chỉ SetItemText.

3. Giữ lựa chọn qua lần refresh: đọc TN dòng đang chọn, dựng lại, tìm lại TN đó và
   SetItemState(LVIS_SELECTED | LVIS_FOCUSED) + EnsureVisible. Nhờ vậy bấm Xoá không nhảy dòng.

4. Ghim dữ liệu vào dòng bằng SetItemData(i, TN) — không dùng chỉ số dòng làm khoá, vì chỉ số
   đổi khi sắp xếp lại. Đây là lý do OnEdit/OnDel đọc TN từ GetItemData(sel).

C2Center thì ngược lại: RefreshTracks gọi DeleteAllItems mỗi 500 ms. Chấp nhận được vì bảng
nhỏ và thứ tự dữ liệu hợp nhất đổi liên tục; nếu số track tăng, hãy chép mẹo số 2 sang.

### 3.8 Modeless dialog (cửa sổ phụ không chặn)

    // RadarSim: OnInitDialog
    m_pSess = new CDlgSess(&m_events, this);
    if (m_pSess->Create(IDD_SESS_DIALOG, this)) { m_pSess->ShowWindow(SW_HIDE); ... }
    m_pBlock = new CDlgBlock(&m_packets, this);
    if (m_pBlock->Create(IDD_BLOCK_DIALOG, this)) m_pBlock->ShowWindow(SW_HIDE);

    void CMainDlg::OnSessToggle()
    {
        if (!m_pSess) return;
        if (!::IsWindow(m_pSess->GetSafeHwnd())) { m_pSess = nullptr; return; }
        if (m_pSess->IsWindowVisible()) m_pSess->ShowWindow(SW_HIDE);
        else { m_pSess->ShowWindow(SW_SHOW); m_pSess->SetForegroundWindow(); m_pSess->Refresh(); }
    }

Ba điều bắt buộc với modeless:
1. new + Create (không DoModal), giữ con trỏ thành viên.
2. Đóng bằng nút X phải là ẨN, không phải huỷ. CDlgLog::OnCancel:
       void CDlgLog::OnCancel() { if (GetSafeHwnd()) ShowWindow(SW_HIDE); }
   Nếu DestroyWindow ở đây, lần sau bấm nút sẽ có HWND chết -> crash.
3. Huỷ thật chỉ ở OnDestroy của cửa sổ cha, sau khi đã Stop() thread mạng.

C2Center tạo hai CDlgLog cùng lớp, phân biệt bằng tham số mode:
    m_pEvents = new CDlgLog(&m_hub, 0, this);   // 0 = nhật ký sự kiện
    m_pPkts   = new CDlgLog(&m_hub, 1, this);   // 1 = nhật ký gói tin (hex)
HexOf in tối đa 64 byte đầu, mỗi byte "%02X " rồi "..." nếu dài hơn. Giới hạn hiển thị:
kMaxEvents = 300, kMaxPackets = 500 dòng cuối (DlgLog.cpp).

### 3.9 Đóng cửa sổ: thứ tự là bắt buộc

    void CMainDlg::OnDestroy()                     // RadarSim
    {
        KillTimer(1);
        m_server.Stop();               // dừng thread mạng TRƯỚC khi huỷ dialog con
        if (m_pSess && ::IsWindow(...)) m_pSess->DestroyWindow();
        if (m_pBlock && ::IsWindow(...)) m_pBlock->DestroyWindow();
        delete m_pSess;  m_pSess = nullptr;
        delete m_pBlock; m_pBlock = nullptr;
        CDialogEx::OnDestroy();
    }

    void CMainDlg::OnDestroy()                     // C2Center
    {
        KillTimer(kTimerUi);
        KillTimer(kTimerStatus);
        m_hub.Stop();                  // ngắt sạch TRƯỚC khi huỷ dialog con
        ... DestroyWindow + delete CDlgLog ...
        CDialogEx::OnDestroy();
    }

Giải thích thứ tự:
1. KillTimer trước: không để OnTimer chạy trên đối tượng đang bị huỷ.
2. Stop() trước: PurServer::Stop() đóng mọi socket và join thread; C2Hub::Stop() ngắt sạch
   mọi link (TER_SERVICE -> REQ_DISCONN). Huỷ dialog con trước là mô hình sai.
3. Stop() cũng là lý do radar gửi được TSE/ngắt phiên đúng cách khi đóng app: đóng cửa sổ
   không phải "rút dây mạng", mà là thoát êm.

Hệ quả thực hành: khi chạy demo, đóng C2Center TRƯỚC rồi mới đóng RadarSim — script
run_in_one.bat in đúng lời nhắc này (xem 7.3).

--------------------------------------------------------------------------------
## 4. UDP — GIAO THỨC
--------------------------------------------------------------------------------

### 4.1 Vì sao UDP

- Dữ liệu track là "trạng thái mới nhất", mất một gói thì gói sau 5 s đã thay thế.
- Cần nhiều client (nhiều C2) cùng nhận từ một radar.
- Cần mô phỏng đúng điều kiện thật (mất gói, đến muộn, trùng) — TCP che mất các hiện tượng này.

Cái giá: tự làm bắt tay, keep-alive, phát hiện chết, xử lý gói muộn. Toàn bộ nằm trong LinkLib.

### 4.2 Vòng đời socket

Phía radar (lnk::PurServer, src/LinkLib/include/link/PurServer.h):
    Start(cfg, source, events, packets)
      - mở socket UDP bind tại cfg.bindIp : cfg.requestPort   (cổng YÊU CẦU)
      - mở sẵn các socket phiên: requestPort+1 .. requestPort+MAX_PUR_SESSIONS
      - tạo thread mạng: recvfrom trên mọi socket, xử lý rồi sendto
      - false nếu bind lỗi -> RadarSim hiện AfxMessageBox và ghi m_startError
    Stop(): đóng mọi socket, join thread; gọi lại được
    Sessions() / Stats() / LastError(): ảnh chụp trạng thái cho UI

Phía C2 (lnk::C2Client, src/LinkLib/include/link/C2Client.h):
    Start(cfg, table, events, packets)
      - mở 1 socket UDP; localPort = 0 nghĩa là HỆ ĐIỀU HÀNH cấp cổng ephemeral
      - gửi REQ_CONNECT ngay
      - khi nhận ACK_CONNECT: tự chuyển sang DEF_SERVICE(SID=2), rồi nhận ACK_SERVICE
    Stop(): TER_SERVICE -> (ACK_TERSERV hoặc hết 10 s/scale) -> REQ_DISCONN ->
            (ACK_DISCONN hoặc hết 10 s/scale) -> đóng; xoá track của link
    Abort(): đóng ngay, không gửi gì; xoá track của link

Ghi chú: source == nullptr / table == nullptr làm Start() trả false. Đây là lý do RadarSim phải
tạo m_store và C2Hub phải có TrackTable trước khi Start.

### 4.3 Cổng — bảng tra

    Thành phần                  Cổng                          Ai chọn
    --------------------------  ----------------------------  -----------------------------
    Radar, cổng yêu cầu         RequestPort, mặc định 8000    radar.ini
    Radar, cổng phiên 1..10     RequestPort+1 .. +10          PurServer, tự động
    ACK_CONNECT gửi từ          cổng PHIÊN, không phải cổng   PurServer (điểm dễ hiểu sai)
                                yêu cầu
    C2 client                   ephemeral (localPort=0)       hệ điều hành
    C2 (tuỳ chọn)               LocalPort trong c2center.ini  người dùng, khi cần cố định
                                                              để mở tường lửa

Vì sao ACK phải đi từ cổng phiên: sau bắt tay, mọi gói của phiên đi trên cổng phiên; nếu ACK
phát từ cổng yêu cầu, client sẽ thấy hai nguồn khác nhau. RadarSim hiển thị cặp này trong bảng
phiên: cột "Cổng phiên" và "Client IP:port" (CMainDlg::RefreshSessions).

MAX_PUR_SESSIONS = 10, MAX_LINKS = 32, MAX_TN = 4095 (src/LinkLib/include/link/LinkTypes.h).

### 4.4 Bắt tay — sơ đồ và byte

    C2 (uid=2, ephemeral)                     Radar (yêu cầu 8000, phiên 8001..8010)
      |                                          |
      |-- REQ_CONNECT ------------------------>  |  vào cổng 8000
      |                                          |  kiểm uid trong AllowedUids
      |<-------------- ACK_CONNECT (sac,sic,T) --|  từ cổng 8001 (cổng phiên)
      |                                          |
      |-- DEF_SERVICE (SID=2) ---------------->  |  vào cổng 8001
      |<-------------- ACK_SERVICE (SID=2) ------|  từ cổng 8001
      |                                          |
      |   ===== LINK_STREAMING =====             |
      |                                          |
      |-- REQ_CONNECT (keep-alive) ----------->  |  mỗi 60 s/scale, tới cổng phiên
      |<-------------- ACK_CONNECT --------------|  (đồng thời là mẫu đồng bộ giờ)
      |                                          |
      |<-------------- CAT-062 block ------------|  mỗi 5 s/scale
      |<-------------- CAT-063 ------------------|  mỗi 60 s/scale
      |                                          |
      |-- TER_SERVICE ------------------------>  |  khi Stop
      |<-------------- ACK_TERSERV --------------|
      |-- REQ_DISCONN ------------------------>  |
      |<-------------- ACK_DISCONN --------------|
      |   đóng socket                            |

  Lưu ý dung lượng: mỗi block CAT-062 tối đa 20 bản ghi và PurServer gửi 1 block/giây (SRV-12),
  nên với N quỹ đạo chu kỳ làm mới thực tế là max(5, ceil(N/20)) giây: 100 track ≈ 5 s, 300 track ≈ 15 s.
  C2 ngoại suy tối đa 60 s (Merge). Đây là giới hạn giao thức, không phải lỗi.

Khung CAT-061 (byte đầu là CAT=0x3D, byte 2-3 là độ dài):

    REQ_CONNECT   "3D 00 09 A8 11 <uid> <t t t>"
                  CAT  LEN=9  FSPEC  I061/030 = uid, I061/140 = time (3 octet, 1/128 s)
    ACK_CONNECT   "3D 00 0B CA 13 <sac> <sic> <t t t> 01"
                  thêm I061/010 (SAC/SIC) và 1 octet trạng thái/khe
    REJ_CONNECT   "3D 00 0D C9 04 14 <sac> <sic> <t t t> 01 <40|code>"
    DEF_SERVICE   "3D 00 0A AC 21 <uid> <t t t> <sid>"
    ACK_SERVICE   "3D 00 0B CC 26 <sac> <sic> <t t t> <sid>"
    TSE/ACK_TERSERV  "3D 00 0B CC 2E ..."
    CAT-063       "3F 00 0C F4 01 <sac> <sic> 02 00 00 01 00"

Ba điều cần hiểu:
- Độ dài đếm theo octet, tính cả 3 octet header; LEN=9 nghĩa là toàn gói 9 byte.
- Byte "01" ở ACK_CONNECT/REJ_CONNECT là trường trạng thái 1 octet, không phải SAC.
- Không có mã giao dịch trong ACK. Đây là lý do ClockSync chỉ giữ MỘT REQ đang chờ; gọi
  OnReqSent lần nữa sẽ thay REQ cũ (ClockSync.h). Hai REQ quá gần -> ACK bị ghép sai, loại
  (rejectedAcks++).

### 4.5 Nhịp, timeout, retry — tất cả chia timeScale

    Việc                          Giá trị (timeScale = 1)   Ghi chú
    ----------------------------  ------------------------  -----------------------------
    keep-alive REQ_CONNECT        60 s                      tới cổng phiên; đồng thời là
                                                            mẫu đo giờ hai chiều
    timeout phiên                 180 s                     không nghe gì -> coi như chết
    retry khi chưa nối được       0 / 60 / 60 / 300 s       RetryDelaySec(attemptsMade)
                                                            (LinkTypes.h)
    TSE (track kết thúc)          2 lần, cách 1 s           PurConfig::tseRepeat = 2
    cập nhật track (CAT-062)      5 s                       TrackUpdatePeriodSec
    CAT-063                       60 s                      trạng thái trạm
    ACK timeout (đo giờ)          3000 ms                   ClockSyncConfig::ackTimeoutMs
    syncBurst                     3 REQ thêm, cách 1 s      ClientConfig mặc định

timeScale=10 nghĩa là keep-alive 6 s, track 0,5 s... Dùng để test nhanh. Mọi hướng dẫn triển
khai thật dùng timeScale = 1.

LinkTypes.h khai báo RetryDelaySec: "0 -> 0 (gui ngay), 1 -> 60, 2 -> 60, >=3 -> 300" và
"Tra ve so giay (CHUA chia timeScale)" — việc chia timeScale do phía gọi làm, đừng chia hai lần.

Vì sao retry bắt đầu bằng 0: lần đầu thử ngay; hai lần sau 60 s (chịu radar khởi động chậm);
sau đó 300 s (không đập cổng liên tục).

### 4.6 CAT-062 — trường, FSPEC, byte mẫu thật

    REC_A_NEW (track 291, mới):
    B9 91 41 08 01 01 00 00 00 01 23 0E F4 1F 4B 46 2B 05 DC 09 C4 40 00 29 A1 61 26 07

    REC_A_UPD (cùng track, cập nhật): giống hệt, chỉ octet Track Status đổi 0xA1 -> 0x81
    B9 91 41 08 01 01 00 00 00 01 23 0E F4 1F 4B 46 2B 05 DC 09 C4 40 00 29 81 61 26 07

    REC_B_NEW (track 4095, toạ độ âm, dữ liệu biên):
    B9 91 41 08 01 01 00 00 00 0F FF E7 EA 60 94 79 30 FF CE 00 00 C0 00 29 A1 61 20 00

    TSE cho track 291:
    3E 00 10 B1 01 40 01 01 00 00 00 01 23 A1 C1 60

Giải FSPEC "B9 91 41 08":
    Octet 1 = 0xB9 = 1011 1001 -> FX=1, FRN 1, 4, 5, 8
    Octet 2 = 0x91 = 1001 0001 -> FRN 11, 16
    Octet 3 = 0x41 = 0100 0001 -> FRN 26
    Octet 4 = 0x08 = 0000 1000 -> FRN 3 (FX=0, hết FSPEC)
    Tập FRN bật: 1, 3, 4, 5, 8, 11, 16, 26

Bảng đọc theo giá trị đã kiểm chứng (track 291):

    Trường          Byte trong REC_A_NEW            Giá trị           Ghi chú
    --------------  ------------------------------  ----------------  -------------------
    SAC/SIC         01 01                           1/1               từ radar.ini
    TN (I062/040)   23 0E -> 12 bit thấp = 0x123    291               tối đa 4095
    Lat (I062/041)  F4 1F 4B                       21.0285°          LSB 180/2^23
    Lon (I062/042)  46 2B 05                       105.8542°         LSB 180/2^23
    Alt (I062/140)  DC 09 C4                       3000 m            LSB 2 m, mã bù 2
    Spd (I062/200)  40                             250 m/s           LSB 0.1 m/s (xem 8)
    Hdg (I062/180)  00 29 A1 -> 0x29A1 = 10657     90°               LSB 360/2^16
    Type (I062/080) 61                             3                 kiểu mục tiêu
    TQ (FRN 26)     26 07                          tq 7              một octet

Các con số trên là giá trị đã kiểm bằng test giải mã; một số trường có hệ số tỉ lệ khác nhau
giữa "giá trị thô" và "giá trị hiển thị" (đặc biệt altitude, speed). Dùng bảng mục 8 khi viết
test mới, đừng suy từ hex.

Track Status (I062/080, octet thứ hai):
    0xA1 = 1010 0001  -> MRH + TSB: bản ghi MỚI (NEW)
    0x81 = 1000 0001  -> chỉ MRH: bản ghi CẬP NHẬT (UPD)
Đây là cách C2 phân biệt NEW/UPD; TSB còn dùng để chống "hồi sinh" track đã xoá (mục 5.8).

REC_B_NEW là ca biên: TN=4095 (lớn nhất), lat -33.8688, lon -151.2093 (kinh độ âm), alt âm
(-100), speed 0, heading 270, type 0, tq 0. Track 4096 KHÔNG thể gửi: I062/040 chỉ 12 bit.
Đây là lý do MAX_TN = 4095 (LinkTypes.h) và UI cảnh báo khi TN vượt.

### 4.7 CAT-063 — trạng thái trạm

    3F 00 0C F4 01 <sac> <sic> 02 00 00 01 00

    CAT = 0x3F (63), LEN = 0x000C (12), FSPEC = 0xF4, I063/010 = SAC/SIC,
    SID = 02 (dịch vụ quỹ đạo), phần còn lại là trạng thái/khe.
Gửi mỗi 60 s/scale. Không có track nào trong CAT-063 — nó trả lời "trạm còn sống và đang phục
vụ dịch vụ gì", khác CAT-062 ("track đang ở đâu").

### 4.8 So sánh với TCP

    Tiêu chí                UDP (đang dùng)                     TCP
    ----------------------  ------------------------------------  ------------------------
    Mất gói                 tự phát hiện qua tuổi dữ liệu          tự truyền lại (không thấy)
    Gói muộn/trùng          phải tự xử lý (late/dup/tombstone)     không xảy ra ở tầng app
    Nhiều client 1 nguồn    tự nhiên (gửi tới nhiều đích)          phải mở nhiều kết nối
    Bắt tay                 tự viết (CAT-061)                      có sẵn
    Phát hiện chết          keep-alive 60 s + timeout 180 s        có sẵn (một phần)
    Độ trễ                  thấp, không chờ hàng                   có thể bị chặn đầu hàng
    Mô phỏng điều kiện thật  đúng                                 quá "sạch"

Kết luận: chọn UDP đúng cho bài toán này, nhưng cái giá là mục 5.4 -> 5.9 phải tự làm và phải
có test.

--------------------------------------------------------------------------------
## 5. CƠ CHẾ VẬN HÀNH VÀ ĐỒNG BỘ THỜI GIAN
--------------------------------------------------------------------------------

### 5.1 Vòng đời một track trong RadarSim

    Thêm (OnAdd)  ->  m_tracks.Add, time128 = NowTime128()
       |                 NowTime128 = m_clock.Now().wallTicks % TICKS_PER_DAY
       |                 (TICKS_PER_DAY = 24*3600*128 = 11059200; ClockSync.h)
       v
    Mỗi 1 s (LogicTick)  -> nếu đủ C2_MOTION_SEC thì Advance(dt, t128)
       |                     Advance: lat += spd*cos(hdg)*dt/111320
       |                              lon += spd*sin(hdg)*dt/(111320*cos(lat))
       |                     (radartrack::advance, src/RadarSim/Common/RadarTrack.h)
       |                 SyncStore() đẩy sang m_store
       |                 ra ngoài Bound* -> RemoveTrack (xoá + TSE)
       v
    PurServer (5 s/scale)  -> đọc m_store, đóng gói CAT-062, gửi cho từng phiên
       v
    C2Client  ->  ClockSync::Observe(time128, stamp) -> TrackTable::Upsert
       |          -> TrackHistory::Add (NEW/UPD, late, dup, tombstone)
       v
    UI C2 (500 ms) -> m_hub.Merged(now, 60000) -> ngoại suy về cùng thời điểm T -> vẽ

Vì sao "motion" nhảy nhiều giây một lần mà track vẫn mượt: tọa độ là hàm tuyến tính của thời
gian, nên kết quả giống cộng dồn từng giây (sai số làm tròn không đáng kể). Cái mất là "thời
điểm tính" thưa hơn — và đó chính là điều time128 ghi lại.

### 5.2 Vì sao dùng "giờ thô" của radar để sắp xếp là sai

    Radar A: đồng hồ nhanh +5 s
    Radar B: đồng hồ chậm -3 s
    Lệch giữa hai radar: 8 s
    Ở 250 m/s: 8 s x 250 m/s = 2000 m

Nghĩa là trong bảng hợp nhất, hai vị trí "cùng thời điểm" thực ra cách nhau 2 km — đủ để kết
luận sai "hai mục tiêu đang áp sát".

Tệ hơn: nếu đồng hồ radar nhảy (NTP, người dùng đổi giờ), thứ tự đảo lộn và track "cũ" có thể
đè lên track "mới". Vì vậy:

    Quy tắc: giờ radar chỉ dùng để SẮP THỨ TỰ TRONG MỘT TRACK (cùng một đồng hồ).
             Mọi so sánh GIỮA các radar phải dùng giờ đã quy về trục C2.

C2Center hiển thị cả hai cột để bạn tự thấy: "Giờ radar" (rawRadarTime) và "Giờ hiệu chỉnh"
(correctedTimeMs) — CMainDlg::RefreshTracks, cột 6 và 7.

### 5.3 Time128 là giờ lúc TÍNH vị trí, không phải lúc gửi

    Sai:  time128 = giờ lúc PurServer gửi gói
    Đúng: time128 = giờ radar tại thời điểm vị trí đó được tính xong

Bằng chứng: src/RadarSim/Common/RadarTrack.h, LinkTrack::time128 ghi rõ
"gio LOCAL cua may radar luc TINH vi tri (I062/070...)"; MainDlg::SyncStore đặt
lt.time128 = t.time128 với chú thích "gio LUC TINH VI TRI, khong phai luc gui".

Vì sao quan trọng: nếu ghi giờ lúc gửi, mọi bản ghi trong một block 5 s đều mang cùng một
time128, và C2 sẽ ngoại suy sai (tưởng vị trí mới hơn thực tế tới 5 s). Với 250 m/s, đó là
1,25 km sai.

Trong RadarSim, time128 được đặt ở ba chỗ, tất cả đều "lúc tính":
- OnInitDialog -> SeedTracks: mỗi track seed lấy NowTime128().
- LogicTick: Advance(..., t128) với t128 lấy một lần cho cả lần tính.
- OnAdd/OnEdit: NowTime128() ngay sau khi người dùng nhập.

### 5.4 Đo offset hai chiều: công thức và ví dụ số

    rtt    = t3 - t0
    offset = T - (t0 + t3)/2          (ước lượng giờ radar trừ giờ C2)
    sai số ~ rtt/2

Ví dụ 1 (đường đối xứng):
    t0 = 1000 ms, T = 1004 ms, t3 = 1010 ms
    rtt = 10 ms
    (t0 + t3)/2 = 1005 ms
    offset = 1004 - 1005 = -1 ms

Diễn giải: radar chậm hơn C2 khoảng 1 ms. Con số -1 là kết quả ước lượng, không phải "độ lệch
vật lý chính xác", mà là độ lệch cộng sai số <= rtt/2 = 5 ms.

Ví dụ 2 (radar chậm thêm 1 ms):
    t0 = 1000, T = 1003, t3 = 1010
    offset = 1003 - 1005 = -2 ms

Hai ví dụ cho thấy cùng một đường mạng, chênh 1 ms ở phía radar làm offset đổi 1 ms — phép đo
có ý nghĩa, không bị "nuốt" trong nhiễu.

Quy ước miền giá trị: offset chuẩn hoá vào [-12 h, +12 h) bằng mod 24 h, để nửa đêm không tạo
bước nhảy 24 h (ClockSync.h: SyncInfo::offsetMs "trong [-12h, +12h)").

Chọn mẫu: mỗi ACK về là một mẫu. Trong cửa sổ 600 s (windowMs = 600000), chọn mẫu có "chi phí"
nhỏ nhất:

    chi phí = rtt/2 + tuổi_mẫu * driftPpm * 1e-6      (driftPpm mặc định 100)

Mẫu rtt nhỏ thì tốt, nhưng mẫu quá cũ bị phạt (đồng hồ trôi). Đây là lý do không đơn giản
"lấy mẫu cuối cùng" — một ACK đến sau một gói bị kẹt có rtt lớn sẽ làm offset xấu nhiều phút.

Chặn mẫu rác (OnAck trả false, rejectedAcks++):
- không có REQ đang chờ, hoặc REQ đã quá cũ,
- t3 - t0 > ackTimeoutMs (3000 ms),
- radarTicks >= TICKS_PER_DAY (giờ không hợp lệ),
- mâu thuẫn với cận dưới một chiều: offset2 + rtt/2 + 1 LSB < max(T - rx) đã thấy.

### 5.5 Mẫu một chiều, và vì sao lấy MAX

    T  = time128 trong bản ghi (giờ radar lúc tính vị trí)
    rx = giờ C2 ngay sau recvfrom
    offset = T - rx  (luôn là CẬN DƯỚI, vì gói phải mất thời gian mới tới)

Suy ra: mẫu TỐT NHẤT là mẫu LỚN NHẤT trong cửa sổ 120 s (oneWayWindowMs = 120000).
ClockSync.h ghi rõ: "lay MAX trong cua so vi gio ban ghi chi co the CU hon".

    Chế độ      Cửa sổ    Cách chọn                Ưu điểm            Nhược điểm
    ----------  --------  -----------------------  -----------------  -------------------
    Một chiều   120 s     MAX(T - rx)              không cần ACK      chỉ là cận dưới;
                                                                      không biết sai số;
                                                                      lùi < 30 s không
                                                                      phát hiện
    Hai chiều   600 s     min(rtt/2 + tuổi*drift)  có sai số, có      cần ACK; phụ thuộc
                                                    keep-alive         đường về

Chế độ hiện tại của một link: SyncInfo::quality = SYNC_NONE / SYNC_ONEWAY / SYNC_TWOWAY.
Trong log B2: Q=TWOWAY. Bảng link của C2Center có cột Quality, Offset(ms), RTT(ms)
(CMainDlg::RefreshRadars).

Khi đã có mẫu hai chiều: offset lấy từ mẫu hai chiều; mẫu một chiều chỉ còn làm cận dưới và
để phát hiện nhảy giờ (ClockSync.h, Observe).

Vì sao không "trung bình cộng": trung bình các cận dưới vẫn là cận dưới, và bị kéo xuống bởi
những gói đến muộn (đúng loại mẫu xấu nhất).

### 5.6 Radar nhảy giờ: step, epoch, backstep

    Phát hiện: |offset mới - offset ước lượng| > stepMs
    stepMs      = 2000 ms (hai chiều), hoặc một chiều NHẢY TỚI > 2000 ms
    backStepMs  = 30000 ms cho một chiều NHẢY LÙI
    backStepCount = 2 mẫu liên tiếp

Khi phát hiện:
    - đặt lại bộ ước lượng (bỏ mẫu cũ),
    - clockSteps++ (đếm tổng đời),
    - epoch++ (thời kỳ giờ radar),
    - mẫu kích hoạt được nạp lại làm mẫu đầu tiên của thời kỳ mới.

Vì sao phải có epoch: giờ radar thô (mod 24 h) không đủ để sắp thứ tự xuyên qua một lần nhảy
giờ. (epoch, rawUnwrapMs) là khoá sắp xếp đúng — TrackHistory.h: "Khoa sap thu tu trong 1 quy
dao = (epoch, rawUnwrapMs) - GIO RADAR THO, khong phu thuoc offset".

Vì sao lùi cần 2 mẫu: một gói đến rất muộn tạo T - rx nhỏ bất thường, trông giống "lùi giờ".
Hai mẫu liên tiếp giảm liên tục giảm thiểu báo động giả.

Số clockSteps hiển thị ở C2Center (cột ClockStep) và ghi vào c2center_status.txt
(clockStep=...). Đây là con số đầu tiên nên xem khi nghi ngờ đồng bộ giờ.

### 5.7 Gói đến muộn (late) và gói trùng (dup)

    Khi Add một bản ghi:
      - mới hơn bản ghi hiện tại  -> thành vị trí hiện tại (ING_NEWEST)
      - cũ hơn                    -> chèn vào lịch sử, KHÔNG đổi vị trí hiện tại, late++
                                     (ING_LATE)
      - trùng (TN + rawUnwrapMs + epoch + nội dung) -> bỏ, dup++ (ING_DUP)

"Chèn vào lịch sử" dùng (epoch, rawUnwrapMs): sắp theo giờ radar thô trong cùng epoch, nên
offset thay đổi không làm đảo lịch sử đã ghi.

Ví dụ: track 291, bản ghi T1=100,000 s tới muộn sau bản ghi T2=105,000 s. Bản ghi T1 vẫn vào
lịch sử (để vẽ đường đi / tính vận tốc), nhưng blip trên PPI vẫn ở vị trí T2. Nếu không làm vậy,
blip sẽ "giật lùi" mỗi khi mạng chập chờn.

Đếm late/dup/gap hiển thị trên bảng link C2Center (cột Late, Dup, Gap) và trong status.txt.
gap = khoảng giữa hai bản ghi liên tiếp (cùng epoch) > gapFactor * updatePeriod
(1.5 x 5 s = 7,5 s) — dấu hiệu mất gói.

### 5.8 Tombstone — chống "hồi sinh" track đã xoá

Vấn đề: radar gửi TSE (track kết thúc). Nhưng một gói CAT-062 cũ (đang trên đường) tới sau TSE
sẽ làm track sống lại, và nó sống mãi vì radar không gửi TSE nữa.

Giải pháp: khi nhận TSE, ghi "bia mộ" (tombstone) cho (TN, epoch, rawUnwrapMs), giữ
tombstoneSec = 120 s.

    TSE tới  -> track chết, tạo tombstone, giữ 120 s
    UPD tới sau TSE        -> bị chặn, blocked++
    NEW tới sau TSE        -> chỉ nhận nếu MỚI HƠN HẲN giờ của TSE; nếu không, blocked++
    TSE cũ hơn bản ghi mới nhất -> bỏ qua (ING_STALE_TSE, track vẫn sống)
    hết 120 s -> quên tombstone (SW_FORGOTTEN)

Bốn kết quả này là enum công khai trong TrackHistory.h (ING_TOMBSTONED, ING_TERMINATED,
ING_STALE_TSE, ...) để test kiểm từng nhánh.

Vì sao 120 s: lớn hơn nhiều so với tuổi tối đa của một gói "đang bay" (5 s/scale + trễ mạng),
nhỏ hơn đủ để không chặn một track mới trùng số hiệu trong tương lai gần.

Vì sao TSE gửi 2 lần cách 1 s: một lần có thể mất; lần hai là bảo hiểm. Nếu PurServer thấy TN
được Upsert lại trong khoảng đó thì huỷ lần gửi thứ hai (PurConfig::tseRepeat: "huy neu TN
duoc Upsert lai").

### 5.9 Nửa đêm và trục thời gian tuyệt đối

Time128 chỉ có 24 h (11059200 tick/ngày). Nếu cộng trực tiếp, 23:59:59 + 2 s = 00:00:01 sẽ bị
hiểu là "lùi 86398 s".

Ba lớp bảo vệ:
1. Stamp::wallTicks là "gio tuong cuc bo, tinh tu 1 moc nua dem bat ky (lien tuc qua nua dem)"
   — bộ đếm TUYỆT ĐỐI, không mod. Chỉ khi gửi vào ASTERIX mới lấy mod TICKS_PER_DAY
   (RadarSim CMainDlg::NowTime128).
2. offset chuẩn hoá vào [-12 h, +12 h) — nửa đêm không tạo bước nhảy 24 h.
3. rawUnwrapMs: giờ radar thô được "trải" liên tục trong một epoch, dùng để sắp thứ tự nội bộ.

Trục của C2 là tuyệt đối (rxTimeMs = wallTicks * MS_PER_TICK). Hiển thị theo giờ trong ngày chỉ
là FormatClock (mod 86400000) ở lớp UI — CMainDlg::FormatClock.

Cảnh báo khi đọc code: nếu thấy phép trừ hai giá trị đã mod ngày mà không qua unwrap, đó là bug
tiềm ẩn. Chỗ duy nhất được phép trừ trực tiếp là trong cùng một epoch và cùng một track.

### 5.10 Hợp nhất và ngoại suy (Merge)

    C2Hub::Merged(tMs, maxExtrapMs)
      -> MergeAtTime(Tracks(), tMs, maxExtrapMs)
         với mỗi track: dt = T - correctedTimeMs
           nếu hasVel và |dt| <= maxExtrapMs:
               dN = v*cos(hdg)*dt ; dE = v*sin(hdg)*dt
               lat += dN / 111194.9 ; lon += dE / (111194.9*cos(lat))
               extrapolated = true
           ngược lại: giữ nguyên vị trí, extrapolated = false

C2Center truyền 60000.0 ms — CMainDlg::OnTimer gọi m_hub.Merged(nowMs, 60000.0).

Vì sao phải ngoại suy: track cập nhật 5 s/lần, nhưng T là "bây giờ". Không ngoại suy thì blip
luôn trễ tới 5 s (1,25 km ở 250 m/s) và các radar lệch pha nhau.

Vì sao phải có trần 60 s: ngoại suy là phỏng đoán tuyến tính; quá 60 s (12 chu kỳ) thì sai số
lớn hơn nhiều so với "đứng yên tại chỗ". Track cũ hơn 60 s vẫn vẽ, nhưng không dịch.

PPI phân biệt bằng hình: ngoại suy vẽ hình thoi rỗng, đo trực tiếp vẽ hình tròn
(CCenterView::Render, nhánh mt.extrapolated). Đây là "trung thực thị giác".

### 5.11 Giới hạn — phải nói rõ với người dùng

1. Không lấy lại gói UDP đã mất. Mất gói = mất dữ liệu; chỉ có gói sau 5 s bù vào.
2. Sai số đồng bộ tới rtt/2. rtt 10 ms -> 5 ms -> 1,25 m ở 250 m/s. rtt 200 ms -> 100 ms
   -> 25 m. Muốn chính xác hơn phải giảm rtt (mạng LAN), không sửa thuật toán.
3. Ở chế độ một chiều, một lần lùi giờ nhỏ hơn 30 s không bị phát hiện (chỉ có cận dưới).
   Đây là lý do nên giữ keep-alive để có mẫu hai chiều.
4. Thời gian trong bản ghi là "lúc tính vị trí", không phải "lúc quan sát mục tiêu". Với radar
   thật, hai mốc này khác nhau; bộ giả lập đặt chúng bằng nhau.
5. Ngoại suy tuyến tính: mục tiêu cơ động sẽ bị vẽ sai trong khoảng 5 s.

--------------------------------------------------------------------------------
## 6. TRIỂN KHAI NHIỀU MÁY
--------------------------------------------------------------------------------

### 6.1 Sơ đồ

    +-------------------+          +-------------------+
    | Máy radar 1        |          | Máy radar 2        |
    | RadarSim.exe       |          | RadarSim.exe       |
    | UDP 8000 (+8001..10)|         | UDP 8100 (+8101..10)|
    +---------+---------+          +---------+---------+
              |                              |
              |        LAN / VPN             |
              +--------------+---------------+
                             |
                   +---------+---------+
                   | Máy C2            |
                   | C2Center.exe      |
                   | UDP ephemeral     |
                   | (hoặc LocalPort)  |
                   +-------------------+

### 6.2 radar.ini trên từng máy radar

    [Radar]
    SAC=1
    SIC=11
    Name=Radar-1
    BindIp=0.0.0.0
    RequestPort=8000
    AllowedUids=1,2,3,4
    TimeScale=1
    TrackUpdatePeriodSec=5
    ClockOffsetSec=0
    SeedTracks=4
    CenterLat=21.03
    CenterLon=105.85
    RangeKm=0
    BoundLatMin=5
    BoundLatMax=26
    BoundLonMin=102
    BoundLonMax=112

Ý nghĩa từng khoá (C2_Local::Load, src/RadarSim/CLocal.h):
- SAC/SIC: danh tính trạm, vào I061/010 và I062/010. SIC phải KHÁC nhau giữa các radar.
  run_in_one.bat đặt SIC = 10 + K (11, 12, 13).
- BindIp: "0.0.0.0" = nghe mọi card mạng.
- RequestPort: cổng yêu cầu; radar còn mở thêm 10 cổng phía trên.
- AllowedUids: danh sách uid được phép; C2Center dùng Uid=2 nên 2 phải nằm trong danh sách.
- ClockOffsetSec: dịch đồng hồ radar (dương = radar nhanh hơn). Dùng để TẬP LỖI đồng bộ giờ;
  đặt 0 khi triển khai thật.
- SeedTracks: tạo sẵn N track demo quanh CenterLat/CenterLon (mỗi track lệch 0.0001° —
  SeedTracks() trong MainDlg.cpp).
- Bound*: ra ngoài vùng thì radar tự xoá track và gửi TSE (LogicTick -> RemoveTrack).

### 6.3 c2center.ini trên máy C2

    [Center]
    Uid=2
    BindIp=0.0.0.0
    TimeScale=1

    [Radar1]
    Name=Radar-1
    Ip=192.168.1.10
    Port=8000
    Enabled=1

    [Radar2]
    Name=Radar-2
    Ip=192.168.1.11
    Port=8100
    Enabled=1

    [View]
    CenterLat=21.03
    CenterLon=105.85
    RangeKm=0

Ghi chú:
- Port là cổng YÊU CẦU của radar (RadarConfig::port, C2Hub.h). C2 tự chuyển sang cổng phiên sau
  ACK_CONNECT (C2Client::RemotePort).
- LocalPort (tuỳ chọn) dùng khi cần cố định cổng phía C2 để mở tường lửa.
- [View]: CenterLat/Lon = 0 -> tâm tự lấy centroid; RangeKm = 0 -> tự fit (CCenterView::Fit).
- Sửa trong app: nút Cfg mở notepad (CMainDlg::OnCfg); thêm/sửa/xoá radar qua hộp thoại,
  SaveConfig ghi [Center]/[RadarN] rồi ghi [View] riêng (SaveIni không giữ [View]).

### 6.4 Tường lửa — người dùng tự mở (cần quyền Administrator)

Trên máy radar, mở cổng yêu cầu VÀ 10 cổng phiên, UDP:

    netsh advfirewall firewall add rule name="C2 RadarSim 8000-8010" ^
      dir=in action=allow protocol=UDP localport=8000-8010

Trên máy C2, nếu đặt LocalPort cố định (ví dụ 9000):

    netsh advfirewall firewall add rule name="C2Center UDP 9000" ^
      dir=in action=allow protocol=UDP localport=9000

Nếu không đặt LocalPort, C2 dùng cổng ephemeral: luật in cho cổng ephemeral rất khó viết, nên
cách thực dụng là cho phép chương trình theo đường dẫn exe, hoặc chỉ cần mở phía radar.

Ba lỗi tường lửa hay gặp:
1. Mở TCP thay vì UDP -> không bao giờ nối được.
2. Chỉ mở 8000, quên 8001..8010 -> bắt tay đứng ở "Connecting" (ACK từ cổng phiên bị chặn).
3. Mở trên máy C2 nhưng quên máy radar -> "Connecting" và retry 0/60/60/300.

Các lệnh trên chỉ là mẫu; người dùng phải tự chạy với quyền phù hợp và tự kiểm tra chính sách
của đơn vị. Tài liệu này không tự chạy lệnh hệ thống.

### 6.5 Đồng bộ đồng hồ máy

Trước khi triển khai nhiều máy: cho mọi máy đồng bộ NTP (w32tm /resync hoặc Group Policy).
Không bắt buộc cho thuật toán (ClockSync đo được lệch tới +/-12 h), nhưng lệch lớn làm offset
gần biên +/-12 h, khó đọc log; và log hai máy khó đối chiếu nếu giờ lệch hàng phút.
Đặt timeScale = 1 trên mọi máy.

### 6.6 Kiểm tra sau khi triển khai

    link=1 name=Radar-1 state=3 ip=192.168.1.10:8000 sic=11 tracks=4 offsetMs=-1 rttMs=10 q=2 late=0 dup=0 gap=0 clockStep=0
    TOTAL tracks=4 links=1 packets=120

Đọc:
- state=3 là LINK_STREAMING (LinkState trong LinkTypes.h).
- q=2 là SYNC_TWOWAY; q=1 một chiều; q=0 chưa có mẫu.
- rttMs nhỏ (vài ms LAN, vài chục ms WAN) là bình thường; lớn bất thường là dấu hiệu mạng/tải.
- clockStep tăng liên tục = radar đang nhảy giờ (kiểm NTP trên máy radar).

--------------------------------------------------------------------------------
## 7. run_in_one.bat
--------------------------------------------------------------------------------

### 7.1 Nó làm gì (theo đúng thứ tự trong file)

    1. cd về thư mục chứa script; đọc tham số %1, mặc định N=1; chỉ nhận 1, 2, 3.
    2. Tìm thư mục exe theo thứ tự ưu tiên:
         bin\Win32\Release -> bin\Win32\Debug -> bin\Release -> bin\Debug
       (yêu cầu CẢ RadarSim.exe và C2Center.exe cùng có mặt)
       Không thấy -> in hướng dẫn MSBuild và exit /b 1.
    3. Tạo run_demo\, và run_demo\radarK cho từng K.
    4. Copy RadarSim.exe vào từng run_demo\radarK\, rồi gọi :WRITERADAR K để sinh radar.ini
       riêng (mỗi radar một thư mục, một ini, không giẫm nhau).
    5. Copy C2Center.exe vào run_demo\c2\, gọi :WRITEC2 sinh c2center.ini.
    6. Kiểm cổng 8000 bằng netstat; nếu bận in [WARN] Port 8000 appears busy.
    7. start từng RadarSim (cách nhau 2 s), đợi 2 s, rồi start C2Center.
    8. In tóm tắt: số radar, danh sách cổng, thư mục, lời nhắc đóng C2Center trước.

### 7.2 Tham số

    run_in_one.bat          -> 1 radar (cổng 8000), C2Center
    run_in_one.bat 2        -> 2 radar (8000, 8100)
    run_in_one.bat 3        -> 3 radar (8000, 8100, 8200)
    run_in_one.bat 9        -> quay về 1 (giá trị lạ bị bỏ, N=1)

    K   SIC   Port   CenterLat/Lon     Track demo
    --  ----  -----  ----------------  ----------
    1   11    8000   21.03 / 105.85    4
    2   12    8100   20.88 / 106.05    4
    3   13    8200   20.73 / 106.25    4

Mọi máy đều SeedTracks=4, TimeScale=1, TrackUpdatePeriodSec=5, ClockOffsetSec=0,
BoundLat 5..26, BoundLon 102..112.

### 7.3 Vì sao "đóng C2Center trước"

Script in: "Close C2Center window first, then close RadarSim windows."

C2Center::OnDestroy gọi m_hub.Stop(), tức gửi TER_SERVICE -> REQ_DISCONN cho từng radar. Nếu
radar chết trước, C2 sẽ chờ ACK_TERSERV tới hết 10 s/scale cho mỗi link rồi mới đóng — cửa sổ
"treo" vài giây, trông như lỗi. Đóng đúng thứ tự thì thoát êm.

### 7.4 Hạn chế đã biết của script

- Chỉ chạy trên cùng một máy (IP 127.0.0.1), không dùng cho nhiều máy.
- Không tự mở tường lửa (không cần khi cùng máy).
- Không kiểm tra cổng 8100/8200 bận (chỉ kiểm 8000).
- Không dọn run_demo; lần chạy sau ghi đè ini và exe.
- Nếu exe đang chạy (bị khoá), copy /Y có thể thất bại — đóng các cửa sổ cũ trước.

### 7.5 Dọn dẹp

Đóng hết cửa sổ, rồi xoá run_demo\ (bản copy exe + ini). Không cần xoá gì khác.

--------------------------------------------------------------------------------
## 8. BẢNG TRƯỜNG BỊ MẤT HOẶC BỊ ĐỔI
--------------------------------------------------------------------------------

    Trường trong RadarSim     Có trong CAT-062?   Ghi chú
    ------------------------  ------------------  ----------------------------------------
    Iden (<= 8 ký tự)         KHÔNG               chỉ hiện cục bộ trên RadarSim; không có
                                                  chỗ trong CAT-062 của dự án
    TN (số hiệu track)        CÓ, nhưng <= 4095   I062/040 chỉ 12 bit; 4096..65535 không
                                                  mang được (MAX_TN = 4095)
    Vĩ độ / kinh độ           CÓ                  LSB 180/2^23, xấp xỉ 2,4 m
    Độ cao                    CÓ                  LSB 2 m
    Tốc độ                    CÓ                  LSB 0,1 m/s
    Hướng                     CÓ                  LSB 360/2^16 độ
    Kiểu mục tiêu (type)      CÓ                  0..15
    Track Quality (tq)        CÓ (FRN 26)         1 octet, 0..255
    Giờ (time128)             CÓ                  I062/070, 1/128 s, mod 24 h
    NEW/UPD                   CÓ                  Track Status: 0xA1 = NEW, 0x81 = UPD
    SAC/SIC                   CÓ                  từ radar.ini
    Trạng thái xoá (TSE)      CÓ (khung riêng)    gửi 2 lần cách 1 s/scale
    Chu kỳ cập nhật           KHÔNG (quy ước)     5 s/scale, hai bên phải cùng giả định
    Số lượng track tối đa     KHÔNG (quy ước)     C2_MAX_TRACK = 300 phía RadarSim

Ba hệ quả cần nhớ:

1. Không thể "gửi iden" — nếu cần nhãn, phải dùng TN và bảng tra ngoài giao thức. Đừng viết
   test kỳ vọng iden xuất hiện ở C2.
2. TN > 4095 bị chặn ngay từ RadarSim (NextTn/Add) chứ không bị cắt âm thầm ở bộ mã hoá.
   Nếu bạn thấy track "biến mất" khi nhập TN lớn, đó là hành vi đúng.
3. Độ phân giải: vị trí ~2,4 m, cao 2 m, tốc 0,1 m/s. Khi so sánh số liệu hai đầu, phải so
   trong dung sai này, đừng so tuyệt đối bằng dấu phẩy động.

Về "Del gửi 2 lần": TSE được PurServer gửi hai lần cách 1 s/scale (tseRepeat = 2). Trong packet
log của C2Center bạn sẽ thấy hai gói giống nhau — chủ ý, không phải lỗi.

Về hằng số khoảng cách: hiển thị dùng 111320 m/độ (RadarView.cpp, CCenterView.cpp), hợp nhất
dùng 111194.9 m/độ (Merge.h). Chênh 0,11%, tức ~11 m ở 10 km. Với PPI thì không thấy; với đối
chiếu toạ độ chính xác thì phải biết.

--------------------------------------------------------------------------------
## 9. PHỤ LỤC
--------------------------------------------------------------------------------

### 9.1 Lỗi thường gặp và cách xử lý

    Triệu chứng                        Nguyên nhân thường gặp           Cách xử lý
    ---------------------------------  -------------------------------  ------------------------
    RadarSim báo "Không mở được cổng   cổng bị chiếm (RadarSim cũ,       tắt tiến trình cũ,
    UDP 8000"                          hoặc app khác)                    đổi RequestPort
    C2Center đứng ở Connecting mãi     tường lửa chặn cổng phiên;      mở UDP 8000-8010 ở
                                       sai IP; radar chưa chạy          máy radar; kiểm IP
    State = Session (2) nhưng không    DEF_SERVICE/ACK_SERVICE không    xem log gói tin ở
    có track                           tới (thường do chặn 8001+)      C2Center
    Có track nhưng cột giờ lệch        chưa có mẫu giờ nào (q=0)        chờ 1 keep-alive (60 s)
    Quality = 1 (ONEWAY)               ACK không về (chặn chiều về,     kiểm tường lửa hai chiều
                                       hoặc ACK bị ghép sai)
    ClockStep tăng liên tục            máy radar bị chỉnh giờ liên tục   tắt NTP khi test, hoặc
                                                                        chấp nhận epoch tăng
    Late tăng nhiều                    mạng chập chờn, CPU quá tải       kiểm tải máy C2, mạng
    Gap tăng                           mất gói CAT-062                   kiểm mạng; giảm tải
    Dup tăng                           TSE/keep-alive gửi lặp            bình thường với TSE 2 lần
    Không thấy radar trong C2Center    Enabled=0, hoặc Ip/Port sai       bật trong bảng, sửa ini
    Bảng track RadarSim trắng          DDX_Control thiếu, hoặc           kiểm DoDataExchange
                                       m_tracks rỗng (SeedTracks=0)
    PPI trắng, không có vòng           control không phải CStatic,       kiểm .rc + DDX_Control
                                       hoặc PreSubclassWindow không chạy
    Nhấp nháy khi vẽ                   thiếu double-buffer hoặc          kiểm OnPaint/ERASEBKGND
                                       Invalidate(TRUE)
    Đóng C2Center bị treo vài giây     đóng radar trước C2              đóng C2 trước
    run_in_one.bat báo không thấy exe  chưa build                        build Win32 Release/Debug

### 9.2 Chạy test

Theo build/run_suite_v140.sh:
    - Rebuild Debug cả solution, ghi build/logs/sln_debug_v140.log.
    - Tuỳ chọn REBUILD_RELEASE=1 để rebuild Release.
    - Chạy LinkTests Debug HAI lần (bắt lỗi chập chờn do thời gian), AsterixTests Debug,
      LinkTests Release, AsterixTests Release.
    - Kết quả gom vào build/logs/suite_summary.txt; dòng cuối "ALLDONE" hoặc "FAIL ...".
    - MSBUILD có thể ghi đè bằng biến môi trường; mặc định script trỏ tới
      /d/VSS/VSS2019/MSBuild/Current/Bin/MSBuild.exe.
    - Chạy nền (Git Bash): nohup bash build/run_suite_v140.sh > /dev/null 2>&1 &

Đọc kết quả:
    TOTAL ...            số test pass/tổng
    [FAIL] ...           test đỏ, kèm tên
    ALLDONE              chuỗi chạy xong không có test đỏ
    FAIL build ...       dừng ở bước build, xem sln_debug_v140.log

Muốn lặp nhiều lần để tìm test "lúc đỏ lúc xanh": build/run_repeat_v140.sh.
LinkTests chạy không cần desktop nhưng vẫn cần bind cổng UDP. Nếu máy có sẵn RadarSim/C2Center
đang chạy, test có thể đỏ vì cổng bận — tắt app trước khi chạy test.

### 9.3 CHƯA KIỂM (đọc kỹ trước khi tin)

1. Nhiều máy thật. Chưa chạy RadarSim và C2Center trên hai máy vật lý khác nhau trong lượt
   này. Mục 6 suy ra từ mã (IP/port trong c2center.ini, PurConfig::bindIp), chưa có log.
2. Tường lửa. Các lệnh netsh ở 6.4 là mẫu tham khảo; chưa chạy thử, chưa kiểm domain policy.
3. Tải nặng. Chưa đo với 300 track x 3 radar x nhiều C2. B2 (4 track, 12 block) là kịch bản
   nhỏ. Chưa có số liệu CPU khi Merged() 2 lần/giây với 900 track.
4. Mở solution bằng IDE VS2015. Lượt này chỉ đọc mã và log; chưa mở .sln trong VS2015 để xác
   nhận toolset/thiết lập /MT, MFC tĩnh bằng mắt trên giao diện.
5. Đấu chéo: C2Center <-> TestScr gốc ĐÃ chạy (state=3 STREAMING, 3 track, ảnh build\\logs\\b4_testscr.png). RadarSim <-> C2Test gốc CHƯA kiểm: đã thử điều khiển C2Test bằng WM_COMMAND/WM_SETTEXT/IPM_SETADDRESS từ script, nhưng ô nhập của bản cũ không nhận lệnh cross-process; cần thao tác tay trên giao diện C2Test.
6. PostMessage: đã grep toàn bộ src/RadarSim và src/C2Center — chỉ còn 1 dòng chú thích trong Common/CDefine.h; không có lời gọi PostMessage nào trong 2 app (UI đọc snapshot bằng timer).
7. hub_tol.ini: chỉ là file tạm do test HUB_03 ghi vào thư mục làm việc khi chạy LinkTests; không phải cấu hình sản phẩm (bản sạch đã xoá).
8. Đã xác nhận trong src/RadarSim/Common/CDefine.h: C2_MOTION_SEC = 5 (giây, khớp TrackUpdatePeriodSec), C2_MAX_TRACK = 300.
9. Các byte mẫu REC_A_NEW/REC_A_UPD/REC_B_NEW/TSE ở 4.6 lấy từ bộ dữ liệu đã kiểm của dự án,
   không đọc lại từ log trong lượt này. Bảng ánh xạ từng octet là diễn giải theo FSPEC đã kiểm
   (FRN 1,3,4,5,8,11,16,26), nên vài dòng (altitude, speed, có hệ số tỉ lệ riêng) cần đối chiếu
   LinkTests trước khi dùng viết test mới.
10. Hai ngưỡng khác nhau, không mâu thuẫn: 40 s là C2_DEL_HOLD_SEC — RadarSim giữ "bia mộ" cục bộ để hiện trong bảng; 45 s là HistoryConfig::staleSec — C2 xoá quỹ đạo không cập nhật (TrackHistory.h), chia theo timeScale. Cả hai đã có trong mã.

--------------------------------------------------------------------------------
## KẾT LUẬN NGẮN CHO NGƯỜI MỚI

- Muốn hiểu giao thức: đọc mục 4, rồi mở src/LinkLib/include/link/PurServer.h và C2Client.h.
- Muốn hiểu UI: đọc mục 3, nhớ ba câu: timer đọc snapshot, double-buffer khi vẽ, Stop() trước
  khi huỷ cửa sổ con.
- Muốn hiểu phần khó nhất: đọc 5.2 -> 5.8. Đó là toàn bộ lý do dự án tồn tại.
- Muốn chạy thử trong 30 giây: build Win32 Release, chạy run_in_one.bat 3, nhìn PPI của
  C2Center, mở Nhat ky goi tin (Hex) để thấy byte thật.
- Muốn tin hay không tin: đọc 9.3 trước khi trích dẫn tài liệu này.


--------------------------------------------------------------------------------
### 9.4 SỐ ĐO B4 (30/11/2026, máy này)

- Build toàn sln v140, Win32: Debug 0 Warning/0 Error; Release 0 Warning/0 Error
  (build\logs\final_Debug.log, final_Release.log).
- LinkTests: Debug 140/140 (73.5 s), Release 140/140 (73.0 s); AsterixTests Debug/Release
  0 failure (build\logs\final_linktests_*.txt, b4_asterix_*.txt).
- RadarSim B2 (ProbeCenter): PASS 2 lần — STREAMING 108/110 ms, PEAK_TRACKS 4, RX062 12,
  DEL_MS 8962/9017, Q=TWOWAY (build\logs\b2_green2.txt).
- B4 3 RadarSim (8000/8100/8200, SIC 11/12/13, scale 20) + C2Center: cả 3 state=3
  (STREAMING), track 3+3+0 (radar 3 tự DEL khi ra vùng nhỏ), offset 0/+5000/−3000 ms, q=2,
  TOTAL 6 track, 254 gói; tắt/bật radar 1 và đóng C2Center bằng WM_CLOSE đều đạt
  (build\logs\b4_radars.txt, ảnh b4_c2center.png, b4_toggle_off.png).
- C2Center <-> TestScr gốc: state=3, 3 track (build\logs\b4_testscr.txt, ảnh b4_testscr.png).
- run_in_one.bat: 1 radar -> 4 track; 3 radar -> 12 track, cả 3 STREAMING
  (build\logs\scale1_status.txt, clean_run_test.txt, run_in_one3_status.txt).
- dumpbin /dependents trên RadarSim.exe, C2Center.exe, LinkTests.exe (Release): không có
  MSVCP140/VCRUNTIME140/MFC140 — không cần VC++ Redistributable.


--------------------------------------------------------------------------------
### 9.5 SỬA SAU SOÁT CƠ CHẾ (30/11/2026)

- Nhịp mô phỏng đổi 10 s -> 5 s (C2_MOTION_SEC) để khớp TrackUpdatePeriodSec: ở TimeScale=1,
  4 track chạy 20 s cho dup=0, gap=0 (trước đây dup/gap tăng dù mọi thứ bình thường).
- Ở TimeScale>1, gap vẫn tăng vì time128 là giây thật còn chu kỳ gửi bị chia theo scale;
  đây là hiện tượng của chế độ test nhanh, không phải lỗi production.
- Bảng track C2Center sửa thứ tự (trước bị đảo do InsertItem(0)); status.txt ghi qua file tạm
  rồi MoveFileEx (reader không đọc phải file dở); lat kẹp ±89.9 và chặn chia 0 ở cực.
- Audit cơ chế sau sửa: timeout 10.109 ms, reconnect 1.009 ms (offset +5000), DEL qua nút Xoá
  1.899 ms, đóng C2Center 229 ms, phiên RadarSim về 0,0,0 sau 3 s, đóng RadarSim 221 ms,
  cổng 8000/8100/8200 sạch, C2Center 0 radar enabled không mở link.
- Hạn chế còn lại: "Sửa radar" trong C2Center = Remove+Add nên linkId/màu/history đổi;
  DlgLinks của RadarSim chỉ áp dụng sau khởi động lại (dialog đã ghi rõ).
