# STM32F411 Bare-Metal ADC1 Internal Temperature Sensor + USART2

Bare-metal C implementation for the **STM32F411E-DISCO** (`ARM Cortex-M4`) that configures **ADC1 Channel 16** (built-in internal temperature sensor) using direct register access—no HAL, no LL drivers—and streams the raw 12-bit reading, voltage (`mV`), and approximate die temperature (`°C`) over **USART2** (`PA2` TX @ `115200 bps`).

## Features
- **Zero HAL / LL dependencies** — pure pointer-based register manipulation using STM32F411 memory-mapped addresses.
- **No external sensors required** — uses the on-chip internal temperature sensor routed to `ADC1_IN16`.
- **USART2 serial output** — sends formatted readings over `PA2` (`AF7`) at `115200` baud (`8N1`) using the default `16 MHz` HSI clock.
- **Live debugger verification** — supports inspecting `raw`, `mv`, and `temp_c` directly in VS Code via ST-LINK/V2 when no USB-to-UART adapter is connected.

## Hardware & Tools
- **Board:** STM32F411E-DISCO (`STM32F411VET6`)
- **Debugger:** ST-LINK/V2 (SWD)
- **Optional Serial Bridge:** ESP32-S3 (3.3V logic) as USB-to-UART bridge
- **IDE / Environment:** Ubuntu 24.04, VS Code, GCC (`arm-none-eabi-gcc`), ST-LINK GDB Server

## Pinout / Wiring
No external potentiometer or sensor is needed for ADC testing.

| STM32F411E-DISCO | ESP32-S3 Bridge (Optional) | Purpose |
| :--- | :--- | :--- |
| `PA2` (`USART2_TX`) | `RX` (or `GPIO43` if `EN`→`GND`) | Serial TX output (`115200 bps`) |
| `GND` | `GND` | Common ground |

> **Note:** Both boards use 3.3V logic, so they can be connected directly without a level shifter.

## Key Registers Used

### 1. Clocks (`RCC`)
- `RCC_AHB1ENR` (`0x40023830`): Enables `GPIOA` clock (Bit `0`).
- `RCC_APB1ENR` (`0x40023840`): Enables `USART2` clock (Bit `17`).
- `RCC_APB2ENR` (`0x40023844`): Enables `ADC1` clock (Bit `8`).

### 2. `ADC1` Internal Temperature Sensor
- `ADC_CCR` (`0x40012304`): Sets `TSVREFE` (Bit `23`) to power on the internal temperature sensor and `VREFINT`.
- `ADC1_SMPR1` (`0x4001200C`): Configures Channel 16 sampling time (`SMP16` = `111` → `480` cycles @ `16 MHz` ≈ `30 µs`, meeting the `≥ 10 µs` requirement).
- `ADC1_SQR1` (`0x4001202C`) & `ADC1_SQR3` (`0x40012034`): Sets sequence length to 1 conversion and selects Channel `16` as `SQ1`.
- `ADC1_CR2` (`0x40012008`): Powers on ADC (`ADON`, Bit `0`) and triggers conversions (`SWSTART`, Bit `30`).
- `ADC1_SR` (`0x40012000`) & `ADC1_DR` (`0x4001204C`): Polls `EOC` (Bit `1`) and reads the 12-bit result (`0–4095`).

### 3. `USART2` Serial TX
- `GPIOA_MODER` & `GPIOA_AFRL`: Configures `PA2` as Alternate Function (`AF7`).
- `USART2_BRR` (`0x40004408`): Sets `(8 << 4) | 11` for `115200 bps` at `16 MHz` HSI.
- `USART2_CR1` (`0x4000440C`): Enables transmitter (`TE`, Bit `3`) and peripheral (`UE`, Bit `13`).

## Temperature Conversion Formula
Using the typical STM32F411 datasheet values ($V_{25} \approx 760\text{ mV}$, $\text{Avg\_Slope} \approx 2.5\text{ mV/°C}$):

$$\text{Voltage (mV)} = \frac{\text{RAW} \times 3300}{4095}$$

$$\text{Temp (°C)} = \frac{(\text{Voltage} - 760) \times 10}{25} + 25$$

## Sample Verification (VS Code Debugger)
Pause at a breakpoint on `uart2_write_string("RAW: ");` inside the `for (;;)` loop and inspect **Variables → Local**:

## Output
<img width="1920" height="972" alt="Screenshot from 2026-12-29 20-47-34" src="https://github.com/user-attachments/assets/9f549d75-bf17-4d65-88f3-a286f3fb6163" />

```text
raw    = 1056
mv     = 850
temp_c = 67
