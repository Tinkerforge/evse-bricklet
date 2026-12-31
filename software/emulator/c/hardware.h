#pragma once

#include <stdint.h>
#include <stdbool.h>

enum {
	SIM_AUX_REAL,
	SIM_AUX_OPEN,
	SIM_AUX_CLOSED
};

typedef struct {
	uint32_t cp_resistance;
	bool button_pressed;
	uint8_t contactor_aux;
} Hardware;

typedef struct {
	uint16_t cp_duty_cycle;
	uint8_t iec61851_state;
	bool contactor;
	uint8_t led_state;
} HardwareState;

extern Hardware hardware;
