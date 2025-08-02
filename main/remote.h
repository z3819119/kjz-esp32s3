#ifndef REMOTE_H
#define REMOTE_H

#include "driver/rmt.h"
#include "esp_err.h"

// 红外接收相关
#define RMT_RX_CHANNEL    RMT_CHANNEL_0
#define RMT_RX_GPIO_NUM   18  // 根据实际硬件修改
#define RMT_CLK_DIV       80  // 时钟分频，80MHz/80=1MHz
#define RMT_TICK_10_US    (1000000 / 10000)  // 10us

// 红外发送相关
#define RMT_TX_CHANNEL    RMT_CHANNEL_1
#define RMT_TX_GPIO_NUM   19  // 根据实际硬件修改

// NEC协议相关
#define NEC_HEADER_MARK    9000
#define NEC_HEADER_SPACE   4500
#define NEC_BIT_MARK       560
#define NEC_BIT_ONE_SPACE  1690
#define NEC_BIT_ZERO_SPACE 560
#define NEC_REPEAT_SPACE   2250

extern uint32_t s_nec_code_address;
extern uint32_t s_nec_code_command;
extern QueueHandle_t receive_queue;

// 初始化红外接收
esp_err_t remote_rx_init(void);

// 初始化红外发送
esp_err_t remote_tx_init(void);

// 发送NEC格式红外数据
esp_err_t remote_send_nec(uint32_t address, uint32_t command);

// 解析NEC帧数据
bool nec_parse_frame(rmt_symbol_word_t *symbols, size_t symbol_num);

#endif