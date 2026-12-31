#include "sim.h"
#include "hardware.h"

#include <string.h>

#include "configs/config.h"
#include "configs/config_ads1118.h"
#include "configs/config_contactor_check.h"
#include "configs/config_evse.h"

#include "xmc_gpio.h"

#include "bricklib2/hal/spi_fifo/spi_fifo.h"
#include "bricklib2/hal/system_timer/system_timer.h"
#include "bricklib2/warp/contactor_check.h"

#include "ads1118.h"
#include "button.h"
#include "charging_slot.h"
#include "communication.h"
#include "evse.h"
#include "iec61851.h"
#include "led.h"
#include "lock.h"

#define ADS1118_INPUT_MASK      (0b111 << 12)
#define ADS1118_TEMPERATURE_BIT (1 << 4)

SIM_PERSISTENT Hardware hardware;

static uint16_t ads1118_config;

static void sim_update_pins(void) {
	const bool contactor   = XMC_GPIO_GetInput(EVSE_CONTACTOR_PIN);
	const bool mains_level = (sim.time_ms / 10) % 2; // 50 Hz

	bool aux_closed = contactor;
	if(hardware.contactor_aux != SIM_AUX_REAL) {
		aux_closed = hardware.contactor_aux == SIM_AUX_CLOSED;
	}

	sim_gpio_drive(EVSE_CONFIG_JUMPER_PIN1, false); // 32 A
	sim_gpio_drive(EVSE_INPUT_GP_PIN,       hardware.button_pressed);
	sim_gpio_drive(CONTACTOR_CHECK_AC1_PIN, mains_level);
	sim_gpio_drive(CONTACTOR_CHECK_AC2_PIN, mains_level && aux_closed);
	sim_gpio_drive(ADS1118_MISO_PORT, ADS1118_MISO_PIN, false); // Data is always ready
}

// ADS1118, hardware version 1.5

static uint16_t sim_get_cp_value(void) {
	const int32_t diode_drop   = 650;
	const int32_t mv_low       = -12090;
	const int32_t resistance   = (int32_t)hardware.cp_resistance;
	const int32_t duty_cycle   = evse_get_cp_duty_cycle();

	int32_t mv_high = 12000;
	if(hardware.cp_resistance != UINT32_MAX) {
		mv_high = (910 * diode_drop + resistance * mv_high) / (910 + resistance);
	}

	// The PWM is smoothed before it is measured.
	const int32_t mv = mv_low + (mv_high - mv_low) * duty_cycle / 1000;
	const int32_t value = 6574 + (mv + 12000) * (31643 - 6574) / 24000;

	return value > 0 ? value : 0;
}

static uint16_t sim_get_ads1118_value(void) {
	if(ads1118_config & ADS1118_TEMPERATURE_BIT) {
		return (25 * 32) << 2; // 25 degree C
	}

	if((ads1118_config & ADS1118_INPUT_MASK) == ADS1118_CONFIG_INP_IS_IN2_AND_INN_IS_IN3) {
		return 901 * 8; // PP with 220 ohm = 32 A
	}

	return sim_get_cp_value();
}

void spi_fifo_init(SPIFifo *spi_fifo) {
	(void)spi_fifo;
}

bool spi_fifo_coop_transceive(SPIFifo *spi_fifo, const uint16_t length, const uint8_t *mosi, uint8_t *miso) {
	(void)spi_fifo;
	(void)length;

	// The answer is the result for the previous configuration.
	const uint16_t value = sim_get_ads1118_value();
	miso[0] = value >> 8;
	miso[1] = value & 0xFF;

	ads1118_config = (mosi[0] << 8) | mosi[1];

	return true;
}

// Time of the conversions, see ads1118_task_tick
uint32_t sim_get_task_interval(void) {
	return XMC_GPIO_GetInput(EVSE_RELAY_PIN) ? 32 : 250;
}

// Same order as in main.c

void sim_init(void) {
	sim_update_pins();

	communication_init();
	evse_init();
	charging_slot_init();
	ads1118_init();
	iec61851_init();
	lock_init();
	contactor_check_init();
	led_init();
	button_init();
}

void sim_tick(void) {
	sim_update_pins();

	communication_tick();
	evse_tick();
	// The firmware divides by the duty cycle. This is only allowed on the real hardware.
	if(evse_get_cp_duty_cycle() != 0) {
		ads1118_tick();
	}
	contactor_check_tick();
	led_tick();
	button_tick();
	charging_slot_tick();
}

void sim_get_state(HardwareState *state) {
	state->iec61851_state = iec61851.state;
	state->cp_duty_cycle  = evse_get_cp_duty_cycle();
	state->contactor      = XMC_GPIO_GetInput(EVSE_CONTACTOR_PIN);
	state->led_state      = led.state;
}
