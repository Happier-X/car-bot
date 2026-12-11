#ifndef CAR_BOT_NECK_LINK_H
#define CAR_BOT_NECK_LINK_H

#include <stdbool.h>
#include <stdint.h>

enum {
    NECK_BAUD = 115200,
    NECK_PAN_LIMIT_DEG = 60,
    NECK_PITCH_LIMIT_DEG = 18,
    NECK_COMMAND = 0x11,
    NECK_STATUS = 0x12,
    NECK_ENABLED = 1,
    NECK_FAULT = 2,
    NECK_NEEDS_HOME = 4,
    NECK_UNCALIBRATED = 8,
    NECK_NEEDS_ZERO = 16,
    NECK_FRAME_SIZE = 7,
};

typedef struct {
    uint8_t bytes[NECK_FRAME_SIZE];
    uint8_t used;
} NeckParser;

static inline uint8_t neck_crc(const uint8_t *bytes)
{
    uint8_t crc = 0;
    for (unsigned i = 2; i < NECK_FRAME_SIZE - 1; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (uint8_t)((crc << 1) ^ ((crc & 0x80) ? 0x07 : 0));
        }
    }
    return crc;
}

static inline void neck_encode(uint8_t *frame, uint8_t kind, int pan, int pitch, uint8_t flags)
{
    frame[0] = 0xa5;
    frame[1] = 0x5a;
    frame[2] = kind;
    frame[3] = (uint8_t)(pan + 128);
    frame[4] = (uint8_t)(pitch + 128);
    frame[5] = flags;
    frame[6] = neck_crc(frame);
}

static inline bool neck_receive(NeckParser *parser, uint8_t byte, uint8_t expected_kind)
{
    if (parser->used == 0 && byte != 0xa5) {
        return false;
    }
    if (parser->used == 1 && byte != 0x5a) {
        parser->used = byte == 0xa5 ? 1 : 0;
        return false;
    }
    parser->bytes[parser->used++] = byte;
    if (parser->used != NECK_FRAME_SIZE) {
        return false;
    }
    const uint8_t *frame = parser->bytes;
    const int pan = (int)frame[3] - 128;
    const int pitch = (int)frame[4] - 128;
    const bool valid = frame[2] == expected_kind && frame[6] == neck_crc(frame) &&
                       pan >= -NECK_PAN_LIMIT_DEG && pan <= NECK_PAN_LIMIT_DEG &&
                       pitch >= -NECK_PITCH_LIMIT_DEG && pitch <= NECK_PITCH_LIMIT_DEG;
    parser->used = 0;
    return valid;
}

#endif
