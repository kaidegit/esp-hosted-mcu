/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "slave_adc_expander.h"

#if H_ADC_EXPANDER_SUPPORT

#include "slave_control.h"
#include "slave_transport_gpio_pin_guard.h"
#include "esp_log.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali_scheme.h"
#include "soc/soc_caps.h"

static const char *TAG = "slave_adc_expander";

typedef enum {
	ADC_CALI_SCHEME_NONE = 0,
	ADC_CALI_SCHEME_CURVE,
	ADC_CALI_SCHEME_LINE,
} slave_adc_cali_scheme_t;

typedef struct {
	bool configured;
	adc_unit_t unit;
	adc_channel_t channel;
	adc_oneshot_chan_cfg_t channel_config;
	adc_cali_handle_t cali_handle;
	slave_adc_cali_scheme_t cali_scheme;
} slave_adc_gpio_entry_t;

typedef struct {
	adc_oneshot_unit_handle_t handle;
	uint32_t channel_count;
} slave_adc_unit_entry_t;

static slave_adc_gpio_entry_t s_gpio_entries[GPIO_NUM_MAX];
static slave_adc_unit_entry_t s_unit_entries[SOC_ADC_PERIPH_NUM];

static esp_err_t map_rpc_atten(RpcAdcAtten rpc_atten, adc_atten_t *atten)
{
	switch (rpc_atten) {
	case RPC__ADC_ATTEN__ADC_ATTEN_DB_0:
		*atten = ADC_ATTEN_DB_0;
		return ESP_OK;
	case RPC__ADC_ATTEN__ADC_ATTEN_DB_2_5:
		*atten = ADC_ATTEN_DB_2_5;
		return ESP_OK;
	case RPC__ADC_ATTEN__ADC_ATTEN_DB_6:
		*atten = ADC_ATTEN_DB_6;
		return ESP_OK;
	case RPC__ADC_ATTEN__ADC_ATTEN_DB_12:
		*atten = ADC_ATTEN_DB_12;
		return ESP_OK;
	default:
		return ESP_ERR_INVALID_ARG;
	}
}

static esp_err_t map_rpc_bitwidth(uint32_t rpc_bitwidth, adc_bitwidth_t *bitwidth)
{
	switch (rpc_bitwidth) {
	case ADC_BITWIDTH_DEFAULT:
	case ADC_BITWIDTH_9:
	case ADC_BITWIDTH_10:
	case ADC_BITWIDTH_11:
	case ADC_BITWIDTH_12:
	case ADC_BITWIDTH_13:
		*bitwidth = (adc_bitwidth_t)rpc_bitwidth;
		return ESP_OK;
	default:
		return ESP_ERR_INVALID_ARG;
	}
}

static esp_err_t ensure_unit(adc_unit_t unit)
{
	if (unit < 0 || unit >= SOC_ADC_PERIPH_NUM) {
		return ESP_ERR_INVALID_ARG;
	}

	if (s_unit_entries[unit].handle) {
		return ESP_OK;
	}

	adc_oneshot_unit_init_cfg_t unit_config = {
		.unit_id = unit,
		.ulp_mode = ADC_ULP_MODE_DISABLE,
	};

	return adc_oneshot_new_unit(&unit_config, &s_unit_entries[unit].handle);
}

static void delete_empty_unit(adc_unit_t unit)
{
	if (unit >= 0 && unit < SOC_ADC_PERIPH_NUM &&
			s_unit_entries[unit].channel_count == 0 &&
			s_unit_entries[unit].handle) {
		adc_oneshot_del_unit(s_unit_entries[unit].handle);
		s_unit_entries[unit].handle = NULL;
	}
}

static void delete_cali_handle(adc_cali_handle_t handle, slave_adc_cali_scheme_t scheme)
{
	if (!handle) {
		return;
	}

	switch (scheme) {
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
	case ADC_CALI_SCHEME_CURVE:
		adc_cali_delete_scheme_curve_fitting(handle);
		break;
#endif
#if ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
	case ADC_CALI_SCHEME_LINE:
		adc_cali_delete_scheme_line_fitting(handle);
		break;
#endif
	default:
		break;
	}
}

static esp_err_t create_cali_handle(adc_unit_t unit, adc_channel_t channel,
		adc_atten_t atten, adc_bitwidth_t bitwidth,
		adc_cali_handle_t *handle, slave_adc_cali_scheme_t *scheme)
{
	*handle = NULL;
	*scheme = ADC_CALI_SCHEME_NONE;

#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
	adc_cali_curve_fitting_config_t cali_config = {
		.unit_id = unit,
		.chan = channel,
		.atten = atten,
		.bitwidth = bitwidth,
	};
	esp_err_t ret = adc_cali_create_scheme_curve_fitting(&cali_config, handle);
	if (ret == ESP_OK) {
		*scheme = ADC_CALI_SCHEME_CURVE;
	}
	return ret;
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
	adc_cali_line_fitting_config_t cali_config = {
		.unit_id = unit,
		.atten = atten,
		.bitwidth = bitwidth,
	};
	esp_err_t ret = adc_cali_create_scheme_line_fitting(&cali_config, handle);
	if (ret == ESP_OK) {
		*scheme = ADC_CALI_SCHEME_LINE;
	}
	return ret;
#else
	return ESP_ERR_NOT_SUPPORTED;
#endif
}

static void clear_gpio_entry(gpio_num_t gpio_num)
{
	slave_adc_gpio_entry_t *entry = &s_gpio_entries[gpio_num];

	if (!entry->configured) {
		return;
	}

	delete_cali_handle(entry->cali_handle, entry->cali_scheme);
	entry->cali_handle = NULL;
	entry->cali_scheme = ADC_CALI_SCHEME_NONE;

	if (entry->unit >= 0 && entry->unit < SOC_ADC_PERIPH_NUM &&
			s_unit_entries[entry->unit].channel_count > 0) {
		s_unit_entries[entry->unit].channel_count--;
		if (s_unit_entries[entry->unit].channel_count == 0 &&
				s_unit_entries[entry->unit].handle) {
			adc_oneshot_del_unit(s_unit_entries[entry->unit].handle);
			s_unit_entries[entry->unit].handle = NULL;
		}
	}

	entry->configured = false;
}

esp_err_t req_adc_config(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespAdcConfig, resp_adc_config,
			RpcReqAdcConfig, req_adc_config,
			rpc__resp__adc_config__init);

	if (!req_payload->config) {
		resp_payload->resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}

	gpio_num_t gpio_num = (gpio_num_t)req_payload->config->gpio_num;
	if (!transport_gpio_pin_guard_is_eligible(gpio_num)) {
		ESP_LOGE(TAG, "GPIO pin %d is reserved by transport", gpio_num);
		resp_payload->resp = ESP_ERR_INVALID_ARG;
		return ESP_OK;
	}

	adc_unit_t unit;
	adc_channel_t channel;
	esp_err_t ret = adc_oneshot_io_to_channel(gpio_num, &unit, &channel);
	if (ret != ESP_OK) {
		resp_payload->resp = ret;
		return ESP_OK;
	}

	adc_atten_t atten;
	adc_bitwidth_t bitwidth;
	ret = map_rpc_atten(req_payload->config->atten, &atten);
	if (ret != ESP_OK) {
		resp_payload->resp = ret;
		return ESP_OK;
	}
	ret = map_rpc_bitwidth(req_payload->config->bitwidth, &bitwidth);
	if (ret != ESP_OK) {
		resp_payload->resp = ret;
		return ESP_OK;
	}

	clear_gpio_entry(gpio_num);

	ret = ensure_unit(unit);
	if (ret != ESP_OK) {
		resp_payload->resp = ret;
		return ESP_OK;
	}

	adc_cali_handle_t new_cali_handle = NULL;
	slave_adc_cali_scheme_t new_cali_scheme = ADC_CALI_SCHEME_NONE;
	ret = create_cali_handle(unit, channel, atten, bitwidth, &new_cali_handle, &new_cali_scheme);
	if (ret != ESP_OK) {
		delete_empty_unit(unit);
		resp_payload->resp = ret;
		return ESP_OK;
	}

	adc_oneshot_chan_cfg_t channel_config = {
		.atten = atten,
		.bitwidth = bitwidth,
	};
	ret = adc_oneshot_config_channel(s_unit_entries[unit].handle, channel, &channel_config);
	if (ret != ESP_OK) {
		delete_cali_handle(new_cali_handle, new_cali_scheme);
		delete_empty_unit(unit);
		resp_payload->resp = ret;
		return ESP_OK;
	}

	slave_adc_gpio_entry_t *entry = &s_gpio_entries[gpio_num];
	entry->configured = true;
	entry->unit = unit;
	entry->channel = channel;
	entry->channel_config = channel_config;
	entry->cali_handle = new_cali_handle;
	entry->cali_scheme = new_cali_scheme;
	s_unit_entries[unit].channel_count++;

	return ESP_OK;
}

esp_err_t req_adc_read(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespAdcRead, resp_adc_read,
			RpcReqAdcRead, req_adc_read,
			rpc__resp__adc_read__init);

	gpio_num_t gpio_num = (gpio_num_t)req_payload->gpio_num;
	if (gpio_num < 0 || gpio_num >= GPIO_NUM_MAX || !s_gpio_entries[gpio_num].configured) {
		resp_payload->resp = ESP_ERR_INVALID_STATE;
		return ESP_OK;
	}

	slave_adc_gpio_entry_t *entry = &s_gpio_entries[gpio_num];
	if (!s_unit_entries[entry->unit].handle || !entry->cali_handle) {
		resp_payload->resp = ESP_ERR_INVALID_STATE;
		return ESP_OK;
	}

	int voltage_mv = 0;
	esp_err_t ret = adc_oneshot_get_calibrated_result(s_unit_entries[entry->unit].handle,
			entry->cali_handle, entry->channel, &voltage_mv);
	if (ret != ESP_OK) {
		resp_payload->resp = ret;
		return ESP_OK;
	}

	resp_payload->voltage_mv = voltage_mv;
	return ESP_OK;
}

esp_err_t req_adc_deinit(Rpc *req, Rpc *resp, void *priv_data)
{
	RPC_TEMPLATE(RpcRespAdcDeinit, resp_adc_deinit,
			RpcReqAdcDeinit, req_adc_deinit,
			rpc__resp__adc_deinit__init);

	gpio_num_t gpio_num = (gpio_num_t)req_payload->gpio_num;
	if (gpio_num < 0 || gpio_num >= GPIO_NUM_MAX || !s_gpio_entries[gpio_num].configured) {
		resp_payload->resp = ESP_ERR_INVALID_STATE;
		return ESP_OK;
	}

	clear_gpio_entry(gpio_num);
	return ESP_OK;
}

#endif
