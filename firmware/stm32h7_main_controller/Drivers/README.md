# Drivers

Hardware peripheral and external sensor drivers for the STM32H743 main controller will be added here as we bring them up one by one in Phase 1:

- `i2c_driver` -> SHT41A-AW1B-R2 (air temperature/humidity) and VEML7700 (ambient light)
- `adc_driver` -> DFRobot SEN0193 capacitive soil moisture + current sense
- `pwm_driver` -> TIM PWM for 2x LM3429 LED drivers and 12 V fan MOSFET stage
- `gpio_driver` -> pump enable, fault inputs, status LEDs
- `rs485_driver` -> SN65LBC176QDRG4 DE/RE direction control + Modbus RTU framing
- `watchdog_driver` -> IWDG supervision
