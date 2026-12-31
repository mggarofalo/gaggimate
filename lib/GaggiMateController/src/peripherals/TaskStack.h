#ifndef TASKSTACK_H
#define TASKSTACK_H

#include <cstddef>
#include <cstdint>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

// Fork: the stack of the small peripheral tasks (thermocouple, heater, digital inputs), and how much of a task's
// stack has never been used. The serial `S` summary prints both, so the margin can be read on a bench.

constexpr uint32_t PERIPHERAL_TASK_STACK = configMINIMAL_STACK_SIZE * 4;

// Least stack the task has had free since it started, in bytes; 0 for a task that was never created.
inline size_t taskStackMinFree(TaskHandle_t task) { return task != nullptr ? uxTaskGetStackHighWaterMark(task) : 0; }

#endif // TASKSTACK_H
