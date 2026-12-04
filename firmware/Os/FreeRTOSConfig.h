#ifndef FREERTOS_CONFIG_H
#define FREERTOS_CONFIG_H

#include <stdint.h>

#ifndef OS_TICK_HZ
#define OS_TICK_HZ 1000
#endif
/* сценарії 7.2.2 і 7.2.5: make OS_STACK_CHECK=0, make OS_HEAP=4600 */
#ifndef OS_HEAP
#define OS_HEAP 5632
#endif
#ifndef OS_STACK_CHECK
#define OS_STACK_CHECK 2
#endif

#define configCPU_CLOCK_HZ                      48000000UL
#define configTICK_RATE_HZ                      OS_TICK_HZ
#define configUSE_PREEMPTION                    1
#define configUSE_TIME_SLICING                  1
#define configUSE_PORT_OPTIMISED_TASK_SELECTION 0
#define configMAX_PRIORITIES                    7
#define configMINIMAL_STACK_SIZE                64
#define configMAX_TASK_NAME_LEN                 8
#define configTICK_TYPE_WIDTH_IN_BITS           TICK_TYPE_WIDTH_32_BITS
#define configIDLE_SHOULD_YIELD                 1

#define configSUPPORT_DYNAMIC_ALLOCATION        1
#define configSUPPORT_STATIC_ALLOCATION         0
/* heap_1: об'єкти створюються лише на старті, звільнення не потрібне */
#define configTOTAL_HEAP_SIZE                   OS_HEAP

#define configUSE_MUTEXES                       1
#define configUSE_RECURSIVE_MUTEXES             0
#define configUSE_COUNTING_SEMAPHORES           0
#define configUSE_TASK_NOTIFICATIONS            1
#define configTASK_NOTIFICATION_ARRAY_ENTRIES   1
#define configUSE_QUEUE_SETS                    0
#define configQUEUE_REGISTRY_SIZE               0
#define configUSE_TIMERS                        0
#define configUSE_CO_ROUTINES                   0
#define configUSE_EVENT_GROUPS                  0
#define configUSE_STREAM_BUFFERS                0

#define configUSE_IDLE_HOOK                     0
#define configUSE_TICK_HOOK                     0
#define configUSE_MALLOC_FAILED_HOOK            1
#define configCHECK_FOR_STACK_OVERFLOW          OS_STACK_CHECK

/* run-time stats: лічильник – мкс із cycles() (у M0+ немає DWT) */
#define configGENERATE_RUN_TIME_STATS           1
#define configRUN_TIME_COUNTER_TYPE             uint32_t
#define configUSE_TRACE_FACILITY                0
#define configUSE_STATS_FORMATTING_FUNCTIONS    0
uint32_t os_us(void);
#define portCONFIGURE_TIMER_FOR_RUN_TIME_STATS()
#define portGET_RUN_TIME_COUNTER_VALUE()        os_us()

#define configENABLE_MPU                        0
#define configENABLE_FPU                        0
#define configENABLE_TRUSTZONE                  0
#define configCHECK_HANDLER_INSTALLATION        0

/* configASSERT вимкнено: ~1 КБ flash, якого бракує; переповнення стека і heap ловлять хуки */

#define INCLUDE_vTaskDelay                      0
#define INCLUDE_xTaskDelayUntil                 1
#define INCLUDE_vTaskDelete                     0
#define INCLUDE_vTaskSuspend                    1
#define INCLUDE_vTaskPrioritySet                0
#define INCLUDE_uxTaskPriorityGet               0
#define INCLUDE_xTaskGetSchedulerState          1
#define INCLUDE_xTaskGetCurrentTaskHandle       1
#define INCLUDE_xTaskGetIdleTaskHandle          1
#define INCLUDE_uxTaskGetStackHighWaterMark     1
#define INCLUDE_eTaskGetState                   0
#define INCLUDE_xTaskResumeFromISR              0
#define INCLUDE_xTimerPendFunctionCall          0

#endif
