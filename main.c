#include <stdint.h>

// Base addresses for STM32F411
#define RCC_BASE        0x40023800UL
#define GPIOA_BASE      0x40020000UL
#define USART2_BASE     0x40004400UL
#define ADC1_BASE       0x40012000UL // APB2 bus

// RCC registers
#define RCC_AHB1ENR     (*(volatile uint32_t *)(RCC_BASE + 0x30))
#define RCC_APB1ENR     (*(volatile uint32_t *)(RCC_BASE + 0x40))
#define RCC_APB2ENR     (*(volatile uint32_t *)(RCC_BASE + 0x44))

// GPIOA registers (PA2 = USART2_TX on AF7)
#define GPIOA_MODER     (*(volatile uint32_t *)(GPIOA_BASE + 0x00))
#define GPIOA_AFRL      (*(volatile uint32_t *)(GPIOA_BASE + 0x20))

// USART2 registers (APB1 bus)
#define USART2_SR       (*(volatile uint32_t *)(USART2_BASE + 0x00))
#define USART2_DR       (*(volatile uint32_t *)(USART2_BASE + 0x04))
#define USART2_BRR      (*(volatile uint32_t *)(USART2_BASE + 0x08))
#define USART2_CR1      (*(volatile uint32_t *)(USART2_BASE + 0x0C))

// ADC1 registers (APB2 bus)
#define ADC1_SR         (*(volatile uint32_t *)(ADC1_BASE + 0x00))  // Status Register
#define ADC1_CR2        (*(volatile uint32_t *)(ADC1_BASE + 0x08))  // Control Register 2
#define ADC1_SMPR1      (*(volatile uint32_t *)(ADC1_BASE + 0x0C))  // Sample Time Reg 1 (Ch 10..18)
#define ADC1_SQR1       (*(volatile uint32_t *)(ADC1_BASE + 0x2C))  // Regular Sequence Reg 1 (Length)
#define ADC1_SQR3       (*(volatile uint32_t *)(ADC1_BASE + 0x34))  // Regular Sequence Reg 3 (1st Conv)
#define ADC1_DR         (*(volatile uint32_t *)(ADC1_BASE + 0x4C))  // Data Register (12-bit result)
#define ADC_CCR         (*(volatile uint32_t *)(ADC1_BASE + 0x304)) // Common Control Register

static void delay(volatile uint32_t count) {
    while (count--) {
        __asm__("nop");
    }
}

static void uart2_init(void) {
    // 1. Enable clocks for GPIOA (AHB1 bit 0) and USART2 (APB1 bit 17)
    RCC_AHB1ENR |= (1U << 0);
    RCC_APB1ENR |= (1U << 17);

    // 2. Configure PA2 (TX) as Alternate Function mode (Bits 5:4 = 10)
    GPIOA_MODER &= ~(3U << (2 * 2));
    GPIOA_MODER |=  (2U << (2 * 2));

    // 3. Select AF7 (USART2_TX) for PA2 in GPIOA_AFRL (Bits 11:8 = 0111)
    GPIOA_AFRL &= ~(0xFU << (2 * 4));
    GPIOA_AFRL |=  (7U   << (2 * 4));

    // 4. Baud Rate = 115200 bps @ 16 MHz HSI clock
    USART2_BRR = (8U << 4) | 11U;

    // 5. Enable Transmitter (TE = Bit 3) and USART2 (UE = Bit 13)
    USART2_CR1 = (1U << 3) | (1U << 13);
}

static void uart2_write_char(char c) {
    while (!(USART2_SR & (1U << 7))) {} // Wait for TXE (Bit 7)
    USART2_DR = (uint8_t)c;
}

static void uart2_write_string(const char *str) {
    while (*str) {
        uart2_write_char(*str++);
    }
}

static void uart2_write_int(int32_t num) {
    char buf[12];
    int i = 0;

    if (num < 0) {
        uart2_write_char('-');
        num = -num;
    }
    if (num == 0) {
        uart2_write_char('0');
        return;
    }
    while (num > 0) {
        buf[i++] = (char)('0' + (num % 10));
        num /= 10;
    }
    while (i > 0) {
        uart2_write_char(buf[--i]);
    }
}

static void adc1_temp_init(void) {
    // 1. Enable ADC1 clock on APB2 (Bit 8)
    RCC_APB2ENR |= (1U << 8);

    // 2. Wake up internal temperature sensor & VREFINT (TSVREFE = Bit 23 in ADC_CCR)
    ADC_CCR |= (1U << 23);

    // 3. Set sampling time for Channel 16 (SMP16 = Bits 20:18 in ADC1_SMPR1)
    // Internal temp sensor needs >= 10 us (111 = 480 cycles @ 16 MHz = 30 us)
    ADC1_SMPR1 &= ~(7U << 18);
    ADC1_SMPR1 |=  (7U << 18);

    // 4. Set sequence length to 1 conversion (L = 0000 in Bits 23:20 of ADC1_SQR1)
    ADC1_SQR1 &= ~(0xFU << 20);

    // 5. Select Channel 16 (Internal Temp Sensor) as 1st conversion in ADC1_SQR3
    ADC1_SQR3 &= ~(0x1FU << 0);
    ADC1_SQR3 |=  (16U   << 0);

    // 6. Power on ADC1 (ADON = Bit 0 in ADC1_CR2)
    ADC1_CR2 |= (1U << 0);

    // Small stabilization delay for the internal temperature sensor (~10+ us)
    delay(5000);
}

static uint16_t adc1_read(void) {
    // Start conversion of regular channel (SWSTART = Bit 30 in ADC1_CR2)
    ADC1_CR2 |= (1U << 30);

    // Wait until End Of Conversion flag is set (EOC = Bit 1 in ADC1_SR)
    while (!(ADC1_SR & (1U << 1))) {}

    // Reading ADC1_DR returns the 12-bit value (0..4095) and clears EOC
    return (uint16_t)(ADC1_DR & 0x0FFFU);
}
int main(void) {
    uart2_init();
    adc1_temp_init();

    uart2_write_string("STM32F411 Bare-Metal Internal Temp Sensor Ready\r\n");

    for (;;) {
        uint16_t raw = adc1_read();

        // Convert raw 12-bit value to millivolts (assuming VDDA = 3.3V)
        int32_t mv = ((int32_t)raw * 3300) / 4095;

        // STM32F411 datasheet formula: Temp(C) = ((Vsense - V25) / Avg_Slope) + 25
        // V25 ~ 760 mV, Avg_Slope ~ 2.5 mV/C
        int32_t temp_c = (((mv - 760) * 10) / 25) + 25;

        uart2_write_string("RAW: ");
        uart2_write_int(raw);
        uart2_write_string(" | V: ");
        uart2_write_int(mv);
        uart2_write_string(" mV | Temp: ");
        uart2_write_int(temp_c);
        uart2_write_string(" C\r\n");

        delay(1500000);
    }
}
