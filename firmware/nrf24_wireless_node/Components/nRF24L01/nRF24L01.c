#include "nRF24L01.h"

/* SPI helper functions */
static inline uint8_t spi_xfer(uint8_t byte)
{
    uint8_t rx = 0;
    HAL_SPI_TransmitReceive(&NRF_SPI_HANDLE, &byte, &rx, 1, 100);
    return rx;
}

static void cmd_only(uint8_t cmd)
{
    NRF_CSN_LOW();
    spi_xfer(cmd);
    NRF_CSN_HIGH();
}

/* Low-level register access */
uint8_t nrf_get_status(void)
{
    uint8_t s;
    NRF_CSN_LOW();
    s = spi_xfer(NRF_CMD_NOP);
    NRF_CSN_HIGH();
    return s;
}

uint8_t nrf_read_reg(uint8_t reg)
{
    uint8_t val;
    NRF_CSN_LOW();
    spi_xfer(NRF_CMD_R_REGISTER(reg));
    val = spi_xfer(0xFF);
    NRF_CSN_HIGH();
    return val;
}

void nrf_write_reg(uint8_t reg, uint8_t val)
{
    NRF_CSN_LOW();
    spi_xfer(NRF_CMD_W_REGISTER(reg));
    spi_xfer(val);
    NRF_CSN_HIGH();
}

void nrf_write_addr(uint8_t reg, const uint8_t *addr5)
{
    NRF_CSN_LOW();
    spi_xfer(NRF_CMD_W_REGISTER(reg));
    for (int i = 0; i < NRF_ADDR_WIDTH; i++) {
        spi_xfer(addr5[i]);
    }
    NRF_CSN_HIGH();
}

void nrf_clear_irq_flags(void)
{
    nrf_write_reg(NRF_REG_STATUS, NRF_STATUS_RX_DR|NRF_STATUS_TX_DS|NRF_STATUS_MAX_RT);
}

void nrf_flush_tx(void) { cmd_only(NRF_CMD_FLUSH_TX); }
void nrf_flush_rx(void) { cmd_only(NRF_CMD_FLUSH_RX); }


void nrf_init_common(const uint8_t *addr5)
{
    NRF_CE_LOW();
    NRF_CSN_HIGH();
    HAL_Delay(5);

    nrf_write_reg(NRF_REG_SETUP_AW, 0x03);
    nrf_write_reg(NRF_REG_EN_AA, 0x00);       // Disable auto-acknowledgment on all data pipes
    nrf_write_reg(NRF_REG_SETUP_RETR, 0x00);  // Retransmissions are not needed when auto-acknowledgment is disabled

    nrf_write_reg(NRF_REG_EN_RXADDR, 0x01);      // Enable RX pipe 0

    nrf_write_reg(NRF_REG_RF_CH, NRF_CHANNEL);          // 76 (0x4C)
    nrf_write_reg(NRF_REG_RF_SETUP, NRF_RF_SETUP_1MB_0DBM); // 1 Mbps, 0 dBm

    nrf_write_addr(NRF_REG_TX_ADDR, addr5);  // Use the same address for TX and RX pipe 0
    nrf_write_addr(NRF_REG_RX_ADDR_P0, addr5);

    nrf_write_reg(NRF_REG_RX_PW_P0, NRF_FIXED_PAYLOAD_LEN); // Use fixed payload length
    nrf_write_reg(NRF_REG_DYNPD, 0x00);      // Disable dynamic payload length
    nrf_write_reg(NRF_REG_FEATURE, 0x00);      // Disable extra feature register options

    nrf_clear_irq_flags();
    nrf_flush_rx();
    nrf_flush_tx();
}


// Convenience initialization with a default 5-byte address
void nrf_init(void)
{
    static const uint8_t addr[NRF_ADDR_WIDTH] = {0xE7,0xE7,0xE7,0xE7,0xE7};
    nrf_init_common(addr);
}


void nrf_set_rx_mode(void)
{
    NRF_CE_LOW();
    uint8_t cfg = NRF_CONFIG_EN_CRC |
                  NRF_CONFIG_CRCO |   // 2-byte CRC
                  NRF_CONFIG_PWR_UP |
                  NRF_CONFIG_PRIM_RX;
    nrf_write_reg(NRF_REG_CONFIG, cfg);
    HAL_Delay(2);
    NRF_CE_HIGH();
    HAL_Delay(1);
}


void nrf_set_tx_mode(void)
{
    NRF_CE_LOW();
    uint8_t cfg = NRF_CONFIG_EN_CRC |
                  NRF_CONFIG_CRCO |   // 2-byte CRC
                  NRF_CONFIG_PWR_UP;
    nrf_write_reg(NRF_REG_CONFIG, cfg);
    HAL_Delay(2);
}


uint8_t nrf_tx_send(const uint8_t *data, uint8_t len)
{
    if (!data || len == 0 || len > NRF_FIXED_PAYLOAD_LEN)
        return NRF_ERR_BADLEN;

    uint8_t tmp[NRF_FIXED_PAYLOAD_LEN];

    // Build fixed-length payload
    for (uint8_t i = 0; i < NRF_FIXED_PAYLOAD_LEN; i++)
        tmp[i] = (i < len) ? data[i] : 0x00;

    // Prepare transmitter state
    NRF_CE_LOW();
    nrf_clear_irq_flags();
    nrf_flush_tx();

    // Load TX payload into the FIFO
    NRF_CSN_LOW();
    spi_xfer(NRF_CMD_W_TX_PAYLOAD);
    for (uint8_t i = 0; i < NRF_FIXED_PAYLOAD_LEN; i++)
        spi_xfer(tmp[i]);
    NRF_CSN_HIGH();

    // Keep CE high long enough to guarantee packet transmission on this hardware
    NRF_CE_HIGH();
    HAL_Delay(1);
    NRF_CE_LOW();

    // Wait for transmission result
    uint32_t t0 = HAL_GetTick();
    while (1)
    {
        uint8_t st = nrf_get_status();

        if (st & NRF_STATUS_TX_DS)
        {
            nrf_clear_irq_flags();
            return NRF_OK;
        }

        if (st & NRF_STATUS_MAX_RT)
        {
            nrf_clear_irq_flags();
            nrf_flush_tx();
            return NRF_ERR_MAX_RT;
        }

        if (HAL_GetTick() - t0 > NRF_TX_WAIT_TIMEOUT_MS)
        {
            nrf_clear_irq_flags();
            nrf_flush_tx();
            return NRF_ERR_TIMEOUT;
        }
    }
}

uint8_t nrf_rx_read_buf(uint8_t *data, uint8_t len_expected)
{
	if (!data || len_expected == 0 || len_expected > NRF_FIXED_PAYLOAD_LEN) {
		return 0;
	}

    // Check FIFO status instead of RX_DR to avoid missing queued packets
    if (nrf_read_reg(NRF_REG_FIFO_STATUS) & 0x01) {
    	return 0; // FIFO is empty
    }

    NRF_CSN_LOW();
    (void)spi_xfer(NRF_CMD_R_RX_PAYLOAD);
    for (uint8_t i = 0; i < len_expected; ++i) {
        data[i] = spi_xfer(0xFF);
    }
    NRF_CSN_HIGH();

    nrf_clear_irq_flags(); // Clear IRQ flags after payload read
    return 1;
}


void nrf_read_addr(uint8_t reg, uint8_t *addr5)
{
    NRF_CSN_LOW();
    spi_xfer(NRF_CMD_R_REGISTER(reg));
    for (int i = 0; i < NRF_ADDR_WIDTH; i++) {
        addr5[i] = spi_xfer(0xFF);
    }
    NRF_CSN_HIGH();
}
