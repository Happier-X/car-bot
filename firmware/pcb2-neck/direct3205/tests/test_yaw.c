#include <assert.h>
#include <stdio.h>
#include "yaw_control.h"

static bool decode(const uint8_t *frame, uint8_t kind)
{
    NeckParser parser = {0};
    for (unsigned i = 0; i < NECK_FRAME_SIZE - 1; ++i)
        assert(!neck_receive(&parser, frame[i], kind));
    return neck_receive(&parser, frame[NECK_FRAME_SIZE - 1], kind);
}

int main(void)
{
    // Synthetic values for host tests, never used in a firmware build.
    Calibration zero = {0}, c = {2048, 1, 1, 0, 60, 80};
    uint8_t frame[NECK_FRAME_SIZE];
    assert(!calibrated(&zero));
    assert(calibrated(&c));
    for (int pan = -60; pan <= 60; ++pan) {
        for (int pitch = -18; pitch <= 18; ++pitch) {
            neck_encode(frame, NECK_COMMAND, pan, pitch, NECK_ENABLED);
            assert(decode(frame, NECK_COMMAND));
            assert(yaw_can_arm(OFF, &c, 50, frame) == (pan == 0 && pitch == 0));
            assert(!yaw_can_arm(FAULT, &c, 50, frame));
            assert(!yaw_can_arm(OFF, &c, 49, frame));
            assert(!yaw_can_arm(OFF, &zero, 50, frame));
        }
    }
    neck_encode(frame, NECK_COMMAND, 0, 0, 0);
    assert(!yaw_can_arm(OFF, &c, 50, frame));
    neck_encode(frame, NECK_COMMAND, 0, 0, 3);
    assert(!yaw_can_arm(OFF, &c, 50, frame));
    frame[6] ^= 1;
    assert(!decode(frame, NECK_COMMAND));
    neck_encode(frame, NECK_COMMAND, 61, 0, NECK_ENABLED);
    assert(!decode(frame, NECK_COMMAND));
    neck_encode(frame, NECK_COMMAND, 0, 19, NECK_ENABLED);
    assert(!decode(frame, NECK_COMMAND));
    yaw_status(frame, OFF, &zero, 0, 0);
    assert(decode(frame, NECK_STATUS) && (frame[5] & NECK_UNCALIBRATED));
    assert(!(frame[5] & NECK_ENABLED));
    yaw_status(frame, FAULT, &c, 0, 0);
    assert(frame[5] == NECK_FAULT);
    yaw_status(frame, RUN, &c, 0, -1024);
    assert(decode(frame, NECK_STATUS) && frame[5] == NECK_ENABLED);
    assert(frame[3] == 68 && frame[4] == 128);
    c.limit = 61;
    assert(!calibrated(&c));
    c.limit = 60;
    c.amplitude = 81;
    assert(!calibrated(&c));
    puts("PASS 4477 legacy targets, arm interlocks, CRC, limits, yaw status");
}
