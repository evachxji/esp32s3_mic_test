#include <math.h>
#include <stdint.h>
#include <stdio.h>

#include "driver/i2c_master.h"
#include "driver/i2s_tdm.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define SAMPLE_RATE 24000
#define BLOCK_SAMPLES 480
#define BLOCKS_PER_SECOND (SAMPLE_RATE / BLOCK_SAMPLES)
#define CHANNEL_COUNT 4
#define MIC_COUNT 2
#define ALL_CHANNELS ((1 << CHANNEL_COUNT) - 1)

void app_main(void)
{
    // Waveshare ESP32-S3-RLCD-4.2: ES7210 microphone ADC.
    i2c_master_bus_handle_t i2c_bus;
    i2c_master_bus_config_t i2c_bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = GPIO_NUM_13,
        .scl_io_num = GPIO_NUM_14,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_bus_cfg, &i2c_bus));
    ESP_ERROR_CHECK(i2c_master_probe(i2c_bus, ES7210_CODEC_DEFAULT_ADDR >> 1, 100));

    i2s_chan_handle_t rx_handle;
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, NULL, &rx_handle));

    i2s_tdm_config_t tdm_cfg = {
        .clk_cfg = {
            .sample_rate_hz = SAMPLE_RATE,
            .clk_src = I2S_CLK_SRC_DEFAULT,
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,
            .bclk_div = 8,
        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_16BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_STEREO,
            .slot_mask = I2S_TDM_SLOT0 | I2S_TDM_SLOT1 | I2S_TDM_SLOT2 | I2S_TDM_SLOT3,
            .ws_width = I2S_TDM_AUTO_WS_WIDTH,
            .bit_shift = true,
            .total_slot = I2S_TDM_AUTO_SLOT_NUM,
        },
        .gpio_cfg = {
            .mclk = GPIO_NUM_16,
            .bclk = GPIO_NUM_9,
            .ws = GPIO_NUM_45,
            .dout = I2S_GPIO_UNUSED,
            .din = GPIO_NUM_10,
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_tdm_mode(rx_handle, &tdm_cfg));

    audio_codec_i2s_cfg_t i2s_cfg = {
        .port = I2S_NUM_0,
        .rx_handle = rx_handle,
    };
    const audio_codec_data_if_t *data_if = audio_codec_new_i2s_data(&i2s_cfg);
    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = I2C_NUM_0,
        .addr = ES7210_CODEC_DEFAULT_ADDR,
        .bus_handle = i2c_bus,
    };
    const audio_codec_ctrl_if_t *ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    es7210_codec_cfg_t es7210_cfg = {
        .ctrl_if = ctrl_if,
        .mic_selected = ES7210_SEL_MIC1 | ES7210_SEL_MIC2 | ES7210_SEL_MIC3 | ES7210_SEL_MIC4,
    };
    const audio_codec_if_t *codec_if = es7210_codec_new(&es7210_cfg);
    esp_codec_dev_cfg_t dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_IN,
        .codec_if = codec_if,
        .data_if = data_if,
    };
    esp_codec_dev_handle_t mic = esp_codec_dev_new(&dev_cfg);
    esp_codec_dev_sample_info_t sample_info = {
        .bits_per_sample = 16,
        .channel = 4,
        .channel_mask = ALL_CHANNELS,
        .sample_rate = SAMPLE_RATE,
    };

    if (!data_if || !ctrl_if || !codec_if || !mic) {
        ESP_LOGE("MIC", "Initialization failed");
        abort();
    }
    ESP_ERROR_CHECK(esp_codec_dev_open(mic, &sample_info));
    ESP_ERROR_CHECK(esp_codec_dev_set_in_channel_gain(mic, ALL_CHANNELS, 30.0f));
    printf("MIC TEST READY: physical MIC1=slot0, physical MIC2=slot2; one line per second.\n");

    static const int mic_slots[MIC_COUNT] = {0, 2};
    static int16_t samples[BLOCK_SAMPLES * CHANNEL_COUNT];
    while (true) {
        uint64_t sum_squares[MIC_COUNT] = {0};
        int peak[MIC_COUNT] = {0};
        int read_errors = 0;

        for (int block = 0; block < BLOCKS_PER_SECOND; block++) {
            int ret = esp_codec_dev_read(mic, samples, sizeof(samples));
            if (ret != 0) {
                read_errors++;
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }
            for (int i = 0; i < BLOCK_SAMPLES; i++) {
                for (int m = 0; m < MIC_COUNT; m++) {
                    int value = samples[i * CHANNEL_COUNT + mic_slots[m]];
                    int magnitude = value < 0 ? -value : value;
                    sum_squares[m] += (uint32_t)(value * value);
                    if (magnitude > peak[m]) peak[m] = magnitude;
                }
            }
        }

        if (read_errors) {
            printf("MIC READ ERROR: %d blocks\n", read_errors);
            continue;
        }
        unsigned rms1 = (unsigned)sqrt((double)sum_squares[0] / SAMPLE_RATE);
        unsigned rms2 = (unsigned)sqrt((double)sum_squares[1] / SAMPLE_RATE);
        printf("MIC1 RMS=%5u PEAK=%5u | MIC2 RMS=%5u PEAK=%5u\n",
               rms1, peak[0], rms2, peak[1]);
    }
}
