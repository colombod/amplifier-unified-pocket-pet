/* Re-enter the scheduler at each ownership boundary. No radio or NVS. */
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef uint32_t TickType_t;
typedef int esp_err_t;
typedef int ml_coord_cmd_t;
typedef struct {
    unsigned started_workers;
    uint32_t released[4];
    unsigned char bootstrap_key[8];
    void *events, *coord_cmd_queue, *config_httpd;
    void *net_io_task, *derp_tx_task, *coord_task, *wg_mgr_task;
    int disco_sock4, stun_sock, stun_sock6, state;
} tailtiny_t;

enum { ESP_OK, ESP_ERR_INVALID_ARG, ESP_ERR_TIMEOUT, ML_STATE_IDLE, ML_CMD_DISCONNECT,
       ML_EVT_SHUTDOWN_REQUEST };
#define portMAX_DELAY UINT32_MAX
#define pdMS_TO_TICKS(ms) (ms)
#define ESP_LOGI(...) ((void)0)
#define xEventGroupSetBits(group, bits) ((void)(group), (void)(bits))
#define ml_derp_wake(ml) ((void)(ml))
#define ml_wg_notify(ml) ((void)(ml))
#define xQueueSend(queue,cmd,delay) ((void)(queue), (void)(cmd), (void)(delay))
#define ml_config_httpd_stop(httpd) ((void)(httpd))
#define ml_secure_zero(bytes,n) memset(bytes,0,n)
static unsigned closes;
static void ml_close_sock(int fd) { assert(fd >= 0); ++closes; }
static TickType_t ticks;
static TickType_t xTaskGetTickCount(void) { return ticks; }
static void vTaskDelay(TickType_t delay);
static void ml_stack_sample(tailtiny_t *ml, unsigned slot);
static void vTaskDelete(void *self);

#include "production.inc"

static tailtiny_t runtime;
static int active_slot, resume_slot;

static void ml_stack_sample(tailtiny_t *ml, unsigned slot) {
    active_slot = (int)slot;
    /* A worker still accessing the runtime must hold up teardown. */
    assert(!ml_wait_workers(ml, slot + 1, 0));
}

static void vTaskDelete(void *self) {
    assert(!self);
    /* Kernel cleanup may still be pending on the other core. */
    assert(runtime.released[active_slot]);
}

static void vTaskDelay(TickType_t delay) {
    ticks += delay;
    if (resume_slot >= 0) {
        unsigned slot = (unsigned)resume_slot;
        resume_slot = -1;
        ml_task_finished(&runtime, slot);
    }
}

/* Replay fixed snapshots through the production stop path. A missing
 * release stays missing until its real timeout. No expected values here. */
static void emit_stop_table(void) {
    resume_slot = -1;
    for (unsigned started = 0; started <= 4; ++started) {
        for (unsigned mask = 0; mask < 16; ++mask) {
            runtime = (tailtiny_t){.events=&runtime, .started_workers=started,
                                   .disco_sock4=5, .stun_sock=-1, .stun_sock6=-1};
            for (unsigned slot = 0; slot < 4; ++slot)
                runtime.released[slot] = (mask >> slot) & 1u;
            ticks = UINT32_MAX - 10;
            int result = tailtiny_stop(&runtime);
            assert(result == ESP_OK || result == ESP_ERR_TIMEOUT);
            printf("%u %u %d\n", started, mask, result == ESP_OK);
        }
    }
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--table")) {
        emit_stop_table();
        return 0;
    }
    assert(argc == 1);
    for (unsigned started = 0; started <= 4; ++started) {
        runtime = (tailtiny_t){.events=&runtime, .started_workers=started,
                               .disco_sock4=5, .stun_sock=-1, .stun_sock6=-1};
        runtime.bootstrap_key[0] = 91;
        closes = 0;
        ticks = UINT32_MAX - 10;
        resume_slot = -1;
        if (started) {
            /* Release the other workers out of order and hold the first. */
            for (unsigned slot=started-1; slot>0; --slot)
                ml_task_finished(&runtime, slot);
            assert(tailtiny_stop(&runtime) == ESP_ERR_TIMEOUT);
            assert(ticks == (TickType_t)(UINT32_MAX - 10 + (TickType_t)9000));
            assert(runtime.started_workers == started && runtime.bootstrap_key[0] == 91);
            assert(runtime.disco_sock4 == 5 && closes == 0);
            resume_slot = 0;
        }
        assert(tailtiny_stop(&runtime) == ESP_OK);
        assert(runtime.started_workers == 0 && runtime.bootstrap_key[0] == 0);
        assert(runtime.disco_sock4 == -1 && closes == 1);
        assert(tailtiny_stop(&runtime) == ESP_OK && closes == 1);
        for (unsigned slot=0; slot<started; ++slot) assert(!runtime.released[slot]);
    }
    /* The netif may be removed once its three producers release the runtime.
     * The owning context still belongs to WG until WG's own release. */
    runtime = (tailtiny_t){.started_workers=4};
    ml_task_finished(&runtime, 2);
    ml_task_finished(&runtime, 0);
    assert(!ml_wait_workers(&runtime, 3, 0));
    resume_slot = 1;
    assert(ml_wait_workers(&runtime, 3, portMAX_DELAY));
    assert(!ml_wait_workers(&runtime, 4, 0));
    ml_task_finished(&runtime, 3);
    assert(ml_wait_workers(&runtime, 4, 0));
    puts("PASS worker ownership: partial start, delayed release, timeout, wrap and repeated stop");
}
