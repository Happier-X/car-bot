#ifndef CAR_BOT_YAW_CONTROL_H
#define CAR_BOT_YAW_CONTROL_H

#include "neck_link.h"

enum { PERIOD = 1280, TURN = 4096 };
enum { OFF, PRECHARGE, WAKING, RUN, FAULT };

typedef struct {
    int center;         // ADC counts at mechanical zero
    int direction;      // sign from raw counts to increasing robot angle
    int pairs;          // signed pole pairs relative to increasing robot angle
    int phase;          // electrical rotor angle at center, one turn = 4096
    int limit;          // degrees, inside the measured stops
    int amplitude;      // maximum phase duty excursion in timer counts
} Calibration;

static inline int clamp(int x, int cap)
{
    return x > cap ? cap : (x < -cap ? -cap : x);
}

static inline int magnitude(int x) { return x < 0 ? -x : x; }

static inline bool calibrated(const Calibration *c)
{
    if ((c->direction != -1 && c->direction != 1) ||
        c->pairs == 0 || c->pairs < -64 || c->pairs > 64 ||
        c->phase < 0 || c->phase >= TURN ||
        c->limit <= 0 || c->limit > NECK_PAN_LIMIT_DEG ||
        c->amplitude <= 0 || c->amplitude > PERIOD / 16) return false;
    int margin = (c->limit + 4) * TURN / 360 + 32;
    return c->center >= margin && c->center < TURN - margin;
}

// Only a neutral command after 50 centered samples can start the power sequence.
static inline bool yaw_can_arm(int state, const Calibration *c, unsigned stable,
                               const uint8_t *command)
{
    return state == OFF && calibrated(c) && stable == 50 &&
           command[5] == NECK_ENABLED && command[3] == 128 && command[4] == 128;
}

static inline void yaw_status(uint8_t *reply, int state, const Calibration *c,
                              unsigned stable, int position)
{
    uint8_t status = calibrated(c) ? 0 : NECK_UNCALIBRATED;
    if (state == FAULT) status |= NECK_FAULT;
    else if (state == RUN) status |= NECK_ENABLED;
    else status |= stable == 50 ? NECK_NEEDS_ZERO : NECK_NEEDS_HOME;
    neck_encode(reply, NECK_STATUS, clamp(position * 360 / TURN, NECK_PAN_LIMIT_DEG),
                0, status);
}

#endif
