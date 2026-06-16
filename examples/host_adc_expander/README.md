# ESP-Hosted ADC Expander Example

This example demonstrates how to configure an ADC-capable GPIO on the slave co-processor and read calibrated voltage in millivolts from the host MCU.

## Feature Switch

Enable ADC Expander on both host and slave with `CONFIG_ESP_HOSTED_ENABLE_ADC_EXPANDER`.

On the slave, run `idf.py menuconfig` and enable:

```text
(Top) ->
    Example Configuration ->
        [*] Enable ADC Expander support (host can read slave ADC GPIOs)
```

The host example enables the host-side option in `sdkconfig.defaults`.

## Build and Flash

1. Build and flash the slave firmware with ADC Expander enabled.
2. Set the host target, for example `idf.py set-target esp32p4`.
3. Build and flash the host example:

```sh
idf.py -p <host_port> build flash monitor
```

The default slave ADC GPIO is configured by `CONFIG_EXAMPLE_ADC_EXPANDER_GPIO` and defaults to GPIO1. Change it with `idf.py menuconfig` if your co-processor board exposes a different ADC-capable GPIO.
