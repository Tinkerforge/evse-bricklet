use std::ptr::addr_of_mut;
use virtual_bricklet::car::{self, Car};
use virtual_bricklet::esp_part::prelude::*;
use virtual_bricklet::Hardware;

const IEC61851_STATE_C: u8 = 2;
const IEC61851_STATE_D: u8 = 3;

#[repr(C)]
struct HardwareInputs {
    cp_resistance: u32,
    button_pressed: bool,
    contactor_aux: u8,
}

#[repr(C)]
#[derive(Default)]
struct HardwareState {
    cp_duty_cycle: u16,
    iec61851_state: u8,
    contactor: bool,
    led_state: u8,
}

extern "C" {
    static mut hardware: HardwareInputs;

    fn sim_get_state(state: *mut HardwareState);
}

fn inputs() -> &'static mut HardwareInputs {
    unsafe { &mut *addr_of_mut!(hardware) }
}

fn get_state() -> HardwareState {
    let mut state = HardwareState::default();
    unsafe { sim_get_state(&mut state) };
    state
}

#[derive(Default)]
struct Evse {
    car: Car,
}

impl Hardware for Evse {
    const NAME: &'static str = "evse";
    const UID: u32 = 7_595_486; // EVSE

    fn hardware_version(&self) -> [u8; 3] {
        [1, 5, 0]
    }

    fn power_on(&mut self) {
        inputs().cp_resistance = car::DISCONNECTED;
    }

    fn input(&mut self, input: &str) {
        let Some((name, value)) = set_value(input) else {
            return;
        };

        let inputs = inputs();

        match name {
            "cp-resistance" => inputs.cp_resistance = value as u32,
            "button" => inputs.button_pressed = value != 0.0,
            "contactor-aux-0" => inputs.contactor_aux = value as u8,
            _ => self.car.input(name, value),
        }
    }

    fn state(&self, state: State) -> State {
        let inputs = inputs();
        let evse = get_state();
        let iec61851_state = b"ABCDF"
            .get(evse.iec61851_state as usize)
            .map_or('?', |state| *state as char);

        let is_charging = evse.contactor
            && (evse.iec61851_state == IEC61851_STATE_C || evse.iec61851_state == IEC61851_STATE_D);

        // The energy meter is connected to the RS485 Bricklet.
        let current = if is_charging {
            self.car.currents(3, evse.cp_duty_cycle)[0]
        } else {
            0.0
        };

        let state = state
            .set("cp-resistance", inputs.cp_resistance)
            .set("button", inputs.button_pressed as u8)
            .set("contactor-aux-0", inputs.contactor_aux)
            .set("iec61851-state", iec61851_state)
            .set("cp-duty-cycle", evse.cp_duty_cycle)
            .set("contactor", evse.contactor as u8)
            .set("phases", 3)
            .set("led-state", evse.led_state)
            .set("load-current", (current * 1000.0) as u32);

        self.car.state(state)
    }
}

virtual_bricklet::export_bricklet!(Evse);
