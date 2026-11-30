#pragma once
#include <cstdint>
#include <cstddef>
#include <cstring>

namespace ast {

class ByteWriter {
public:
    ByteWriter(uint8_t* buffer, size_t capacity)
        : m_buffer(buffer), m_capacity(capacity), m_offset(0), m_overflow(false) {}

    bool WriteU8(uint8_t val) {
        if (m_offset + 1 > m_capacity) { m_overflow = true; return false; }
        m_buffer[m_offset++] = val;
        return true;
    }

    bool WriteU16BE(uint16_t val) {
        if (m_offset + 2 > m_capacity) { m_overflow = true; return false; }
        m_buffer[m_offset++] = static_cast<uint8_t>((val >> 8) & 0xFF);
        m_buffer[m_offset++] = static_cast<uint8_t>(val & 0xFF);
        return true;
    }

    bool WriteU24BE(uint32_t val) {
        if (m_offset + 3 > m_capacity) { m_overflow = true; return false; }
        m_buffer[m_offset++] = static_cast<uint8_t>((val >> 16) & 0xFF);
        m_buffer[m_offset++] = static_cast<uint8_t>((val >> 8) & 0xFF);
        m_buffer[m_offset++] = static_cast<uint8_t>(val & 0xFF);
        return true;
    }

    bool WriteU32BE(uint32_t val) {
        if (m_offset + 4 > m_capacity) { m_overflow = true; return false; }
        m_buffer[m_offset++] = static_cast<uint8_t>((val >> 24) & 0xFF);
        m_buffer[m_offset++] = static_cast<uint8_t>((val >> 16) & 0xFF);
        m_buffer[m_offset++] = static_cast<uint8_t>((val >> 8) & 0xFF);
        m_buffer[m_offset++] = static_cast<uint8_t>(val & 0xFF);
        return true;
    }

    bool WriteI16BE(int16_t val) {
        return WriteU16BE(static_cast<uint16_t>(val));
    }

    bool WriteI24BE(int32_t val) {
        return WriteU24BE(static_cast<uint32_t>(val & 0x00FFFFFF));
    }

    bool WriteBytes(const uint8_t* src, size_t len) {
        if (m_offset + len > m_capacity) { m_overflow = true; return false; }
        std::memcpy(&m_buffer[m_offset], src, len);
        m_offset += len;
        return true;
    }

    bool SetU16BE(size_t offset, uint16_t val) {
        if (offset + 2 > m_capacity) return false;
        m_buffer[offset]     = static_cast<uint8_t>((val >> 8) & 0xFF);
        m_buffer[offset + 1] = static_cast<uint8_t>(val & 0xFF);
        return true;
    }

    size_t Offset() const { return m_offset; }
    size_t Capacity() const { return m_capacity; }
    bool HasOverflow() const { return m_overflow; }
    uint8_t* Data() { return m_buffer; }
    const uint8_t* Data() const { return m_buffer; }

private:
    uint8_t* m_buffer;
    size_t   m_capacity;
    size_t   m_offset;
    bool     m_overflow;
};

class ByteReader {
public:
    ByteReader(const uint8_t* buffer, size_t length)
        : m_buffer(buffer), m_length(length), m_offset(0), m_error(false) {}

    size_t Remaining() const {
        return (m_offset < m_length) ? (m_length - m_offset) : 0;
    }

    size_t Offset() const { return m_offset; }
    bool HasError() const { return m_error; }

    bool ReadU8(uint8_t& val) {
        if (Remaining() < 1) { m_error = true; return false; }
        val = m_buffer[m_offset++];
        return true;
    }

    bool ReadU16BE(uint16_t& val) {
        if (Remaining() < 2) { m_error = true; return false; }
        val = (static_cast<uint16_t>(m_buffer[m_offset]) << 8) |
              (static_cast<uint16_t>(m_buffer[m_offset + 1]));
        m_offset += 2;
        return true;
    }

    bool ReadU24BE(uint32_t& val) {
        if (Remaining() < 3) { m_error = true; return false; }
        val = (static_cast<uint32_t>(m_buffer[m_offset]) << 16) |
              (static_cast<uint32_t>(m_buffer[m_offset + 1]) << 8) |
              (static_cast<uint32_t>(m_buffer[m_offset + 2]));
        m_offset += 3;
        return true;
    }

    bool ReadU32BE(uint32_t& val) {
        if (Remaining() < 4) { m_error = true; return false; }
        val = (static_cast<uint32_t>(m_buffer[m_offset]) << 24) |
              (static_cast<uint32_t>(m_buffer[m_offset + 1]) << 16) |
              (static_cast<uint32_t>(m_buffer[m_offset + 2]) << 8) |
              (static_cast<uint32_t>(m_buffer[m_offset + 3]));
        m_offset += 4;
        return true;
    }

    bool ReadI16BE(int16_t& val) {
        uint16_t u = 0;
        if (!ReadU16BE(u)) return false;
        val = static_cast<int16_t>(u);
        return true;
    }

    bool ReadI24BE(int32_t& val) {
        uint32_t u = 0;
        if (!ReadU24BE(u)) return false;
        // Sign-extend from 24-bit to 32-bit
        if (u & 0x00800000) {
            u |= 0xFF000000;
        }
        val = static_cast<int32_t>(u);
        return true;
    }

    bool ReadBytes(uint8_t* dst, size_t len) {
        if (Remaining() < len) { m_error = true; return false; }
        std::memcpy(dst, &m_buffer[m_offset], len);
        m_offset += len;
        return true;
    }

    bool Skip(size_t len) {
        if (Remaining() < len) { m_error = true; return false; }
        m_offset += len;
        return true;
    }

    const uint8_t* Current() const {
        return &m_buffer[m_offset];
    }

private:
    const uint8_t* m_buffer;
    size_t         m_length;
    size_t         m_offset;
    bool           m_error;
};

} // namespace ast
