#include <unity.h>

#include "chronometer.h"

static chronometer_config_t default_cfg(void) {
    chronometer_config_t cfg = {
        .place_threshold   = 60,
        .lift_threshold    = 30,
        .debounce_ms       = 45UL,
        .drift_band        = 8,
        .drift_interval_ms = 500UL,
        .rises_on_load     = true
    };
    return cfg;
}

static uint32_t feed_samples(chronometer_t *c,
                             uint16_t raw_adc,
                             uint32_t start_ms,
                             uint16_t count,
                             uint32_t step_ms) {
    uint32_t t = start_ms;
    for (uint16_t i = 0U; i < count; ++i) {
        (void)chronometer_step(c, raw_adc, t);
        t += step_ms;
    }
    return t;
}

void setUp(void) {}
void tearDown(void) {}

static void test_boot_state_is_lifted_zero(void) {
    chronometer_t c;
    chronometer_config_t cfg = default_cfg();
    chronometer_init(&c, &cfg, 100U);

    TEST_ASSERT_EQUAL(CHRONO_STATE_FINISHED_LIFTED, c.state);
    TEST_ASSERT_FALSE(c.can_down);
    TEST_ASSERT_EQUAL_INT16(100, c.baseline);
    TEST_ASSERT_EQUAL_UINT32(0UL, chronometer_display_ms(&c, 500UL));
}

static void test_full_measurement_cycle(void) {
    chronometer_t c;
    chronometer_config_t cfg = default_cfg();
    chronometer_init(&c, &cfg, 100U);

    /* 1. Place container on coaster -> arms and zeroes */
    uint32_t t = feed_samples(&c, 350U, 0UL, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RESET_ZERO, c.state);
    TEST_ASSERT_TRUE(c.can_down);
    TEST_ASSERT_EQUAL_UINT32(0UL, chronometer_display_ms(&c, t));

    /* 2. Lift container -> starts live timing */
    t = feed_samples(&c, 100U, t, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RUNNING, c.state);
    TEST_ASSERT_FALSE(c.can_down);
    TEST_ASSERT_TRUE(chronometer_display_ms(&c, t) > 0UL);

    /* 3. Return container after ~1 s -> freezes final time */
    t = feed_samples(&c, 100U, t, 200U, 5UL);
    t = feed_samples(&c, 220U, t, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_FINISHED_SHOW, c.state);
    uint32_t frozen = chronometer_display_ms(&c, t);
    TEST_ASSERT_TRUE(frozen >= 1000UL);

    /* 4. Lift container again -> retains score */
    t = feed_samples(&c, 100U, t, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_FINISHED_LIFTED, c.state);
    TEST_ASSERT_EQUAL_UINT32(frozen, chronometer_display_ms(&c, t + 5000UL));

    /* 5. Place next container -> resets score back to 0 */
    t = feed_samples(&c, 350U, t, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RESET_ZERO, c.state);
    TEST_ASSERT_EQUAL_UINT32(0UL, chronometer_display_ms(&c, t));
}

static void test_debounce_rejects_short_glitches(void) {
    chronometer_t c;
    chronometer_config_t cfg = default_cfg();
    chronometer_init(&c, &cfg, 100U);

    /* Place and lift cleanly into RUNNING */
    uint32_t t = feed_samples(&c, 350U, 0UL, 40U, 5UL);
    t = feed_samples(&c, 100U, t, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RUNNING, c.state);

    /* Inject a strong 20 ms knock (tail stays above threshold ~35 ms after EMA < 45 ms debounce) */
    t = feed_samples(&c, 400U, t, 4U, 5UL);
    t = feed_samples(&c, 100U, t, 20U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RUNNING, c.state);
    TEST_ASSERT_FALSE(c.can_down);
}

static void test_debounce_preserves_exact_edge_timestamp(void) {
    chronometer_t c;
    chronometer_config_t cfg = default_cfg();
    chronometer_init(&c, &cfg, 100U);

    /* Settle can on coaster */
    uint32_t t = feed_samples(&c, 350U, 0UL, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RESET_ZERO, c.state);

    /* Lift and capture the exact millisecond the lift edge first triggers debounce */
    uint32_t lift_edge_ms = 0UL;
    while (c.state == CHRONO_STATE_RESET_ZERO) {
        (void)chronometer_step(&c, 100U, t);
        if (c.pending_change && lift_edge_ms == 0UL) {
            lift_edge_ms = t;
        }
        t += 5UL;
    }
    TEST_ASSERT_EQUAL(CHRONO_STATE_RUNNING, c.state);
    TEST_ASSERT_EQUAL_UINT32(lift_edge_ms, c.session_start_ms);

    /* Keep empty for 1000 ms, then place down and capture exact placement edge */
    t = feed_samples(&c, 100U, t, 200U, 5UL);
    uint32_t place_edge_ms = 0UL;
    while (c.state == CHRONO_STATE_RUNNING) {
        (void)chronometer_step(&c, 350U, t);
        if (c.pending_change && place_edge_ms == 0UL) {
            place_edge_ms = t;
        }
        t += 5UL;
    }

    TEST_ASSERT_EQUAL(CHRONO_STATE_FINISHED_SHOW, c.state);
    TEST_ASSERT_EQUAL_UINT32(place_edge_ms - lift_edge_ms, c.last_duration_ms);
}

static void test_hysteresis_prevents_boundary_chatter(void) {
    chronometer_t c;
    chronometer_config_t cfg = default_cfg();
    chronometer_init(&c, &cfg, 100U);

    /* Place can -> RESET_ZERO */
    uint32_t t = feed_samples(&c, 350U, 0UL, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RESET_ZERO, c.state);

    /* Hover inside hysteresis deadband (delta = 45, between lift=30 and place=60) */
    t = feed_samples(&c, 145U, t, 60U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RESET_ZERO, c.state);
    TEST_ASSERT_TRUE(c.can_down);

    /* Lift cleanly -> RUNNING */
    t = feed_samples(&c, 100U, t, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RUNNING, c.state);

    /* Hover inside hysteresis deadband again -> must NOT prematurely finish */
    t = feed_samples(&c, 145U, t, 60U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RUNNING, c.state);
    TEST_ASSERT_FALSE(c.can_down);
}

static void test_inverted_sensor_polarity(void) {
    chronometer_t c;
    chronometer_config_t cfg = default_cfg();
    cfg.rises_on_load = false;
    chronometer_init(&c, &cfg, 900U);

    /* On inverted sensors, raw ADC drops when container is placed down */
    uint32_t t = feed_samples(&c, 600U, 0UL, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RESET_ZERO, c.state);

    /* Raw ADC rises back to 900 when lifted */
    (void)feed_samples(&c, 900U, t, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RUNNING, c.state);
}

static void test_idle_baseline_drift_tracking(void) {
    chronometer_t c;
    chronometer_config_t cfg = default_cfg();
    chronometer_init(&c, &cfg, 100U);

    /* Small +5 drift over several seconds while idle should be absorbed */
    uint32_t t = feed_samples(&c, 105U, 0UL, 100U, 50UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_FINISHED_LIFTED, c.state);
    TEST_ASSERT_EQUAL_INT16(105, c.baseline);

    /* Large load step must trigger placement without pulling baseline */
    (void)feed_samples(&c, 300U, t, 40U, 5UL);
    TEST_ASSERT_EQUAL(CHRONO_STATE_RESET_ZERO, c.state);
    TEST_ASSERT_EQUAL_INT16(105, c.baseline);
}

static void test_time_formatting_and_overflow_clamp(void) {
    char buf[9];

    chronometer_format_time(0UL, buf);
    TEST_ASSERT_EQUAL_STRING("00:00:00", buf);

    chronometer_format_time(4560UL, buf);
    TEST_ASSERT_EQUAL_STRING("00:04:56", buf);

    chronometer_format_time(83459UL, buf);
    TEST_ASSERT_EQUAL_STRING("01:23:45", buf);

    chronometer_format_time(CHRONO_MAX_DISPLAY_MS, buf);
    TEST_ASSERT_EQUAL_STRING("99:59:99", buf);

    chronometer_format_time(CHRONO_MAX_DISPLAY_MS + 123456UL, buf);
    TEST_ASSERT_EQUAL_STRING("99:59:99", buf);
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_boot_state_is_lifted_zero);
    RUN_TEST(test_full_measurement_cycle);
    RUN_TEST(test_debounce_rejects_short_glitches);
    RUN_TEST(test_debounce_preserves_exact_edge_timestamp);
    RUN_TEST(test_hysteresis_prevents_boundary_chatter);
    RUN_TEST(test_inverted_sensor_polarity);
    RUN_TEST(test_idle_baseline_drift_tracking);
    RUN_TEST(test_time_formatting_and_overflow_clamp);
    return UNITY_END();
}
