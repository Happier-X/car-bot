#include <ti/driverlib/driverlib.h>

#include "neck_link.h"

enum {
    BUS_HZ = 32000000,
    MOTOR_POWER = DL_GPIO_PIN_25,
    LINK_TIMEOUT_MS = 200,
    VM_STARTUP_MS = 25,
    WAKE_MS = 2,
    HOME_STABLE_MS = 25,
    STEP_INTERVAL_MS = 20,
};

typedef struct {
    uint32_t step;
    uint32_t dir;
    uint32_t enable;
    uint32_t wake;
    uint32_t home;
    uint32_t fault;
    int steps_per_degree_milli;
    int limit_deg;
    int position;
    int target;
    uint32_t next_step;
    bool pulse_high;
    bool dir_high;
} Axis;

// Signed millisteps/degree and travel limits are measured at the assembled head.
// Zero keeps motor power disabled. Right 42:1 yaw, left 118:1 pitch.
static Axis yaw = {
    .step = DL_GPIO_PIN_7, .dir = DL_GPIO_PIN_8, .enable = DL_GPIO_PIN_12,
    .wake = DL_GPIO_PIN_14, .home = DL_GPIO_PIN_16, .fault = DL_GPIO_PIN_22,
    .steps_per_degree_milli = 0, .limit_deg = 0,
};
static Axis pitch = {
    .step = DL_GPIO_PIN_24, .dir = DL_GPIO_PIN_9, .enable = DL_GPIO_PIN_13,
    .wake = DL_GPIO_PIN_15, .home = DL_GPIO_PIN_17, .fault = DL_GPIO_PIN_23,
    .steps_per_degree_milli = 0, .limit_deg = 0,
};

typedef enum { MOTOR_OFF, MOTOR_POWERING, MOTOR_WAKING, MOTOR_RUNNING, MOTOR_FAULT } MotorState;

static MotorState motor_state;
static uint32_t now_ms;
static uint32_t state_since;
static uint32_t last_command_ms;
static unsigned home_stable_ms;
static NeckParser command;
static uint8_t reply[NECK_FRAME_SIZE];
static unsigned reply_index = NECK_FRAME_SIZE;

static void pin_write(uint32_t pin, bool high)
{
    if (high) {
        DL_GPIO_setPins(GPIOA, pin);
    } else {
        DL_GPIO_clearPins(GPIOA, pin);
    }
}

static void motor_off(MotorState next)
{
    DL_GPIO_clearPins(GPIOA, yaw.enable | pitch.enable | yaw.wake | pitch.wake |
                                  yaw.step | pitch.step | MOTOR_POWER);
    yaw.pulse_high = false;
    pitch.pulse_high = false;
    home_stable_ms = 0;
    motor_state = next;
}

static bool calibrated(void)
{
    // Require at least one whole step across the usable range of each axis.
    return yaw.limit_deg > 0 && yaw.limit_deg <= NECK_PAN_LIMIT_DEG &&
           pitch.limit_deg > 0 && pitch.limit_deg <= NECK_PITCH_LIMIT_DEG &&
           yaw.steps_per_degree_milli >= -100000 && yaw.steps_per_degree_milli <= 100000 &&
           pitch.steps_per_degree_milli >= -100000 && pitch.steps_per_degree_milli <= 100000 &&
           yaw.limit_deg * yaw.steps_per_degree_milli / 1000 != 0 &&
           pitch.limit_deg * pitch.steps_per_degree_milli / 1000 != 0;
}

static void set_target(Axis *axis, int angle)
{
    if (angle > axis->limit_deg) angle = axis->limit_deg;
    if (angle < -axis->limit_deg) angle = -axis->limit_deg;
    axis->target = angle * axis->steps_per_degree_milli / 1000;
}

static void step_axis(Axis *axis)
{
    if (axis->pulse_high) {
        pin_write(axis->step, false);
        axis->pulse_high = false;
        return;
    }
    if (axis->position == axis->target || (int32_t)(now_ms - axis->next_step) < 0) {
        return;
    }
    const bool dir_high = axis->position < axis->target;
    if (axis->dir_high != dir_high) {
        pin_write(axis->dir, dir_high);
        axis->dir_high = dir_high;
        axis->next_step = now_ms + 1;
        return;
    }
    pin_write(axis->step, true);
    axis->pulse_high = true;
    axis->position += dir_high ? 1 : -1;
    axis->next_step = now_ms + STEP_INTERVAL_MS;
}

static void motor_tick(void)
{
    const uint32_t homes = yaw.home | pitch.home;
    const uint32_t faults = yaw.fault | pitch.fault;
    const uint32_t inputs = DL_GPIO_readPins(GPIOA, homes | faults);
    if (motor_state == MOTOR_OFF) {
        // Both active-low HOME sensors must stay asserted at the calibrated zero.
        if (inputs & homes) {
            home_stable_ms = 0;
        } else if (home_stable_ms < HOME_STABLE_MS) {
            ++home_stable_ms;
        }
        return;
    }
    if (motor_state == MOTOR_FAULT) return;
    if (now_ms - last_command_ms >= LINK_TIMEOUT_MS) {
        motor_off(MOTOR_FAULT);
        return;
    }
    const uint32_t elapsed = now_ms - state_since;
    if (motor_state == MOTOR_POWERING) {
        if (elapsed >= VM_STARTUP_MS) {
            DL_GPIO_setPins(GPIOA, yaw.wake | pitch.wake);
            state_since = now_ms;
            motor_state = MOTOR_WAKING;
        }
        return;
    }
    if (motor_state == MOTOR_WAKING && elapsed < WAKE_MS) return;
    if ((inputs & faults) != faults) {
        motor_off(MOTOR_FAULT);
        return;
    }
    if (motor_state == MOTOR_WAKING) {
        yaw.next_step = now_ms;
        pitch.next_step = now_ms;
        DL_GPIO_setPins(GPIOA, yaw.enable | pitch.enable);
        motor_state = MOTOR_RUNNING;
    }
    step_axis(&yaw);
    step_axis(&pitch);
}

static void handle_command(void)
{
    const uint8_t flags = command.bytes[5];
    const int pan = (int)command.bytes[3] - 128;
    const int tilt = (int)command.bytes[4] - 128;
    if (flags != 0 && flags != NECK_ENABLED) return;
    const bool ready = calibrated();
    last_command_ms = now_ms;
    if (motor_state != MOTOR_FAULT && flags == 0 && motor_state != MOTOR_OFF) {
        motor_off(MOTOR_OFF);
    }
    if (motor_state == MOTOR_OFF && flags == NECK_ENABLED && ready &&
        home_stable_ms == HOME_STABLE_MS && pan == 0 && tilt == 0) {
        yaw.position = yaw.target = 0;
        pitch.position = pitch.target = 0;
        pin_write(MOTOR_POWER, true);
        state_since = now_ms;
        motor_state = MOTOR_POWERING;
    }

    uint8_t status = ready ? 0 : NECK_UNCALIBRATED;
    int pan_deg = 0;
    int tilt_deg = 0;
    if (motor_state == MOTOR_RUNNING) {
        set_target(&yaw, pan);
        set_target(&pitch, tilt);
        status |= NECK_ENABLED;
        pan_deg = yaw.position * 1000 / yaw.steps_per_degree_milli;
        tilt_deg = pitch.position * 1000 / pitch.steps_per_degree_milli;
    } else if (motor_state == MOTOR_FAULT) {
        status |= NECK_FAULT;
    } else if (motor_state == MOTOR_OFF) {
        status |= home_stable_ms == HOME_STABLE_MS ? NECK_NEEDS_ZERO : NECK_NEEDS_HOME;
    }
    if (reply_index == NECK_FRAME_SIZE) {
        neck_encode(reply, NECK_STATUS, pan_deg, tilt_deg, status);
        reply_index = 0;
    }
}

static void init_board(void)
{
    DL_GPIO_enablePower(GPIOA);
    DL_UART_Main_reset(UART0);
    DL_UART_Main_enablePower(UART0);
    DL_Common_delayCycles(32);

    const uint32_t outputs = yaw.step | yaw.dir | yaw.enable | yaw.wake |
                             pitch.step | pitch.dir | pitch.enable | pitch.wake | MOTOR_POWER;
    DL_GPIO_clearPins(GPIOA, outputs);
    const uint32_t output_mux[] = {
        IOMUX_PINCM14, IOMUX_PINCM19, IOMUX_PINCM34, IOMUX_PINCM36,
        IOMUX_PINCM54, IOMUX_PINCM20, IOMUX_PINCM35, IOMUX_PINCM37, IOMUX_PINCM55,
    };
    const uint32_t input_mux[] = {IOMUX_PINCM38, IOMUX_PINCM39, IOMUX_PINCM47, IOMUX_PINCM53};
    for (unsigned i = 0; i < sizeof(output_mux) / sizeof(output_mux[0]); ++i) {
        DL_GPIO_initDigitalOutput(output_mux[i]);
    }
    for (unsigned i = 0; i < sizeof(input_mux) / sizeof(input_mux[0]); ++i) {
        DL_GPIO_initDigitalInput(input_mux[i]);
    }
    DL_GPIO_enableOutput(GPIOA, outputs);

    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM21, IOMUX_PINCM21_PF_UART0_TX);
    DL_GPIO_initPeripheralInputFunction(IOMUX_PINCM22, IOMUX_PINCM22_PF_UART0_RX);
    const DL_UART_ClockConfig clock = {
        .clockSel = DL_UART_CLOCK_BUSCLK,
        .divideRatio = DL_UART_CLOCK_DIVIDE_RATIO_1,
    };
    const DL_UART_Config config = {
        .mode = DL_UART_MODE_NORMAL,
        .direction = DL_UART_DIRECTION_TX_RX,
        .flowControl = DL_UART_FLOW_CONTROL_NONE,
        .parity = DL_UART_PARITY_NONE,
        .wordLength = DL_UART_WORD_LENGTH_8_BITS,
        .stopBits = DL_UART_STOP_BITS_ONE,
    };
    DL_UART_Main_setClockConfig(UART0, &clock);
    DL_UART_Main_init(UART0, &config);
    DL_UART_Main_configBaudRate(UART0, BUS_HZ, NECK_BAUD);
    DL_UART_Main_enableFIFOs(UART0);
    DL_UART_Main_enable(UART0);
    SysTick->LOAD = BUS_HZ / 1000 - 1;
    SysTick->VAL = 0;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk | SysTick_CTRL_ENABLE_Msk;
}

int main(void)
{
    init_board();
    for (;;) {
        if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) {
            ++now_ms;
            motor_tick();
        }
        if (!DL_UART_Main_isRXFIFOEmpty(UART0)) {
            const uint8_t byte = DL_UART_Main_receiveData(UART0);
            if (neck_receive(&command, byte, NECK_COMMAND)) {
                handle_command();
            }
        }
        if (reply_index < NECK_FRAME_SIZE && !DL_UART_Main_isTXFIFOFull(UART0)) {
            DL_UART_Main_transmitData(UART0, reply[reply_index++]);
        }
    }
}
