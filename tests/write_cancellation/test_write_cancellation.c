#include "../../main/app/modbus_service.c"

#define CHECK(condition) do { if (!(condition)) return __LINE__; } while (0)

const gateway_point_mapping_t USER_POINT_MAPPINGS[2] = {0};
const size_t USER_POINT_MAPPING_COUNT = 2;
static modbus_write_command_t queued;
static bool queue_full;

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

void test_log(const char *tag, const char *format, ...)
{
    (void)tag;
    (void)format;
}

bool gateway_mapping_validate(const gateway_point_mapping_t *points, size_t count,
    gateway_mapping_error_t *error)
{
    (void)points; (void)count; (void)error;
    return true;
}

int64_t esp_timer_get_time(void) { return 0; }

void modbus_point_check_stale(modbus_point_state_t *state,
    const gateway_point_mapping_t *point, uint64_t now_ms)
{
    (void)state; (void)point; (void)now_ms;
}

bool modbus_build_write(const gateway_point_mapping_t *points, size_t count,
    const modbus_write_command_t *command, modbus_request_t *request)
{
    (void)points;
    (void)request;
    return command->count && command->first_point < count &&
        command->count <= count - command->first_point;
}

BaseType_t xQueueSend(QueueHandle_t queue, const void *item, TickType_t timeout)
{
    (void)queue;
    (void)timeout;
    if (queue_full) return 0;
    queued = *(const modbus_write_command_t *)item;
    return pdTRUE;
}

__declspec(dllexport) int test_cancel_and_claim(void)
{
    service_mode = MODBUS_SERVICE_RUNNING;
    write_queue = (QueueHandle_t)1;
    modbus_write_command_t command = {.id = 1, .first_point = 0, .count = 2};
    CHECK(modbus_service_queue_write(&command) == ESP_OK);
    CHECK(pending[0] && pending[1]);
    modbus_service_cancel_pending_write(1);
    CHECK(!begin_queued_write(&queued));
    CHECK(!pending[0] && !pending[1] && !cancel_pending[1]);

    command.id = 2;
    command.count = 1;
    CHECK(modbus_service_queue_write(&command) == ESP_OK);
    CHECK(begin_queued_write(&queued));
    modbus_service_cancel_pending_write(0);
    CHECK(pending[0] && cancel_pending[0]);
    /* A claimed command continues; the worker clears both flags on completion. */
    pending[0] = false;
    cancel_pending[0] = false;
    command.id = 3;
    CHECK(modbus_service_queue_write(&command) == ESP_OK);
    CHECK(begin_queued_write(&queued));
    CHECK(queued.id == 3);
    return 0;
}

__declspec(dllexport) int test_queue_failure_clears_cancellation(void)
{
    pending[0] = false;
    cancel_pending[0] = false;
    queue_full = true;
    modbus_write_command_t command = {.id = 4, .first_point = 0, .count = 1};
    CHECK(modbus_service_queue_write(&command) == ESP_ERR_NO_MEM);
    CHECK(!pending[0] && !cancel_pending[0]);
    queue_full = false;
    return 0;
}
