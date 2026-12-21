#ifndef COASTER_CONFIG_H
#define COASTER_CONFIG_H

/* --- OLED Display (Internal I2C SSD1306 128x32) --- */
#define OLED_I2C_ADDR             0x3CU
#define TWI_FREQ_HZ               400000UL

/* Set to 1 for 180-degree display rotation, 0 for default orientation. */
#define DISPLAY_ROTATE_180        1

/* --- Analog Force Sensor (RFP602 + Breakout AO -> ADC0 / A0) --- */
#define SENSOR_ADC_CHANNEL        0U
/* Set to 1 if AO voltage rises with load, 0 if AO voltage drops with load. */
#define SENSOR_RISES_ON_LOAD      0
#define SENSOR_OVERSAMPLES        4U

/* Hysteresis thresholds in ADC counts above the auto-tared baseline (0..1023). */
#define SENSOR_PLACE_THRESHOLD    60
#define SENSOR_LIFT_THRESHOLD     30
#define SENSOR_DEBOUNCE_MS        45UL

/* Slow zero-drift tracking when idle and empty */
#define SENSOR_DRIFT_BAND         8
#define SENSOR_DRIFT_INTERVAL_MS  500UL

/* Startup baseline calibration */
#define CALIBRATION_SETTLE_MS     1500UL
#define CALIBRATION_SAMPLES       32U

/* Task scheduling intervals */
#define SENSOR_POLL_INTERVAL_MS   5UL
#define DISPLAY_REFRESH_MS        20UL

/* --- UART Telemetry (9600 8N1) --- */
/* Set to 0 for production build to clock-gate USART0 via PRR and save power. */
#define ENABLE_UART_DEBUG         1
#define UART_BAUD_RATE            9600UL
#define UART_DEBUG_INTERVAL_MS    200UL

#endif /* COASTER_CONFIG_H */
