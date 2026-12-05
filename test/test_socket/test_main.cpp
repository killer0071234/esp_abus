#include <unity.h>
#include "abus_socket.h"

// builds a packet the same way as abus_socket::sendSocket()
static size_t buildPacket(char *buf, size_t bufsize, ab_socket &s)
{
    ab_header h;
    h.dir = 1;
    h.typ = s.config.socket_id;
    h.from = s.sender;
    h.len = s.bitdata.size() + s.intdata.size() * 2 + s.longdata.size() * 4 + s.realdata.size() * 4 + 4;
    ab_setHeader(buf, bufsize, h);
    ab_setSocket(buf, bufsize, s);
    ab_setUIntVal(buf, bufsize, h.len + 12, ab_calcCRC(buf, h.len + 12));
    return h.len + 14;
}

// the udp driver of the last created abus_socket
static WiFiUDP &udpOf(abus_socket &)
{
    return *WiFiUDP::last();
}

static int g_received = 0;
static int16_t g_lastInt = 0;

static void onSocket(const ab_socket &s)
{
    g_received++;
    g_lastInt = s.intdata.empty() ? 0 : s.intdata[0];
}

static size_t validPacket(char *buf, size_t bufsize, int16_t val)
{
    ab_socket s;
    s.config.socket_id = 5;
    s.sender = 0x11223344;
    ab_addIntTag(&s, val);
    return buildPacket(buf, bufsize, s);
}

void setUp()
{
    g_received = 0;
    g_lastInt = 0;
}
void tearDown() {}

void test_receive_valid_packet()
{
    abus_socket sock(1234u);
    sock.begin();
    sock.setSocketCallback(5, 0, 1, 0, 0, onSocket);
    char buf[MAX_DATA_LEN];
    size_t n = validPacket(buf, sizeof(buf), 42);
    udpOf(sock).push(buf, n);
    sock.loop();
    TEST_ASSERT_EQUAL(1, g_received);
    TEST_ASSERT_EQUAL(42, g_lastInt);
}

// issue #6: a packet longer than MAX_DATA_LEN blocked every further receive on the ESP32
void test_too_long_packet_does_not_block_receive()
{
    abus_socket sock(1234u);
    sock.begin();
    sock.setSocketCallback(5, 0, 1, 0, 0, onSocket);
    WiFiUDP &udp = udpOf(sock);

    char big[MAX_DATA_LEN + 100] = {};
    udp.push(big, sizeof(big));
    char buf[MAX_DATA_LEN];
    size_t n = validPacket(buf, sizeof(buf), 7);
    udp.push(buf, n);

    sock.loop(); // too long packet, discarded
    TEST_ASSERT_EQUAL(0, udp.available());
    sock.loop(); // valid packet
    TEST_ASSERT_EQUAL(1, g_received);
    TEST_ASSERT_EQUAL(7, g_lastInt);
}

// packets with a wrong length field, wrong header or crc must not block the receive either
void test_invalid_packets_do_not_block_receive()
{
    abus_socket sock(1234u);
    sock.begin();
    sock.setSocketCallback(5, 0, 1, 0, 0, onSocket);
    WiFiUDP &udp = udpOf(sock);

    char buf[MAX_DATA_LEN];
    size_t n = validPacket(buf, sizeof(buf), 9);

    char wrongLen[MAX_DATA_LEN];
    memcpy(wrongLen, buf, n);
    wrongLen[2] = 100; // length field doesn't match the packet length
    udp.push(wrongLen, n);
    char wrongCrc[MAX_DATA_LEN];
    memcpy(wrongCrc, buf, n);
    wrongCrc[n - 1] ^= 0xFF;
    udp.push(wrongCrc, n);
    udp.push(buf, 5); // too short
    udp.push(buf, n);

    for (int i = 0; i < 4; i++)
        sock.loop();
    TEST_ASSERT_EQUAL(1, g_received);
    TEST_ASSERT_EQUAL(9, g_lastInt);
}

int main()
{
    UNITY_BEGIN();
    RUN_TEST(test_receive_valid_packet);
    RUN_TEST(test_too_long_packet_does_not_block_receive);
    RUN_TEST(test_invalid_packets_do_not_block_receive);
    return UNITY_END();
}
