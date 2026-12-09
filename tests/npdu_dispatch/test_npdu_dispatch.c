#include "../../main/bacnet/bacnet_npdu_dispatch.c"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

static const char *link_name = "bip";
static unsigned apdu_calls;
static unsigned network_calls;
static BACNET_ADDRESS last_source;
static uint16_t current_network;
static uint8_t last_priority;

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return (unsigned char)*a - (unsigned char)*b;
}

void *memset(void *dest, int value, size_t length)
{
    unsigned char *p = dest;
    for (size_t i = 0; i < length; ++i) p[i] = (unsigned char)value;
    return dest;
}

const char *datalink_name(void) { return link_name; }
void apdu_network_priority_set(uint8_t priority) { last_priority = priority; }
void apdu_handler(BACNET_ADDRESS *src, uint8_t *apdu, uint16_t len)
{
    (void)apdu; (void)len;
    last_source = *src;
    ++apdu_calls;
}
void npdu_network_number_set(uint16_t number) { current_network = number; }
uint16_t npdu_network_number(void) { return current_network; }
void npdu_handler(BACNET_ADDRESS *src, uint8_t *pdu, uint16_t len)
{
    (void)len;
    last_source = *src;
    ++network_calls;
    if (pdu[2] == NETWORK_MESSAGE_NETWORK_NUMBER_IS) {
        current_network = (uint16_t)((pdu[3] << 8) | pdu[4]);
    }
}

int bacnet_npdu_decode(const uint8_t *pdu, uint16_t length,
    BACNET_ADDRESS *dest, BACNET_ADDRESS *src, BACNET_NPDU_DATA *data)
{
    (void)length;
    unsigned offset = 2;
    uint8_t control = pdu[1];
    data->network_layer_message = (control & 0x80) != 0;
    data->data_expecting_reply = (control & 0x04) != 0;
    data->priority = (BACNET_MESSAGE_PRIORITY)(control & 3);
    if (control & 0x20) {
        dest->net = (uint16_t)((pdu[offset] << 8) | pdu[offset + 1]);
        dest->len = pdu[offset + 2];
        offset += 3U + dest->len;
    }
    if (control & 0x08) {
        src->net = (uint16_t)((pdu[offset] << 8) | pdu[offset + 1]);
        src->len = pdu[offset + 2];
        for (unsigned i = 0; i < src->len; ++i) src->adr[i] = pdu[offset + 3 + i];
        offset += 3U + src->len;
    } else {
        src->net = 0;
        src->len = 0;
    }
    if (control & 0x20) ++offset;
    if (control & 0x80) {
        uint8_t type = pdu[offset++];
        if (type >= 0x80) offset += 2;
    }
    return (int)offset;
}

__declspec(dllexport) int test_local_and_routed_frames(void)
{
    BACNET_ADDRESS src = {.mac_len = 6, .mac = {10, 0, 0, 1, 0xba, 0xc0},
        .len = 6, .adr = {10, 0, 0, 1, 0xba, 0xc0}};
    uint8_t local[] = {1, 0x07, 0x00, 0, 0, 0};
    CHECK(bacnet_dispatch_npdu(&src, local, sizeof(local)));
    CHECK(apdu_calls == 1 && last_source.len == 6 && last_source.mac[0] == 10);
    CHECK(last_priority == 3);
    uint8_t remote[] = {1, 0x20, 0x12, 0x34, 0, 255, 0x10};
    CHECK(!bacnet_dispatch_npdu(&src, remote, sizeof(remote)));
    uint8_t confirmed_broadcast[] = {1, 0x20, 0xff, 0xff, 0, 255, 0x00};
    CHECK(!bacnet_dispatch_npdu(&src, confirmed_broadcast, sizeof(confirmed_broadcast)));
    uint8_t global[] = {1, 0x20, 0xff, 0xff, 0, 255, 0x10};
    CHECK(bacnet_dispatch_npdu(&src, global, sizeof(global)));
    CHECK(apdu_calls == 2);
    return 0;
}

__declspec(dllexport) int test_network_and_malformed_frames(void)
{
    BACNET_ADDRESS src = {.mac_len = 1, .mac = {34}};
    uint8_t network[] = {1, 0x80, NETWORK_MESSAGE_NETWORK_NUMBER_IS, 0, 12, 0};
    link_name = "mstp";
    CHECK(!bacnet_dispatch_npdu(&src, network, sizeof(network)));
    CHECK(network_calls == 1 && current_network == 12 && last_source.mac[0] == 34);
    link_name = "bip";
    network[4] = 15;
    CHECK(!bacnet_dispatch_npdu(&src, network, sizeof(network)));
    CHECK(current_network == 15);
    link_name = "mstp";
    uint8_t query[] = {1, 0x80, NETWORK_MESSAGE_WHAT_IS_NETWORK_NUMBER};
    CHECK(!bacnet_dispatch_npdu(&src, query, sizeof(query)));
    CHECK(current_network == 12 && network_calls == 3);
    uint8_t malformed_dest[] = {1, 0x20, 0xff};
    uint8_t malformed_network[] = {1, 0x80};
    uint8_t malformed_vendor[] = {1, 0x80, 0x80, 1};
    uint8_t wrong_version[] = {2, 0, 0x10};
    CHECK(!bacnet_dispatch_npdu(&src, malformed_dest, sizeof(malformed_dest)));
    CHECK(!bacnet_dispatch_npdu(&src, malformed_network, sizeof(malformed_network)));
    CHECK(!bacnet_dispatch_npdu(&src, malformed_vendor, sizeof(malformed_vendor)));
    CHECK(!bacnet_dispatch_npdu(&src, wrong_version, sizeof(wrong_version)));
    CHECK(network_calls == 3);
    return 0;
}
