#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "bacnet/bacaddr.h"

/* Caller holds the datalink lock and selects the receiving link. */
bool bacnet_dispatch_npdu(BACNET_ADDRESS *src, uint8_t *pdu, uint16_t length);
