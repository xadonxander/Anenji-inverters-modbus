# Home Assistant dashboard installation

First complete the [ESPHome setup](../README.md). Tested with ANJ-3600W-LVP-WIFI only; other models may work but are untested.

## 1. Install dependencies

The dashboard uses two custom Lovelace cards: **ApexCharts Card** (`custom:apexcharts-card`) and **TabDeck Card** (`custom:tabdeck-card`). Install them through HACS if available in your catalog, or follow their upstream manual installation instructions. Confirm their JavaScript resources are registered as modules in Settings > Dashboards > Resources (advanced mode may be required). Refresh the browser. The legacy `www/anenji-setting-row.js` is not referenced by the current dashboard and is not required.

## 2. Check entity IDs

Open Developer tools > States and find your inverter entities. The supplied YAML expects the prefix `garage_anenji_inverter_manager_`. If your ESPHome device has a different name or Home Assistant assigned different entity IDs, download dashboard.yaml and replace the prefix throughout using a text editor. Verify the actual entity IDs, including the serial entity domain. Apply corresponding changes to optional template-sensors.yaml and friendly-names.yaml if using them.

## 3. Import the dashboard

1. Download [dashboard.yaml](dashboard.yaml) using GitHub's Raw or download option.
2. In Home Assistant go to Settings > Dashboards > Add dashboard. Create a new dashboard named ANENJI Inverters.
3. Open the new dashboard, enter edit mode, and open the three-dot menu > Raw configuration editor.
4. Replace the entire raw configuration with the contents of dashboard.yaml and save.
5. Exit edit mode and refresh the page. Check the Overview and settings views. Unavailable inverter slots are intended to be hidden.

## 4. Using settings

Select a setting to open its configuration tab and explanatory text. The component supports setting writes, schedules and restart controls. Verify the selected inverter and readback before changing settings. Restart can interrupt output; do not use it casually. Do not write settings on untested inverter models.

## 5. Optional power and energy sensors

[template-sensors.yaml](template-sensors.yaml) provides system solar power, AC output power and estimated battery net power. Merge its template list into your existing configuration.yaml template section, or include it as a Home Assistant package. Do not duplicate the top-level template key. Verify entity IDs and check configuration before restarting.

Battery net power is estimated from signed battery current times voltage (positive discharge), not an independent BMS measurement. Grid line power is not verified utility-meter import/export. For the Energy dashboard, select validated cumulative kWh sensors, checking direction and avoiding double counting shared totals. Power sensors in W are not energy counters; use an Integral helper if a suitable cumulative energy sensor is unavailable.

## Troubleshooting

- Custom element does not exist: verify both custom cards and their resources, then refresh the browser.
- Entity not found: check actual entity IDs and the prefix in the imported YAML.
- No inverter data: check ESPHome logs, connectivity and serial discovery.
- Settings not updating: verify the device is online and the write/readback in ESPHome logs.
