"""Fan entity: power and speed."""

import esphome.codegen as cg
from esphome.components import fan
import esphome.config_validation as cv

from . import CONF_MAXXFAN_ID, MaxxFan, maxxfan_ns

MaxxFanFan = maxxfan_ns.class_("MaxxFanFan", fan.Fan, cg.Parented.template(MaxxFan))

CONFIG_SCHEMA = fan.fan_schema(MaxxFanFan).extend(
    {cv.GenerateID(CONF_MAXXFAN_ID): cv.use_id(MaxxFan)}
)


async def to_code(config):
    var = await fan.new_fan(config)
    hub = await cg.get_variable(config[CONF_MAXXFAN_ID])
    cg.add(var.set_parent(hub))
    cg.add(hub.set_fan(var))
