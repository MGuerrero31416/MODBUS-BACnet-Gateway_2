#include "../../components/bacnet-stack/ports/esp32/src/bip_init_minimal.c"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

static BACNET_IP_ADDRESS remote_bbmd;
static unsigned send_count;
static uint8_t sent_packet[1502];
static unsigned sent_length;
static struct sockaddr_in sent_address;
static uint8_t received_packet[32];
static unsigned received_length;
static struct sockaddr_in received_address;
static unsigned result_decodes;

void *memcpy(void *dest, const void *src, size_t length)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    for (size_t i = 0; i < length; ++i) d[i] = s[i];
    return dest;
}
void *memset(void *dest, int value, size_t length)
{
    unsigned char *d = dest;
    for (size_t i = 0; i < length; ++i) d[i] = (unsigned char)value;
    return dest;
}
void *memmove(void *dest, const void *src, size_t length)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    if (d < s) {
        for (size_t i = 0; i < length; ++i) d[i] = s[i];
    } else {
        while (length) { --length; d[length] = s[length]; }
    }
    return dest;
}
int printf(const char *format, ...) { (void)format; return 0; }
uint16_t htons(uint16_t value) { return (uint16_t)((value << 8) | (value >> 8)); }
uint16_t ntohs(uint16_t value) { return htons(value); }
uint32_t htonl(uint32_t value)
{
    return ((value & 0xffU) << 24) | ((value & 0xff00U) << 8) |
        ((value >> 8) & 0xff00U) | ((value >> 24) & 0xffU);
}
uint32_t ntohl(uint32_t value) { return htonl(value); }
esp_netif_t *esp_netif_get_handle_from_ifkey(const char *name) { (void)name; return 0; }
int esp_netif_get_ip_info(esp_netif_t *netif, esp_netif_ip_info_t *info)
{ (void)netif; (void)info; return -1; }
int socket(int a, int b, int c) { (void)a; (void)b; (void)c; return 1; }
int close(int fd) { (void)fd; return 0; }
int setsockopt(int fd, int level, int name, const void *value, socklen_t len)
{ (void)fd; (void)level; (void)name; (void)value; (void)len; return 0; }
int bind(int fd, const struct sockaddr *address, socklen_t len)
{ (void)fd; (void)address; (void)len; return 0; }
int recvfrom(int fd, char *buffer, size_t len, int flags, struct sockaddr *src, socklen_t *src_len)
{
    (void)fd; (void)flags; (void)src_len;
    if (!received_length || len < received_length) return -1;
    memcpy(buffer, received_packet, received_length);
    *(struct sockaddr_in *)src = received_address;
    return (int)received_length;
}
int sendto(int fd, const char *buffer, size_t len, int flags,
    const struct sockaddr *address, socklen_t address_len)
{
    (void)fd; (void)flags; (void)address_len;
    memcpy(sent_packet, buffer, len);
    sent_length = (unsigned)len;
    sent_address = *(const struct sockaddr_in *)address;
    ++send_count;
    return (int)len;
}
void bvlc_remote_bbmd_address(BACNET_IP_ADDRESS *address) { *address = remote_bbmd; }
int bvlc_encode_header(uint8_t *pdu, uint16_t size, uint8_t function, uint16_t length)
{
    if (size < 4) return 0;
    pdu[0] = 0x81; pdu[1] = function; pdu[2] = (uint8_t)(length >> 8); pdu[3] = (uint8_t)length;
    return 4;
}
int bvlc_encode_distribute_broadcast_to_network(
    uint8_t *pdu, uint16_t size, const uint8_t *npdu, uint16_t length)
{
    if (size < (unsigned)length + 4U) return 0;
    bvlc_encode_header(pdu, size, BVLC_DISTRIBUTE_BROADCAST_TO_NETWORK, length + 4);
    memcpy(pdu + 4, npdu, length);
    return length + 4;
}
int bvlc_decode_result(const uint8_t *pdu, uint16_t len, uint16_t *result)
{
    if (len < 2) return 0;
    ++result_decodes;
    *result = (uint16_t)((pdu[0] << 8) | pdu[1]);
    return 2;
}

__declspec(dllexport) int test_bbmd_and_local_broadcasts(void)
{
    bip_socket = 1;
    BACNET_ADDRESS broadcast = {.mac_len = 6, .mac = {255,255,255,255,0xba,0xc0}};
    BACNET_ADDRESS unicast = {.mac_len = 6, .mac = {10,1,2,3,0xba,0xc0}};
    uint8_t pdu[] = {1, 0, 0x10};
    BACNET_NPDU_DATA data = {0};
    CHECK(bip_send_pdu(&broadcast, &data, pdu, sizeof(pdu)) == 7);
    CHECK(sent_packet[1] == BVLC_ORIGINAL_BROADCAST_NPDU);
    remote_bbmd = (BACNET_IP_ADDRESS){{10, 4, 5, 6}, 0xbac0};
    CHECK(bip_send_pdu(&broadcast, &data, pdu, sizeof(pdu)) == 7);
    CHECK(sent_packet[1] == BVLC_DISTRIBUTE_BROADCAST_TO_NETWORK);
    CHECK(ntohl(sent_address.sin_addr.s_addr) == 0x0a040506U &&
        ntohs(sent_address.sin_port) == 0xbac0 && sent_length == 7);
    CHECK(bip_send_pdu(&unicast, &data, pdu, sizeof(pdu)) == 7);
    CHECK(sent_packet[1] == BVLC_ORIGINAL_UNICAST_NPDU);
    CHECK(ntohl(sent_address.sin_addr.s_addr) == 0x0a010203U);
    CHECK(!bip_send_pdu(&unicast, &data, pdu, 1499));
    CHECK(send_count == 3);
    return 0;
}

__declspec(dllexport) int test_forwarded_and_result_packets(void)
{
    bip_socket = 1;
    remote_bbmd = (BACNET_IP_ADDRESS){{10, 4, 5, 6}, 0xbac0};
    received_address.sin_addr.s_addr = htonl(0x0a040506U);
    received_address.sin_port = htons(0xbac0);
    BACNET_ADDRESS src = {0};
    uint8_t buffer[32];
    const uint8_t forwarded[] = {0x81, BVLC_FORWARDED_NPDU, 0, 13,
        10, 1, 2, 3, 0xba, 0xc0, 1, 0, 0x10};
    memcpy(received_packet, forwarded, sizeof(forwarded));
    received_length = sizeof(forwarded);
    CHECK(bip_receive(&src, buffer, sizeof(buffer), 1) == 3);
    CHECK(src.mac_len == 6 && src.mac[0] == 10 && src.mac[3] == 3 &&
        src.mac[4] == 0xba && src.mac[5] == 0xc0);
    CHECK(buffer[0] == 1 && buffer[2] == 0x10);
    received_packet[3] = 12;
    CHECK(bip_receive(&src, buffer, sizeof(buffer), 1) == 0);
    const uint8_t result[] = {0x81, BVLC_RESULT, 0, 6, 0, 0};
    memcpy(received_packet, result, sizeof(result));
    received_length = sizeof(result);
    CHECK(bip_receive(&src, buffer, sizeof(buffer), 1) == 0);
    CHECK(result_decodes == 1);
    received_address.sin_port = htons(0xbac1);
    CHECK(bip_receive(&src, buffer, sizeof(buffer), 1) == 0);
    CHECK(result_decodes == 1);
    return 0;
}
