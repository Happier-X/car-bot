// Direct3205B yaw, STSPIN233. 32 MHz reset clock.
#include <ti/driverlib/dl_adc12.h>
#include <ti/driverlib/dl_gpio.h>
#include <ti/driverlib/dl_timera.h>
#include <ti/driverlib/dl_uart_main.h>
#include "yaw_control.h"

enum {
    BUS_HZ = 32000000,
    MOTOR_POWER = DL_GPIO_PIN_25, EN = DL_GPIO_PIN_14,
    FAULT_PINS = DL_GPIO_PIN_23
};
// Deliberately invalid until yaw calibration has been measured on this unit.
static const Calibration cal = {0};
typedef struct {
    int position, velocity, demand, ramp, drive, stalled;
} Axis;
static Axis axis;
static int state = OFF;
static unsigned stable;
static uint32_t ms, last_command, power_on;
static NeckParser parser;
static uint8_t reply[NECK_FRAME_SIZE];
static unsigned sent = NECK_FRAME_SIZE;
volatile uint16_t raw_angle;  // SWD calibration, readable with motor power off
volatile uint32_t driver_faults; // PA23 yaw. Latched until reset.

static void pwm_init(void)
{
    GPTIMER_Regs *timer = TIMA0;
    const DL_Timer_ClockConfig clk = {
        .clockSel = DL_TIMER_CLOCK_BUSCLK, .divideRatio = DL_TIMER_CLOCK_DIVIDE_1,
        .prescale = 0
    };
    const DL_Timer_PWMConfig cfg = {
        .period = PERIOD, .pwmMode = DL_TIMER_PWM_MODE_EDGE_ALIGN,
        .isTimerWithFourCC = true, .startTimer = DL_TIMER_STOP
    };
    DL_Timer_setClockConfig(timer, &clk);
    DL_Timer_initPWMMode(timer, &cfg);
    for (int i = 0; i < 3; ++i) {
        DL_Timer_setCaptureCompareValue(timer, PERIOD / 2, (DL_TIMER_CC_INDEX)i);
        DL_Timer_setCaptCompUpdateMethod(timer, DL_TIMER_CC_UPDATE_METHOD_ZERO_EVT,
                                        (DL_TIMER_CC_INDEX)i);
    }
    DL_Timer_setCCPDirection(timer, DL_TIMER_CC0_OUTPUT | DL_TIMER_CC1_OUTPUT | DL_TIMER_CC2_OUTPUT);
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
    DL_ADC12_initSingleSample(ADC1, DL_ADC12_REPEAT_MODE_DISABLED,
        DL_ADC12_SAMPLING_SOURCE_AUTO, DL_ADC12_TRIG_SRC_SOFTWARE,
        DL_ADC12_SAMP_CONV_RES_12_BIT, DL_ADC12_SAMP_CONV_DATA_FORMAT_UNSIGNED);
    DL_ADC12_configConversionMem(ADC1, DL_ADC12_MEM_IDX_0, DL_ADC12_INPUT_CHAN_1,
        DL_ADC12_REFERENCE_VOLTAGE_VDDA, DL_ADC12_SAMPLE_TIMER_SOURCE_SCOMP0,
        DL_ADC12_AVERAGING_MODE_DISABLED, DL_ADC12_BURN_OUT_SOURCE_DISABLED,
        DL_ADC12_TRIGGER_MODE_AUTO_NEXT, DL_ADC12_WINDOWS_COMP_MODE_DISABLED);
    DL_ADC12_setSampleTime0(ADC1, 128);
}

static bool sample(void)
{
    DL_ADC12_clearInterruptStatus(ADC1, DL_ADC12_INTERRUPT_MEM0_RESULT_LOADED);
    DL_ADC12_enableConversions(ADC1);
    DL_ADC12_startConversion(ADC1);
    for (unsigned n = 0; n < 256; ++n) {
        if (DL_ADC12_getRawInterruptStatus(ADC1, DL_ADC12_INTERRUPT_MEM0_RESULT_LOADED)) {
            raw_angle = DL_ADC12_getMemResult(ADC1, DL_ADC12_MEM_IDX_0);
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

static void commutate(int q)
{
    // Inverse Park with Vd = 0. Down counting PWM is high until compare.
    const Calibration *c = &cal;
    int theta = q ? c->phase + c->pairs * axis.position : 0;
    if (c->pairs < 0) q = -q;
    int u = PERIOD / 2 + q * sine(theta) / 1024;
    int v = PERIOD / 2 + q * sine(theta - 1365) / 1024;
    int w = PERIOD / 2 + q * sine(theta + 1365) / 1024;
    DL_Timer_setCaptureCompareValue(TIMA0, u, DL_TIMER_CC_0_INDEX);
    DL_Timer_setCaptureCompareValue(TIMA0, v, DL_TIMER_CC_1_INDEX);
    DL_Timer_setCaptureCompareValue(TIMA0, w, DL_TIMER_CC_2_INDEX);
}

static void stop(int next)
{
    DL_GPIO_clearPins(GPIOA, EN | MOTOR_POWER);
    axis = (Axis){0};
    commutate(0);
    stable = 0;
    state = next;
}

static bool feedback(void)
{
    Axis *a = &axis;
    const Calibration *c = &cal;
    int pos = ((int)raw_angle - c->center) * c->direction;
    int delta = pos - a->position;
    if (magnitude(pos) > (c->limit + 2) * TURN / 360 ||
        (state != OFF && magnitude(delta) > 32)) return false;
    a->velocity = (7 * a->velocity + delta * 64) / 8;
    a->position = pos;
    return true;
}

static bool control(void)
{
    Axis *a = &axis;
    const Calibration *c = &cal;
    // Ramp in 1/64 ADC counts. Roughly 60 degrees per second.
    a->ramp += clamp(a->demand * 64 - a->ramp, 44);
    int error = a->ramp / 64 - a->position;
    if (magnitude(error) > 45) {
        if (++a->stalled >= 250) return false;
    } else a->stalled = 0;
    int q = clamp(2 * error - a->velocity / 4, c->amplitude);
    a->drive += clamp(q - a->drive, 2);
    commutate(a->drive);
    return true;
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
    if (!calibrated(&cal)) return;
    if (!DL_Timer_isRunning(TIMA0)) { stop(FAULT); return; }
    if (!feedback()) {
        if (state != OFF) stop(FAULT);
        else stable = 0;
        return;
    }
    bool centered = magnitude(axis.position) <= 11;
    if (state == OFF) {
        if (!centered) stable = 0;
        else if (stable < 50) ++stable;
        return;
    }
    if (ms - last_command >= 200) { stop(FAULT); return; }
    if (state == PRECHARGE || state == WAKING) {
        if (!centered) { stop(FAULT); return; }
        if (state == PRECHARGE && ms - power_on >= 30) {
            // The fault input must be low before enabling the pull-up.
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
    if (!control()) stop(FAULT);
}

static void receive(void)
{
    uint8_t flags = parser.bytes[5];
    int pan = (int)parser.bytes[3] - 128;
    if (flags != 0 && flags != NECK_ENABLED) return;
    last_command = ms;
    if (!flags && state != FAULT && state != OFF) stop(OFF);
    if (yaw_can_arm(state, &cal, stable, parser.bytes)) {
        DL_GPIO_setPins(GPIOA, MOTOR_POWER);
        power_on = ms;
        state = PRECHARGE;
    }
    if (state == RUN) {
        axis.demand = clamp(pan, cal.limit) * TURN / 360;
    }
    if (sent == NECK_FRAME_SIZE) {
        yaw_status(reply, state, &cal, stable, axis.position);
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
    DL_Timer_reset(TIMA0);
    DL_Timer_enablePower(TIMA0);
    DL_Common_delayCycles(64);
    DL_GPIO_clearPins(GPIOA, EN | MOTOR_POWER);
    DL_GPIO_initDigitalOutput(IOMUX_PINCM36);
    DL_GPIO_initDigitalOutput(IOMUX_PINCM55);
    DL_GPIO_enableOutput(GPIOA, EN | MOTOR_POWER);
    DL_GPIO_initDigitalInput(IOMUX_PINCM53);
    DL_GPIO_setUpperPinsPolarity(GPIOA,
        DL_GPIO_PIN_23_EDGE_FALL);
    DL_GPIO_clearInterruptStatus(GPIOA, FAULT_PINS);
    // PA16 remains in reset (digital buffers disabled).
    adc_init();
    pwm_init();
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM19, IOMUX_PINCM19_PF_TIMA0_CCP0);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM20, IOMUX_PINCM20_PF_TIMA0_CCP1);
    DL_GPIO_initPeripheralOutputFunction(IOMUX_PINCM14, IOMUX_PINCM14_PF_TIMA0_CCP2);
    DL_GPIO_enableOutput(GPIOA, DL_GPIO_PIN_7 | DL_GPIO_PIN_8 | DL_GPIO_PIN_9);
    DL_Timer_startCounter(TIMA0);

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
