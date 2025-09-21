
/* is25lp256d.c
 *
 * Драйвер IS25WP256D для STM32 HAL QSPI (QPI режим + 4B адресация)
 */

#include "is25lp256d.h"

IS25LP256D_t IS25LP256D;
/* ---------------------------
 * Вспомогательные функции
 * --------------------------- */
/**
 * @brief  Read arbitrary register.
 * @param  cmdCode  Register read opcode
 * @param  value    Pointer to buffer
 * @param  size     Number of bytes to read
 * @retval HAL status
 */
HAL_StatusTypeDef IS25_ReadRegister(uint8_t cmdCode, uint8_t *value, uint32_t size);

/* Обёртки для популярных регистров */
HAL_StatusTypeDef IS25_ReadStatusReg(IS25LP256D_StatusReg_t *reg);
HAL_StatusTypeDef IS25_ReadFunctionReg(IS25LP256D_FunctionReg_t *reg);
HAL_StatusTypeDef IS25_ReadReadParamReg(IS25LP256D_ReadParamReg_t *reg);
HAL_StatusTypeDef IS25_ReadExtReadReg(IS25LP256D_ExtReadReg_t *reg);
HAL_StatusTypeDef IS25_ReadBankAddrReg(IS25LP256D_BankAddrReg_t *reg);
HAL_StatusTypeDef IS25_ReadASPReg(IS25LP256D_ASPReg_t *reg);
HAL_StatusTypeDef IS25_Reset(void);
HAL_StatusTypeDef IS25_WriteRegister(uint8_t regAdr, uint8_t *reg);

/* Ожидание окончания операции (WIP=0) */
static HAL_StatusTypeDef IS25_WaitForReady(uint32_t timeout)
{
    QSPI_CommandTypeDef cmd = {0};
    uint8_t status;

    cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    cmd.Instruction       = IS25_CMD_RDSR;
    cmd.AddressMode       = QSPI_ADDRESS_NONE;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_4_LINES;
    cmd.DummyCycles       = 0;
    cmd.NbData            = 1;

    uint32_t tickstart = HAL_GetTick();

    do {
        if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
            return HAL_ERROR;
        if (HAL_QSPI_Receive(IS25LP256D.qspi, &status, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
            return HAL_ERROR;
        if (!(status & 0x01)) { /* WIP бит */
            return HAL_OK;
        }
    } while ((HAL_GetTick() - tickstart) < timeout);

    return HAL_TIMEOUT;
}

/* Write Enable */
static HAL_StatusTypeDef IS25_WriteEnable(void)
{
    QSPI_CommandTypeDef cmd = {0};
    cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    cmd.Instruction       = IS25_CMD_WREN;
    cmd.AddressMode       = QSPI_ADDRESS_NONE;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_NONE;
    return HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE);
}

/* ---------------------------
 * API
 * --------------------------- */

HAL_StatusTypeDef IS25_Init(QSPI_HandleTypeDef *qspi)
{

    QSPI_CommandTypeDef cmd = {0};
    IS25LP256D.qspi = qspi;

    IS25_Reset();
    IS25_ReadStatusReg(&IS25LP256D.Regs.StatusReg);
    if(IS25LP256D.Regs.StatusReg.bits.QE == 0){
    	IS25LP256D.Regs.StatusReg.bits.QE = 1;
    	IS25_WriteRegister(IS25_CMD_WRSR, &IS25LP256D.Regs.StatusReg.byte);
    }
    cmd.InstructionMode = QSPI_INSTRUCTION_1_LINE;
    cmd.AddressMode     = QSPI_ADDRESS_NONE;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode        = QSPI_DATA_NONE;

    /* Enter 4-byte Address Mode (1-line) */
    cmd.Instruction = IS25_CMD_EN4B;
    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    /* Enable QPI (1-line команда) */
    cmd.Instruction = IS25_CMD_QPIEN;
    cmd.DataMode = QSPI_DATA_NONE;
    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;
    IS25LP256D.QPIEnabled =1;

    IS25_SetDummyCycles(14);
    if (IS25_WaitForReady(100) != HAL_OK) return HAL_ERROR;
    IS25_ReadReadParamReg(&IS25LP256D.Regs.ReadParamReg);
    IS25_ReadStatusReg(&IS25LP256D.Regs.StatusReg);
    IS25_ReadBankAddrReg(&IS25LP256D.Regs.BankAddrReg);
    return HAL_OK;
}

HAL_StatusTypeDef IS25_Read(uint32_t addr, uint8_t *pData, uint32_t size)
{
    QSPI_CommandTypeDef cmd = {0};

    cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    cmd.Instruction       = 0xEC;
    cmd.AddressMode       = QSPI_ADDRESS_4_LINES;
    cmd.AddressSize       = QSPI_ADDRESS_32_BITS;
    cmd.Address           = addr;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_4_LINES;
    cmd.DummyCycles       = IS25LP256D.Regs.ReadParamReg.bits.DummyCycles;
    cmd.NbData            = size;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    if (HAL_QSPI_Receive(IS25LP256D.qspi, pData, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    return HAL_OK;
}

/**
 * @brief  Запись произвольного количества данных во флеш.
 *         Делит запись на страницы (256B).
 * @param  addr   Начальный адрес (32-bit)
 * @param  pData  Указатель на буфер с данными
 * @param  size   Размер данных в байтах
 * @retval HAL status
 */
HAL_StatusTypeDef IS25_Write(uint32_t addr, const uint8_t *pData, uint32_t size)
{
    HAL_StatusTypeDef status = HAL_OK;
    uint32_t remaining = size;
    uint32_t current_addr = addr;
    const uint8_t *current_buf = pData;

    while (remaining > 0) {
        /* Вычисляем сколько влезет в текущую страницу */
        uint32_t page_offset = current_addr % 256;
        uint32_t chunk = 256 - page_offset;
        if (chunk > remaining) {
            chunk = remaining;
        }

        /* WREN */
        if (IS25_WriteEnable() != HAL_OK) {
            return HAL_ERROR;
        }

        /* Команда Page Program */
        QSPI_CommandTypeDef cmd = {0};
        cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
        cmd.Instruction       = IS25_CMD_PP4;
        cmd.AddressMode       = QSPI_ADDRESS_4_LINES;
        cmd.AddressSize       = QSPI_ADDRESS_32_BITS;
        cmd.Address           = current_addr;
        cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
        cmd.DataMode          = QSPI_DATA_4_LINES;
        cmd.DummyCycles       = 0;
        cmd.NbData            = chunk;

        if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) {
            return HAL_ERROR;
        }

        if (HAL_QSPI_Transmit(IS25LP256D.qspi, (uint8_t*)current_buf, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK) {
            return HAL_ERROR;
        }

        /* Ждём окончания программирования */
        status = IS25_WaitForReady(1500);
        if (status != HAL_OK) {
            return status;
        }

        /* Переходим к следующему блоку */
        current_addr += chunk;
        current_buf  += chunk;
        remaining    -= chunk;
    }

    return HAL_OK;
}

HAL_StatusTypeDef IS25_EnableMemoryMapped(void)
{
    QSPI_CommandTypeDef cmd = {0};
    QSPI_MemoryMappedTypeDef cfg = {0};

    cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    cmd.Instruction       = 0xEC;
    cmd.AddressMode       = QSPI_ADDRESS_4_LINES;
    cmd.AddressSize       = QSPI_ADDRESS_32_BITS;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_4_LINES;
    cmd.DummyCycles       = IS25LP256D.Regs.ReadParamReg.bits.DummyCycles;
    cmd.SIOOMode = QSPI_SIOO_INST_EVERY_CMD;

    cmd.DdrMode = QSPI_DDR_MODE_DISABLE;
    cfg.TimeOutActivation = QSPI_TIMEOUT_COUNTER_DISABLE;

    return HAL_QSPI_MemoryMapped(IS25LP256D.qspi, &cmd, &cfg);
}

HAL_StatusTypeDef IS25_ReadID(uint8_t *id, uint32_t size)
{
    if (size < 3) return HAL_ERROR;

    QSPI_CommandTypeDef cmd = {0};

    if(IS25LP256D.QPIEnabled){
    	cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    	cmd.DataMode          = QSPI_DATA_4_LINES;
    }else {
    	cmd.InstructionMode   = QSPI_INSTRUCTION_1_LINE;
    	cmd.DataMode          = QSPI_DATA_1_LINE;
    }

    cmd.Instruction       = IS25_CMD_RDID;
    cmd.AddressMode       = QSPI_ADDRESS_NONE;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;

    cmd.DummyCycles       = 0;
    cmd.NbData            = size;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    if (HAL_QSPI_Receive(IS25LP256D.qspi, id, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    return HAL_OK;
}

HAL_StatusTypeDef IS25_SetDummyCycles(uint8_t dc)
{
    uint8_t reg = (dc & 0x0F) << 3;

    if (IS25_WriteEnable() != HAL_OK) return HAL_ERROR;

    QSPI_CommandTypeDef cmd = {0};
    cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    cmd.Instruction       = IS25_CMD_SRPV;
    cmd.AddressMode       = QSPI_ADDRESS_NONE;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_4_LINES;
    cmd.DummyCycles       = 0;
    cmd.NbData            = 1;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;
    if (HAL_QSPI_Transmit(IS25LP256D.qspi, &reg, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    return IS25_WaitForReady(500);
}

/* Стирание 4KB сектора */
HAL_StatusTypeDef IS25_EraseSector4K(uint32_t addr)
{
    if (IS25_WriteEnable() != HAL_OK) return HAL_ERROR;

    QSPI_CommandTypeDef cmd = {0};
    cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    cmd.Instruction       = IS25_CMD_SE4K4;
    cmd.AddressMode       = QSPI_ADDRESS_4_LINES;
    cmd.AddressSize       = QSPI_ADDRESS_32_BITS;
    cmd.Address           = addr;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_NONE;
    cmd.DummyCycles       = 0;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    return IS25_WaitForReady(400); /* до 400ms на сектор */
}

/* Стирание 32KB блока */
HAL_StatusTypeDef IS25_EraseBlock32K(uint32_t addr)
{
    if (IS25_WriteEnable() != HAL_OK) return HAL_ERROR;

    QSPI_CommandTypeDef cmd = {0};
    cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    cmd.Instruction       = IS25_CMD_BE32K4;
    cmd.AddressMode       = QSPI_ADDRESS_4_LINES;
    cmd.AddressSize       = QSPI_ADDRESS_32_BITS;
    cmd.Address           = addr;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_NONE;
    cmd.DummyCycles       = 0;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    return IS25_WaitForReady(2000); /* до 2s */
}

/* Стирание 64KB блока */
HAL_StatusTypeDef IS25_EraseBlock64K(uint32_t addr)
{
    if (IS25_WriteEnable() != HAL_OK) return HAL_ERROR;

    QSPI_CommandTypeDef cmd = {0};
    cmd.InstructionMode   = QSPI_INSTRUCTION_4_LINES;
    cmd.Instruction       = IS25_CMD_BE64K4;
    cmd.AddressMode       = QSPI_ADDRESS_4_LINES;
    cmd.AddressSize       = QSPI_ADDRESS_32_BITS;
    cmd.Address           = addr;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_NONE;
    cmd.DummyCycles       = 0;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    return IS25_WaitForReady(3000); /* до 3s */
}

/* Универсальное чтение регистра */
HAL_StatusTypeDef IS25_ReadRegister(uint8_t cmdCode, uint8_t *value, uint32_t size)
{
    QSPI_CommandTypeDef cmd = {0};

    /* Определяем режим: SPI (1-line) или QPI (4-line) */
    cmd.InstructionMode   = IS25LP256D.QPIEnabled ? QSPI_INSTRUCTION_4_LINES : QSPI_INSTRUCTION_1_LINE;
    cmd.Instruction       = cmdCode;
    cmd.AddressMode       = QSPI_ADDRESS_NONE;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = IS25LP256D.QPIEnabled  ? QSPI_DATA_4_LINES : QSPI_DATA_1_LINE;
    cmd.DummyCycles       = 0;
    cmd.NbData            = size;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    if (HAL_QSPI_Receive(IS25LP256D.qspi, value, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    return HAL_OK;
}

HAL_StatusTypeDef IS25_WriteRegister(uint8_t regAdr, uint8_t *reg)
{
//    uint8_t reg = (dc & 0x0F) << 4;
	IS25_WaitForReady(500);
    if (IS25_WriteEnable() != HAL_OK) return HAL_ERROR;

    QSPI_CommandTypeDef cmd = {0};
    cmd.InstructionMode   = IS25LP256D.QPIEnabled ? QSPI_INSTRUCTION_4_LINES : QSPI_INSTRUCTION_1_LINE;;
    cmd.Instruction       = regAdr;
    cmd.AddressMode       = QSPI_ADDRESS_NONE;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = IS25LP256D.QPIEnabled  ? QSPI_DATA_4_LINES : QSPI_DATA_1_LINE;;
    cmd.DummyCycles       = 0;
    cmd.NbData            = 1;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;
    if (HAL_QSPI_Transmit(IS25LP256D.qspi, (uint8_t*)reg, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    return IS25_WaitForReady(500);
}
/* Обёртки для удобства */
HAL_StatusTypeDef IS25_ReadStatusReg(IS25LP256D_StatusReg_t *reg)
{
    return IS25_ReadRegister(IS25_CMD_RDSR, &reg->byte, 1);
}

HAL_StatusTypeDef IS25_ReadFunctionReg(IS25LP256D_FunctionReg_t *reg)
{
    return IS25_ReadRegister(IS25_CMD_RDFR, &reg->byte, 1);
}

HAL_StatusTypeDef IS25_ReadReadParamReg(IS25LP256D_ReadParamReg_t *reg)
{
    return IS25_ReadRegister(IS25_CMD_RDRP, &reg->byte, 1);
}

HAL_StatusTypeDef IS25_ReadExtReadReg(IS25LP256D_ExtReadReg_t *reg)
{
    return IS25_ReadRegister(IS25_CMD_RDERP, &reg->byte, 1);
}

HAL_StatusTypeDef IS25_ReadBankAddrReg(IS25LP256D_BankAddrReg_t *reg)
{
    return IS25_ReadRegister(IS25_CMD_RDBR, &reg->byte, 1);
}

HAL_StatusTypeDef IS25_ReadASPReg(IS25LP256D_ASPReg_t *reg)
{
    return IS25_ReadRegister(IS25_CMD_RDASP, &reg->byte, 1);
}

/* Вспомогательная функция: отправка RSTEN + RST в указанном режиме */
static HAL_StatusTypeDef IS25_SendResetInMode(uint32_t instr_mode, uint32_t data_mode)
{
    QSPI_CommandTypeDef cmd = {0};

    cmd.InstructionMode   = instr_mode;
    cmd.Instruction       = IS25_CMD_RSTEN;
    cmd.AddressMode       = QSPI_ADDRESS_NONE;
    cmd.AlternateByteMode = QSPI_ALTERNATE_BYTES_NONE;
    cmd.DataMode          = QSPI_DATA_NONE;

    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;
    cmd.Instruction = IS25_CMD_RST;
    if (HAL_QSPI_Command(IS25LP256D.qspi, &cmd, HAL_QSPI_TIMEOUT_DEFAULT_VALUE) != HAL_OK)
        return HAL_ERROR;

    HAL_Delay(10); /* дать флешу время на сброс */

    return HAL_OK;
}

/**
 * @brief  Сброс памяти (RSTEN + RST).
 *         Отправляет команды и в SPI (1-line), и в QPI (4-line) режиме.
 *         После сброса чип всегда возвращается в SPI + 3-byte addressing.
 * @retval HAL status
 */
HAL_StatusTypeDef IS25_Reset(void)
{
    HAL_StatusTypeDef status_curr, status_other;
    IS25LP256D.QPIEnabled = 0;
    if (IS25LP256D.QPIEnabled) {
        /* Попытка QPI → затем SPI */
        status_curr  = IS25_SendResetInMode(QSPI_INSTRUCTION_4_LINES, QSPI_DATA_4_LINES);
        HAL_Delay(100);
        status_other = IS25_SendResetInMode(QSPI_INSTRUCTION_1_LINE, QSPI_DATA_1_LINE);
        HAL_Delay(100);
    } else {
        /* Попытка SPI → затем QPI */
        status_curr  = IS25_SendResetInMode(QSPI_INSTRUCTION_1_LINE, QSPI_DATA_1_LINE);
        HAL_Delay(100);
        status_other = IS25_SendResetInMode(QSPI_INSTRUCTION_4_LINES, QSPI_DATA_4_LINES);
        HAL_Delay(100);
    }

    if (status_curr == HAL_OK || status_other == HAL_OK) {
    	IS25LP256D.QPIEnabled = 0; /* после сброса всегда SPI+3B */
        return HAL_OK;
    }

    return HAL_ERROR;
}
