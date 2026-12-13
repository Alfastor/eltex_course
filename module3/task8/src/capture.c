#define _POSIX_C_SOURCE 200809L

#include "capture.h"
#include "protocol.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <errno.h>
#include <net/if.h>
#include <linux/if_ether.h>
#include <linux/if_packet.h>
#include <linux/if_arp.h>
#include <netinet/ip.h>
#include <netinet/udp.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

#define ETHERNET_HEADER_LENGTH 14U
#define IPV4_MIN_HEADER_LENGTH 20U
#define UDP_HEADER_LENGTH 8U
#define VLAN_ETHERTYPE 0x8100U
#define VLAN_QINQ_ETHERTYPE 0x88A8U
#define VLAN_PROVIDER_ETHERTYPE 0x9100U

static uint16_t read_be16(const uint8_t *data)
{
    return (uint16_t)(((uint16_t)data[0] << 8U) | (uint16_t)data[1]);
}

int capture_parse_ethernet_ipv4_udp(const uint8_t *frame, size_t frame_length,
                                    UdpPacketInfo *packet)
{
    size_t network_offset = ETHERNET_HEADER_LENGTH;
    uint16_t ether_type;
    uint8_t version;
    size_t ip_header_length;
    uint16_t ip_total_length;
    uint16_t fragment_field;
    size_t udp_offset;
    uint16_t udp_length;

    if (frame == NULL || packet == NULL || frame_length < ETHERNET_HEADER_LENGTH) {
        return -1;
    }

    memset(packet, 0, sizeof(*packet));
    memcpy(packet->destination_mac, frame, 6);
    memcpy(packet->source_mac, frame + 6, 6);
    packet->mac_available = true;

    ether_type = read_be16(frame + 12);
    while (ether_type == VLAN_ETHERTYPE || ether_type == VLAN_QINQ_ETHERTYPE ||
           ether_type == VLAN_PROVIDER_ETHERTYPE) {
        if (frame_length < network_offset + 4U) {
            return -1;
        }
        ether_type = read_be16(frame + network_offset + 2U);
        network_offset += 4U;
    }

    if (ether_type != ETH_P_IP || frame_length < network_offset + IPV4_MIN_HEADER_LENGTH) {
        return -1;
    }

    version = (uint8_t)(frame[network_offset] >> 4U);
    ip_header_length = (size_t)(frame[network_offset] & 0x0FU) * 4U;
    if (version != 4U || ip_header_length < IPV4_MIN_HEADER_LENGTH ||
        frame_length < network_offset + ip_header_length) {
        return -1;
    }

    if (frame[network_offset + 9U] != IPPROTO_UDP) {
        return -1;
    }

    ip_total_length = read_be16(frame + network_offset + 2U);
    if (ip_total_length < ip_header_length + UDP_HEADER_LENGTH ||
        ip_total_length > frame_length - network_offset) {
        return -1;
    }

    fragment_field = read_be16(frame + network_offset + 6U);
    if ((fragment_field & 0x3FFFU) != 0U) {
        return -1;
    }

    udp_offset = network_offset + ip_header_length;
    udp_length = read_be16(frame + udp_offset + 4U);
    if (udp_length < UDP_HEADER_LENGTH ||
        udp_length > (size_t)ip_total_length - ip_header_length ||
        frame_length < udp_offset + (size_t)udp_length) {
        return -1;
    }

    memcpy(&packet->source_ip.s_addr, frame + network_offset + 12U, 4U);
    memcpy(&packet->destination_ip.s_addr, frame + network_offset + 16U, 4U);
    packet->source_port = read_be16(frame + udp_offset);
    packet->destination_port = read_be16(frame + udp_offset + 2U);
    packet->udp_length = udp_length;
    packet->payload = frame + udp_offset + UDP_HEADER_LENGTH;
    packet->payload_length = (size_t)udp_length - UDP_HEADER_LENGTH;
    packet->frame_length = frame_length;

    return 0;
}

int capture_decode_task6(const UdpPacketInfo *packet, void *decoded_packet)
{
    ChatPacket local_packet;
    ChatPacket *result = decoded_packet != NULL ? (ChatPacket *)decoded_packet : &local_packet;

    if (packet == NULL || packet->payload == NULL) {
        return 0;
    }

    return protocol_decode(packet->payload, packet->payload_length, result) == 0;
}

static int valid_dns_payload(const UdpPacketInfo *packet)
{
    if (packet == NULL || packet->payload == NULL || packet->payload_length < 12U) {
        return 0;
    }

    return packet->source_port == 53U || packet->destination_port == 53U;
}

int capture_matches_filter(const UdpPacketInfo *packet, CaptureFilter filter)
{
    if (packet == NULL) {
        return 0;
    }

    switch (filter) {
        case CAPTURE_FILTER_TASK6:
            return capture_decode_task6(packet, NULL);
        case CAPTURE_FILTER_DNS:
            return valid_dns_payload(packet);
        default:
            return 0;
    }
}

const char *capture_filter_name(CaptureFilter filter)
{
    switch (filter) {
        case CAPTURE_FILTER_TASK6:
            return "UDP-чат задания 6";
        case CAPTURE_FILTER_DNS:
            return "DNS через UDP (порт 53)";
        default:
            return "неизвестный фильтр";
    }
}

int capture_interface_is_ethernet(const char *interface_name)
{
    int control_fd;
    struct ifreq request;

    if (interface_name == NULL || interface_name[0] == '\0' ||
        strlen(interface_name) >= IFNAMSIZ) {
        return 0;
    }

    control_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (control_fd < 0) {
        return 0;
    }

    memset(&request, 0, sizeof(request));
    strncpy(request.ifr_name, interface_name, sizeof(request.ifr_name) - 1U);
    if (ioctl(control_fd, SIOCGIFHWADDR, &request) != 0) {
        close(control_fd);
        return 0;
    }

    close(control_fd);
    return request.ifr_hwaddr.sa_family == ARPHRD_ETHER;
}

int capture_open_interface(const char *interface_name)
{
    int packet_fd;
    unsigned int interface_index;
    struct sockaddr_ll address;

    if (!capture_interface_is_ethernet(interface_name)) {
        errno = EINVAL;
        return -1;
    }

    interface_index = if_nametoindex(interface_name);
    if (interface_index == 0U) {
        return -1;
    }

    packet_fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));
    if (packet_fd < 0) {
        return -1;
    }

    memset(&address, 0, sizeof(address));
    address.sll_family = AF_PACKET;
    address.sll_protocol = htons(ETH_P_ALL);
    address.sll_ifindex = (int)interface_index;

    if (bind(packet_fd, (struct sockaddr *)&address, sizeof(address)) != 0) {
        int saved_errno = errno;
        close(packet_fd);
        errno = saved_errno;
        return -1;
    }

    return packet_fd;
}

static void mac_to_string(const uint8_t mac[6], char output[18])
{
    (void)snprintf(output, 18, "%02X:%02X:%02X:%02X:%02X:%02X",
                   mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static void sanitize_text(const char *source, char *destination, size_t capacity)
{
    size_t used = 0;
    size_t i;

    if (capacity == 0U) {
        return;
    }

    for (i = 0; source[i] != '\0' && used + 1U < capacity; ++i) {
        unsigned char character = (unsigned char)source[i];
        if (character < 32U || character == 127U) {
            int count = snprintf(destination + used, capacity - used, "\\x%02X", character);
            if (count < 0 || (size_t)count >= capacity - used) {
                break;
            }
            used += (size_t)count;
        } else {
            destination[used++] = (char)character;
        }
    }
    destination[used] = '\0';
}

static const char *chat_packet_type_name(PacketType type)
{
    switch (type) {
        case PACKET_JOIN: return "JOIN";
        case PACKET_CHAT: return "CHAT";
        case PACKET_HEARTBEAT: return "HEARTBEAT";
        case PACKET_LEAVE: return "LEAVE";
        default: return "UNKNOWN";
    }
}

int capture_format_packet(char *output, size_t output_capacity,
                          uint64_t elapsed_ms, const UdpPacketInfo *packet,
                          CaptureFilter filter)
{
    char source_mac[18];
    char destination_mac[18];
    char source_ip[INET_ADDRSTRLEN];
    char destination_ip[INET_ADDRSTRLEN];
    int written;

    if (output == NULL || output_capacity == 0U || packet == NULL) {
        return -1;
    }

    mac_to_string(packet->source_mac, source_mac);
    mac_to_string(packet->destination_mac, destination_mac);
    if (inet_ntop(AF_INET, &packet->source_ip, source_ip, sizeof(source_ip)) == NULL ||
        inet_ntop(AF_INET, &packet->destination_ip, destination_ip, sizeof(destination_ip)) == NULL) {
        return -1;
    }

    written = snprintf(output, output_capacity,
                       "[+%llu.%03llu s] MAC %s -> %s | IP %s:%u -> %s:%u | UDP payload=%zu bytes",
                       (unsigned long long)(elapsed_ms / 1000ULL),
                       (unsigned long long)(elapsed_ms % 1000ULL),
                       source_mac, destination_mac,
                       source_ip, (unsigned int)packet->source_port,
                       destination_ip, (unsigned int)packet->destination_port,
                       packet->payload_length);
    if (written < 0 || (size_t)written >= output_capacity) {
        return -1;
    }

    if (filter == CAPTURE_FILTER_TASK6) {
        ChatPacket chat;
        char safe_name[CHAT_NAME_MAX * 4U + 1U];
        char safe_text[CHAT_MESSAGE_MAX * 4U + 1U];
        int extra;

        if (capture_decode_task6(packet, &chat)) {
            sanitize_text(chat.name, safe_name, sizeof(safe_name));
            sanitize_text(chat.text, safe_text, sizeof(safe_text));
            extra = snprintf(output + written, output_capacity - (size_t)written,
                             " | TASK6 %s | client_id=%llu | name=\"%s\" | text=\"%s\"",
                             chat_packet_type_name(chat.type),
                             (unsigned long long)chat.client_id, safe_name, safe_text);
            if (extra < 0 || (size_t)extra >= output_capacity - (size_t)written) {
                return -1;
            }
            written += extra;
        }
    } else if (filter == CAPTURE_FILTER_DNS && packet->payload_length >= 12U) {
        uint16_t dns_id = read_be16(packet->payload);
        uint16_t dns_flags = read_be16(packet->payload + 2U);
        uint16_t questions = read_be16(packet->payload + 4U);
        int extra = snprintf(output + written, output_capacity - (size_t)written,
                             " | DNS id=0x%04X | %s | questions=%u",
                             (unsigned int)dns_id,
                             (dns_flags & 0x8000U) != 0U ? "response" : "query",
                             (unsigned int)questions);
        if (extra < 0 || (size_t)extra >= output_capacity - (size_t)written) {
            return -1;
        }
        written += extra;
    }

    return written;
}
