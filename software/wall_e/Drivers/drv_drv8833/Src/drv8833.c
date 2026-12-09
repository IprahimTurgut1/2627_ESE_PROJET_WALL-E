#include "drv8833.h"

void drv8833_init(drv8833_t *dev)
{
    for (uint8_t ch = 0; ch < 4; ch++) {
        dev->set_pwm(ch, 0);
    }
    dev->set_sleep(false);
}

void drv8833_enable(drv8833_t *dev, bool on)
{
    if (!on) {
        for (uint8_t ch = 0; ch < 4; ch++) {
            dev->set_pwm(ch, 0);
        }
    }
    dev->set_sleep(on);
}

void drv8833_set(drv8833_t *dev, drv8833_motor_t motor, int32_t duty)
{
    if (duty > 1000)  duty = 1000;
    if (duty < -1000) duty = -1000;

    uint32_t mag = (uint32_t)(duty >= 0 ? duty : -duty) * dev->period / 1000u;
    uint8_t in1 = (motor == DRV8833_MOTOR_A) ? 0 : 2;
    uint8_t in2 = in1 + 1;

    dev->set_pwm(in1, duty > 0 ? mag : 0);
    dev->set_pwm(in2, duty < 0 ? mag : 0);
}

bool drv8833_fault(drv8833_t *dev)
{
    return dev->read_fault();
}
