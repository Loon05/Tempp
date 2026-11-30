# SỔ ĐĂNG KÝ QUYẾT ĐỊNH KỸ THUẬT (DECISIONS REGISTER)
## Dự án: Hệ thống Mô phỏng Giao thức PUR ⇄ C2 (ASTERIX CAT 061/062/063)

Tài liệu này lưu trữ toàn bộ các quyết định giải quyết mâu thuẫn giữa các tài liệu đặc tả và các thiết kế mở rộng.

---

## 1. MÔI TRƯỜNG BIÊN DỊCH VÀ TOOLSET

### D-01: Cấu hình Toolset và Phiên bản Ngôn ngữ C++
- **Bối cảnh:** `ROADMAP_AI_AGENT.md` yêu cầu toolset `v140` (Visual Studio 2015, `_MSC_VER == 1900`) để bảo đảm mã nguồn tương thích với môi trường phòng thí nghiệm/máy tính lab. Tuy nhiên, trên máy phát triển hiện tại cài đặt Visual Studio 2022 Community với toolset `v143` (MSVC 19.44, có sẵn thư viện MFC và Windows SDK `10.0.26100.0`), trong khi component MFC của `v140` không có sẵn.
- **Quyết định:**
  1. Trong project files (`.vcxproj`), đặt `<PlatformToolset Condition="'$(PlatformToolset)' == ''">v143</PlatformToolset>`. Khi truyền tham số qua dòng lệnh hoặc môi trường khác, có thể chỉ định `v140` dễ dàng.
  2. Trong `ToolsetGuard.h`: Kiểm tra `_MSC_VER >= 1900` (cho phép từ VS2015 trở lên).
  3. **Nguyên tắc bất biến:** Toàn bộ mã nguồn C++ tuân thủ nghiêm ngặt tập con C++14 hỗ trợ bởi VS2015 (không dùng C++17 như `std::optional`, `std::string_view`, structured bindings, `if constexpr`, v.v.). Như vậy, mã nguồn sẽ biên dịch thành công 100% trên cả VS2015 (v140) và VS2022 (v143).
- **Ngày:** 2026-11-03.

---

## 2. GIẢI QUYẾT MÂU THUẪN ĐẶC TẢ (CONFLICT REGISTER)

| ID | Vấn đề / Mâu thuẫn | Tài liệu A | Tài liệu B | Quyết định áp dụng |
| :---: | :--- | :--- | :--- | :--- |
| **C-01** | Tọa độ & Vận tốc CAT 062 | `AI_AGENT_BUILD_SPEC.md` §6.2 mô tả Cartesian $X, Y$ (m) và $V_x, V_y$ | `7. Track Interface Specs PUR` Table 4/5: Không dùng Cartesian; dùng WGS-84 (`I062/105` - FRN 5) và Vận tốc cực Polar (`I062/180` - FRN 11) | **Theo tài liệu [7]**. Mô phỏng nội bộ tính bằng mét, sau đó chuyển đổi sang kinh vĩ độ WGS-84 (độ) và tốc độ (m/s) + góc hướng (độ so với Bắc thật) trước khi đóng gói nhị phân. |
| **C-02** | Ý nghĩa trường `I061/010` (SPDS Identifier) | md: Byte 0=`0x01`, Byte 1=`m_LocUid` | Tài liệu [7]: SAC (bitmask radar khả dụng) + SIC (số trạm PUR `1..100`) | **Theo tài liệu [7]**. SAC là bitmask của các đài radar mở; SIC lưu số trạm PUR. |
| **C-03** | Cổng mạng và quy tắc ràng buộc cổng | md: Cổng 10022/20301, ràng buộc cổng $\ge 10000$ | Tài liệu [5]: PUR lắng nghe cổng yêu cầu UDP `8000`, cổng phiên `8000+n`, C2 sử dụng dải `8000..8020` | Mặc định theo [5]. Ràng buộc cổng $\ge 10000$ chỉ áp dụng cho cổng thu nhận dữ liệu cảm biến (Sensor UDP). C2 mặc định dùng cổng `8015` khi chạy loopback để tránh xung đột với PUR (`8000` và các cổng phiên `8001..8010`). |
| **C-04** | Bản tin `0x2D MSG_REJ_TERSERV` | md có mã `0x2D` | Tài liệu [7] không định nghĩa bản tin này | Giữ định nghĩa hằng số nhưng không chủ động encode; decoder nếu gặp sẽ ghi nhận "UNKNOWN(0x2D)". |
| **C-05** | Cơ sở tính thời gian ASTERIX 1/128s | md ghi UTC | Tài liệu [5]/[7] ghi thời gian cục bộ hệ thống PUR | Hỗ trợ cấu hình `TimeBase` (Mặc định: Local, tùy chọn: UTC). |
| **C-06** | Các loại dịch vụ SID | md liệt kê Plot, Track, AIS, Weather | Tài liệu [7] chỉ định nghĩa SID=1 (Plot) và SID=2 (Track) | Hệ thống chỉ chấp nhận SID=2 (Track); yêu cầu SID khác sẽ bị phản hồi `REJ_SERVICE`. |
| **C-07** | Thời gian chờ ngắt kết nối (Disconnect timeout) | Tài liệu [7] ghi 60s | Tài liệu [5] mục 2.2 ghi 10s (và [7] quy định "điểm này phải theo [5]") | **Theo tài liệu [5]**: Timeout là 10 giây. |
| **C-08** | Chiến lược thử kết nối lại | Tài liệu [7] ghi sau 3 lần thì thôi | Tài liệu [5] quy định thử lại 2 lần (mỗi lần 60s), sau đó thử định kỳ mỗi 5 phút | **Theo tài liệu [5]**. |
| **C-09** | Hàm kiểm tra chuỗi IPv4 | md không kiểm tra octet > 255 hoặc octet rỗng | Yêu cầu kiểm tra an toàn bộ nhớ | Cài đặt hàm `ParseIPv4` kiểm tra chặt chẽ giá trị từng octet $[0..255]$ và từ chối chuỗi sai. |
| **C-10** | Giao thức vận chuyển | md có chỗ ghi TCP/C2 | Tài liệu [5] quy định mọi bản tin gửi bằng UDP unicast | **100% sử dụng UDP unicast**. Đổi nhãn giao diện thành "Distribution (UDP)". |
| **C-11** | Cổng gửi bản tin phản hồi | md không nêu rõ | Tài liệu [5] nêu: `ACK_CONNECT` gửi từ cổng phiên `8000+n`; `REJ_CONNECT` gửi từ cổng yêu cầu `8000` | Thực hiện chuẩn xác theo [5]. |
| **C-12** | Macro `FRN_13`, `FRN_14` | md thiếu macro cho octet 2 của FSPEC | - | Định nghĩa trong `Fspec.h`: `FRN_13 = 0x04`, `FRN_14 = 0x02`. |

---

## 3. CÁC CÂU HỎI MỞ VÀ GIẢI PHÁP MẶC ĐỊNH (OPEN QUESTIONS)

| ID | Câu hỏi | Giải pháp mặc định |
| :---: | :--- | :--- |
| **Q-01** | Cơ sở thời gian: Local hay UTC? | Sử dụng **Local Time** của hệ thống làm mặc định. |
| **Q-02** | Mã lỗi từ chối phiên / dịch vụ (Reason Code) | Áp dụng bảng mã tại Phụ lục B của Roadmap: Từ chối kết nối (1: UID sai, 2: Hết phiên, 3: Phiên đã tồn tại, 4: Không hỗ trợ); Từ chối dịch vụ (1: SID không hỗ trợ, 2: Chưa có phiên, 3: Không có radar). |
| **Q-03** | Định dạng trường `I062/290` (Update Ages) | Primary subfield 2 octet (`0x80, 0x00`) + PSR age 1 octet (độ phân giải 0.25s) = 3 octet. |
| **Q-04** | Độ phân giải độ cao `I062/130` | LSB = 2 mét theo tài liệu [7]. |
| **Q-05** | Bản tin "Disconnect reject" | Bỏ qua nếu có yêu cầu ngắt kết nối khi đang mở phiên, ghi log. |
| **Q-06** | Cấu trúc `I063/061` Jamming Descriptor | Tạm thời chỉ cài đặt `I063/040` SDPS Status (Type 1); Jamming Area (Type 3) là tùy chọn mở rộng. |
| **Q-07** | Độ dài trường Track Status trong Termination | Bản tin hủy quỹ đạo (Termination) sử dụng Track Status 3 octet (với cờ `TSE=1`), bản tin cập nhật sử dụng 4 octet. |
