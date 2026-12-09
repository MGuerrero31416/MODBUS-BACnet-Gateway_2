#include "../../components/bacnet-stack/src/bacnet/basic/service/h_cov.c"

static unsigned char stored[sizeof(cov_persist_blob_t)];
static size_t stored_length;
static unsigned commits;
static int storage_error;
static unsigned log_errors;
static unsigned established_info;
static unsigned queued_debug;
static unsigned subscription_debug;
static unsigned subscription_warnings;
static uint32_t device_instance = 55534;
static const char *current_link = "bip";
static unsigned sent;
static const char *sent_link;
static uint32_t sent_object;
static BACNET_ADDRESS sent_destination;
static bool removed_object;
static bool unexpected_call;
static bool fsm_testing;
static bool failed_transaction;
static bool property_testing;
static BACNET_ERROR_CLASS property_error_class;
static BACNET_ERROR_CODE property_error_code;
static bool subscribe(unsigned object, uint32_t lifetime, bool cancel);

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

void *memset(void *dest, int value, size_t length)
{
    unsigned char *p = dest;
    for (size_t i = 0; i < length; i++) p[i] = (unsigned char)value;
    return dest;
}

void *memcpy(void *dest, const void *src, size_t length)
{
    unsigned char *d = dest;
    const unsigned char *s = src;
    for (size_t i = 0; i < length; i++) d[i] = s[i];
    return dest;
}

int strcmp(const char *a, const char *b)
{
    while (*a && *a == *b) { a++; b++; }
    return (unsigned char)*a - (unsigned char)*b;
}

void test_log(int level, const char *tag, const char *format, ...)
{
    (void)tag;
    log_errors += level == 1 ? 1U : 0U;
    if (level == 3 && strcmp(format, "Subscription established: link=%s object=%u:%lu process=%lu confirmed=%u lifetime=%lu") == 0) {
        established_info++;
    } else if (level == 4 && strcmp(format, "Notification queued: link=%s object=%u:%lu process=%lu confirmed=%u invoke=%u bytes=%d") == 0) {
        queued_debug++;
    } else if (level == 4 && strcmp(format, "Subscription %s: link=%s object=%u:%lu process=%lu confirmed=%u lifetime=%lu reply_queued=%d") == 0) {
        subscription_debug++;
    } else if (level == 2 && strcmp(format, "Subscription failed: link=%s object=%u:%lu error=%u:%u queued=%d") == 0) {
        subscription_warnings++;
    }
}

const char *esp_err_to_name(esp_err_t err) { (void)err; return "mock storage error"; }
esp_err_t nvs_open(const char *name, int mode, nvs_handle_t *handle)
{
    (void)name;
    if (storage_error) return storage_error;
    if (mode == NVS_READONLY && !stored_length) return ESP_ERR_NVS_NOT_FOUND;
    *handle = 1;
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t handle, const char *key, const void *data, size_t length)
{
    (void)handle; (void)key;
    if (storage_error) return storage_error;
    memcpy(stored, data, length);
    stored_length = length;
    return ESP_OK;
}
esp_err_t nvs_get_blob(nvs_handle_t handle, const char *key, void *data, size_t *length)
{
    (void)handle; (void)key;
    if (*length < stored_length) return -2;
    memcpy(data, stored, stored_length);
    *length = stored_length;
    return ESP_OK;
}
esp_err_t nvs_erase_key(nvs_handle_t handle, const char *key)
{
    (void)handle; (void)key;
    stored_length = 0;
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t handle) { (void)handle; commits++; return ESP_OK; }
void nvs_close(nvs_handle_t handle) { (void)handle; }

const char *datalink_name(void) { return current_link; }
void datalink_set(const char *name) { current_link = name; }
uint32_t Device_Object_Instance_Number(void) { return device_instance; }
bool Device_Valid_Object_Id(BACNET_OBJECT_TYPE type, uint32_t instance)
{
    return type == OBJECT_ANALOG_INPUT && instance >= 1 && instance <= 4 && !removed_object;
}
bool Device_Value_List_Supported(BACNET_OBJECT_TYPE type)
{
    return type == OBJECT_ANALOG_INPUT;
}
void bacnet_address_copy(BACNET_ADDRESS *dest, const BACNET_ADDRESS *src)
{
    memcpy(dest, src, sizeof(*dest));
}
bool bacnet_address_same(const BACNET_ADDRESS *a, const BACNET_ADDRESS *b)
{
    if (a->mac_len != b->mac_len || a->net != b->net) return false;
    for (unsigned i = 0; i < a->mac_len; i++) if (a->mac[i] != b->mac[i]) return false;
    if (a->net == 0) return true;
    if (a->len != b->len) return false;
    for (unsigned i = 0; i < a->len; i++) if (a->adr[i] != b->adr[i]) return false;
    return true;
}
#ifndef COV_TEST_REAL_APDU_TSM
void tsm_free_invoke_id(uint8_t id) { (void)id; }
#endif
bool dcc_communication_enabled(void) { return true; }
void datalink_get_my_address(BACNET_ADDRESS *address) { memset(address, 0, sizeof(*address)); }
void npdu_encode_npdu_data(BACNET_NPDU_DATA *data, bool confirmed, BACNET_MESSAGE_PRIORITY priority)
{
    (void)data; (void)confirmed; (void)priority;
}
int npdu_encode_pdu(uint8_t *pdu, BACNET_ADDRESS *dest, BACNET_ADDRESS *src, const BACNET_NPDU_DATA *data)
{
    (void)pdu; (void)dest; (void)src; (void)data;
    return 2;
}
#ifndef COV_TEST_REAL_APDU_TSM
uint8_t Handler_Transmit_Buffer[MAX_PDU];
uint8_t tsm_next_free_invokeID(void) { return 7; }
#endif
int ccov_notify_encode_apdu(uint8_t *apdu, unsigned length, uint8_t id, const BACNET_COV_DATA *data)
{
    (void)apdu; (void)length; (void)id; sent_object = data->monitoredObjectIdentifier.instance;
    return 10;
}
int ucov_notify_encode_apdu(uint8_t *apdu, unsigned length, const BACNET_COV_DATA *data)
{
    return ccov_notify_encode_apdu(apdu, length, 0, data);
}
#ifndef COV_TEST_REAL_APDU_TSM
void tsm_set_confirmed_unsegmented_transaction(uint8_t id, const BACNET_ADDRESS *dest,
    const BACNET_NPDU_DATA *data, const uint8_t *pdu, uint16_t length)
{
    (void)id; (void)dest; (void)data; (void)pdu; (void)length;
}
#endif
int datalink_send_pdu(BACNET_ADDRESS *dest, BACNET_NPDU_DATA *data, uint8_t *pdu, unsigned length)
{
    (void)data; (void)pdu;
    sent_destination = *dest;
    sent++; sent_link = datalink_name();
    return (int)length;
}

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunused-parameter"
#define UNEXPECTED() do { unexpected_call = true; return 0; } while (0)
#ifndef COV_TEST_REAL_APDU_TSM
uint8_t tsm_transaction_idle_count(void) { UNEXPECTED(); }
bool tsm_transaction_available(void) { if (fsm_testing) return true; UNEXPECTED(); }
bool tsm_invoke_id_free(uint8_t id) { if (fsm_testing) return false; UNEXPECTED(); }
bool tsm_invoke_id_failed(uint8_t id) { if (fsm_testing) return failed_transaction; UNEXPECTED(); }
#endif
bool Device_COV(BACNET_OBJECT_TYPE type, uint32_t instance) { if (fsm_testing) return false; UNEXPECTED(); }
void Device_COV_Clear(BACNET_OBJECT_TYPE type, uint32_t instance) { if (!fsm_testing) unexpected_call = true; }
bool Device_Encode_Value_List(BACNET_OBJECT_TYPE type, uint32_t instance, BACNET_PROPERTY_VALUE *value) { if (fsm_testing) return true; UNEXPECTED(); }
void bacapp_property_value_list_init(BACNET_PROPERTY_VALUE *value, size_t count) { if (!fsm_testing) unexpected_call = true; }
int encode_opening_tag(uint8_t *apdu, uint8_t tag) { UNEXPECTED(); }
int encode_closing_tag(uint8_t *apdu, uint8_t tag) { UNEXPECTED(); }
int encode_application_unsigned(uint8_t *apdu, BACNET_UNSIGNED_INTEGER value) { UNEXPECTED(); }
int encode_context_unsigned(uint8_t *apdu, uint8_t tag, BACNET_UNSIGNED_INTEGER value) { UNEXPECTED(); }
int encode_context_object_id(uint8_t *apdu, uint8_t tag, BACNET_OBJECT_TYPE type, uint32_t instance) { UNEXPECTED(); }
int encode_context_boolean(uint8_t *apdu, uint8_t tag, bool value) { UNEXPECTED(); }
int encode_context_enumerated(uint8_t *apdu, uint8_t tag, uint32_t value) { UNEXPECTED(); }
int encode_application_octet_string(uint8_t *apdu, const BACNET_OCTET_STRING *value) { UNEXPECTED(); }
bool octetstring_init(BACNET_OCTET_STRING *value, const uint8_t *bytes, size_t length) { UNEXPECTED(); }
int encode_simple_ack(uint8_t *apdu, uint8_t id, uint8_t service) { UNEXPECTED(); }
BACNET_ABORT_REASON abort_convert_error_code(BACNET_ERROR_CODE error) { UNEXPECTED(); }
int abort_encode_apdu(uint8_t *apdu, uint8_t id, uint8_t reason, bool server) { UNEXPECTED(); }
BACNET_REJECT_REASON reject_convert_error_code(BACNET_ERROR_CODE error) { UNEXPECTED(); }
int reject_encode_apdu(uint8_t *apdu, uint8_t id, uint8_t reason) { UNEXPECTED(); }
int bacerror_encode_apdu(uint8_t *apdu, uint8_t id, BACNET_CONFIRMED_SERVICE service,
    BACNET_ERROR_CLASS cls, BACNET_ERROR_CODE error)
{
    if (property_testing) {
        property_error_class = cls;
        property_error_code = error;
        return 3;
    }
    UNEXPECTED();
}
int cov_subscribe_decode_service_request(const uint8_t *apdu, unsigned length,
    BACNET_SUBSCRIBE_COV_DATA *data) { UNEXPECTED(); }
int cov_subscribe_property_decode_service_request(const uint8_t *apdu, unsigned length,
    BACNET_SUBSCRIBE_COV_DATA *data)
{
    if (property_testing) {
        data->monitoredObjectIdentifier.type = OBJECT_ANALOG_INPUT;
        data->monitoredObjectIdentifier.instance = 1;
        data->monitoredProperty.property_identifier = PROP_PRESENT_VALUE;
        data->monitoredProperty.property_array_index = BACNET_ARRAY_ALL;
        data->covIncrementPresent = true;
        return 1;
    }
    UNEXPECTED();
}
#pragma clang diagnostic pop

__declspec(dllexport) int test_unexpected_calls(void) { return unexpected_call ? 1 : 0; }

static void reset_test(void)
{
    stored_length = 0;
    commits = 0;
    storage_error = 0;
    log_errors = 0;
    established_info = 0;
    queued_debug = 0;
    subscription_debug = 0;
    subscription_warnings = 0;
    device_instance = 55534;
    current_link = "bip";
    sent = 0;
    removed_object = false;
    fsm_testing = false;
    property_testing = false;
    failed_transaction = false;
    unexpected_call = false;
    handler_cov_init();
}

__declspec(dllexport) int test_confirmed_retry_and_reject(void)
{
    reset_test();
    current_link = "mstp";
    CHECK(subscribe(1, 120, false));
    BACNET_COV_SUBSCRIPTION *sub = &COV_Subscriptions[0];
    BACNET_ADDRESS recipient = COV_Addresses[sub->dest_index].dest;
    BACNET_ADDRESS other = recipient;
    other.mac[0]++;
    sub->flag.send_requested = false;
    sub->invokeID = 7;
    handler_cov_notification_failed(&other, 7);
    CHECK(sub->invokeID == 7 && !sub->flag.send_requested);
    current_link = "bip";
    handler_cov_notification_failed(&recipient, 7);
    CHECK(sub->invokeID == 7 && !sub->flag.send_requested);
    current_link = "mstp";
    handler_cov_notification_failed(&recipient, 7);
    CHECK(sub->invokeID == 0 && sub->flag.send_requested && sub->retry_seconds == 30);
    fsm_testing = true;
    do {} while (!handler_cov_fsm());
    CHECK(sent == 0);
    handler_cov_timer_seconds(29);
    do {} while (!handler_cov_fsm());
    CHECK(sent == 0);
    handler_cov_timer_seconds(1);
    do {} while (!handler_cov_fsm());
    CHECK(sent == 1 && sub->invokeID == 7 && !sub->flag.send_requested);
    failed_transaction = true;
    do {} while (!handler_cov_fsm());
    CHECK(sent == 1 && sub->invokeID == 0 && sub->flag.send_requested &&
        sub->retry_seconds == 30);
    CHECK(subscribe(1, 0, true));
    handler_cov_timer_seconds(30);
    failed_transaction = false;
    do {} while (!handler_cov_fsm());
    CHECK(sent == 1);
    return 0;
}

__declspec(dllexport) int test_property_increment_rejected(void)
{
    reset_test();
    property_testing = true;
    uint8_t request = 1;
    BACNET_ADDRESS src = {0};
    BACNET_CONFIRMED_SERVICE_DATA service = {0};
    handler_cov_subscribe_property(&request, 1, &src, &service);
    CHECK(property_error_class == ERROR_CLASS_SERVICES);
    CHECK(property_error_code == ERROR_CODE_OPTIONAL_FUNCTIONALITY_NOT_SUPPORTED);
    CHECK(!COV_Subscriptions[0].flag.valid && sent == 1);
    return 0;
}

__declspec(dllexport) int test_unavailable_link_persistence(void)
{
    reset_test();
    current_link = "bip";
    CHECK(subscribe(1, 120, false));
    current_link = "mstp";
    CHECK(subscribe(2, 0, false));
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(false, true));
    CHECK(COV_Deferred_Count == 1 && COV_Subscriptions[0].flag.valid);
    CHECK(subscribe(3, 0, false));
    handler_cov_timer_seconds(60);
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(COV_Subscriptions[0].flag.valid && COV_Subscriptions[1].flag.valid &&
        COV_Subscriptions[2].flag.valid);
    CHECK(COV_Subscriptions[2].monitoredObjectIdentifier.instance == 1 &&
        COV_Subscriptions[2].lifetime == 60);
    return 0;
}

static bool subscribe_address(unsigned object, uint32_t lifetime, bool cancel, uint8_t peer)
{
    BACNET_ADDRESS src = {0};
    src.mac_len = strcmp(current_link, "mstp") == 0 ? 1 : 6;
    src.mac[0] = peer;
    if (src.mac_len == 6) {
        src.mac[4] = 0xba;
        src.mac[5] = 0xc0;
        src.len = 6;
        memcpy(src.adr, src.mac, 6);
    }
    BACNET_SUBSCRIBE_COV_DATA data = {0};
    data.monitoredObjectIdentifier.type = OBJECT_ANALOG_INPUT;
    data.monitoredObjectIdentifier.instance = object;
    data.subscriberProcessIdentifier = 16;
    data.issueConfirmedNotifications = true;
    data.lifetime = lifetime;
    data.cancellationRequest = cancel;
    BACNET_ERROR_CLASS cls;
    BACNET_ERROR_CODE code;
    return cov_list_subscribe(&src, &data, &cls, &code);
}

static bool subscribe(unsigned object, uint32_t lifetime, bool cancel)
{
    return subscribe_address(object, lifetime, cancel, 9);
}

__declspec(dllexport) int test_subscription_logging(void)
{
    reset_test();
    CHECK(subscribe(1, 120, false));
    CHECK(established_info == 1);
    CHECK(subscribe(1, 240, false));
    CHECK(established_info == 1);
    CHECK(subscribe_address(1, 120, false, 10));
    CHECK(established_info == 2);
    current_link = "mstp";
    CHECK(subscribe(1, 120, false));
    CHECK(established_info == 3);
    CHECK(subscribe(1, 0, true));
    CHECK(established_info == 3);
    CHECK(subscribe(1, 120, false));
    CHECK(established_info == 4);
    BACNET_PROPERTY_VALUE value = {0};
    CHECK(cov_send_request(&COV_Subscriptions[0], &value));
    CHECK(queued_debug == 1);
    BACNET_SUBSCRIBE_COV_DATA data = {0};
    cov_log_subscription_result(&data, false, 1);
    cov_log_subscription_result(&data, true, 1);
    cov_log_subscription_result(&data, false, 0);
    CHECK(subscription_debug == 1 && subscription_warnings == 2);
    return 0;
}

__declspec(dllexport) int test_restart_and_transport(void)
{
    reset_test();
    current_link = "mstp";
    CHECK(subscribe(1, 7200, false));
    current_link = "bip";
    CHECK(subscribe(1, 0, false));
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(COV_Subscriptions[0].flag.valid && COV_Subscriptions[1].flag.valid);
    CHECK(COV_Subscriptions[0].lifetime == 7200 && COV_Subscriptions[1].lifetime == 0);
    CHECK(COV_Subscriptions[0].flag.send_requested && COV_Subscriptions[0].invokeID == 0);
    CHECK(COV_Addresses[COV_Subscriptions[0].dest_index].dest.net == 0);
    CHECK(COV_Addresses[COV_Subscriptions[0].dest_index].dest.mac[0] == 9);
    CHECK(COV_Subscriptions[0].subscriberProcessIdentifier == 16);
    BACNET_PROPERTY_VALUE value = {0};
    CHECK(cov_send_request(&COV_Subscriptions[0], &value));
    CHECK(sent == 1 && strcmp(sent_link, "mstp") == 0 && sent_object == 1);
    CHECK(strcmp(current_link, "bip") == 0);
    CHECK(cov_send_request(&COV_Subscriptions[1], &value));
    CHECK(sent == 2 && strcmp(sent_link, "bip") == 0);
    current_link = "mstp";
    CHECK(subscribe(1, 0, true));
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(COV_Subscriptions[0].flag.valid && !COV_Subscriptions[1].flag.valid);
    CHECK(strcmp(COV_Addresses[COV_Subscriptions[0].dest_index].datalink, "bip") == 0);
    return 0;
}

__declspec(dllexport) int test_distinct_ip_and_legacy_restore(void)
{
    reset_test();
    current_link = "mstp";
    CHECK(subscribe_address(1, 120, false, 34));
    current_link = "bip";
    CHECK(subscribe_address(1, 120, false, 10));
    CHECK(subscribe_address(1, 120, false, 11));
    CHECK(COV_Subscriptions[1].dest_index != COV_Subscriptions[2].dest_index);
    BACNET_PROPERTY_VALUE value = {0};
    CHECK(cov_send_request(&COV_Subscriptions[1], &value));
    CHECK(sent_destination.mac[0] == 10);
    CHECK(cov_send_request(&COV_Subscriptions[2], &value));
    CHECK(sent_destination.mac[0] == 11);

    cov_persist_blob_t blob;
    memcpy(&blob, stored, stored_length);
    blob.records[1].destination.mac_len = 0;
    memset(blob.records[1].destination.mac, 0, MAX_MAC_LEN);
    memcpy(stored, &blob, stored_length);
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(COV_Subscriptions[0].flag.valid && COV_Subscriptions[1].flag.valid &&
        COV_Subscriptions[2].flag.valid);
    CHECK(cov_send_request(&COV_Subscriptions[1], &value));
    CHECK(sent_destination.mac_len == 6 && sent_destination.mac[0] == 10);
    CHECK(cov_send_request(&COV_Subscriptions[2], &value));
    CHECK(sent_destination.mac[0] == 11);
    CHECK(subscribe_address(1, 0, true, 10));
    CHECK(!COV_Subscriptions[1].flag.valid && COV_Subscriptions[2].flag.valid);
    return 0;
}

__declspec(dllexport) int test_checkpoint_renew_cancel_expire(void)
{
    reset_test();
    current_link = "mstp";
    CHECK(subscribe(2, 7200, false));
    CHECK(commits == 1);
    for (unsigned i = 0; i < 59; i++) handler_cov_timer_seconds(1);
    CHECK(commits == 1);
    handler_cov_timer_seconds(1);
    CHECK(commits == 2);
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(COV_Subscriptions[0].lifetime == 7140);
    CHECK(subscribe(2, 120, false));
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(COV_Subscriptions[0].lifetime == 120);
    CHECK(subscribe(2, 0, true));
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(!COV_Subscriptions[0].flag.valid);
    CHECK(subscribe(2, 1, false));
    handler_cov_timer_seconds(1);
    CHECK(!stored_length);
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(!COV_Subscriptions[0].flag.valid);
    CHECK(subscribe(2, 0, false));
    unsigned before = commits;
    handler_cov_timer_seconds(UINT32_MAX);
    CHECK(commits == before && COV_Subscriptions[0].flag.valid);
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(COV_Subscriptions[0].flag.valid && COV_Subscriptions[0].lifetime == 0);
    return 0;
}

__declspec(dllexport) int test_invalid_data_and_disabled_links(void)
{
    reset_test();
    current_link = "mstp";
    CHECK(subscribe(1, 7200, false));
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, false));
    CHECK(!COV_Subscriptions[0].flag.valid);
    removed_object = true;
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(!COV_Subscriptions[0].flag.valid);
    removed_object = false;
    device_instance++;
    CHECK(!handler_cov_restore_subscriptions(true, true));
    CHECK(!COV_Subscriptions[0].flag.valid);
    device_instance--;
    stored_length--;
    CHECK(!handler_cov_restore_subscriptions(true, true));
    stored_length++;
    cov_persist_blob_t corrupt;
    memcpy(&corrupt, stored, stored_length);
    corrupt.records[0].destination.mac_len = MAX_MAC_LEN + 1;
    memcpy(stored, &corrupt, stored_length);
    CHECK(!handler_cov_restore_subscriptions(true, true));
    CHECK(!COV_Subscriptions[0].flag.valid);
    return 0;
}

__declspec(dllexport) int test_storage_failure_retry(void)
{
    reset_test();
    current_link = "mstp";
    storage_error = -1;
    CHECK(subscribe(1, 0, false));
    CHECK(log_errors && COV_Persist_Dirty && !stored_length);
    storage_error = 0;
    handler_cov_timer_seconds(60);
    CHECK(stored_length && !COV_Persist_Dirty);
    handler_cov_init();
    CHECK(handler_cov_restore_subscriptions(true, true));
    CHECK(COV_Subscriptions[0].flag.valid);
    return 0;
}
