import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import uart, output, sensor, text_sensor, switch, number, select, datetime, button
from esphome.const import CONF_ID

DEPENDENCIES = ["uart"]
AUTO_LOAD = ["sensor", "text_sensor", "switch", "number", "select", "datetime", "button"]
CONF_DIRECTION_OUTPUT = "direction_output"
CONF_SCAN_START = "scan_start"
CONF_SCAN_END = "scan_end"
CONF_MAX_INVERTERS = "max_inverters"
CONF_POLL_INTERVAL = "poll_interval"

anenji_ns = cg.esphome_ns.namespace("anenji")
AnenjiManager = anenji_ns.class_("AnenjiManager", cg.PollingComponent, uart.UARTDevice)

InverterRestart = anenji_ns.class_("InverterRestart", button.Button)
EcoSwitch = anenji_ns.class_("EcoSwitch", switch.Switch)

SettingNumber = anenji_ns.class_("SettingNumber", number.Number)

SettingTime = anenji_ns.class_("SettingTime", datetime.TimeEntity)
SettingSelect = anenji_ns.class_("SettingSelect", select.Select)
SettingSwitch = anenji_ns.class_("SettingSwitch", switch.Switch)

CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(AnenjiManager),
    cv.Required(CONF_DIRECTION_OUTPUT): cv.use_id(output.BinaryOutput),
    cv.Optional(CONF_SCAN_START, default=1): cv.int_range(min=1, max=247),
    cv.Optional(CONF_SCAN_END, default=6): cv.int_range(min=1, max=247),
    cv.Optional(CONF_MAX_INVERTERS, default=6): cv.int_range(min=1, max=6),
    cv.Optional(CONF_POLL_INTERVAL, default="5s"): cv.positive_time_period_milliseconds,
}).extend(cv.polling_component_schema("5s")).extend(uart.UART_DEVICE_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    await uart.register_uart_device(var, config)
    direction = await cg.get_variable(config[CONF_DIRECTION_OUTPUT])
    cg.add(var.set_direction_output(direction))
    cg.add(var.set_scan_start(config[CONF_SCAN_START]))
    cg.add(var.set_scan_end(config[CONF_SCAN_END]))
    cg.add(var.set_max_inverters(config[CONF_MAX_INVERTERS]))
    cg.add(var.set_poll_ms(config[CONF_POLL_INTERVAL].total_milliseconds))

    for slot in range(config[CONF_MAX_INVERTERS]):
        prefix = f"Inverter {slot + 1}"
        restart = await button.new_button(button.button_schema(InverterRestart)({"name": f"{prefix} Restart", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_restart"}))
        cg.add(restart.configure(var, slot))
        serial = await text_sensor.new_text_sensor(text_sensor.text_sensor_schema()({"name": f"{prefix} Serial", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_serial"}))
        cg.add(var.set_serial_sensor(slot, serial))
        addr = await sensor.new_sensor(sensor.sensor_schema(accuracy_decimals=0)({"name": f"{prefix} Modbus Address", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_address"}))
        cg.add(var.set_address_sensor(slot, addr))
        for metric, (name, unit, decimals, device_class) in enumerate([["Battery Voltage","V",1,"voltage"],["Battery Current","A",1,"current"],["Battery SOC","%",0,"battery"],["AC Output Voltage","V",1,"voltage"],["AC Generation Power","W",0,"power"],["Grid Voltage","V",1,"voltage"],["Grid Current","A",1,"current"],["Grid Power","W",0,"power"],["DC Bus Voltage","V",1,"voltage"],["Temperature 1","°C",1,"temperature"],["Temperature 2","°C",1,"temperature"],["Temperature 3","°C",1,"temperature"],["AC Energy Today","kWh",1,"energy"],["Battery Discharge Today","kWh",1,"energy"],["PV Energy Total","kWh",1,"energy"],["Load Energy Total","kWh",1,"energy"],["AC Energy Total","kWh",1,"energy"],["Battery Charging Power","W",0,"power"],["AC Charging Current","A",1,"current"],["PV Charging Current","A",1,"current"],["AC Output Power","W",0,"power"],["AC Output Apparent Power","VA",0,"apparent_power"],["AC Output Load","%",0,None],["Grid Frequency","Hz",2,"frequency"],["Battery Charge Today","kWh",1,"energy"],["PV Energy Today","kWh",1,"energy"],["Load Energy Today","kWh",1,"energy"],["Battery Charge Total","kWh",1,"energy"],["Battery Discharge Total","kWh",1,"energy"],["Grid Charging Energy Today","kWh",1,"energy"],["Load Energy From Grid Today","kWh",1,"energy"],["PV Voltage","V",1,"voltage"],["PV Current","A",1,"current"],["PV Power","W",0,"power"],["AC Output Current","A",1,"current"],["AC Output Frequency","Hz",2,"frequency"]]):
            s = await sensor.new_sensor(sensor.sensor_schema(unit_of_measurement=unit, accuracy_decimals=decimals, **({"device_class": device_class} if device_class else {}), state_class="total_increasing" if unit == "kWh" else "measurement")({"name": f"{prefix} {name}", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_metric_{metric}"}))
            cg.add(var.set_metric(slot, metric, s))

        eco = await switch.new_switch(switch.switch_schema(EcoSwitch)({"name": f"{prefix} Eco Mode", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_eco"}))
        cg.add(eco.configure(var, slot))
        cg.add(var.set_eco(slot, eco))
        for index, (reg, name, minimum, maximum, scale, unit) in enumerate([[41007,"Maximum Charging Current",0,80,10,"A"],[41008,"Solar Charging Current",0,80,10,"A"],[41009,"Grid Charging Current",0,60,10,"A"],[41013,"Charge Full Current",2,15,10,"A"],[41115,"SOC Alarm",0,100,1,"%"],[41116,"SOC Discharge Stop",0,100,1,"%"],[41117,"SOC Full",0,100,1,"%"],[41118,"Inverter to Grid SOC",0,100,1,"%"],[41119,"Grid to Inverter SOC",10,100,1,"%"],[41101,"CV Charging Voltage",18,60,10,"V"],[41102,"Float Voltage",18,60,10,"V"],[41103,"Battery Overvoltage Alarm",18,70,10,"V"],[41104,"CV Charging Time",5,900,1,"min"],[41105,"CV Recharge Voltage",18,60,10,"V"],[41106,"Inverter to Grid Voltage",18,60,10,"V"],[41107,"Grid to Inverter Voltage",18,60,10,"V"],[41108,"Battery Low Voltage Alarm",18,60,10,"V"],[41109,"Battery Delayed Shutdown Voltage",18,60,10,"V"],[41110,"Battery End of Discharge Voltage",18,60,10,"V"],[41111,"Battery Shutdown Delay",0,120,1,"s"],[41112,"Battery EOD Recovery Voltage",0,60,10,"V"],[41079,"Secondary Output Time",0,1000,1,"min"],[41080,"Secondary Output Off Voltage",18,60,10,"V"],[41081,"Secondary Output Off SOC",0,100,1,"%"],[41023,"Grid Active Power",0,3600,1,"W"],[41078,"Anti-backflow Compensation",-500,500,1,"W"],[41114,"BMS Protocol Code",0,60,1,None],[41138,"Battery Hybrid Current",0,350,10,"A"]]):
            n = await number.new_number(number.number_schema(SettingNumber, **({"unit_of_measurement": unit} if unit is not None else {}))({"mode": "BOX", "name": f"{prefix} {name}", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_number_{reg}"}), min_value=minimum, max_value=maximum, step=0.1 if unit == "V" or reg == 41138 else 1)
            cg.add(n.configure(var, slot, index))
            cg.add(var.set_setting_number(slot, index, n))
        for index, (reg, name, options, values) in enumerate([[41000,"Output Priority",["PV","Grid","Battery","Hybrid"],[0,1,2,3]],[41006,"Charging Priority",["Solar priority","Grid priority","Solar and grid","Solar only"],[0,1,2,3]],[41003,"Line Range",["UPS","APL","Generator"],[0,1,2]],[41001,"Output Voltage",["100 V","105 V","110 V","120 V"],[1000,1050,1100,1200]],[41002,"Output Frequency",["50 Hz","60 Hz"],[5000,6000]],[41113,"BMS Function",["Disabled","RS485","CAN"],[0,1,2]],[41004,"Parallel Mode",["Single","Parallel","2P0","2P1","2P2","3P1","3P2","3P3"],[0,1,2,3,4,5,6,7]],[41100,"Battery Type",["User defined","SLD","FLD","GEL","L14","L15","L16","L7","L8","L9","N7","N8","N13","N14","L10"],[0,1,2,3,4,5,6,7,8,9,10,11,12,13,14]],[41012,"Grid Mode",["Backup load","Fixed feed-in","Anti-backflow CT","Wireless meter","Wired meter","Smart outlet"],[0,1,2,3,4,5]],[41027,"Grid Standard",["None","VDE4105","IEEE1547","CEI021","VDE0126","EN50549","EN50549 SE","EN50549 DK1","EN50549 DK2","SI4777","TOR Z1","EN50549 Poland","EN50549 Czech"],[0,1,2,3,4,5,6,7,8,9,10,11,12]],[41032,"Output Phase",["0 degrees","120 degrees","180 degrees"],[0,1,2]]]):
            entity = await select.new_select(select.select_schema(SettingSelect)({"name": f"{prefix} {name}", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_select_{reg}"}), options=options)
            cg.add(entity.configure(var, slot, index))
            cg.add(var.set_setting_select(slot, index, entity))
        for index, (reg, name) in enumerate([[41011,"Mute"],[41120,"Scheduled Grid Charging"],[41127,"Scheduled Battery Discharge"],[41014,"Neutral Ground Connection"],[41022,"Battery Activation"],[41025,"Hybrid Priority"],[41031,"External CT Host"],[41091,"Output Phase Enable"]]):
            entity = await switch.new_switch(switch.switch_schema(SettingSwitch)({"name": f"{prefix} {name}", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_switch_{reg}"}))
            cg.add(entity.configure(var, slot, index))
            cg.add(var.set_setting_switch(slot, index, entity))
        for index, (reg, name) in enumerate([[41121,"Grid Charge Start 1"],[41122,"Grid Charge End 1"],[41123,"Grid Charge Start 2"],[41124,"Grid Charge End 2"],[41128,"Discharge Start 1"],[41129,"Discharge End 1"],[41130,"Discharge Start 2"],[41131,"Discharge End 2"]]):
            entity = await datetime.new_datetime(datetime.time_schema(SettingTime)({"name": f"{prefix} {name}", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_schedule_{reg}"}))
            cg.add(entity.configure(var, slot, index))
            cg.add(var.set_schedule(slot, index, entity))
        for index, reg in enumerate([40000, 40001, 41000, 41001, 41002, 41003, 41004, 41005, 41006, 41007, 41008, 41009, 41011, 41012, 41013, 41014, 41018, 41022, 41023, 41025, 41027, 41031, 41032, 41065, 41078, 41079, 41080, 41081, 41091, 41100, 41101, 41102, 41104, 41105, 41106, 41107, 41108, 41109, 41112, 41113, 41114, 41115, 41116, 41117, 41118, 41119, 41120, 41121, 41122, 41123, 41124, 41127, 41128, 41129, 41130, 41131, 41135, 41138, 41103, 41110, 41111]):
            unit = "V" if reg in [41001,41080,41101,41102,41103,41105,41106,41107,41108,41109,41110,41112] else "A" if reg in [41007,41008,41009,41013,41138] else "Hz" if reg == 41002 else None
            options = {"accuracy_decimals": 2 if reg == 41002 else 1 if unit else 0}
            if unit:
                options["unit_of_measurement"] = unit
            s = await sensor.new_sensor(sensor.sensor_schema(**options)({"name": f"{prefix} Setting {reg}", CONF_ID: f"{config[CONF_ID]}_slot_{slot}_setting_{reg}"}))
            cg.add(var.set_metric(slot, 36 + index, s))

    for index, (name, unit, decimals, device_class, state_class) in enumerate([
        ("Discovered Inverters", "", 0, None, "measurement"),
        ("Registered Inverters", "", 0, None, "measurement"),
        ("System Battery Current Sum", "A", 1, "current", "measurement"),
        ("System AC Generation Power", "W", 0, "power", "measurement"),
        ("System Grid Power", "W", 0, "power", "measurement"),
        ("System AC Energy Today", "kWh", 1, "energy", "total_increasing"),
        ("System Battery Discharge Today", "kWh", 1, "energy", "total_increasing"),
    ]):
        options = {"accuracy_decimals": decimals, "state_class": state_class}
        if unit:
            options["unit_of_measurement"] = unit
        if device_class:
            options["device_class"] = device_class
        s = await sensor.new_sensor(sensor.sensor_schema(**options)({
            "name": name, CONF_ID: f"{config[CONF_ID]}_system_{index}"
        }))
        cg.add(var.set_system_sensor(index, s))
