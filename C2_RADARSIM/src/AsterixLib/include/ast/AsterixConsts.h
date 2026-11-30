#pragma once
#include <cstdint>

namespace ast {

// ASTERIX Category Constants
const uint8_t CAT_061 = 61; // 0x3D: Connection and Service Messages
const uint8_t CAT_062 = 62; // 0x3E: System Track Messages
const uint8_t CAT_063 = 63; // 0x3F: Sensor Status and Jamming Messages

// CAT 061 Message Types (I061/000)
const uint8_t MSG_REQ_CONNECT = 0x11;
const uint8_t MSG_REQ_DISCONN = 0x12;
const uint8_t MSG_ACK_CONNECT = 0x13;
const uint8_t MSG_REJ_CONNECT = 0x14;
const uint8_t MSG_ACK_DISCONN = 0x15;
const uint8_t MSG_DEF_SERVICE = 0x21;
const uint8_t MSG_TER_SERVICE = 0x25;
const uint8_t MSG_ACK_SERVICE = 0x26;
const uint8_t MSG_REJ_SERVICE = 0x27;
const uint8_t MSG_ACK_TERSERV = 0x2E;
const uint8_t MSG_REJ_TERSERV = 0x2D;

// CAT 063 Message Types (I063/000)
const uint8_t MSG_CAT063_STATUS  = 0x01; // SDPS Status
const uint8_t MSG_CAT063_JAMMING = 0x03; // Jamming Area

// Service Identifiers (SID - I061/015)
const uint8_t SID_PLOT    = 1;
const uint8_t SID_TRACK   = 2;
const uint8_t SID_AIS     = 3;
const uint8_t SID_WEATHER = 4;

// Default Networking Ports (Doc [5])
const uint16_t PUR_REQUEST_PORT       = 8000;
const uint16_t PUR_SESSION_PORT_BASE  = 8000; // 8000 + n
const uint16_t C2_DEFAULT_PORT        = 8015; // To avoid loopback collision
const uint16_t SENSOR_MIN_PORT        = 10000;

// Protocol Timing Constraints (seconds)
const int KEEP_ALIVE_INTERVAL_SEC     = 60;
const int SESSION_TIMEOUT_SEC         = 180;
const int DISCONNECT_TIMEOUT_SEC      = 10;
const int SERVICE_REQ_TIMEOUT_SEC     = 60;
const int TRACK_BLOCK_INTERVAL_MS     = 1000;
const int TRACK_UPDATE_PERIOD_SEC     = 5;

// System Capacities
const size_t MAX_RECORDS_PER_062_BLOCK = 20;
const size_t MAX_SESSIONS              = 10;
const size_t MAX_SENSORS               = 16;
const size_t MAX_DATA_QUEUE            = 1024;
const size_t MAX_RECV_LIST_ITEMS       = 1024;
const size_t MAX_SEND_LIST_ITEMS       = 10;

// Rejection Reason Codes (Appendix B)
// Connection Refused (NATURE = 2)
const uint8_t REJ_CONN_UID_NOT_ALLOWED = 1;
const uint8_t REJ_CONN_MAX_SESSIONS    = 2;
const uint8_t REJ_CONN_ALREADY_EXISTS  = 3;
const uint8_t REJ_CONN_VERSION_UNSUPP  = 4;

// Service Refused (NATURE = 0)
const uint8_t REJ_SVC_SID_NOT_SUPPORTED= 1;
const uint8_t REJ_SVC_NO_ACTIVE_SESSION= 2;
const uint8_t REJ_SVC_NO_RADAR_AVAIL   = 3;

// Coordinate and Unit Constants
const double WGS84_R           = 6378137.0;             // meters
const double LATLON_LSB_DEG    = 180.0 / 8388608.0;     // 180 / 2^23 deg
const double HEADING_LSB_DEG   = 360.0 / 65536.0;       // 360 / 2^16 deg
const double SPEED_LSB_MS      = 0.1;                   // m/s
const double ALT_LSB_M         = 2.0;                   // meters (Q-04)
const double PSR_AGE_LSB_S     = 0.25;                  // seconds

// Status & Link constants (C2Test / TestScr UI)
const uint8_t STAT_SESS_NONE   = 0x00; // Closed / Not initialized
const uint8_t STAT_SESS_OPEN   = 0x01; // Normal active link
const uint8_t STAT_SESS_WAIT   = 0x03; // Waiting for packet / handshake
const uint8_t STAT_SESS_WARN   = 0x05; // Warning timeout 1
const uint8_t STAT_SESS_DROP   = 0x07; // Timeout waiting ACK
const uint8_t STAT_SESS_STOP   = 0x09; // Disconnecting / timeout 2
const uint8_t STAT_SESS_ERRO   = 0x10; // Socket error

} // namespace ast
