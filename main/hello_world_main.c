#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

static const char *TAG = "IOT_EDGE_NODE";

#define I2C_MASTER_SCL_IO           22
#define I2C_MASTER_SDA_IO           21
#define I2C_MASTER_FREQ_HZ          400000
#define MPU6050_SENSOR_ADDR         0x68
#define MPU6050_PWR_MGMT_1_REG      0x6B
#define MPU6050_ACCEL_XOUT_H_REG    0x3B
#define MPU6050_WHO_AM_I_REG        0x75

typedef struct {
    uint32_t sample_id;
    float ax_g;
    float ay_g;
    float az_g;
} imu_sample_t;

static QueueHandle_t imu_queue;

// Task 1: High-Priority Sensor Acquisition Task (I2C -> FreeRTOS Queue)
void sensor_acquisition_task(void *pvParameters) {
    i2c_master_bus_config_t bus_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = I2C_NUM_0,
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus_handle;
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus_handle));

    i2c_device_config_t dev_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = MPU6050_SENSOR_ADDR,
        .scl_speed_hz = I2C_MASTER_FREQ_HZ,
    };
    i2c_master_dev_handle_t dev_handle;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_config, &dev_handle));

    // Verify WHO_AM_I register (0x68)
    uint8_t who_reg = MPU6050_WHO_AM_I_REG, who_val = 0;
    ESP_ERROR_CHECK(i2c_master_transmit_receive(dev_handle, &who_reg, 1, &who_val, 1, -1));
    ESP_LOGI(TAG, "[SENSOR] MPU6050 Online (WHO_AM_I = 0x%02X)", who_val);

    // Wake up MPU6050
    uint8_t wake_cmd[2] = {MPU6050_PWR_MGMT_1_REG, 0x00};
    ESP_ERROR_CHECK(i2c_master_transmit(dev_handle, wake_cmd, sizeof(wake_cmd), -1));

    uint8_t accel_reg = MPU6050_ACCEL_XOUT_H_REG;
    uint8_t raw[6];
    uint32_t count = 0;

    while (1) {
        if (i2c_master_transmit_receive(dev_handle, &accel_reg, 1, raw, 6, 100) == ESP_OK) {
            int16_t rx = (int16_t)((raw[0] << 8) | raw[1]);
            int16_t ry = (int16_t)((raw[2] << 8) | raw[3]);
            int16_t rz = (int16_t)((raw[4] << 8) | raw[5]);

            imu_sample_t sample = {
                .sample_id = ++count,
                .ax_g = rx / 16384.0f,
                .ay_g = ry / 16384.0f,
                .az_g = rz / 16384.0f
            };
            xQueueSend(imu_queue, &sample, pdMS_TO_TICKS(50));
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

// Task 2: Telemetry Packaging Task (FreeRTOS Queue -> JSON Payload)
void telemetry_json_task(void *pvParameters) {
    imu_sample_t rx_sample;
    char json_payload[128];

    while (1) {
        if (xQueueReceive(imu_queue, &rx_sample, portMAX_DELAY) == pdPASS) {
                     snprintf(json_payload, sizeof(json_payload),
                  "{\"device\":\"esp32-node-01\",\"id\":%lu,\"ax\":%.2f,\"ay\":%.2f,\"az\":%.2f}",
                  rx_sample.sample_id, rx_sample.ax_g, rx_sample.ay_g, rx_sample.az_g);
            ESP_LOGI(TAG, "[MQTT_READY] %s", json_payload);
        }
    }
}

void app_main(void) {
    imu_queue = xQueueCreate(10, sizeof(imu_sample_t));
    if (imu_queue != NULL) {
        xTaskCreate(sensor_acquisition_task, "sensor_task", 4096, NULL, 5, NULL);
        xTaskCreate(telemetry_json_task, "telemetry_task", 4096, NULL, 3, NULL);
    }
}
