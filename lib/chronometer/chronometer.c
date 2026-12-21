#include "chronometer.h"

static int16_t normalize_adc(uint16_t raw_adc, bool rises_on_load) {
    if (raw_adc > 1023U) {
        raw_adc = 1023U;
    }
    return rises_on_load ? (int16_t)raw_adc : (int16_t)(1023U - raw_adc);
}

void chronometer_init(chronometer_t *c,
                      const chronometer_config_t *cfg,
                      uint16_t raw_baseline) {
    int16_t base = normalize_adc(raw_baseline, cfg->rises_on_load);

    c->cfg = *cfg;
    c->state = CHRONO_STATE_FINISHED_LIFTED;
    c->baseline = base;
    c->filtered_x16 = ((int32_t)base) << 4;
    c->can_down = false;
    c->pending_change = false;
    c->pending_since_ms = 0UL;
    c->last_transition_ms = 0UL;
    c->last_drift_ms = 0UL;
    c->session_start_ms = 0UL;
    c->last_duration_ms = 0UL;
}

int16_t chronometer_filtered_load(const chronometer_t *c) {
    return (int16_t)((c->filtered_x16 + 8L) >> 4);
}

int16_t chronometer_load_delta(const chronometer_t *c) {
    return (int16_t)(chronometer_filtered_load(c) - c->baseline);
}

static void update_filter(chronometer_t *c, int16_t sample) {
    /* Fixed-point EMA (alpha = 1/4) with 4 fractional bits to avoid truncation bias */
    int32_t target_x16 = ((int32_t)sample) << 4;
    c->filtered_x16 = (c->filtered_x16 * 3L + target_x16 + 2L) / 4L;
}

static void update_presence(chronometer_t *c, int16_t delta, uint32_t now_ms) {
    bool target_down = c->can_down;

    if (!c->can_down && delta >= c->cfg.place_threshold) {
        target_down = true;
    } else if (c->can_down && delta <= c->cfg.lift_threshold) {
        target_down = false;
    }

    if (target_down != c->can_down) {
        if (!c->pending_change) {
            c->pending_change = true;
            c->pending_since_ms = now_ms;
        } else if ((now_ms - c->pending_since_ms) >= c->cfg.debounce_ms) {
            c->can_down = target_down;
            c->pending_change = false;
            /* Timestamp the initial edge to avoid adding debounce latency to timing */
            c->last_transition_ms = c->pending_since_ms;
        }
    } else {
        c->pending_change = false;
    }
}

static void update_idle_drift(chronometer_t *c, int16_t filtered, uint32_t now_ms) {
    if (c->state != CHRONO_STATE_FINISHED_LIFTED || c->can_down || c->pending_change) {
        return;
    }
    if ((now_ms - c->last_drift_ms) < c->cfg.drift_interval_ms) {
        return;
    }
    c->last_drift_ms = now_ms;

    int16_t delta = (int16_t)(filtered - c->baseline);
    if (delta > 0 && delta <= c->cfg.drift_band) {
        c->baseline++;
    } else if (delta < 0 && delta >= -c->cfg.drift_band) {
        c->baseline--;
    }
}

bool chronometer_step(chronometer_t *c, uint16_t raw_adc, uint32_t now_ms) {
    int16_t sample = normalize_adc(raw_adc, c->cfg.rises_on_load);
    update_filter(c, sample);

    int16_t filtered = chronometer_filtered_load(c);
    int16_t delta = (int16_t)(filtered - c->baseline);

    update_presence(c, delta, now_ms);
    update_idle_drift(c, filtered, now_ms);

    chronometer_state_t prev = c->state;
    switch (c->state) {
        case CHRONO_STATE_FINISHED_LIFTED:
            if (c->can_down) {
                c->last_duration_ms = 0UL;
                c->state = CHRONO_STATE_RESET_ZERO;
            }
            break;

        case CHRONO_STATE_RESET_ZERO:
            if (!c->can_down) {
                c->session_start_ms = c->last_transition_ms;
                c->state = CHRONO_STATE_RUNNING;
            }
            break;

        case CHRONO_STATE_RUNNING:
            if (c->can_down) {
                c->last_duration_ms = c->last_transition_ms - c->session_start_ms;
                c->state = CHRONO_STATE_FINISHED_SHOW;
            }
            break;

        case CHRONO_STATE_FINISHED_SHOW:
            if (!c->can_down) {
                c->state = CHRONO_STATE_FINISHED_LIFTED;
            }
            break;
    }

    return c->state != prev;
}

uint32_t chronometer_display_ms(const chronometer_t *c, uint32_t now_ms) {
    if (c->state == CHRONO_STATE_RUNNING) {
        return now_ms - c->session_start_ms;
    }
    return c->last_duration_ms;
}

void chronometer_format_time(uint32_t time_ms, char out[9]) {
    if (time_ms > CHRONO_MAX_DISPLAY_MS) {
        time_ms = CHRONO_MAX_DISPLAY_MS;
    }

    uint32_t total_cs = time_ms / 10UL;
    uint8_t cs = (uint8_t)(total_cs % 100UL);
    uint32_t total_sec = total_cs / 100UL;
    uint8_t sec = (uint8_t)(total_sec % 60UL);
    uint8_t min = (uint8_t)(total_sec / 60UL);

    out[0] = (char)('0' + (min / 10U));
    out[1] = (char)('0' + (min % 10U));
    out[2] = ':';
    out[3] = (char)('0' + (sec / 10U));
    out[4] = (char)('0' + (sec % 10U));
    out[5] = ':';
    out[6] = (char)('0' + (cs / 10U));
    out[7] = (char)('0' + (cs % 10U));
    out[8] = '\0';
}

const char *chronometer_state_name(chronometer_state_t state) {
    switch (state) {
        case CHRONO_STATE_RESET_ZERO:      return "RESET_ZERO";
        case CHRONO_STATE_RUNNING:         return "RUNNING";
        case CHRONO_STATE_FINISHED_SHOW:   return "FINISHED_SHOW";
        case CHRONO_STATE_FINISHED_LIFTED: return "FINISHED_LIFTED";
        default:                           return "UNKNOWN";
    }
}
