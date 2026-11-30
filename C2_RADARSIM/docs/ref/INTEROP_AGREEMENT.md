# BẢN THỎA THUẬN KẾT NỐI VÀ ĐẤU CHÉO HỆ THỐNG (INTEROPERABILITY AGREEMENT)
## Giao thức: ASTERIX CAT 061 / CAT 062 / CAT 063 (UDP Unicast)

Tài liệu này xác lập các tham số kỹ thuật dùng để đấu chéo giữa ứng dụng máy trạm C2 (`C2Test`) và cổng giao tiếp radar PUR (`TestScr`) với các phân hệ/nhóm khác.

---

## 1. THÔNG SỐ ĐỊA CHỈ VÀ CỔNG TRUYỀN THÔNG

| Hạng mục | Nhóm ta (Local) | Đối tác (Remote / Partner) | Ghi chú thống nhất |
| :--- | :--- | :--- | :--- |
| **Vai trò Chiều A** | C2Test (Client) | PUR Gateway (Server) | C2Test gửi yêu cầu kết nối tới PUR đối tác |
| **Vai trò Chiều B** | TestScr (PUR Server) | C2 Terminal (Client) | TestScr tiếp nhận kết nối từ C2 đối tác |
| **Cổng tiếp nhận yêu cầu PUR** | `8000` (UDP) | `8000` (UDP) | Lắng nghe `REQ_CONNECT` ban đầu |
| **Dải cổng phiên PUR** | `8001 .. 8010` (UDP) | `8001 .. 8010` (UDP) | Cấp phát động theo số hiệu phiên `n` |
| **Cổng trạm C2 (Client)** | `8015` (hoặc dải `8000..8020`) | Tùy chọn phía đối tác | Tránh trùng cổng `8000..8010` trên loopback |
| **Giao thức mạng** | UDP Unicast | UDP Unicast | 100% không dùng TCP cho dữ liệu ASTERIX |

---

## 2. QUY CHUẨN ĐỊNH DẠNG BẢN TIN VÀ TRƯỜNG DỮ LIỆU

| Hạng mục | Quy định chốt | Giải thích & Chi tiết |
| :--- | :--- | :--- |
| **Danh sách UID hợp lệ** | `1, 2, 3, 4` | `1`: NaOC, `2`: MRC#1 (Mặc định cho C2Test), `3`: MRC#2, `4`: Phụ trợ |
| **Cơ sở thời gian (`TimeBase`)** | Giờ cục bộ (Local Time) | Nhãn thời gian tính từ 00:00:00 theo đơn vị 1/128 giây |
| **Thứ tự Byte (Endianness)** | Big-Endian (Network Byte Order) | Áp dụng cho CAT, LEN, Time, Track Number, Tọa độ, Vận tốc |
| **Ý nghĩa `I061/010` (SPDS)** | `Byte 0 = SAC, Byte 1 = SIC` | SAC: bitmask các đài radar mở; SIC: số trạm PUR |
| **Dịch vụ hỗ trợ (SID)** | `SID = 2` (Quỹ đạo - Track) | Dịch vụ Plot (`SID=1`) chưa hỗ trợ trong pha 1 $\rightarrow$ `REJ_SERVICE` |
| **Mã lý do từ chối (REJ Code)** | Theo bảng mã chuẩn (Phụ lục B) | `REJ_CONNECT`: 1 (UID sai), 2 (Hết phiên); `REJ_SERVICE`: 1 (SID sai) |
| **Chu kỳ phát Keep-alive** | 60 giây | C2 gửi `REQ_CONNECT` lên cổng phiên; PUR gửi CAT 063 Status |
| **Thời gian hết hạn phiên (Timeout)**| 180 giây | Nếu sau 180s không nhận gói keep-alive $\rightarrow$ PUR tự động đóng phiên |
| **Thời gian chờ ngắt kết nối** | 10 giây | Quá 10s không có ACK $\rightarrow$ bên yêu cầu tự giải phóng tài nguyên |
| **CAT 062 - Tọa độ mục tiêu** | WGS-84 (`I062/105` - FRN 5) | Kinh vĩ độ: Số nguyên 24-bit có dấu bù 2, $\text{LSB} = \frac{180^\circ}{2^{23}} \approx 2.14577 \times 10^{-5\circ}$ |
| **CAT 062 - Độ cao** | Độ cao hình học (`I062/130`) | Số nguyên 16-bit có dấu bù 2, $\text{LSB} = 2\text{ mét}$ |
| **CAT 062 - Vận tốc cực (Polar)** | Tốc độ + Góc hướng (`I062/180`) | Speed: 16-bit, $\text{LSB} = 0.1\text{ m/s}$; Heading: 16-bit, $\text{LSB} = \frac{360^\circ}{2^{16}} \approx 0.00549^\circ$ |
| **CAT 062 - Track Status** | 4 octet cho Update; 3 octet cho Termination | Bật cờ `SIM=1` cho mục tiêu mô phỏng; `TSB=1` cho quỹ đạo mới; `TSE=1` khi kết thúc |
| **Định dạng khối CAT 062** | Tối đa 20 record / khối dữ liệu | Chu kỳ phát: 1.0 giây / khối |
| **Số hiệu phiên bản (`AVN`)** | `1` | Trường `I061/045` trong `ACK_CONNECT` |
