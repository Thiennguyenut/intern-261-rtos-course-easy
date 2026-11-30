/* Week 4 / Ex2 -- data logger mini project, main implementation.
 * Native FreeRTOS API only.
 */
#include "FreeRTOS.h"
#include "task.h"

#include "main.h"
#include "params.h"
#include "mpu6050.h"
#include "sampler_isr.h"
#include "proc_task.h"
#include "logger_task.h"
#include "measure_task.h"

/* Priority theo week4/ex1/REPORT.md mục 1. 1, 3, 4 để dành cho ex3. */
#define PROC_TASK_PRIO      5U
#define LOGGER_TASK_PRIO    2U
#define PROC_STACK_WORDS    256U
#define LOGGER_STACK_WORDS  256U

#define MEASURE_TASK_PRIO   4U    /* ex3: cao hơn noise để vẫn in được stats */
#define NOISE_TASK_PRIO     3U    /* ex3: cao hơn logger, thấp hơn proc */
#define MEASURE_STACK_WORDS 512U
#define NOISE_STACK_WORDS   128U

TaskHandle_t proc_task_handle;
TaskHandle_t logger_task_handle;
TaskHandle_t measure_task_handle;
TaskHandle_t noise_task_handle;

void app_main(void)
{
    mpu6050_init();
    sampler_isr_init();
    logger_task_init();

    /* TODO: xTaskCreate(logger_task, ...) at the priority you justified in
     *       week4/ex1/REPORT.md section 1. Do not pick priorities
     *       differently here without updating the design doc. */
    BaseType_t status;
    status = xTaskCreate(proc_task, "proc", PROC_STACK_WORDS, NULL,
                        PROC_TASK_PRIO, &proc_task_handle);
    configASSERT(status == pdPASS);

    status = xTaskCreate(logger_task, "logger", LOGGER_STACK_WORDS, NULL,
                        LOGGER_TASK_PRIO, &logger_task_handle);
    configASSERT(status == pdPASS);

    status = xTaskCreate(measure_task, "measure", MEASURE_STACK_WORDS, NULL,
                        MEASURE_TASK_PRIO, &measure_task_handle);
    configASSERT(status == pdPASS);

#if NOISE_ENABLE
    status = xTaskCreate(noise_task, "noise", NOISE_STACK_WORDS, NULL,
                        NOISE_TASK_PRIO, &noise_task_handle);
    configASSERT(status == pdPASS);
#endif

    vTaskStartScheduler();

    for (;;) {
    }
}

void vApplicationStackOverflowHook(TaskHandle_t task, char *name)
{
    (void)task;
    (void)name;
    portDISABLE_INTERRUPTS();
    for (;;) {
    }
}

void vApplicationMallocFailedHook(void)
{
    portDISABLE_INTERRUPTS();
    for (;;) {
    }
}