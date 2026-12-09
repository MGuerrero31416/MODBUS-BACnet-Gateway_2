#include "bacnet_npdu_dispatch.h"

#include <stddef.h>
#include <string.h>

#include "bacnet/apdu.h"
#include "bacnet/npdu.h"
#include "bacnet/basic/npdu/h_npdu.h"
#include "bacnet/basic/service/h_apdu.h"
#include "bacnet/datalink/datalink.h"

static bool bacnet_npdu_header_valid(const uint8_t *pdu, uint16_t length)
{
    if (length < 2 || pdu[0] != BACNET_PROTOCOL_VERSION) {
        return false;
    }
    size_t pos = 2;
    uint8_t control = pdu[1];
    if (control & 0x20) {
        if (length - pos < 3) return false;
        uint8_t address_length = pdu[pos + 2];
        if ((pdu[pos] == 0 && pdu[pos + 1] == 0) ||
            address_length > MAX_MAC_LEN || length - pos < 3U + address_length) return false;
        pos += 3U + address_length;
    }
    if (control & 0x08) {
        if (length - pos < 3) return false;
        uint8_t address_length = pdu[pos + 2];
        if (address_length == 0 || address_length > MAX_MAC_LEN ||
            length - pos < 3U + address_length) return false;
        pos += 3U + address_length;
    }
    if (control & 0x20) {
        if (length - pos < 1) return false;
        ++pos;
    }
    if (control & 0x80) {
        if (length - pos < 1) return false;
        uint8_t type = pdu[pos++];
        if (type >= 0x80 && length - pos < 2) return false;
    }
    return true;
}

bool bacnet_dispatch_npdu(BACNET_ADDRESS *src, uint8_t *pdu, uint16_t length)
{
    BACNET_ADDRESS original = *src;
    BACNET_ADDRESS dest = {0};
    BACNET_NPDU_DATA npdu = {0};
    if (!bacnet_npdu_header_valid(pdu, length)) {
        return false;
    }
    int offset = bacnet_npdu_decode(pdu, length, &dest, src, &npdu);
    if (offset <= 0 || offset > length ||
        (dest.net != 0 && dest.net != BACNET_BROADCAST_NETWORK)) {
        return false;
    }
    if (npdu.network_layer_message) {
        static uint16_t bip_network_number;
        static uint16_t mstp_network_number;
        uint16_t *network_number = strcmp(datalink_name(), "mstp") == 0 ?
            &mstp_network_number : &bip_network_number;
        npdu_network_number_set(*network_number);
        npdu_handler(&original, pdu, length);
        *network_number = npdu_network_number();
        return false;
    }
    if (offset == length) {
        return false;
    }
    if (dest.net == BACNET_BROADCAST_NETWORK &&
        (pdu[offset] & 0xF0) == PDU_TYPE_CONFIRMED_SERVICE_REQUEST) {
        return false;
    }
    if (src->len == 0) {
        *src = original;
    }
    apdu_network_priority_set(npdu.data_expecting_reply ?
        npdu.priority : MESSAGE_PRIORITY_NORMAL);
    apdu_handler(src, &pdu[offset], length - offset);
    return true;
}
