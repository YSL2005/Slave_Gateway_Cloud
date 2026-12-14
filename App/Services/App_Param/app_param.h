/**
 * @file    app_param.h
 * @brief   掉电保存的参数区（双页冗余）。
 *
 * 为什么需要它：
 *   从机地址、角色、波特率如果写死在代码里，一台设备一份固件，
 *   量产时无法用同一份固件刷所有设备。参数区让"固件唯一、配置不同"。
 *
 * 双页冗余的原因：
 *   Flash 写之前必须先擦整页。擦除过程中断电，这一页就是废的。
 *   所以保留 A/B 两页，写的时候只动"旧"的那一页，另一页始终是完整的。
 */
#ifndef APP_PARAM_H
#define APP_PARAM_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define APP_PARAM_MAGIC         ( 0x50415241U )   /* "PARA" */
#define APP_PARAM_VERSION       ( 1U )

/** 从机角色：决定寄存器映射和本地行为 */
typedef enum
{
    APP_ROLE_COLLECTOR = 1,     /**< 采集：温湿度等模拟量 */
    APP_ROLE_MOTOR     = 2,     /**< 电机：设定值 + PWM 输出 */
    APP_ROLE_IO        = 3      /**< 数字 IO：开关量 + 本地联锁 */
} AppRole_t;

/** 参数结构（长度必须是偶数，适配半字编程） */
typedef struct
{
    uint32_t magic;             /* APP_PARAM_MAGIC */
    uint32_t seq;               /* 递增序号，A/B 两页取大的 */
    uint16_t version;           /* 结构体版本，升级时兼容用 */
    uint8_t  slave_addr;        /* Modbus 从站地址 1~247 */
    uint8_t  role;              /* AppRole_t */
    uint32_t baudrate;          /* 9600 / 19200 / 115200 */
    uint8_t  parity;            /* 0=NONE 1=ODD 2=EVEN（与 eMBParity 一致）*/
    uint8_t  stop_bits;         /* 1 或 2 */
    uint8_t  reserved[ 2 ];
    uint32_t crc;               /* 前面所有字节的 CRC32 */
} app_param_t;

/**
 * @brief 上电加载参数。从 A/B 两页中选出有效且序号更大的一份。
 * @note  两页都无效时自动使用默认值，并在内部把结果写回 A 页。
 *        必须在 eMBInit 之前调用。
 * @return true 表示读到的是 flash 里的有效参数；false 表示用了默认值
 */
bool App_Param_Load( void );

/** 取当前生效的参数（只读，指向 RAM 副本） */
const app_param_t * App_Param_Get( void );

/**
 * @brief 保存参数到"较旧"的那一页，并立即生效（更新 RAM 副本）。
 * @note  会擦除 1 页，耗时 20~40 ms，期间中断被屏蔽。
 *        不要在 Modbus 通信高峰期调用。
 * @return true 成功
 */
bool App_Param_Save( const app_param_t * pNew );

/** 用默认值填充一个结构体 */
void App_Param_GetDefault( app_param_t * pOut );

/** 当前生效参数是否来自默认值（从未被保存过） */
bool App_Param_IsDefault( void );

#ifdef __cplusplus
}
#endif

#endif /* APP_PARAM_H */
