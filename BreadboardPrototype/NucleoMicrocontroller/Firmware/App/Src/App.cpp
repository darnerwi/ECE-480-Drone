#include "App.h"
#include "Mpu6050.h"
#include "ImuBus.h"
#include "main.h"
#include <cstdio>

extern "C" {
extern UART_HandleTypeDef huart2;

/* C linkage keeps the diagnostic names convenient in the debugger. */
volatile uint32_t UartTxCount = 0U;
volatile uint32_t UartErrorCount = 0U;
volatile uint32_t UartBusyCount = 0U;
volatile uint32_t UartTimeoutCount = 0U;
volatile uint32_t LastHalTick = 0U;
volatile uint32_t HalTickStallCount = 0U;
volatile HAL_StatusTypeDef UartStatus = HAL_OK;
volatile uint32_t ImuSampleCount = 0U;
volatile uint32_t ImuErrorCount = 0U;
volatile uint32_t ImuStatusCode = 0U;
}

namespace {
constexpr uint32_t kUartPeriodMs = 50U;
constexpr uint32_t kTransmitTimeoutMs = 100U;
char uartMessage[256] = {};
Mpu6050 imu;
uint32_t previousCycles = 0U;
uint64_t elapsedCycles = 0U;

uint32_t uartPeriodCycles = 0U;
uint32_t transmitTimeoutCycles = 0U;
uint32_t lastUartCycles = 0U;
uint32_t transmitStartCycles = 0U;
volatile bool transmitActive = false;

/* Protect state shared with UART callbacks, preserving the caller's mask. */
class InterruptLock {
 public:
  InterruptLock() : savedMask_(__get_PRIMASK()) { __disable_irq(); }
  ~InterruptLock() { __set_PRIMASK(savedMask_); }
  InterruptLock(const InterruptLock&) = delete;
  InterruptLock& operator=(const InterruptLock&) = delete;

 private:
  uint32_t savedMask_;
};

void CheckTransmitTimeout(uint32_t nowCycles)
{
  const InterruptLock lock;
  if (!transmitActive ||
      static_cast<uint32_t>(nowCycles - transmitStartCycles) < transmitTimeoutCycles)
  {
    return;
  }

  /* With interrupt-only TX and no DMA, this HAL abort has no wait loop. */
  HAL_UART_AbortTransmit(&huart2);
  transmitActive = false;
  UartStatus = HAL_TIMEOUT;
  ++UartTimeoutCount;
  ++UartErrorCount;
}

void StartTransmit(uint32_t nowCycles, uint32_t nowMs)
{
  {
    const InterruptLock lock;
    if (transmitActive)
    {
      ++UartBusyCount;
      return;
    }
  }

  /* Format only while idle. IRQ transmission owns this buffer until completion. */
  const ImuSample& sample = imu.Latest();
  const ImuHealth& health = imu.Health();
  int length;
  if (imu.Fresh(nowMs))
  {
    length = std::snprintf(uartMessage, sizeof(uartMessage),
        "IMU t_ms=%lu sample_ms=%lu seq=%lu ax_mg=%ld ay_mg=%ld az_mg=%ld "
        "gx_mdps=%ld gy_mdps=%ld gz_mdps=%ld status=OK id=0x%02X config=OK errors=%lu\r\n",
        static_cast<unsigned long>(nowMs), static_cast<unsigned long>(sample.timestampMs),
        static_cast<unsigned long>(sample.sequence),
        static_cast<long>(sample.accelMg[0]), static_cast<long>(sample.accelMg[1]),
        static_cast<long>(sample.accelMg[2]), static_cast<long>(sample.gyroMdps[0]),
        static_cast<long>(sample.gyroMdps[1]), static_cast<long>(sample.gyroMdps[2]),
        static_cast<unsigned>(health.identity), static_cast<unsigned long>(health.errors));
  }
  else
  {
    const char* status = health.status == ImuStatus::Ready
        ? (sample.valid ? "STALE" : "WAITING_SAMPLE") : Mpu6050::StatusName(health.status);
    length = std::snprintf(uartMessage, sizeof(uartMessage),
        "IMU t_ms=%lu seq=%lu status=%s id=0x%02X errors=%lu attempts=%lu i2c=0x%08lX\r\n",
        static_cast<unsigned long>(nowMs), static_cast<unsigned long>(health.samples), status,
        static_cast<unsigned>(health.identity), static_cast<unsigned long>(health.errors),
        static_cast<unsigned long>(health.attempts), static_cast<unsigned long>(ImuBus_LastError()));
  }
  if (length <= 0 || static_cast<unsigned>(length) >= sizeof(uartMessage))
  {
    ++UartErrorCount;
    UartStatus = HAL_ERROR;
    return;
  }
  const InterruptLock lock;
  transmitStartCycles = nowCycles;
  transmitActive = true;
  UartStatus = HAL_UART_Transmit_IT(
      &huart2, reinterpret_cast<const uint8_t*>(uartMessage), static_cast<uint16_t>(length));
  if (UartStatus != HAL_OK)
  {
    transmitActive = false;
    if (UartStatus == HAL_BUSY)
    {
      ++UartBusyCount;
    }
    else
    {
      ++UartErrorCount;
    }
  }
}
}  // namespace

extern "C" void App_Init(void)
{
  CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
  DWT->CYCCNT = 0U;
  DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
  __DSB();
  __ISB();

  uartPeriodCycles = (SystemCoreClock / 1000U) * kUartPeriodMs;
  transmitTimeoutCycles = (SystemCoreClock / 1000U) * kTransmitTimeoutMs;
  lastUartCycles = DWT->CYCCNT;
  previousCycles = lastUartCycles;
  elapsedCycles = 0U;
  LastHalTick = HAL_GetTick();
  HAL_GPIO_WritePin(GPIOA, GPIO_PIN_5, GPIO_PIN_RESET);
  imu.Begin(0U);
}

extern "C" void App_Task(void)
{
  const uint32_t nowCycles = DWT->CYCCNT;
  elapsedCycles += static_cast<uint32_t>(nowCycles - previousCycles);
  previousCycles = nowCycles;
  const uint32_t nowMs = static_cast<uint32_t>(elapsedCycles / (SystemCoreClock / 1000U));
  imu.Service(nowMs);
  ImuSampleCount = imu.Health().samples;
  ImuErrorCount = imu.Health().errors;
  ImuStatusCode = static_cast<uint32_t>(imu.Health().status);
  CheckTransmitTimeout(nowCycles);
  if (static_cast<uint32_t>(nowCycles - lastUartCycles) < uartPeriodCycles)
  {
    return;
  }

  /* Skip missed deadlines instead of replaying a burst after a long pause. */
  lastUartCycles = nowCycles;

  const uint32_t tick = HAL_GetTick();
  if (tick == LastHalTick)
  {
    ++HalTickStallCount;
  }
  LastHalTick = tick;

  /* Interrupt TX and the DWT watchdog remain independent of the HAL tick. */
  StartTransmit(nowCycles, nowMs);
}

extern "C" void HAL_UART_TxCpltCallback(UART_HandleTypeDef* uart)
{
  if (uart == &huart2 && transmitActive)
  {
    transmitActive = false;
    UartStatus = HAL_OK;
    ++UartTxCount;
  }
}

extern "C" void HAL_UART_ErrorCallback(UART_HandleTypeDef* uart)
{
  if (uart == &huart2)
  {
    HAL_UART_AbortTransmit(uart);
    transmitActive = false;
    UartStatus = HAL_ERROR;
    ++UartErrorCount;
  }
}
