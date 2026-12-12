// Direct3205B R4, STSPIN233. 32 MHz reset clock.
#include <ti/driverlib/dl_adc12.h>
#include <ti/driverlib/dl_gpio.h>
#include <ti/driverlib/dl_timera.h>
#include <ti/driverlib/dl_timerg.h>
#include <ti/driverlib/dl_uart_main.h>
#include "neck_link.h"

enum {
    BUS_HZ = 32000000, PERIOD = 1280, TURN = 4096,
    MOTOR_POWER = DL_GPIO_PIN_25, EN = DL_GPIO_PIN_14 | DL_GPIO_PIN_15,
    FAULT_PINS = DL_GPIO_PIN_23 | DL_GPIO_PIN_24
};
enum { OFF, PRECHARGE, WAKING, RUN, FAULT };

typedef struct {
    int center;         // ADC counts at mechanical zero
    int direction;      // sign from raw counts to increasing robot angle
    int pairs;          // signed pole pairs relative to increasing robot angle
    int phase;          // electrical rotor angle at center, one turn = 4096
    int limit;          // degrees, inside the measured stops
    int amplitude;      // maximum phase duty excursion in timer counts
    int16_t hold_cos, hold_sin; // signed pitch feedforward in PWM counts, zero disables
} Calibration;

// Both axes must be measured before either output can be armed.
static const Calibration cal[2] = {{0}, {0}};
static const int limits[2] = {NECK_PAN_LIMIT_DEG, NECK_PITCH_LIMIT_DEG};
typedef struct {
    int position, velocity, demand, ramp, drive, stalled;
} Axis;
static Axis axis[2];
static int state = OFF;
static unsigned stable;
static uint32_t ms, last_command, power_on;
static NeckParser parser;
static uint8_t reply[NECK_FRAME_SIZE];
static unsigned sent = NECK_FRAME_SIZE;
volatile uint16_t raw_angle[2];  // SWD calibration, readable with motor power off
volatile uint32_t driver_faults; // PA23 yaw, PA24 pitch. Latched until reset.

static int clamp(int x, int cap)
{
    return x > cap ? cap : (x < -cap ? -cap : x);
}

static int magnitude(int x) { return x < 0 ? -x : x; }

static bool calibrated(void)
{
    for (int i = 0; i < 2; ++i) {
        const Calibration *c = &cal[i];
        if ((c->direction != -1 && c->direction != 1) ||
            c->pairs == 0 || c->pairs < -64 || c->pairs > 64 ||
            c->phase < 0 || c->phase >= TURN ||
            c->limit <= 0 || c->limit > limits[i] ||
            c->amplitude <= 0 || c->amplitude > PERIOD / 16) return false;
        if (magnitude(c->hold_cos) + magnitude(c->hold_sin) >
            (i ? c->amplitude : 0)) return false;
        // Keep the full travel away from the analog output discontinuity.
        int margin = (c->limit + 4) * TURN / 360 + 32;
        if (c->center < margin || c->center >= TURN - margin) return false;
    }
    return true;
}

static void pwm_init(GPTIMER_Regs *timer, bool four, uint32_t mask)
{
    const DL_Timer_ClockConfig clk = {
        .clockSel = DL_TIMER_CLOCK_BUSCLK, .divideRatio = DL_TIMER_CLOCK_DIVIDE_1,
        .prescale = 0
    };
    const DL_Timer_PWMConfig cfg = {
        .period = PERIOD, .pwmMode = DL_TIMER_PWM_MODE_EDGE_ALIGN,
        .isTimerWithFourCC = four, .startTimer = DL_TIMER_STOP
    };
    DL_Timer_setClockConfig(timer, &clk);
    DL_Timer_initPWMMode(timer, &cfg);
    for (int i = 0; i < (four ? 3 : 2); ++i) {
        DL_Timer_setCaptureCompareValue(timer, PERIOD / 2, (DL_TIMER_CC_INDEX)i);
        DL_Timer_setCaptCompUpdateMethod(timer, DL_TIMER_CC_UPDATE_METHOD_ZERO_EVT,
                                        (DL_TIMER_CC_INDEX)i);
    }
    DL_Timer_setCCPDirection(timer, mask);
    DL_Timer_enableClock(timer);
}

static void adc_init(void)
{
    const DL_ADC12_ClockConfig clk = {
        .clockSel = DL_ADC12_CLOCK_SYSOSC,
        .freqRange = DL_ADC12_CLOCK_FREQ_RANGE_24_TO_32,
        .divideRatio = DL_ADC12_CLOCK_DIVIDE_1
    };
    DL_ADC12_setClockConfig(ADC1, &clk);
    DL_ADC12_initSeqSample(ADC1, DL_ADC12_REPEAT_MODE_DISABLED,
        DL_ADC12_SAMPLING_SOURCE_AUTO, DL_ADC12_TRIG_SRC_SOFTWARE,
        DL_ADC12_SEQ_START_ADDR_00, DL_ADC12_SEQ_END_ADDR_01,
        DL_ADC12_SAMP_CONV_RES_12_BIT, DL_ADC12_SAMP_CONV_DATA_FORMAT_UNSIGNED);
    for (int i = 0; i < 2; ++i) {
        DL_ADC12_configConversionMem(ADC1, (DL_ADC12_MEM_IDX)i,
            i ? DL_ADC12_INPUT_CHAN_2 : DL_ADC12_INPUT_CHAN_1,
            DL_ADC12_REFERENCE_VOLTAGE_VDDA, DL_ADC12_SAMPLE_TIMER_SOURCE_SCOMP0,
            DL_ADC12_AVERAGING_MODE_DISABLED, DL_ADC12_BURN_OUT_SOURCE_DISABLED,
            DL_ADC12_TRIGGER_MODE_AUTO_NEXT, DL_ADC12_WINDOWS_COMP_MODE_DISABLED);
    }
    DL_ADC12_setSampleTime0(ADC1, 128);
}

static bool sample(void)
{
    DL_ADC12_clearInterruptStatus(ADC1, DL_ADC12_INTERRUPT_MEM1_RESULT_LOADED);
    DL_ADC12_enableConversions(ADC1);
    DL_ADC12_startConversion(ADC1);
    for (unsigned n = 0; n < 256; ++n) {
        if (DL_ADC12_getRawInterruptStatus(ADC1, DL_ADC12_INTERRUPT_MEM1_RESULT_LOADED)) {
            raw_angle[0] = DL_ADC12_getMemResult(ADC1, DL_ADC12_MEM_IDX_0);
            raw_angle[1] = DL_ADC12_getMemResult(ADC1, DL_ADC12_MEM_IDX_1);
            return true;
        }
    }
    return false;
}

static int sine(int phase)
{
    static const int16_t quarter[65] = {
        0, 25, 50, 75, 100, 125, 150, 175, 200, 224, 249, 273,
        297, 321, 345, 369, 392, 415, 438, 460, 483, 505, 526, 548,
        569, 590, 610, 630, 650, 669, 688, 706, 724, 742, 759, 775,
        792, 807, 822, 837, 851, 865, 878, 891, 903, 915, 926, 936,
        946, 955, 964, 972, 980, 987, 993, 999, 1004, 1009, 1013, 1016,
        1019, 1021, 1023, 1024, 1024
    };
    unsigned k = ((unsigned)phase + 8u) / 16u & 255u;
    int a = quarter[(k & 64u) ? 64u - (k & 63u) : k & 63u];
    return k & 128u ? -a : a;
}

static void commutate(int i, int q)
{
    // Inverse Park with Vd = 0. Down counting PWM is high until compare.
    const Calibration *c = &cal[i];
    int theta = q ? c->phase + c->pairs * axis[i].position : 0;
    if (c->pairs < 0) q = -q;
    int u = PERIOD / 2 + q * sine(theta) / 1024;
    int v = PERIOD / 2 + q * sine(theta - 1365) / 1024;
    int w = PERIOD / 2 + q * sine(theta + 1365) / 1024;
    GPTIMER_Regs *timer = i ? TIMG0 : TIMA0;
    DL_Timer_setCaptureCompareValue(timer, u, DL_TIMER_CC_0_INDEX);
    DL_Timer_setCaptureCompareValue(timer, v, DL_TIMER_CC_1_INDEX);
    DL_Timer_setCaptureCompareValue(i ? TIMG8 : TIMA0, w,
        i ? DL_TIMER_CC_1_INDEX : DL_TIMER_CC_2_INDEX);
}

static void stop(int next)
{
    DL_GPIO_clearPins(GPIOA, EN | MOTOR_POWER);
    for (int i = 0; i < 2; ++i) {
        axis[i] = (Axis){0};
        commutate(i, 0);
    }
    stable = 0;
    state = next;
}

static bool feedback(int i)
{
    Axis *a = &axis[i];
    const Calibration *c = &cal[i];
    int pos = ((int)raw_angle[i] - c->center) * c->direction;
    int delta = pos - a->position;
    if (magnitude(pos) > (c->limit + 2) * TURN / 360 ||
        (state != OFF && magnitude(delta) > 32)) return false;
    a->velocity = (7 * a->velocity + delta * 64) / 8;
    a->position = pos;
    return true;
}

static bool control(int i)
{
    Axis *a = &axis[i];
    const Calibration *c = &cal[i];
    // Ramp in 1/64 ADC counts. Roughly 60 and 30 degrees per second.
    a->ramp += clamp(a->demand * 64 - a->ramp, i ? 22 : 44);
    int error = a->ramp / 64 - a->position;
    if (magnitude(error) > 45) {
        if (++a->stalled >= 250) return false;
    } else a->stalled = 0;
    // Mechanical angle, independent of rotor phase and pole count.
    int hold = 0;
    if (i && (c->hold_cos || c->hold_sin)) {
        hold = (c->hold_cos * sine(a->position + TURN / 4) +
                c->hold_sin * sine(a->position)) / 1024;
    }
    int q = clamp(2 * error - a->velocity / 4 + hold, c->amplitude);
    a->drive += clamp(q - a->drive, 2);
    commutate(i, a->drive);
    return true;
}

// Both pitch timers use BUSCLK. Reject a stopped counter or excessive skew.
// Sampling offsets include the time between peripheral reads.
static bool carriers_ok(void)
{
    int a = (int)DL_Timer_getTimerCount(TIMG0);
    int b = (int)DL_Timer_getTimerCount(TIMG8);
    int skew = magnitude(a - b);
    return DL_Timer_isRunning(TIMA0) && DL_Timer_isRunning(TIMG0) &&
           DL_Timer_isRunning(TIMG8) && (skew <= 32 || skew >= PERIOD - 32);
}

// EN/FAULT is open drain. Observe falling edges as well as levels: the
// driver's RC retry interval can be shorter than one control period.
static bool driver_failed(void)
{
    uint32_t low = FAULT_PINS & ~DL_GPIO_readPins(GPIOA, FAULT_PINS);
    driver_faults |= low | DL_GPIO_getRawInterruptStatus(GPIOA, FAULT_PINS);
    return driver_faults != 0;
}

static void tick(void)
{
    ++ms;
    if (state == FAULT) return;
    if (!sample()) { stop(FAULT); return; }
    if (!calibrated()) return;
    if (!carriers_ok()) { stop(FAULT); return; }
    if (!feedback(0) || !feedback(1)) {
        if (state != OFF) stop(FAULT);
        else stable = 0;
        return;
    }
    bool centered = magnitude(axis[0].position) <= 11 &&
                    magnitude(axis[1].position) <= 11;
    if (state == OFF) {
        if (!centered) stable = 0;
        else if (stable < 50) ++stable;
        return;
    }
    if (ms - last_command >= 200) { stop(FAULT); return; }
    if (state == PRECHARGE || state == WAKING) {
        if (!centered) { stop(FAULT); return; }
        if (state == PRECHARGE && ms - power_on >= 30) {
            // Both fault inputs must be low while the pull-ups are disabled.
            if (DL_GPIO_readPins(GPIOA, FAULT_PINS)) { stop(FAULT); return; }
            DL_GPIO_clearInterruptStatus(GPIOA, FAULT_PINS);
            DL_GPIO_setPins(GPIOA, EN);
            power_on = ms;
            state = WAKING;
        } else if (state == WAKING && ms - power_on >= 5) {
            if (driver_failed()) { stop(FAULT); return; }
            state = RUN;
        }
        return;
    }
    if (!control(0) || !control(1)) stop(FAULT);
}

static void receive(void)
{
    uint8_t flags = parser.bytes[5];
    int pan = (int)parser.bytes[3] - 128;
    int tilt = (int)parser.bytes[4] - 128;
    if (flags != 0 && flags != NECK_ENABLED) return;
    last_command = ms;
    if (!flags && state != FAULT && state != OFF) stop(OFF);
    if (state == OFF && flags && calibrated() && stable == 50 &&
        pan == 0 && tilt == 0) {
        DL_GPIO_setPins(GPIOA, MOTOR_POWER);
        power_on = ms;
        state = PRECHARGE;
    }
    if (state == RUN) {
        axis[0].demand = clamp(pan, cal[0].limit) * TURN / 360;
        axis[1].demand = clamp(tilt, cal[1].limit) * TURN / 360;
    }
    uint8_t status = calibrated() ? 0 : NECK_UNCALIBRATED;
    if (state == FAULT) status |= NECK_FAULT;
    else if (state == RUN) status |= NECK_ENABLED;
    else status |= stable == 50 ? NECK_NEEDS_ZERO : NECK_NEEDS_HOME;
    if (sent == NECK_FRAME_SIZE) {
        neck_encode(reply, NECK_STATUS,
            clamp(axis[0].position * 360 / TURN, NECK_PAN_LIMIT_DEG),
            clamp(axis[1].position * 360 / TURN, NECK_PITCH_LIMIT_DEG), status);
        sent = 0;
    }
}

static void init_board(void)
{
    DL_GPIO_enablePower(GPIOA);
    DL_UART_Main_reset(UART0);
    DL_UART_Main_enablePower(UART0);
    DL_ADC12_reset(ADC1);
    DL_ADC12_enablePower(ADC1);
    GPTIMER_Regs *timers[] = {TIMA0, TIMG0, TIMG8};
    for (int i = 0; i < 3; ++i) {
        DL_Timer_reset(timers[i]);
        DL_Timer_enablePower(timers[i]);
    }
    DL_Common_delayCycles(64);
    DL_GPIO_clearPins(GPIOA, EN | MOTOR_POWER);
    DL_GPIO_initDigitalOutput(IOMUX_PINCM36);
    DL_GPIO_initDigitalOutput(IOMUX_PINCM37);
    DL_GPIO_initDigitalOutput(IOMUX_PINCM55);
    DL_GPIO_enableOutput(GPIOA, EN | MOTOR_POWER);
    DL_GPIO_initDigitalInput(IOMUX_PINCM53);
    DL_GPIO_initDigitalInput(IOMUX_PINCM54);
    DL_GPIO_setUpperPinsPolarity(GPIOA,
        DL_GPIO_PIN_23_EDGE_FALL | DL_GPIO_PIN_24_EDGE_FALL);
    DL_GPIO_clearInterruptStatus(GPIOA, FAULT_PINS);
    // PA16 and PA17 remain in reset (digital buffers disabled).
    adc_init();
    pwm_init(TIMA0, true, DL_TIMER_CC0_OUTPUT | DL_TIMER_CC1_OUTPUT | DL_TIMER_CC2_OUTPUT);
    pwm_init(TIMG0, false, DL_TIMER_CC0_OUTPUT | DL_TIMER_CC1_OUTPUT);
    pwm_init(TIMG8, false, DL_TIMER_CC1_OUTPUT);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM19, IOMUX_PINCM19_PF_TIMA0_CCP0);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM20, IOMUX_PINCM20_PF_TIMA0_CCP1);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM14, IOMUX_PINCM14_PF_TIMA0_CCP2);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM34, IOMUX_PINCM34_PF_TIMG0_CCP0);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM35, IOMUX_PINCM35_PF_TIMG0_CCP1);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM47, IOMUX_PINCM47_PF_TIMG8_CCP1);
    DL_GPIO_enableOutput(GPIOA, DL_GPIO_PIN_7 | DL_GPIO_PIN_8 | DL_GPIO_PIN_9 |
        DL_GPIO_PIN_12 | DL_GPIO_PIN_13 | DL_GPIO_PIN_22);
    DL_Timer_startCounter(TIMA0);
    DL_Timer_startCounter(TIMG0);
    DL_Timer_startCounter(TIMG8);

    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM21, IOMUX_PINCM21_PF_UART0_TX);
    DL_GPIO_enableOutput(GPIOA, DL_GPIO_PIN_10);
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
        if (state == RUN && driver_failed()) stop(FAULT);
        if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) {
            tick();
            if (SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) stop(FAULT);
        }
        if (!DL_UART_Main_isRXFIFOEmpty(UART0)) {
            if (neck_receive(&parser, DL_UART_Main_receiveData(UART0), NECK_COMMAND))
                receive();
        }
        if (sent < NECK_FRAME_SIZE && !DL_UART_Main_isTXFIFOFull(UART0))
            DL_UART_Main_transmitData(UART0, reply[sent++]);
    }
}
