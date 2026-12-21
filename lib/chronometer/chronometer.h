#ifndef CHRONOMETER_H
#define CHRONOMETER_H

#include <stdbool.h>
#include <stdint.h>

#define CHRONO_MAX_DISPLAY_MS  5999990UL /* 99:59:99 */

typedef enum {
    CHRONO_STATE_RESET_ZERO = 0,    /* Container on coaster; armed at 00:00:00 */
    CHRONO_STATE_RUNNING,           /* Container lifted; live timing in progress */
    CHRONO_STATE_FINISHED_SHOW,     /* Container returned; final time frozen */
    CHRONO_STATE_FINISHED_LIFTED    /* Container lifted post-run; retaining score */
} chronometer_state_t;

typedef struct {
    int16_t  place_threshold;       /* Delta above baseline to detect placement */
    int16_t  lift_threshold;        /* Delta at/below which lift is detected */
    uint32_t debounce_ms;           /* Stable edge duration before state commit */
    int16_t  drift_band;            /* Max |delta| tracked as slow idle drift */
    uint32_t drift_interval_ms;     /* Interval between +-1 baseline adjustments */
    bool     rises_on_load;         /* true: ADC rises on load; false: inverted */
} chronometer_config_t;

typedef struct {
    chronometer_config_t cfg;
    chronometer_state_t  state;
    int32_t              filtered_x16;     /* Q12.4 fixed-point EMA value */
    int16_t              baseline;
    bool                 can_down;
    bool                 pending_change;
    uint32_t             pending_since_ms;
    uint32_t             last_transition_ms;
    uint32_t             last_drift_ms;
    uint32_t             session_start_ms;
    uint32_t             last_duration_ms;
} chronometer_t;

void chronometer_init(chronometer_t *c,
                      const chronometer_config_t *cfg,
                      uint16_t raw_baseline);

/* Feeds one raw 10-bit ADC sample (0..1023). Returns true if FSM state changed. */
bool chronometer_step(chronometer_t *c, uint16_t raw_adc, uint32_t now_ms);

uint32_t chronometer_display_ms(const chronometer_t *c, uint32_t now_ms);
int16_t  chronometer_filtered_load(const chronometer_t *c);
int16_t  chronometer_load_delta(const chronometer_t *c);

/* Formats milliseconds into "MM:SS:CC" (clamped at 99:59:99), NUL-terminated. */
void chronometer_format_time(uint32_t time_ms, char out[9]);

const char *chronometer_state_name(chronometer_state_t state);

#endif /* CHRONOMETER_H */
