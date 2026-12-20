#include "processing_core.h"

#include <string.h>

static float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

void mavg_init(moving_avg_t *f)
{
    memset(f, 0, sizeof(*f));
}

float mavg_push(moving_avg_t *f, float x)
{
    if (f->count == FILTER_LEN) {
        f->sum -= f->buf[f->idx];   /* drop the oldest sample */
    } else {
        f->count++;
    }
    f->buf[f->idx] = x;
    f->sum += x;
    f->idx = (f->idx + 1) % FILTER_LEN;
    if (f->idx == 0) {
        /* Recompute the sum once per window: removes the floating-point drift that
         * a running sum accumulates over days (it showed up as "-0.00 mA"). */
        f->sum = 0.0f;
        for (int i = 0; i < FILTER_LEN; i++) {
            f->sum += f->buf[i];
        }
    }
    return f->sum / (float)f->count;
}

float mv_to_current_ma(int mv, float shunt_ohms)
{
    return mv > 0 ? (float)mv / shunt_ohms : 0.0f;  /* mV / ohm = mA, never negative */
}

bool current_is_valid(float current_ma)
{
    return current_ma >= NAMUR_MIN_MA && current_ma <= NAMUR_MAX_MA;
}

float current_to_value(float current_ma, float range)
{
    return clampf((current_ma - 4.0f) / 16.0f * range, 0.0f, range);
}

float mv_to_percent(int mv, int mv_at_0, int mv_at_100)
{
    if (mv_at_100 == mv_at_0) {
        return 0.0f;
    }
    const float pct = (float)(mv - mv_at_0) * 100.0f / (float)(mv_at_100 - mv_at_0);
    return clampf(pct, 0.0f, 100.0f);
}
