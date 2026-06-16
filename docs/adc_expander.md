# ESP-Hosted ADC Expander

ADC Expander lets the host configure an ADC-capable GPIO on the co-processor and read the calibrated voltage in millivolts through the existing ESP-Hosted RPC channel.

The feature is disabled by default. Enable it on both host and slave:

- Host: `CONFIG_ESP_HOSTED_ENABLE_ADC_EXPANDER=y`
- Slave: `CONFIG_ESP_HOSTED_ENABLE_ADC_EXPANDER=y`

## Host APIs

Include `esp_hosted.h`.

```c
esp_err_t esp_hosted_cp_adc_config(const esp_hosted_cp_adc_config_t *config);
esp_err_t esp_hosted_cp_adc_read(uint32_t gpio_num, int *voltage_mv);
esp_err_t esp_hosted_cp_adc_deinit(uint32_t gpio_num);
```

The ADC configuration is GPIO-first:

```c
esp_hosted_cp_adc_config_t config = {
	.gpio_num = 1,
	.atten = H_CP_ADC_ATTEN_DB_12,
	.bitwidth = H_CP_ADC_BITWIDTH_DEFAULT,
};
```

Supported attenuation values:

- `H_CP_ADC_ATTEN_DB_0`
- `H_CP_ADC_ATTEN_DB_2_5`
- `H_CP_ADC_ATTEN_DB_6`
- `H_CP_ADC_ATTEN_DB_12`

Supported bit widths:

- `H_CP_ADC_BITWIDTH_DEFAULT`
- `H_CP_ADC_BITWIDTH_9`
- `H_CP_ADC_BITWIDTH_10`
- `H_CP_ADC_BITWIDTH_11`
- `H_CP_ADC_BITWIDTH_12`
- `H_CP_ADC_BITWIDTH_13`

## Behavior

The slave validates that the requested GPIO is an ADC pad and rejects pins already reserved for ESP-Hosted transport. ADC units are created lazily and released when no configured channel remains on that unit.

Reading or deinitializing a GPIO before it has been configured returns `ESP_ERR_INVALID_STATE`. Reconfiguring the same GPIO replaces the previous calibration handle and channel configuration.

`esp_hosted_cp_adc_read()` returns only calibrated millivolts. Raw ADC counts are not exposed.

## Example

See `examples/host_adc_expander`.
