/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __ESP_HOSTED_CP_ADC_H__
#define __ESP_HOSTED_CP_ADC_H__

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
	H_CP_ADC_ATTEN_DB_0 = 0,
	H_CP_ADC_ATTEN_DB_2_5 = 1,
	H_CP_ADC_ATTEN_DB_6 = 2,
	H_CP_ADC_ATTEN_DB_12 = 3,
} esp_hosted_cp_adc_atten_t;

typedef enum {
	H_CP_ADC_BITWIDTH_DEFAULT = 0,
	H_CP_ADC_BITWIDTH_9 = 9,
	H_CP_ADC_BITWIDTH_10 = 10,
	H_CP_ADC_BITWIDTH_11 = 11,
	H_CP_ADC_BITWIDTH_12 = 12,
	H_CP_ADC_BITWIDTH_13 = 13,
} esp_hosted_cp_adc_bitwidth_t;

typedef struct {
	uint32_t gpio_num;
	esp_hosted_cp_adc_atten_t atten;
	esp_hosted_cp_adc_bitwidth_t bitwidth;
} esp_hosted_cp_adc_config_t;

esp_err_t esp_hosted_cp_adc_config(const esp_hosted_cp_adc_config_t *config);
esp_err_t esp_hosted_cp_adc_read(uint32_t gpio_num, int *voltage_mv);
esp_err_t esp_hosted_cp_adc_deinit(uint32_t gpio_num);

#ifdef __cplusplus
}
#endif

#endif /* __ESP_HOSTED_CP_ADC_H__ */
