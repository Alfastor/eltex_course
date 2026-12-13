#ifndef CAPTURE_H
#define CAPTURE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <netinet/in.h>

typedef enum {
    CAPTURE_FILTER_TASK6 = 1,
    CAPTURE_FILTER_DNS = 2
} CaptureFilter;

typedef struct {
    uint8_t source_mac[6];
    uint8_t destination_mac[6];
    struct in_addr source_ip;
    struct in_addr destination_ip;
    uint16_t source_port;
    uint16_t destination_port;
    const uint8_t *payload;
    size_t payload_length;
    size_t frame_length;
    uint16_t udp_length;
    bool mac_available;
} UdpPacketInfo;

int capture_parse_ethernet_ipv4_udp(const uint8_t *frame, size_t frame_length,
                                    UdpPacketInfo *packet);
int capture_matches_filter(const UdpPacketInfo *packet, CaptureFilter filter);
int capture_decode_task6(const UdpPacketInfo *packet, void *decoded_packet);
const char *capture_filter_name(CaptureFilter filter);
int capture_interface_is_ethernet(const char *interface_name);
int capture_open_interface(const char *interface_name);
int capture_format_packet(char *output, size_t output_capacity,
                          uint64_t elapsed_ms, const UdpPacketInfo *packet,
                          CaptureFilter filter);

#endif
