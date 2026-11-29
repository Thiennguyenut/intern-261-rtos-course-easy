/* Week 4 / Ex2 -- MPU6050 over I2C1.
 * Native FreeRTOS API only.
 */
#include "main.h"
#include "mpu6050.h"
#include "FreeRTOSConfig.h"

#define MPU6050_ADDR        (0x68 << 1)
#define REG_PWR_MGMT_1       0x6B
#define REG_ACCEL_XOUT_H     0x3B
#define REG_WHO_AM_I         0x75
#define WHO_AM_I_VALUE       0x68

#define I2C_INIT_TIMEOUT_MS   100U   
#define I2C_READ_TIMEOUT_MS   2U    

extern I2C_HandleTypeDef hi2c1; 

void dwt_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

uint32_t dwt_cycles(void)
{
    return DWT->CYCCNT;
}

void mpu6050_init(void)
{
    /* TODO 1: HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, REG_PWR_MGMT_1, 1,
     *         &(uint8_t){0}, 1, 100) -- wake the sensor up out of sleep. */
    uint8_t who = 0;
    uint8_t wake = 0x00;

    if (HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, REG_WHO_AM_I, I2C_MEMADD_SIZE_8BIT,
                         &who, 1, I2C_INIT_TIMEOUT_MS) != HAL_OK || who != WHO_AM_I_VALUE) {
        Error_Handler();
    }

    if (HAL_I2C_Mem_Write(&hi2c1, MPU6050_ADDR, REG_PWR_MGMT_1, I2C_MEMADD_SIZE_8BIT,
                          &wake, 1, I2C_INIT_TIMEOUT_MS) != HAL_OK) {
        Error_Handler();
    }

}

void mpu6050_read_sample(sensor_sample_t *out)
{
    /* TODO 2: HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, REG_ACCEL_XOUT_H, 1,
     *         buf, 14, 100) -- 14 bytes: accel x/y/z, temp, gyro x/y/z,
     *         big-endian. Fill out->timestamp with the DWT cycle counter
     *         (reuse runtime_stats_timer_value() style from week3/ex4) and
     *         the fields you added to sensor_sample_t in week4/ex1. */
    uint8_t b[14];

    if (HAL_I2C_Mem_Read(&hi2c1, MPU6050_ADDR, REG_ACCEL_XOUT_H, I2C_MEMADD_SIZE_8BIT,
                         b, sizeof b, I2C_READ_TIMEOUT_MS) != HAL_OK) {
        out->timestamp = 0U;
        return;
    }

    out->accel_x = (int16_t)((b[0] << 8) | b[1]);
    out->accel_y = (int16_t)((b[2] << 8) | b[3]);
    out->accel_z = (int16_t)((b[4] << 8) | b[5]);
    out->gyro_x  = (int16_t)((b[8] << 8) | b[9]);
    out->gyro_y  = (int16_t)((b[10] << 8) | b[11]);
    out->gyro_z  = (int16_t)((b[12] << 8) | b[13]);

    out->timestamp = dwt_cycles();
}
