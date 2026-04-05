#ifndef NRF24L01_H
#define NRF24L01_H

#include <stdint.h>
#include "main.h"

#ifndef NRF_SPI_HANDLE
#define NRF_SPI_HANDLE hspi1
#endif
extern SPI_HandleTypeDef NRF_SPI_HANDLE;

/* GPIO mapping based on CubeMX-generated names */
#define NRF_CE_GPIO_Port    nRF_CE_GPIO_Port
#define NRF_CE_Pin          nRF_CE_Pin
#define NRF_CSN_GPIO_Port   nRF_CSN_GPIO_Port
#define NRF_CSN_Pin         nRF_CSN_Pin

#define NRF_CE_LOW()   HAL_GPIO_WritePin(NRF_CE_GPIO_Port,  NRF_CE_Pin,  GPIO_PIN_RESET)
#define NRF_CE_HIGH()  HAL_GPIO_WritePin(NRF_CE_GPIO_Port,  NRF_CE_Pin,  GPIO_PIN_SET)
#define NRF_CSN_LOW()  HAL_GPIO_WritePin(NRF_CSN_GPIO_Port, NRF_CSN_Pin, GPIO_PIN_RESET)
#define NRF_CSN_HIGH() HAL_GPIO_WritePin(NRF_CSN_GPIO_Port, NRF_CSN_Pin, GPIO_PIN_SET)

/* REGISTERS */
#define NRF_REG_CONFIG      0x00
#define NRF_REG_EN_AA       0x01
#define NRF_REG_EN_RXADDR   0x02
#define NRF_REG_SETUP_AW    0x03
#define NRF_REG_SETUP_RETR  0x04
#define NRF_REG_RF_CH       0x05
#define NRF_REG_RF_SETUP    0x06
#define NRF_REG_STATUS      0x07
#define NRF_REG_RPD         0x09
#define NRF_REG_RX_ADDR_P0  0x0A
#define NRF_REG_TX_ADDR     0x10
#define NRF_REG_RX_PW_P0    0x11
#define NRF_REG_FIFO_STATUS 0x17
#define NRF_REG_DYNPD       0x1C
#define NRF_REG_FEATURE     0x1D

/* COMMANDS */
#define NRF_CMD_R_REGISTER(reg)   (0x00 | ((reg) & 0x1F))
#define NRF_CMD_W_REGISTER(reg)   (0x20 | ((reg) & 0x1F))
#define NRF_CMD_R_RX_PAYLOAD      0x61
#define NRF_CMD_W_TX_PAYLOAD      0xA0
#define NRF_CMD_FLUSH_TX          0xE1
#define NRF_CMD_FLUSH_RX          0xE2
#define NRF_CMD_NOP               0xFF

/* STATUS bits */
#define NRF_STATUS_RX_DR  0x40
#define NRF_STATUS_TX_DS  0x20
#define NRF_STATUS_MAX_RT 0x10

/* CONFIG bits */
#define NRF_CONFIG_EN_CRC  (1u << 3)
#define NRF_CONFIG_CRCO    (1u << 2)
#define NRF_CONFIG_PWR_UP  (1u << 1)
#define NRF_CONFIG_PRIM_RX (1u << 0)

/* Defaults */
#define NRF_ADDR_WIDTH            5u
#define NRF_CHANNEL               76u
#define NRF_RF_SETUP_1MB_0DBM     0x06u // 1 Mbps, 0 dBm

/* Radio params / return codes */
#define NRF_FIXED_PAYLOAD_LEN     32u
#define NRF_CE_TX_PULSE_MS        1u
#define NRF_TX_WAIT_TIMEOUT_MS    10u

#define NRF_OK            0u
#define NRF_ERR_MAX_RT    1u
#define NRF_ERR_TIMEOUT   2u
#define NRF_ERR_BADLEN    3u

/* Public API */
void     nrf_init(void);
void     nrf_init_common(const uint8_t *addr5);
void     nrf_set_rx_mode(void);
void     nrf_set_tx_mode(void);
uint8_t  nrf_tx_send(const uint8_t *data, uint8_t len);
uint8_t  nrf_rx_read_buf(uint8_t *data, uint8_t len_expected);

/* Low-level API (useful for debugging) */
uint8_t  nrf_get_status(void);
uint8_t  nrf_read_reg(uint8_t reg);
void     nrf_write_reg(uint8_t reg, uint8_t val);
void     nrf_write_addr(uint8_t reg, const uint8_t *addr5);
void     nrf_clear_irq_flags(void);
void     nrf_flush_tx(void);
void     nrf_flush_rx(void);
void     nrf_read_addr(uint8_t reg, uint8_t *addr5);

#endif /* NRF24L01_H */
