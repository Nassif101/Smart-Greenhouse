/*
 * board_pins.h - Every pin, frequency and electrical fact about the board.
 *
 * Start here when moving to another PCB. A pin on another port or timer also
 * needs its clock and AF number changed in the driver that uses it.
 * This file includes nothing, so the Mac tests can read it too.
 */
#ifndef BOARD_PINS_H
#define BOARD_PINS_H

/* ---- Outputs ---------------------------------------------------------- */
#define LED1_PORT             GPIOC
#define LED1_PIN              6U    /* AF2 = TIM3 channel 1 */
#define LED2_PORT             GPIOC
#define LED2_PIN              7U    /* AF2 = TIM3 channel 2 */
#define FAN_PORT              GPIOD
#define FAN_PIN               12U   /* AF2 = TIM4 channel 1 */
#define PUMP_PORT             GPIOD
#define PUMP_PIN              13U   /* plain on/off output */

/* 16 Hz or more, because the timers count to 65536 at most. */
#define LED_PWM_HZ            1000U
#define FAN_PWM_HZ            100U  /* choose on the bench */

/* 1: a high signal turns the load on. 0: a low signal does. */
#define LED_ACTIVE_HIGH       1
#define FAN_ACTIVE_HIGH       1
#define PUMP_ACTIVE_HIGH      1

/* ---- Analog inputs ---------------------------------------------------- */
#define SOIL_PORT             GPIOA
#define SOIL_PIN              3U    /* ADC1 input 15 */
#define SOIL_ADC_INPUT        15U
#define PUMP_CURRENT_PORT     GPIOC
#define PUMP_CURRENT_PIN      0U    /* ADC1 input 10 */
#define PUMP_CURRENT_ADC_INPUT 10U
/* Depends on the sense resistor and amplifier. 3.3 V must mean clearly more than the
 * 3 A limit in control.c. Otherwise too much current is never noticed. */
#define PUMP_AMPS_PER_VOLT    1.0f

/* 1 once a pump current sensor is fitted. Until then its input is ignored. */
#define PUMP_CURRENT_FITTED   0

/* ---- Float switch: closed to ground = water present ------------------- */
#define FLOAT_SWITCH_PORT     GPIOE
#define FLOAT_SWITCH_PIN      4U

/* ---- I2C1: SHT41 and VEML7700 ----------------------------------------- */
#define I2C_PORT              GPIOB
#define I2C_SCL_PIN           8U    /* AF4 */
#define I2C_SDA_PIN           9U    /* AF4 */

/* ---- USART2: link to the ESP32 ---------------------------------------- */
#define LINK_PORT             GPIOD
#define LINK_TX_PIN           5U    /* AF7 */
#define LINK_RX_PIN           6U    /* AF7 */

/* 1: use the USB console instead, to type commands without an ESP32. The build option
 * -DLINK_ON_USB=ON does the same. */
#ifndef LINK_ON_USB
#define LINK_ON_USB           0
#endif

#endif /* BOARD_PINS_H */
