#include "App.h"
#include "MavlinkTelemetry.h"
#include "main.h"
#include "FakeImuBus.h"
#include "FakeFlowBus.h"
#include "FakeAfbrS50.h"
#include <cstdio>
#include <cstring>

static_assert(MavlinkTelemetry::kMaxPacketBytes <= 164U, "Bounded MAVLink UART buffer");

extern "C" {
UART_HandleTypeDef huart2{};
CoreDebug_Type debugRegisters{};
DWT_Type dwtRegisters{};
GPIO_TypeDef gpioRegisters{};
CoreDebug_Type* CoreDebug = &debugRegisters;
DWT_Type* DWT = &dwtRegisters;
GPIO_TypeDef* GPIOA = &gpioRegisters;
uint32_t SystemCoreClock = 64000000U;
extern volatile uint32_t UartTxCount, UartErrorCount, UartBusyCount, UartTimeoutCount;
extern volatile uint32_t LastHalTick, HalTickStallCount;
extern volatile HAL_StatusTypeDef UartStatus;
}

namespace {
struct FakeState {
  uint32_t tick = 0U, mask = 0U, startMask = 0U, abortMask = 0U;
  unsigned starts = 0U, aborts = 0U;
  const uint8_t* bytes = nullptr;
  uint16_t length = 0U;
  HAL_StatusTypeDef nextStatus = HAL_OK;
} fake;
unsigned failures = 0U;

void Expect(bool condition, const char* description)
{
  if (!condition) { std::fprintf(stderr, "FAIL: %s\n", description); ++failures; }
}
void Scenario(const char* name, void (*test)())
{
  const unsigned before = failures;
  std::printf("[RUN ] %s\n", name);
  test();
  std::printf("[%s] %s\n", before == failures ? "PASS" : "FAIL", name);
}
void Reset()
{
  HAL_UART_TxCpltCallback(&huart2);
  fake = FakeState{};
  UartTxCount = UartErrorCount = UartBusyCount = UartTimeoutCount = HalTickStallCount = 0U;
  LastHalTick = 0U; UartStatus = HAL_OK;
  FakeImuBus::Reset(); FakeFlowBus::Reset(); FakeAfbrS50::Reset();
  App_Init();
}
void AtMs(uint32_t ms, bool tickAdvances = true)
{
  DWT->CYCCNT = ms * (SystemCoreClock / 1000U);
  if (tickAdvances) { fake.tick = ms; }
  FakeImuBus::Advance(ms); FakeFlowBus::SetTime(ms);
  App_Task();
}
struct Packet { const uint8_t* payload = nullptr; uint8_t length = 0U; };
Packet Find(uint8_t messageId)
{
  size_t offset = 0U;
  while (fake.bytes && offset + 12U <= fake.length)
  {
    const uint8_t* frame = fake.bytes + offset;
    const size_t size = 12U + frame[1];
    if (frame[0] != 0xFDU || offset + size > fake.length) { return {}; }
    if (frame[7] == messageId && frame[8] == 0U && frame[9] == 0U)
    {
      return {frame + 10U, frame[1]};
    }
    offset += size;
  }
  return {};
}
uint8_t Byte(Packet packet, unsigned offset)
{
  return packet.payload && offset < packet.length ? packet.payload[offset] : 0U;
}
uint16_t U16(Packet packet, unsigned offset)
{
  return static_cast<uint16_t>(Byte(packet, offset) | (static_cast<uint16_t>(Byte(packet, offset + 1U)) << 8U));
}
bool WholeFrames()
{
  if (!fake.bytes || fake.length == 0U || fake.length > 164U) { return false; }
  size_t offset = 0U;
  while (offset + 12U <= fake.length)
  {
    if (fake.bytes[offset] != 0xFDU) { return false; }
    offset += 12U + fake.bytes[offset + 1U];
  }
  return offset == fake.length;
}

void TestBinaryCadenceAndCompletion()
{
  Reset();
  FakeAfbrS50::Ranging(742, 1850U, 96U);
  AtMs(99U);
  Expect(fake.starts == 0U, "no UART transfer before the 100 ms publication period");
  AtMs(100U);
  Expect(fake.starts == 1U && WholeFrames(), "persistent UART buffer contains bounded, complete MAVLink2 frames");
  Expect(fake.bytes && fake.bytes[0] == 0xFDU, "wire output begins with binary MAVLink2 magic");
  Expect(Find(0U).payload && Find(106U).payload && Find(132U).payload,
         "startup frame includes heartbeat, optical-flow and valid distance messages");
  Expect(U16(Find(132U), 8U) == 74U, "742 mm is transmitted as 74 cm, not raw millimetres");
  Expect(UartTxCount == 0U, "starting a transfer does not count it completed");
  HAL_UART_TxCpltCallback(&huart2);
  HAL_UART_TxCpltCallback(&huart2);
  Expect(UartTxCount == 1U, "a completion is counted exactly once");
  Expect(fake.startMask == 1U && fake.mask == 0U, "UART start protects shared state and restores the interrupt mask");
}

void TestInFlightOwnership()
{
  Reset();
  FakeAfbrS50::Ranging(742, 1850U, 96U);
  AtMs(100U);
  uint8_t saved[164] = {};
  const uint16_t length = fake.length;
  const uint8_t* const owned = fake.bytes;
  if (owned && length > 0U && length <= sizeof(saved)) { std::memcpy(saved, owned, length); }
  FakeAfbrS50::Ranging(1550, 1850U, 96U);
  AtMs(150U); AtMs(199U);
  Expect(fake.starts == 1U && fake.aborts == 0U && fake.bytes == owned && fake.length == length,
         "servicing new sensor data cannot replace an unfinished UART transfer");
  Expect(owned && length > 0U && length <= sizeof(saved) && std::memcmp(saved, owned, length) == 0,
         "new ToF readings leave all in-flight binary bytes unchanged");
  HAL_UART_TxCpltCallback(&huart2);
  AtMs(200U);
  Expect(fake.starts == 2U && fake.bytes == owned && WholeFrames(), "completed UART buffer is reused for the next whole message batch");
  Expect(U16(Find(132U), 8U) == 155U, "new data appears only after ownership returns to the application");
  HAL_UART_TxCpltCallback(&huart2);
}

void TestStoppedTickWatchdog()
{
  Reset();
  AtMs(100U, false);
  AtMs(199U, false);
  Expect(fake.aborts == 0U, "the cycle watchdog does not abort before 100 ms");
  AtMs(200U, false);
  Expect(fake.aborts == 1U && UartTimeoutCount == 1U && UartErrorCount == 1U,
         "100 ms watchdog recovers a lost completion independently of HAL tick progress");
  Expect(fake.starts == 2U && WholeFrames(), "the same service pass starts a fresh bounded binary batch");
  Expect(fake.abortMask == 1U && fake.mask == 0U, "watchdog preserves interrupt-mask ownership");
  HAL_UART_TxCpltCallback(&huart2);
  Expect(UartTxCount == 1U && HalTickStallCount == 2U, "recovered transfer completes while stopped HAL tick is diagnosed");
}

void TestBusyAndFailedStart()
{
  Reset();
  FakeAfbrS50::Ranging(1000, 1200U, 100U);
  fake.nextStatus = HAL_BUSY;
  AtMs(100U);
  Expect(UartBusyCount == 1U && UartTxCount == 0U && Find(132U).payload,
         "HAL_BUSY is diagnosed and is not counted as transmitted data");
  FakeAfbrS50::InitFailed(-101);
  fake.nextStatus = HAL_OK;
  AtMs(200U);
  Expect(fake.starts == 2U && !Find(132U).payload && Find(106U).payload && WholeFrames(),
         "a failed ToF omits its previous distance even immediately after a busy start");
  HAL_UART_TxCpltCallback(&huart2);
  fake.nextStatus = HAL_ERROR;
  AtMs(300U);
  Expect(UartErrorCount == 1U && UartStatus == HAL_ERROR, "a failed HAL start is reported");
  fake.nextStatus = HAL_OK;
  AtMs(400U);
  Expect(fake.starts == 4U && !Find(132U).payload, "failed starts leave no stuck ownership or replayed old range");
  HAL_UART_TxCpltCallback(&huart2);
  Expect(UartTxCount == 2U, "only successful, completed transfers are counted");
}

void TestSensorFaultIsolation()
{
  Reset();
  FakeAfbrS50::Ranging(2000, 1600U, 100U);
  for (uint32_t ms = 1U; ms <= 400U; ++ms) { AtMs(ms); HAL_UART_TxCpltCallback(&huart2); }
  Expect(WholeFrames() && Find(26U).payload && Find(106U).payload && Find(132U).payload,
         "initialized IMU, flow and distance share the MAVLink UART batch");
  Expect(Byte(Find(106U), 43U) > 0U && U16(Find(132U), 8U) == 200U,
         "tracking quality and correctly scaled range survive actual application routing");
  FakeFlowBus::FailNextRead(); FakeAfbrS50::InitFailed(-101);
  for (uint32_t ms = 401U; ms <= 500U; ++ms) { AtMs(ms); HAL_UART_TxCpltCallback(&huart2); }
  Expect(WholeFrames() && Find(26U).payload && Find(106U).payload && !Find(132U).payload,
         "independent flow and ToF faults preserve healthy IMU output while omitting stale distance");
  Expect(Byte(Find(106U), 43U) == 0U, "lost optical tracking is explicitly sent with quality zero");
}
}  // namespace

extern "C" uint32_t __get_PRIMASK(void) { return fake.mask; }
extern "C" void __disable_irq(void) { fake.mask = 1U; }
extern "C" void __set_PRIMASK(uint32_t mask) { fake.mask = mask; }
extern "C" void __DSB(void) {}
extern "C" void __ISB(void) {}
extern "C" uint32_t HAL_GetTick(void) { return fake.tick; }
extern "C" void HAL_GPIO_WritePin(GPIO_TypeDef*, uint16_t, GPIO_PinState) {}
extern "C" void HAL_GPIO_TogglePin(GPIO_TypeDef*, uint16_t) {}
extern "C" HAL_StatusTypeDef HAL_UART_Transmit_IT(UART_HandleTypeDef*, const uint8_t* bytes, uint16_t length)
{
  ++fake.starts; fake.startMask = fake.mask; fake.bytes = bytes; fake.length = length;
  return fake.nextStatus;
}
extern "C" HAL_StatusTypeDef HAL_UART_AbortTransmit(UART_HandleTypeDef*)
{
  ++fake.aborts; fake.abortMask = fake.mask; return HAL_OK;
}
int main()
{
  Scenario("MAVLink application cadence and binary completion", TestBinaryCadenceAndCompletion);
  Scenario("MAVLink in-flight UART buffer ownership", TestInFlightOwnership);
  Scenario("MAVLink UART watchdog with stopped HAL tick", TestStoppedTickWatchdog);
  Scenario("MAVLink HAL busy and failed-start recovery", TestBusyAndFailedStart);
  Scenario("MAVLink independent sensor-fault isolation", TestSensorFaultIsolation);
  std::printf("5 MAVLink application scenarios: %s (%u failed checks)\n", failures ? "FAIL" : "PASS", failures);
  return failures ? 1 : 0;
}
