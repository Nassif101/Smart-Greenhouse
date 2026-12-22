/*
 * main.c - Starts the greenhouse controller and its three tasks.
 *
 *                 readings                    report
 *   sensors_task ---------->  control_task  ---------->  link_task ----> ESP32
 *   every 1 s                 every 20 ms   ---------->  every 20 ms
 *                                            answers
 *                                           <----------
 *                                            commands
 *
 * Every arrow is a FreeRTOS queue. The only variables that tasks share are the two
 * "alive" times below. The queues "readings" and "report" have one place: a new value
 * replaces the old one, and the reader looks at it without taking it out.
 *
 * Only control_task switches the outputs.
 */
#include <stdio.h>
#include <string.h>

#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"

#include "analog.h"
#include "board_clock.h"
#include "board_pins.h"
#include "board_uart.h"
#include "control.h"
#include "i2c_sensors.h"
#include "messages.h"
#include "outputs.h"
#include "serial.h"
#include "settings.h"
#include "storage.h"
#include "stm32h7xx.h"
#include "watchdog.h"

#define CONTROL_PERIOD_MS   20U
#define LINK_PERIOD_MS      20U
#define SENSORS_PERIOD_MS   1000U
#define SOIL_PERIOD_MS      1000U
#define SEND_SENSORS_MS     5000U
#define SEND_HEARTBEAT_MS   2000U
#define SAVE_AFTER_MS       3000U
#define TASK_SILENT_MS      5000U       /* then the watchdog may restart the STM32 */
#define NO_READING_MS       10000U      /* age that counts as a sensor fault */

typedef struct {
    float air_c, humidity_pct, lux;
    uint32_t air_age_ms, lux_age_ms;
} readings_t;

typedef struct {
    bool has_id;
    uint32_t id;
    const char *reason;                 /* NULL = accepted */
} answer_t;

static QueueHandle_t readings_queue, report_queue, commands_queue, answers_queue;

/* When the two other tasks last completed a round. */
static volatile TickType_t sensors_alive, link_alive;

static control_t control;               /* only for control_task, once it runs */
static settings_t stored;               /* what flash contains; only for link_task */

/* ---- When something is badly wrong ---- */

/* Everything off. Then nobody feeds the watchdog, and it restarts the STM32. */
static void give_up(void)
{
    __disable_irq();
    outputs_all_off();
    for (;;) {
    }
}

void HardFault_Handler(void)
{
    give_up();
}

void vApplicationAssertHook(void)
{
    give_up();
}

void vApplicationMallocFailedHook(void)
{
    give_up();
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    give_up();
}

/* ---- Sensors task ---- */

static uint32_t next_age(bool ok, uint32_t age_ms)
{
    return ok ? 0U : (age_ms < NO_READING_MS) ? age_ms + SENSORS_PERIOD_MS : NO_READING_MS;
}

static void sensors_task(void *arg)
{
    (void)arg;
    readings_t r = {.air_age_ms = NO_READING_MS, .lux_age_ms = NO_READING_MS};
    TickType_t wake = xTaskGetTickCount();

    i2c_sensors_init();
    for (;;) {
        r.air_age_ms = next_age(sht41_read(&r.air_c, &r.humidity_pct), r.air_age_ms);
        r.lux_age_ms = next_age(veml7700_read(&r.lux), r.lux_age_ms);
        (void)xQueueOverwrite(readings_queue, &r);

        sensors_alive = xTaskGetTickCount();
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(SENSORS_PERIOD_MS));
    }
}

/* ---- Control task ---- */

static void send_answer(const command_t *cmd, const char *reason)
{
    answer_t answer = {.has_id = cmd->has_id, .id = cmd->id, .reason = reason};
    (void)xQueueSend(answers_queue, &answer, 0U);
}

static void read_inputs(inputs_t *in, uint32_t dt_ms)
{
    static uint32_t soil_wait_ms = 0U;
    readings_t r = {.air_age_ms = NO_READING_MS, .lux_age_ms = NO_READING_MS};

    (void)xQueuePeek(readings_queue, &r, 0U);   /* still empty: r stays "no reading" */
    in->air_c = r.air_c;
    in->humidity_pct = r.humidity_pct;
    in->lux = r.lux;
    in->air_age_ms = r.air_age_ms;
    in->lux_age_ms = r.lux_age_ms;

    in->water_present = analog_water_present();
    in->pump_amps = analog_pump_amps();

    if (soil_wait_ms > dt_ms) {
        soil_wait_ms -= dt_ms;
    } else {
        soil_wait_ms = SOIL_PERIOD_MS;
        in->soil_raw = analog_soil_raw();
        in->soil_ok = analog_soil_percent(in->soil_raw, control.settings.soil_raw_dry,
                                          control.settings.soil_raw_wet, &in->soil_pct);
    }
}

static void save_backup(void)
{
    control_backup_t backup;
    control_get_backup(&control, &backup);
    storage_backup_save(&backup, sizeof backup);
}

static void control_task(void *arg)
{
    (void)arg;
    inputs_t in = {0};
    outputs_t out;
    TickType_t wake = xTaskGetTickCount();
    TickType_t last = wake;

    for (;;) {
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(CONTROL_PERIOD_MS));
        TickType_t now = xTaskGetTickCount();
        uint32_t dt_ms = now - last;            /* one tick is 1 ms */
        last = now;

        command_t cmd;
        while (xQueueReceive(commands_queue, &cmd, 0U) == pdTRUE) {
            const char *reason = control_command(&control, &cmd);
            if (cmd.kind != CMD_NETWORK) {
                send_answer(&cmd, reason);
            }
        }

        read_inputs(&in, dt_ms);
        control_step(&control, &in, dt_ms, &out);

        /* First remember that the pump runs, then switch it on: if that pulls the
         * supply down, the program knows about it after the restart. */
        save_backup();
        outputs_pump(out.pump);
        outputs_led(0, out.led_pct[0]);
        outputs_led(1, out.led_pct[1]);
        outputs_fan(out.fan_pct);

        report_t report;
        control_get_report(&control, &report);
        (void)xQueueOverwrite(report_queue, &report);

        if (now - sensors_alive < TASK_SILENT_MS && now - link_alive < TASK_SILENT_MS) {
            watchdog_feed();
        }
    }
}

/* ---- Link task ---- */

static void receive_commands(void)
{
    static line_reader_t reader;
    char ch;

    while (serial_read(&ch)) {
        line_result_t result = line_feed(&reader, ch);
        if (result == LINE_NONE) {
            continue;
        }
        command_t cmd = {0};
        const char *reason = "invalid_json";
        if (result == LINE_READY) {
            reason = messages_parse(reader.text, &cmd);
        }
        if (reason == NULL && xQueueSend(commands_queue, &cmd, 0U) != pdTRUE) {
            reason = "controller_busy";
        }
        if (reason != NULL) {
            send_answer(&cmd, reason);          /* otherwise control_task answers */
        }
    }
}

/* Saves the settings once they have stayed the same for 3 s. Changing several of them
 * then takes only one save. */
static void save_settings(const report_t *now)
{
    static settings_t last;
    static uint32_t same_ms;

    same_ms = (memcmp(&last, &now->settings, sizeof last) == 0) ? same_ms + LINK_PERIOD_MS : 0U;
    last = now->settings;

    /* With settings_invalid, these are only the defaults. */
    bool invalid = (now->faults & (1U << FAULT_SETTINGS_INVALID)) != 0U;
    if (invalid || same_ms < SAVE_AFTER_MS || memcmp(&last, &stored, sizeof last) == 0) {
        return;
    }
    if (!storage_save(&last, sizeof last)) {
        printf("The settings could not be saved.\n");
    }
    stored = last;      /* even after a failure: trying again and again wears out the flash */
}

static void link_task(void *arg)
{
    (void)arg;
    static report_t now, sent;          /* sent = what the other side knows */

    for (uint32_t round = 0U;; round++) {
        receive_commands();

        answer_t answer;
        while (xQueueReceive(answers_queue, &answer, 0U) == pdTRUE) {
            char line[LINE_MAX_LEN + 1];
            messages_ack(line, sizeof line, answer.has_id, answer.id, answer.reason);
            (void)serial_write_line(line);
        }

        (void)xQueuePeek(report_queue, &now, portMAX_DELAY);
        bool all = sent.state == NULL || sent.resend != now.resend;
        if (serial_idle() && messages_changes(&now, &sent, all, serial_write_line)) {
            sent = now;
        }
        if (round % (SEND_SENSORS_MS / LINK_PERIOD_MS) == 0U) {
            (void)messages_sensors(&now, serial_write_line);
        }
        if (round % (SEND_HEARTBEAT_MS / LINK_PERIOD_MS) == 0U) {
            (void)messages_heartbeat(&now, serial_write_line);
        }
        save_settings(&now);

        link_alive = xTaskGetTickCount();
        vTaskDelay(pdMS_TO_TICKS(LINK_PERIOD_MS));
    }
}

/* ---- Start ---- */

static void start_control(void)
{
    _Static_assert(sizeof(settings_t) <= STORAGE_MAX_SIZE, "settings do not fit in a slot");
    _Static_assert(sizeof(control_backup_t) <= STORAGE_MAX_SIZE, "backup does not fit");

    control_backup_t backup;
    bool backup_ok = storage_backup_load(&backup, sizeof backup);
    bool unexpected = watchdog_unexpected_reset(backup_ok);

    settings_t settings;
    storage_result_t result = storage_load(&settings, sizeof settings);
    if (result == STORAGE_OK && !settings_valid(&settings)) {
        result = STORAGE_BAD;
    }
    if (result != STORAGE_OK) {
        settings_defaults(&settings);
    }
    if (result != STORAGE_BAD) {
        stored = settings;      /* if bad, it stays 0, and the next change is saved */
    }

    control_init(&control, &settings, result == STORAGE_BAD, backup_ok ? &backup : NULL, unexpected);
    save_backup();

    printf("\n=== Smart greenhouse ===\n");
    printf("last reset: %s\n", unexpected ? "UNEXPECTED (watchdog or supply dip)" : "normal");
    printf("settings: %s\n", result == STORAGE_OK ? "loaded" :
                             result == STORAGE_EMPTY ? "defaults, none stored yet" :
                                                       "DEFAULTS, the stored ones are damaged");
    printf("pump current check: %s\n", PUMP_CURRENT_FITTED ? "on" : "off");
}

int main(void)
{
    outputs_init();                     /* before anything else: everything off */
    board_clock_init_400mhz();
    board_uart_init(115200U);
    serial_init();
    analog_init();
    start_control();
    watchdog_start();

    readings_queue = xQueueCreate(1U, sizeof(readings_t));
    report_queue = xQueueCreate(1U, sizeof(report_t));
    commands_queue = xQueueCreate(16U, sizeof(command_t));
    answers_queue = xQueueCreate(16U, sizeof(answer_t));

    /* Stack sizes are in words of 4 bytes. */
    (void)xTaskCreate(control_task, "control", 512U, NULL, 3U, NULL);
    (void)xTaskCreate(sensors_task, "sensors", 512U, NULL, 2U, NULL);
    (void)xTaskCreate(link_task, "link", 1024U, NULL, 2U, NULL);
    vTaskStartScheduler();              /* does not return */
    give_up();
}
