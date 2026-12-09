#define COV_TEST_REAL_APDU_TSM
#include "test_cov_persistence.c"
#include "../../components/bacnet-stack/src/bacnet/basic/tsm/tsm.c"
#include "../../components/bacnet-stack/src/bacnet/basic/service/h_apdu.c"

static unsigned negative_callbacks;

void npdu_copy_data(BACNET_NPDU_DATA *dest, const BACNET_NPDU_DATA *src)
{
    *dest = *src;
}

bool dcc_communication_disabled(void) { return false; }
bool dcc_communication_initiation_disabled(void) { return false; }
void debug_printf_disabled(const char *format, ...) { (void)format; }
int decode_max_segs(uint8_t octet) { (void)octet; return 0; }
int decode_max_apdu(uint8_t octet) { (void)octet; return 0; }
int bacerror_decode_error_class_and_code(const uint8_t *apdu, unsigned size,
    BACNET_ERROR_CLASS *cls, BACNET_ERROR_CODE *code)
{
    (void)apdu;
    if (size < 2) return 0;
    *cls = ERROR_CLASS_SERVICES;
    *code = ERROR_CODE_OTHER;
    return 2;
}

static void on_error(BACNET_ADDRESS *src, uint8_t id,
    BACNET_ERROR_CLASS cls, BACNET_ERROR_CODE code)
{
    (void)cls;
    (void)code;
    ++negative_callbacks;
    handler_cov_notification_failed(src, id);
}

static void on_reject(BACNET_ADDRESS *src, uint8_t id, uint8_t reason)
{
    (void)reason;
    ++negative_callbacks;
    handler_cov_notification_failed(src, id);
}

static void on_abort(BACNET_ADDRESS *src, uint8_t id, uint8_t reason, bool server)
{
    (void)reason;
    (void)server;
    ++negative_callbacks;
    handler_cov_notification_failed(src, id);
}

static int check_negative_response(uint8_t type, const char *link, const char *other_link)
{
    reset_test();
    negative_callbacks = 0;
    current_link = link;
    fsm_testing = true;
    CHECK(subscribe(1, 120, false));
    BACNET_COV_SUBSCRIPTION *sub = &COV_Subscriptions[0];
    BACNET_ADDRESS recipient = COV_Addresses[sub->dest_index].dest;
    BACNET_ADDRESS wrong = recipient;
    wrong.mac[0]++;
    apdu_set_error_handler(SERVICE_CONFIRMED_COV_NOTIFICATION, on_error);
    apdu_set_reject_handler(on_reject);
    apdu_set_abort_handler(on_abort);

    do {} while (!handler_cov_fsm());
    uint8_t id = sub->invokeID;
    CHECK(id && !tsm_invoke_id_free(id) && sent == 1);
    uint8_t reply[] = {type, id, 1, 0, 0};
    uint16_t length = 3;
    if (type == PDU_TYPE_ERROR) {
        reply[2] = SERVICE_CONFIRMED_COV_NOTIFICATION;
        length = 5;
    } else if (type == PDU_TYPE_ABORT) {
        reply[0] |= 1;
    }

    apdu_handler(&wrong, reply, length);
    CHECK(!negative_callbacks && sub->invokeID == id && !tsm_invoke_id_free(id));
    current_link = other_link;
    apdu_handler(&recipient, reply, length);
    CHECK(!negative_callbacks && sub->invokeID == id && !tsm_invoke_id_free(id));
    current_link = link;
    reply[1] = 0;
    apdu_handler(&recipient, reply, length);
    CHECK(!negative_callbacks && sub->invokeID == id && !tsm_invoke_id_free(id));
    reply[1] = id == 1 ? 2 : 1;
    apdu_handler(&recipient, reply, length);
    CHECK(!negative_callbacks && sub->invokeID == id && !tsm_invoke_id_free(id));
    reply[1] = id;

    current_link = other_link;
    tsm_timer_milliseconds(apdu_timeout());
    CHECK(sent == 2 && strcmp(sent_link, link) == 0 &&
        strcmp(current_link, other_link) == 0 && sub->invokeID == id);
    current_link = link;
    apdu_handler(&recipient, reply, length);
    CHECK(negative_callbacks == 1 && tsm_invoke_id_free(id) &&
        sub->invokeID == 0 && sub->flag.send_requested && sub->retry_seconds == 30);
    do {} while (!handler_cov_fsm());
    CHECK(sent == 2);
    handler_cov_timer_seconds(29);
    do {} while (!handler_cov_fsm());
    CHECK(sent == 2);
    handler_cov_timer_seconds(1);
    current_link = other_link;
    do {} while (!handler_cov_fsm());
    CHECK(sent == 3 && strcmp(sent_link, link) == 0 &&
        sub->invokeID && sub->invokeID != id);
    tsm_free_invoke_id(sub->invokeID);
    return 0;
}

__declspec(dllexport) int test_negative_responses(void)
{
    const uint8_t types[] = {PDU_TYPE_ERROR, PDU_TYPE_REJECT, PDU_TYPE_ABORT};
    for (unsigned i = 0; i < sizeof(types); ++i) {
        int result = check_negative_response(types[i], "bip", "mstp");
        if (result) return result;
        result = check_negative_response(types[i], "mstp", "bip");
        if (result) return result;
    }
    return 0;
}
