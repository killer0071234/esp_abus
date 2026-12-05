// minimal WiFiUdp.h replacement to compile abus_socket.h on the host
// WiFiUDP mimics the receive behaviour of the ESP32 core: parsePacket() returns 0
// as long as the previous packet was not read completely (or flushed).
#pragma once
#include <cstdint>
#include <cstring>
#include <deque>
#include <vector>
#include "Arduino.h"

class IPAddress
{
public:
    IPAddress() {}
    IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) : m_addr((uint32_t)a | (uint32_t)b << 8 | (uint32_t)c << 16 | (uint32_t)d << 24) {}
    struct FakeString { const char *c_str() const { return ""; } };
    FakeString toString() const { return {}; }

private:
    uint32_t m_addr = 0;
};

struct FakeWiFi
{
    void macAddress(uint8_t *mac) { for (int i = 0; i < 6; i++) mac[i] = (uint8_t)(i + 1); }
};
static FakeWiFi WiFi;

class WiFiUDP
{
public:
    // test helpers
    static WiFiUDP *&last() { static WiFiUDP *p = nullptr; return p; } // last created instance
    WiFiUDP() { last() = this; }
    std::deque<std::vector<char>> incoming;   // packets waiting in the socket
    std::vector<std::vector<char>> sent;      // packets sent with beginPacket() / endPacket()

    void push(const char *data, size_t len) { incoming.emplace_back(data, data + len); }

    // WiFiUDP api
    uint8_t begin(uint16_t) { return 1; }
    void stop() {}
    int parsePacket()
    {
        if (!m_rx.empty())
            return 0; // ESP32: unread data blocks every further packet
        if (incoming.empty())
            return 0;
        m_rx = incoming.front();
        m_rxPos = 0;
        incoming.pop_front();
        return (int)m_rx.size();
    }
    int available() { return (int)(m_rx.size() - m_rxPos); }
    int read(char *buf, size_t len)
    {
        size_t n = m_rx.size() - m_rxPos;
        if (n > len)
            n = len;
        memcpy(buf, m_rx.data() + m_rxPos, n);
        m_rxPos += n;
        if (m_rxPos >= m_rx.size())
        {
            m_rx.clear();
            m_rxPos = 0;
        }
        return (int)n;
    }
    int beginPacket(IPAddress, uint16_t) { m_tx.clear(); return 1; }
    size_t write(const uint8_t *data, size_t len) { m_tx.insert(m_tx.end(), data, data + len); return len; }
    size_t write(const char *data, size_t len) { return write((const uint8_t *)data, len); }
    size_t write(uint8_t c) { m_tx.push_back((char)c); return 1; }
    int endPacket() { sent.push_back(m_tx); return 1; }

private:
    std::vector<char> m_rx;
    size_t m_rxPos = 0;
    std::vector<char> m_tx;
};
