"""MaxxFan controller component for ESPHome.

Presses the MaxxFan wall-control buttons through relays and keeps track of what
the fan should be doing, because the fan cannot report its state.
"""

import esphome.codegen as cg
from esphome import pins
from esphome.components import binary_sensor
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.helpers import fnv1a_32bit_hash

AUTO_LOAD = ["binary_sensor", "fan", "switch"]
MULTI_CONF = True

CONF_MAXXFAN_ID = "maxxfan_id"
CONF_POWER_PIN = "power_pin"
CONF_UP_PIN = "up_pin"
CONF_DOWN_PIN = "down_pin"
CONF_DIRECTION_PIN = "direction_pin"
CONF_SHARES_POWER_WITH_FAN = "shares_power_with_fan"
CONF_FAN_SUPPLY = "fan_supply"

maxxfan_ns = cg.esphome_ns.namespace("maxxfan")
MaxxFan = maxxfan_ns.class_("MaxxFan", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(MaxxFan),
        cv.Required(CONF_POWER_PIN): pins.gpio_output_pin_schema,
        cv.Required(CONF_UP_PIN): pins.gpio_output_pin_schema,
        cv.Required(CONF_DOWN_PIN): pins.gpio_output_pin_schema,
        cv.Required(CONF_DIRECTION_PIN): pins.gpio_output_pin_schema,
        cv.Optional(CONF_SHARES_POWER_WITH_FAN, default=True): cv.boolean,
        cv.Optional(CONF_FAN_SUPPLY): cv.use_id(binary_sensor.BinarySensor),
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID], fnv1a_32bit_hash(config[CONF_ID].id))
    await cg.register_component(var, config)

    cg.add(var.set_power_pin(await cg.gpio_pin_expression(config[CONF_POWER_PIN])))
    cg.add(var.set_up_pin(await cg.gpio_pin_expression(config[CONF_UP_PIN])))
    cg.add(var.set_down_pin(await cg.gpio_pin_expression(config[CONF_DOWN_PIN])))
    cg.add(
        var.set_direction_pin(await cg.gpio_pin_expression(config[CONF_DIRECTION_PIN]))
    )
    cg.add(var.set_shares_power_with_fan(config[CONF_SHARES_POWER_WITH_FAN]))
    if CONF_FAN_SUPPLY in config:
        cg.add(var.set_fan_supply(await cg.get_variable(config[CONF_FAN_SUPPLY])))
