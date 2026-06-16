/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_hosted.h"

static const char *TAG = "adc_expander_example";

#define SLAVE_ADC_GPIO CONFIG_EXAMPLE_ADC_EXPANDER_GPIO

void app_main(void)
{
	esp_err_t ret;
	esp_hosted_cp_adc_config_t adc_config = {
		.gpio_num = SLAVE_ADC_GPIO,
		.atten = H_CP_ADC_ATTEN_DB_12,
		.bitwidth = H_CP_ADC_BITWIDTH_DEFAULT,
	};

	ret = esp_hosted_init();
	if (ret != ESP_OK) {
		ESP_LOGE(TAG, "ESP-Hosted init failed: %s", esp_err_to_name(ret));
		return;
	}

	ret = esp_hosted_connect_to_slave();
	if (ret != ESP_OK) {
		ESP_LOGE(TAG, "Connect to slave failed: %s", esp_err_to_name(ret));
		goto cleanup;
	}

	ret = esp_hosted_cp_adc_config(&adc_config);
	if (ret != ESP_OK) {
		ESP_LOGE(TAG, "ADC config for GPIO %d failed: %s", SLAVE_ADC_GPIO, esp_err_to_name(ret));
		goto cleanup;
	}

	for (int i = 0; i < 10; i++) {
		int voltage_mv = 0;

		ret = esp_hosted_cp_adc_read(SLAVE_ADC_GPIO, &voltage_mv);
		if (ret != ESP_OK) {
			ESP_LOGE(TAG, "ADC read for GPIO %d failed: %s", SLAVE_ADC_GPIO, esp_err_to_name(ret));
			break;
		}

		ESP_LOGI(TAG, "GPIO %d voltage: %d mV", SLAVE_ADC_GPIO, voltage_mv);
		vTaskDelay(pdMS_TO_TICKS(1000));
	}

	ret = esp_hosted_cp_adc_deinit(SLAVE_ADC_GPIO);
	if (ret != ESP_OK) {
		ESP_LOGW(TAG, "ADC deinit for GPIO %d failed: %s", SLAVE_ADC_GPIO, esp_err_to_name(ret));
	}

cleanup:
	esp_hosted_deinit();
}
