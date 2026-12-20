#include "alarm_logic.h"

alarm_state_t alarm_step(alarm_state_t state, bool condition)
{
    switch (state) {
    case ALM_NORMAL:       return condition ? ALM_ACTIVE_UNACK : ALM_NORMAL;
    case ALM_ACTIVE_UNACK: return condition ? ALM_ACTIVE_UNACK : ALM_RTN_UNACK;
    case ALM_ACTIVE_ACK:   return condition ? ALM_ACTIVE_ACK : ALM_NORMAL;
    case ALM_RTN_UNACK:    return condition ? ALM_ACTIVE_UNACK : ALM_RTN_UNACK;
    default:               return ALM_ACTIVE_UNACK;   /* corrupted state: fail safe */
    }
}

alarm_state_t alarm_acknowledge(alarm_state_t state)
{
    switch (state) {
    case ALM_ACTIVE_UNACK: return ALM_ACTIVE_ACK;
    case ALM_RTN_UNACK:    return ALM_NORMAL;
    default:               return state;
    }
}

bool alarm_is_unacknowledged(alarm_state_t state)
{
    return state == ALM_ACTIVE_UNACK || state == ALM_RTN_UNACK;
}

bool alarm_threshold(bool currently_active, float value, float set_point,
                     float hysteresis, bool high_alarm)
{
    if (high_alarm) {
        return currently_active ? (value > set_point - hysteresis) : (value > set_point);
    }
    return currently_active ? (value < set_point + hysteresis) : (value < set_point);
}
