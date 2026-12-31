#!/usr/bin/env python3

from pathlib import Path
import sys

EMULATOR_DIR = Path(__file__).resolve().parent
sys.path.insert(0, str(EMULATOR_DIR.parent / 'src' / 'bricklib2' / 'emulator'))

from virtual_bricklet import build

build(EMULATOR_DIR, 'XMC1302_Q024x0032', [
    'ads1118.c',
    'button.c',
    'charging_slot.c',
    'communication.c',
    'evse.c',
    'iec61851.c',
    'led.c',
    'lock.c',
    'bricklib2/hal/ccu4_pwm/ccu4_pwm.c',
    'bricklib2/protocols/tfp/tfp.c',
    'bricklib2/utility/communication_callback.c',
    'bricklib2/utility/led_flicker.c',
    'bricklib2/utility/moving_average.c',
    'bricklib2/warp/contactor_check.c',
])
