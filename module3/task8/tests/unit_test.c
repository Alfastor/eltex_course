#include "capture.h"
#include "protocol.h"
#include "unity.h"

#include <arpa/inet.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TEST_FRAME_CAPACITY 2048U
#define TEST_ETH_HEADER 14U
#define TEST_IP_HEADER 20U
#define TEST_UDP_HEADER 8U

static uint8_t frame[TEST_FRAME_CAPACITY];
static uint8_t encoded_chat[CHAT_PACKET_MAX];
static size_t encoded_chat_length;

void setUp(void)
{
    memset(frame, 0, sizeof(frame));
    memset(encoded_chat, 0, sizeof(encoded_chat));
    encoded_chat_length = 0;
}

void tearDown(void)
{
}

static void write_be16(uint8_t *destination, uint16_t value)
{
    destination[0] = (uint8_t)(value >> 8U);
    destination[1] = (uint8_t)value;
}

static size_t build_udp_frame(uint8_t *destination, size_t capacity,
                              const uint8_t *payload, size_t payload_length,
                              uint16_t source_port, uint16_t destination_port)
{
    size_t total_length = TEST_ETH_HEADER + TEST_IP_HEADER + TEST_UDP_HEADER + payload_length;
    uint8_t *ip;
    uint8_t *udp;

    if (destination == NULL || payload == NULL || total_length > capacity ||
        payload_length > UINT16_MAX - TEST_UDP_HEADER) {
        return 0;
    }

    memset(destination, 0, total_length);
    destination[0] = 0x00;
    destination[1] = 0x11;
    destination[2] = 0x22;
    destination[3] = 0x33;
    destination[4] = 0x44;
    destination[5] = 0x55;
    destination[6] = 0x66;
    destination[7] = 0x77;
    destination[8] = 0x88;
    destination[9] = 0x99;
    destination[10] = 0xAA;
    destination[11] = 0xBB;
    write_be16(destination + 12, 0x0800);

    ip = destination + TEST_ETH_HEADER;
    ip[0] = 0x45;
    write_be16(ip + 2, (uint16_t)(TEST_IP_HEADER + TEST_UDP_HEADER + payload_length));
    ip[8] = 64;
    ip[9] = 17;
    ip[12] = 192;
    ip[13] = 168;
    ip[14] = 1;
    ip[15] = 10;
    ip[16] = 192;
    ip[17] = 168;
    ip[18] = 1;
    ip[19] = 20;

    udp = ip + TEST_IP_HEADER;
    write_be16(udp, source_port);
    write_be16(udp + 2, destination_port);
    write_be16(udp + 4, (uint16_t)(TEST_UDP_HEADER + payload_length));
    memcpy(udp + TEST_UDP_HEADER, payload, payload_length);
    return total_length;
}

static void make_task6_payload(void)
{
    ChatPacket packet;

    memset(&packet, 0, sizeof(packet));
    packet.type = PACKET_CHAT;
    packet.client_id = UINT64_C(0x123456789ABCDEF0);
    (void)snprintf(packet.name, sizeof(packet.name), "Alice");
    (void)snprintf(packet.text, sizeof(packet.text), "Hello from task 6");
    TEST_ASSERT_EQUAL_INT(0, protocol_encode(&packet, encoded_chat,
                                             sizeof(encoded_chat), &encoded_chat_length));
}

static UdpPacketInfo parse_current_frame(size_t length)
{
    UdpPacketInfo packet;
    int result = capture_parse_ethernet_ipv4_udp(frame, length, &packet);
    TEST_ASSERT_EQUAL_INT(0, result);
    return packet;
}

void test_parse_ethernet_udp_packet_fields(void)
{
    static const uint8_t payload[] = {1, 2, 3, 4};
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), payload, sizeof(payload), 12345, 45454);

    TEST_ASSERT_NOT_EQUAL_size_t(0, length);
    TEST_ASSERT_EQUAL_INT(0, capture_parse_ethernet_ipv4_udp(frame, length, &packet));
    TEST_ASSERT_EQUAL_UINT16(12345, packet.source_port);
    TEST_ASSERT_EQUAL_UINT16(45454, packet.destination_port);
    TEST_ASSERT_EQUAL_size_t(sizeof(payload), packet.payload_length);
    TEST_ASSERT_EQUAL_UINT8(0x66, packet.source_mac[0]);
    TEST_ASSERT_EQUAL_UINT8(0x00, packet.destination_mac[0]);
    TEST_ASSERT_EQUAL_UINT8(192, ((const uint8_t *)&packet.source_ip.s_addr)[0]);
    TEST_ASSERT_TRUE(packet.mac_available);
}

void test_parse_vlan_tagged_udp_packet(void)
{
    static const uint8_t payload[] = {9, 8, 7};
    uint8_t vlan_frame[TEST_FRAME_CAPACITY];
    size_t plain_length = build_udp_frame(frame, sizeof(frame), payload, sizeof(payload), 1111, 2222);
    size_t vlan_length = plain_length + 4U;
    UdpPacketInfo packet;

    memcpy(vlan_frame, frame, 12);
    write_be16(vlan_frame + 12, 0x8100);
    write_be16(vlan_frame + 14, 7);
    write_be16(vlan_frame + 16, 0x0800);
    memcpy(vlan_frame + 18, frame + 14, plain_length - 14U);

    TEST_ASSERT_EQUAL_INT(0, capture_parse_ethernet_ipv4_udp(vlan_frame, vlan_length, &packet));
    TEST_ASSERT_EQUAL_UINT16(1111, packet.source_port);
    TEST_ASSERT_EQUAL_UINT16(2222, packet.destination_port);
    TEST_ASSERT_EQUAL_size_t(sizeof(payload), packet.payload_length);
}

void test_reject_short_ethernet_frame(void)
{
    UdpPacketInfo packet;
    TEST_ASSERT_EQUAL_INT(-1, capture_parse_ethernet_ipv4_udp(frame, 10, &packet));
}

void test_reject_non_ipv4_frame(void)
{
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), (const uint8_t *)"x", 1, 1, 2);
    write_be16(frame + 12, 0x86DD);
    TEST_ASSERT_EQUAL_INT(-1, capture_parse_ethernet_ipv4_udp(frame, length, &packet));
}

void test_reject_non_udp_ipv4_packet(void)
{
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), (const uint8_t *)"x", 1, 1, 2);
    frame[TEST_ETH_HEADER + 9] = 6;
    TEST_ASSERT_EQUAL_INT(-1, capture_parse_ethernet_ipv4_udp(frame, length, &packet));
}

void test_reject_invalid_ipv4_header_length(void)
{
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), (const uint8_t *)"x", 1, 1, 2);
    frame[TEST_ETH_HEADER] = 0x44;
    TEST_ASSERT_EQUAL_INT(-1, capture_parse_ethernet_ipv4_udp(frame, length, &packet));
}

void test_reject_noninitial_ip_fragment(void)
{
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), (const uint8_t *)"x", 1, 1, 2);
    write_be16(frame + TEST_ETH_HEADER + 6, 1);
    TEST_ASSERT_EQUAL_INT(-1, capture_parse_ethernet_ipv4_udp(frame, length, &packet));
}

void test_reject_first_fragment_with_more_fragments_flag(void)
{
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), (const uint8_t *)"x", 1, 1, 2);
    write_be16(frame + TEST_ETH_HEADER + 6, 0x2000);
    TEST_ASSERT_EQUAL_INT(-1, capture_parse_ethernet_ipv4_udp(frame, length, &packet));
}

void test_reject_invalid_udp_length(void)
{
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), (const uint8_t *)"x", 1, 1, 2);
    write_be16(frame + TEST_ETH_HEADER + TEST_IP_HEADER + 4, 7);
    TEST_ASSERT_EQUAL_INT(-1, capture_parse_ethernet_ipv4_udp(frame, length, &packet));
}

void test_task6_filter_accepts_task6_protocol(void)
{
    UdpPacketInfo packet;
    size_t length;
    make_task6_payload();
    length = build_udp_frame(frame, sizeof(frame), encoded_chat, encoded_chat_length, 45454, 45454);
    packet = parse_current_frame(length);
    TEST_ASSERT_TRUE(capture_matches_filter(&packet, CAPTURE_FILTER_TASK6));
}

void test_task6_filter_rejects_other_payload(void)
{
    UdpPacketInfo packet;
    static const uint8_t payload[] = "ordinary udp data";
    size_t length = build_udp_frame(frame, sizeof(frame), payload, sizeof(payload) - 1U, 45454, 45454);
    packet = parse_current_frame(length);
    TEST_ASSERT_FALSE(capture_matches_filter(&packet, CAPTURE_FILTER_TASK6));
}

void test_dns_filter_accepts_destination_port_53(void)
{
    uint8_t dns_payload[12] = {0x12, 0x34, 0x01, 0x00, 0, 1, 0, 0, 0, 0, 0, 0};
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), dns_payload, sizeof(dns_payload), 53000, 53);
    packet = parse_current_frame(length);
    TEST_ASSERT_TRUE(capture_matches_filter(&packet, CAPTURE_FILTER_DNS));
}

void test_dns_filter_accepts_source_port_53(void)
{
    uint8_t dns_payload[12] = {0x12, 0x34, 0x81, 0x80, 0, 1, 0, 1, 0, 0, 0, 0};
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), dns_payload, sizeof(dns_payload), 53, 53000);
    packet = parse_current_frame(length);
    TEST_ASSERT_TRUE(capture_matches_filter(&packet, CAPTURE_FILTER_DNS));
}

void test_dns_filter_rejects_non_dns_port(void)
{
    uint8_t dns_payload[12] = {0};
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), dns_payload, sizeof(dns_payload), 53000, 53001);
    packet = parse_current_frame(length);
    TEST_ASSERT_FALSE(capture_matches_filter(&packet, CAPTURE_FILTER_DNS));
}

void test_dns_filter_rejects_short_payload(void)
{
    static const uint8_t payload[] = {1, 2, 3, 4};
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), payload, sizeof(payload), 53000, 53);
    packet = parse_current_frame(length);
    TEST_ASSERT_FALSE(capture_matches_filter(&packet, CAPTURE_FILTER_DNS));
}

void test_unknown_filter_rejects_packet(void)
{
    static const uint8_t payload[] = {0};
    UdpPacketInfo packet;
    size_t length = build_udp_frame(frame, sizeof(frame), payload, sizeof(payload), 1, 2);
    packet = parse_current_frame(length);
    TEST_ASSERT_FALSE(capture_matches_filter(&packet, (CaptureFilter)99));
}

void test_format_contains_elapsed_time_macs_ips_and_ports(void)
{
    static const uint8_t payload[] = {0, 1, 2, 3};
    UdpPacketInfo packet;
    char output[1024];
    size_t length = build_udp_frame(frame, sizeof(frame), payload, sizeof(payload), 1234, 5678);

    packet = parse_current_frame(length);
    TEST_ASSERT_GREATER_THAN_INT(0, capture_format_packet(output, sizeof(output),
                                                          2345, &packet,
                                                          CAPTURE_FILTER_DNS));
    TEST_ASSERT_NOT_NULL(strstr(output, "+2.345 s"));
    TEST_ASSERT_NOT_NULL(strstr(output, "00:11:22:33:44:55"));
    TEST_ASSERT_NOT_NULL(strstr(output, "66:77:88:99:AA:BB"));
    TEST_ASSERT_NOT_NULL(strstr(output, "192.168.1.10:1234"));
    TEST_ASSERT_NOT_NULL(strstr(output, "192.168.1.20:5678"));
}

void test_task6_output_contains_chat_metadata(void)
{
    UdpPacketInfo packet;
    char output[2048];
    size_t length;

    make_task6_payload();
    length = build_udp_frame(frame, sizeof(frame), encoded_chat, encoded_chat_length, 45454, 45454);
    packet = parse_current_frame(length);
    TEST_ASSERT_GREATER_THAN_INT(0, capture_format_packet(output, sizeof(output),
                                                          1000, &packet,
                                                          CAPTURE_FILTER_TASK6));
    TEST_ASSERT_NOT_NULL(strstr(output, "TASK6 CHAT"));
    TEST_ASSERT_NOT_NULL(strstr(output, "Alice"));
    TEST_ASSERT_NOT_NULL(strstr(output, "Hello from task 6"));
}

void test_dns_output_contains_query_details(void)
{
    uint8_t dns_payload[12] = {0xBE, 0xEF, 0x01, 0x00, 0, 1, 0, 0, 0, 0, 0, 0};
    UdpPacketInfo packet;
    char output[1024];
    size_t length = build_udp_frame(frame, sizeof(frame), dns_payload, sizeof(dns_payload), 53000, 53);

    packet = parse_current_frame(length);
    TEST_ASSERT_GREATER_THAN_INT(0, capture_format_packet(output, sizeof(output),
                                                          15, &packet,
                                                          CAPTURE_FILTER_DNS));
    TEST_ASSERT_NOT_NULL(strstr(output, "DNS id=0xBEEF"));
    TEST_ASSERT_NOT_NULL(strstr(output, "query"));
    TEST_ASSERT_NOT_NULL(strstr(output, "questions=1"));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_parse_ethernet_udp_packet_fields);
    RUN_TEST(test_parse_vlan_tagged_udp_packet);
    RUN_TEST(test_reject_short_ethernet_frame);
    RUN_TEST(test_reject_non_ipv4_frame);
    RUN_TEST(test_reject_non_udp_ipv4_packet);
    RUN_TEST(test_reject_invalid_ipv4_header_length);
    RUN_TEST(test_reject_noninitial_ip_fragment);
    RUN_TEST(test_reject_first_fragment_with_more_fragments_flag);
    RUN_TEST(test_reject_invalid_udp_length);
    RUN_TEST(test_task6_filter_accepts_task6_protocol);
    RUN_TEST(test_task6_filter_rejects_other_payload);
    RUN_TEST(test_dns_filter_accepts_destination_port_53);
    RUN_TEST(test_dns_filter_accepts_source_port_53);
    RUN_TEST(test_dns_filter_rejects_non_dns_port);
    RUN_TEST(test_dns_filter_rejects_short_payload);
    RUN_TEST(test_unknown_filter_rejects_packet);
    RUN_TEST(test_format_contains_elapsed_time_macs_ips_and_ports);
    RUN_TEST(test_task6_output_contains_chat_metadata);
    RUN_TEST(test_dns_output_contains_query_details);
    return UNITY_END();
}
