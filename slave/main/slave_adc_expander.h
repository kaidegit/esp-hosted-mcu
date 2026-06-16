/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __H_SLAVE_ADC_EXPANDER_H__
#define __H_SLAVE_ADC_EXPANDER_H__

#include "sdkconfig.h"
#include "esp_err.h"
#include "esp_hosted_rpc.pb-c.h"

#ifdef CONFIG_ESP_HOSTED_ENABLE_ADC_EXPANDER
#define H_ADC_EXPANDER_SUPPORT (1)

esp_err_t req_adc_config(Rpc *req, Rpc *resp, void *priv_data);
esp_err_t req_adc_read(Rpc *req, Rpc *resp, void *priv_data);
esp_err_t req_adc_deinit(Rpc *req, Rpc *resp, void *priv_data);

#else
#define H_ADC_EXPANDER_SUPPORT (0)
#endif

#endif
