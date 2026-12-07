/*
 * iv_monitor.c
 * STM32 application layer for the IV Line Monitoring prototype.
 *
 * Target: STM32F103-class MCU using STM32CubeIDE and HAL.
 * This is the application layer from the project report; it expects
 * CubeMX-generated peripheral handles and pin definitions in main.h.
 */

#include "main.h"
#include <stdio.h>
#include <string.h>

#define DEBOUNCE_MS       50u
#define NODROP_MS      10000u
#define RESUME_OK_MS    3000u
#define SERVO_OPEN_US   1000u
#define SERVO_CLOSE_US  2000u

typedef enum {
    ST_INIT,
    ST_MONITOR,
    ST_ALERT,
    ST_CLAMPED
} State_t;

static volatile uint32_t last_drop_ms;
static volatile uint32_t drop_interval_ms;
static volatile uint8_t new_drop;

static State_t state = ST_INIT;
static uint32_t ok_since_ms;
static uint32_t alert_since_ms;
static uint32_t rate_dpm;
static uint8_t saw_empty;

extern TIM_HandleTypeDef htim3;       /* TIM3_CH1: 50 Hz servo PWM */
extern UART_HandleTypeDef huart1;     /* USART1: STM32-to-ESP8266 */

static uint32_t last_tx_ms;

static void servo_set_us(uint16_t pulse_us)
{
    __HAL_TIM_SET_COMPARE(&htim3, TIM_CHANNEL_1, pulse_us);
}

/* Adjust the active logic level to match the level-sensor module. */
static uint8_t fluid_present(void)
{
    return (HAL_GPIO_ReadPin(LEVEL_GPIO_Port, LEVEL_Pin) == GPIO_PIN_SET);
}

/* One falling edge from the drip sensor represents one detected drop. */
void HAL_GPIO_EXTI_Callback(uint16_t pin)
{
    if (pin != DROP_Pin) {
        return;
    }

    uint32_t now = HAL_GetTick();

    if ((now - last_drop_ms) < DEBOUNCE_MS) {
        return;
    }

    drop_interval_ms = now - last_drop_ms;
    last_drop_ms = now;
    new_drop = 1;
}

void app_init(void)
{
    HAL_TIM_PWM_Start(&htim3, TIM_CHANNEL_1);

    servo_set_us(SERVO_OPEN_US);
    last_drop_ms = HAL_GetTick();
    state = ST_MONITOR;
}

/* Send one status line per second to the ESP8266. */
static void telemetry_send(uint32_t now)
{
    char buffer[40];

    if ((now - last_tx_ms) < 1000u) {
        return;
    }

    last_tx_ms = now;

    int length = snprintf(
        buffer,
        sizeof(buffer),
        "$IV,%lu,%u,%d\n",
        (unsigned long)rate_dpm,
        fluid_present(),
        (int)state
    );

    if (length > 0 && length < (int)sizeof(buffer)) {
        HAL_UART_Transmit(
            &huart1,
            (uint8_t *)buffer,
            (uint16_t)length,
            20
        );
    }
}

/*
 * Call app_step() repeatedly from the main while(1) loop.
 * State values sent over UART:
 * 0 = INIT, 1 = MONITOR, 2 = ALERT, 3 = CLAMPED.
 */
void app_step(void)
{
    uint32_t now = HAL_GetTick();

    if (new_drop) {
        new_drop = 0;

        if (drop_interval_ms != 0u) {
            rate_dpm = 60000u / drop_interval_ms;
        }
    }

    switch (state) {
        case ST_MONITOR:
            if (((now - last_drop_ms) > NODROP_MS) || !fluid_present()) {
                alert_since_ms = now;
                state = ST_ALERT;
            }
            break;

        case ST_ALERT:
            if (((now - last_drop_ms) <= NODROP_MS) && fluid_present()) {
                state = ST_MONITOR;
            }
            else if ((now - alert_since_ms) > 2000u) {
                servo_set_us(SERVO_CLOSE_US);
                rate_dpm = 0;

                ok_since_ms = now;
                saw_empty = !fluid_present();
                state = ST_CLAMPED;
            }
            break;

        case ST_CLAMPED:
            /*
             * Since the clamp stops drops, release is based on the level
             * sensor: the bottle must first be seen empty, then fluid must
             * be present continuously for the resume interval.
             */
            if (!fluid_present()) {
                saw_empty = 1;
                ok_since_ms = now;
            }

            if (saw_empty && ((now - ok_since_ms) > RESUME_OK_MS)) {
                servo_set_us(SERVO_OPEN_US);
                last_drop_ms = now;
                state = ST_MONITOR;
            }
            break;

        case ST_INIT:
        default:
            break;
    }

    telemetry_send(now);
}
