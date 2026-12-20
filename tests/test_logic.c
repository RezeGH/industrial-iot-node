/**
 * Host unit tests for the hardware-independent logic.
 * Build and run on a PC:  make -C tests
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "alarm_logic.h"
#include "processing_core.h"

static int s_failures = 0;
static int s_checks   = 0;

#define CHECK(cond)                                                         \
    do {                                                                    \
        s_checks++;                                                         \
        if (!(cond)) {                                                      \
            s_failures++;                                                   \
            printf("  FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);       \
        }                                                                   \
    } while (0)

#define CHECK_NEAR(a, b) CHECK(fabsf((a) - (b)) < 1e-3f)

static void test_moving_average(void)
{
    moving_avg_t f;
    mavg_init(&f);
    CHECK_NEAR(mavg_push(&f, 10.0f), 10.0f);            /* first sample */
    CHECK_NEAR(mavg_push(&f, 20.0f), 15.0f);            /* partial window */
    for (int i = 0; i < FILTER_LEN; i++) {
        mavg_push(&f, 4.0f);
    }
    CHECK_NEAR(mavg_push(&f, 4.0f), 4.0f);              /* old samples fully dropped */
}

static void test_loop_scaling(void)
{
    CHECK_NEAR(mv_to_current_ma(400, 100.0f), 4.0f);
    CHECK_NEAR(mv_to_current_ma(2000, 100.0f), 20.0f);
    CHECK_NEAR(current_to_value(4.0f, 10.0f), 0.0f);
    CHECK_NEAR(current_to_value(12.0f, 10.0f), 5.0f);
    CHECK_NEAR(current_to_value(20.0f, 10.0f), 10.0f);
    CHECK_NEAR(current_to_value(25.0f, 10.0f), 10.0f);  /* clamped */
}

static void test_namur(void)
{
    CHECK(current_is_valid(4.0f));
    CHECK(current_is_valid(20.0f));
    CHECK(!current_is_valid(3.5f));                     /* wire break */
    CHECK(!current_is_valid(21.0f));                    /* short circuit */
}

static void test_percent(void)
{
    CHECK_NEAR(mv_to_percent(800, 0, 1600), 50.0f);
    CHECK_NEAR(mv_to_percent(-50, 0, 1600), 0.0f);
    CHECK_NEAR(mv_to_percent(5000, 0, 1600), 100.0f);
    CHECK_NEAR(mv_to_percent(100, 100, 100), 0.0f);     /* bad calibration does not divide by zero */
}

static void test_hysteresis(void)
{
    /* high alarm at 8.0 with 0.5 hysteresis */
    CHECK(!alarm_threshold(false, 7.9f, 8.0f, 0.5f, true));
    CHECK(alarm_threshold(false, 8.1f, 8.0f, 0.5f, true));
    CHECK(alarm_threshold(true, 7.8f, 8.0f, 0.5f, true));    /* still active inside the band */
    CHECK(!alarm_threshold(true, 7.4f, 8.0f, 0.5f, true));   /* cleared below 7.5 */
    /* low alarm at 20 with 5 hysteresis */
    CHECK(alarm_threshold(false, 19.0f, 20.0f, 5.0f, false));
    CHECK(alarm_threshold(true, 24.0f, 20.0f, 5.0f, false));
    CHECK(!alarm_threshold(true, 26.0f, 20.0f, 5.0f, false));
}

static void test_alarm_state_machine(void)
{
    alarm_state_t s = ALM_NORMAL;
    s = alarm_step(s, true);
    CHECK(s == ALM_ACTIVE_UNACK);
    CHECK(alarm_is_unacknowledged(s));

    s = alarm_acknowledge(s);
    CHECK(s == ALM_ACTIVE_ACK);
    CHECK(!alarm_is_unacknowledged(s));

    s = alarm_step(s, false);
    CHECK(s == ALM_NORMAL);

    /* alarm that disappears before the operator sees it must stay visible */
    s = alarm_step(ALM_NORMAL, true);
    s = alarm_step(s, false);
    CHECK(s == ALM_RTN_UNACK);
    CHECK(alarm_is_unacknowledged(s));
    CHECK(alarm_step(s, true) == ALM_ACTIVE_UNACK);   /* comes back: active again */
    CHECK(alarm_acknowledge(s) == ALM_NORMAL);

    CHECK(alarm_acknowledge(ALM_NORMAL) == ALM_NORMAL);
    CHECK(alarm_step((alarm_state_t)42, false) == ALM_ACTIVE_UNACK);   /* corrupted state: fail safe */
}

int main(void)
{
    test_moving_average();
    test_loop_scaling();
    test_namur();
    test_percent();
    test_hysteresis();
    test_alarm_state_machine();

    printf("%d checks, %d failure(s)\n", s_checks, s_failures);
    return s_failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
