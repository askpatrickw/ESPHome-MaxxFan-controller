"""Switch entities: cover (on = open) and direction (on = exhaust)."""

import esphome.codegen as cg
from esphome.components import switch
import esphome.config_validation as cv
from esphome.const import CONF_DIRECTION

from . import CONF_MAXXFAN_ID, MaxxFan, maxxfan_ns

CONF_COVER = "cover"

CoverSwitch = maxxfan_ns.class_(
    "CoverSwitch", switch.Switch, cg.Parented.template(MaxxFan)
)
DirectionSwitch = maxxfan_ns.class_(
    "DirectionSwitch", switch.Switch, cg.Parented.template(MaxxFan)
)

# The hub restores and publishes the state itself, so restore_mode does not apply.
CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(CONF_MAXXFAN_ID): cv.use_id(MaxxFan),
        cv.Optional(CONF_COVER): switch.switch_schema(
            CoverSwitch, block_inverted=True, default_restore_mode="DISABLED"
        ),
        cv.Optional(CONF_DIRECTION): switch.switch_schema(
            DirectionSwitch, block_inverted=True, default_restore_mode="DISABLED"
        ),
    }
)


async def to_code(config):
    hub = await cg.get_variable(config[CONF_MAXXFAN_ID])
    for key, setter in (
        (CONF_COVER, hub.set_cover_switch),
        (CONF_DIRECTION, hub.set_direction_switch),
    ):
        if key in config:
            var = await switch.new_switch(config[key])
            cg.add(var.set_parent(hub))
            cg.add(setter(var))
