#pragma once

#include "driver/i2c_master.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
    IMU_ROTATION_NORMAL = 0,
    IMU_ROTATION_FLIPPED = 1,
} imu_rotation_t;

typedef void (*imu_rotation_cb_t)(imu_rotation_t rotation, void *user_ctx);

esp_err_t imu_init(i2c_port_num_t i2c_port_num);
esp_err_t imu_deinit(void);
esp_err_t imu_prepare_for_deepsleep(void);
void imu_register_rotation_cb(imu_rotation_cb_t cb, void *user_ctx);
void imu_start_flip_detection_task(void);
void imu_stop_flip_detection_task(void);

#ifdef __cplusplus
}
#endif
