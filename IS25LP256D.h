#ifndef IS25LP256D_H
#define IS25LP256D_H

#include <stdint.h>
#include "main.h"   /* для HAL_StatusTypeDef, заменить под ваш MCU */

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 *                  COMMAND OPCODES
 * ============================================================ */

/* Reset */
#define IS25_CMD_RSTEN        0x66U
#define IS25_CMD_RST          0x99U

/* Addressing */
#define IS25_CMD_EN4B         0xB7U    /* Enter 4-byte address mode */
#define IS25_CMD_EX4B         0xE9U    /* Exit 4-byte address mode */

/* Write enable/disable */
#define IS25_CMD_WREN         0x06U
#define IS25_CMD_WRDI         0x04U

/* JEDEC ID */
#define IS25_CMD_RDID         0x9FU
#define IS25_CMD_RDUID        0x4BU
#define IS25_CMD_RDSFDP       0x5AU

/* Status & configuration registers */
#define IS25_CMD_RDSR         0x05U
#define IS25_CMD_WRSR         0x01U
#define IS25_CMD_RDFR         0x48U
#define IS25_CMD_WRFR         0x42U
#define IS25_CMD_RDRP         0x61U
#define IS25_CMD_SRPNV        0x65U
#define IS25_CMD_SRPV         0x63U
#define IS25_CMD_RDERP        0x81U
#define IS25_CMD_SERPNV       0x85U
#define IS25_CMD_SERPV        0x83U
#define IS25_CMD_CLERP        0x82U
#define IS25_CMD_RDBR         0x16U
#define IS25_CMD_WRBRV        0x17U
#define IS25_CMD_WRBRNV       0x18U
#define IS25_CMD_RDASP        0x2BU
#define IS25_CMD_PGASP        0x2FU

/* Program / erase */
#define IS25_CMD_PP           0x02U
#define IS25_CMD_PP4          0x12U
#define IS25_CMD_QPP          0x32U
#define IS25_CMD_QPP4         0x38U
#define IS25_CMD_SE4K         0x20U
#define IS25_CMD_SE4K4        0x21U
#define IS25_CMD_BE32K        0x52U
#define IS25_CMD_BE32K4       0x5CU
#define IS25_CMD_BE64K        0xD8U
#define IS25_CMD_BE64K4       0xDCU
#define IS25_CMD_CER1         0xC7U
#define IS25_CMD_CER2         0x60U

/* Read */
#define IS25_CMD_READ         0x03U
#define IS25_CMD_READ4        0x13U
#define IS25_CMD_FREAD        0x0BU
#define IS25_CMD_FREAD4       0x0CU
#define IS25_CMD_FRDO         0xEBU
#define IS25_CMD_4FRDO        0xECU
#define IS25_CMD_FRQO         0x6BU
#define IS25_CMD_4FRQO        0x6CU
#define IS25_CMD_FRQDTR       0xEDU

/* QPI */
#define IS25_CMD_QPIEN        0x35U
#define IS25_CMD_QPIDI        0xF5U

/* Protection registers (DYB/PPB/PLB/Password) */
#define IS25_CMD_RDDYB        0xFAU
#define IS25_CMD_WRDYB        0xFBU
#define IS25_CMD_RDPPB        0xFCU
#define IS25_CMD_PGPPB        0xFDU
#define IS25_CMD_ERPPB        0xE4U
#define IS25_CMD_RDPLB        0xA7U
#define IS25_CMD_WRPLB        0xA6U
#define IS25_CMD_RDPWD        0xE7U
#define IS25_CMD_PGPWD        0xE8U
#define IS25_CMD_UNPWD        0xE9U

/* ============================================================
 *                  REGISTERS
 * ============================================================ */

/* Status Register */
typedef union {
    uint8_t byte;
    struct {
        uint8_t WIP   : 1;
        uint8_t WEL   : 1;
        uint8_t BP0   : 1;
        uint8_t BP1   : 1;
        uint8_t BP2   : 1;
        uint8_t BP3   : 1;
        uint8_t QE    : 1;
        uint8_t SRWD  : 1;
    } bits;
} IS25LP256D_StatusReg_t;

/* Function Register */
typedef union {
    uint8_t byte;
    struct {
        uint8_t IRL0   : 1;
        uint8_t IRL1   : 1;
        uint8_t PSUS   : 1;
        uint8_t ESUS   : 1;
        uint8_t TBS    : 1;
        uint8_t RSV5   : 1;
        uint8_t RSTSEL : 1;
        uint8_t RSTDIS : 1;
    } bits;
} IS25LP256D_FunctionReg_t;

/* Read Parameters Register */
typedef union {
    uint8_t byte;
    struct {
        uint8_t BL0         : 1;
        uint8_t BL1         : 1;
        uint8_t WE          : 1;
        uint8_t DummyCycles : 4;
        uint8_t HRSEL       : 1;
    } bits;
} IS25LP256D_ReadParamReg_t;

/* Extended Read Register */
typedef union {
    uint8_t byte;
    struct {
        uint8_t ODS0   : 1;
        uint8_t ODS1   : 1;
        uint8_t ODS2   : 1;
        uint8_t RSV3   : 1;
        uint8_t RSV4   : 1;
        uint8_t P_ERR  : 1;
        uint8_t E_ERR  : 1;
        uint8_t PROT_E : 1;
    } bits;
} IS25LP256D_ExtReadReg_t;

/* Bank Address Register */
typedef union {
    uint8_t byte;
    struct {
    	uint8_t EXTADD : 1;
    	uint8_t        : 6;
        uint8_t BA0    : 1;
    } bits;
} IS25LP256D_BankAddrReg_t;

/* ASP Register */
typedef union {
    uint8_t byte;
    struct {
        uint8_t RSV0   : 6;
        uint8_t ASP6   : 1;
        uint8_t ASP7   : 1;
    } bits;
} IS25LP256D_ASPReg_t;

/* AutoBoot Register (32-bit) */
typedef union {
    uint32_t word;
    struct {
        uint32_t ABSA : 24;
        uint32_t ABSD : 7;
        uint32_t ABE  : 1;
    } bits;
} IS25LP256D_AutoBootReg_t;

/* DYB (Dynamic Protection Bits) */
typedef union {
    uint8_t byte;
    struct {
        uint8_t DYB : 1;
        uint8_t RSV : 7;
    } bits;
} IS25LP256D_DYB_t;

/* PPB (Persistent Protection Bits) */
typedef union {
    uint8_t byte;
    struct {
        uint8_t PPB : 1;
        uint8_t RSV : 7;
    } bits;
} IS25LP256D_PPB_t;

/* PLB (PPB Lock Bits) */
typedef union {
    uint8_t byte;
    struct {
        uint8_t PLB : 1;
        uint8_t RSV : 7;
    } bits;
} IS25LP256D_PLB_t;

/* Password Register (64-bit) */
typedef struct {
    uint8_t bytes[8];
} IS25LP256D_PasswordReg_t;


typedef struct {
	IS25LP256D_StatusReg_t StatusReg;
	IS25LP256D_FunctionReg_t FunctionReg;
	IS25LP256D_ReadParamReg_t ReadParamReg;
	IS25LP256D_ExtReadReg_t ExtReadReg;
	IS25LP256D_BankAddrReg_t BankAddrReg;
	IS25LP256D_ASPReg_t ASPReg;
	IS25LP256D_AutoBootReg_t AutoBootReg;
	IS25LP256D_DYB_t DYBReg;
	IS25LP256D_PPB_t PPBReg;
	IS25LP256D_PLB_t PLBReg;
	IS25LP256D_PasswordReg_t PasswordReg;
}IS25LP256D_Regs_t;

typedef struct {
	IS25LP256D_Regs_t Regs;
	QSPI_HandleTypeDef *qspi;
	uint8_t QPIEnabled;
}IS25LP256D_t;
/* ============================================================
 *                  DRIVER API PROTOTYPES
 * ============================================================ */

HAL_StatusTypeDef IS25_Init(QSPI_HandleTypeDef *qspi);
HAL_StatusTypeDef IS25_Read(uint32_t addr, uint8_t *pData, uint32_t size);
/**
 * @brief  Write arbitrary size buffer into flash (auto-split into 256B pages).
 * @param  addr   32-bit flash address
 * @param  pData  Data buffer pointer
 * @param  size   Number of bytes to write
 * @retval HAL status
 */
HAL_StatusTypeDef IS25_Write(uint32_t addr, const uint8_t *pData, uint32_t size);
HAL_StatusTypeDef IS25_EnableMemoryMapped(void);
HAL_StatusTypeDef IS25_ReadID(uint8_t *id, uint32_t size);
HAL_StatusTypeDef IS25_SetDummyCycles(uint8_t dc);
/**
 * @brief  Erase one 4KB sector.
 * @param  addr  32-bit flash address (sector-aligned)
 * @retval HAL status
 */
HAL_StatusTypeDef IS25_EraseSector4K(uint32_t addr);

/**
 * @brief  Erase one 32KB block.
 * @param  addr  32-bit flash address (block-aligned)
 * @retval HAL status
 */
HAL_StatusTypeDef IS25_EraseBlock32K(uint32_t addr);

/**
 * @brief  Erase one 64KB block.
 * @param  addr  32-bit flash address (block-aligned)
 * @retval HAL status
 */
HAL_StatusTypeDef IS25_EraseBlock64K(uint32_t addr);
#ifdef __cplusplus
}
#endif

#endif /* IS25LP256D_H */

