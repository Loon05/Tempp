#pragma once
// Dự án kiểm tra toolset: Mục tiêu thiết kế là Visual Studio 2015 (v140, _MSC_VER == 1900)
// Hỗ trợ biên dịch trên VS2015 đến VS2022 (_MSC_VER >= 1900)
// nhưng mã nguồn bắt buộc tuân thủ nghiêm ngặt tập con C++14 tương thích VS2015 (không dùng C++17/20).
#if !defined(_MSC_VER) || (_MSC_VER < 1900)
#  error "Toolset sai: bat buoc Visual Studio 2015 (v140, _MSC_VER == 1900) tro len."
#endif
