/**
 * @file pulseoxymeter_registers.inc.h
 *
 * @authors MarioS271
 * @copyright AGPLv3 License
 */

static constexpr uint8_t REG_INT_STATUS_1   = 0x00;
static constexpr uint8_t REG_INT_ENABLE_1   = 0x02;
static constexpr uint8_t REG_FIFO_WR_PTR    = 0x04;
static constexpr uint8_t REG_OVF_COUNTER    = 0x05;
static constexpr uint8_t REG_FIFO_RD_PTR    = 0x06;
static constexpr uint8_t REG_FIFO_DATA      = 0x07;
static constexpr uint8_t REG_FIFO_CONFIG    = 0x08;
static constexpr uint8_t REG_MODE_CONFIG    = 0x09;
static constexpr uint8_t REG_SPO2_CONFIG    = 0x0A;
static constexpr uint8_t REG_LED1_PA        = 0x0C;
static constexpr uint8_t REG_LED2_PA        = 0x0D;