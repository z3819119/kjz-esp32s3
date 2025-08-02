#include "remote.h"
#include "esp_log.h"
#include "freertos/queue.h"

static const char *TAG = "remote";

uint32_t s_nec_code_address = 0;
uint32_t s_nec_code_command = 0;
QueueHandle_t receive_queue;

// 初始化红外接收
esp_err_t remote_rx_init(void) {
    rmt_config_t rmt_rx = {
        .channel = RMT_RX_CHANNEL,
        .gpio_num = RMT_RX_GPIO_NUM,
        .clk_div = RMT_CLK_DIV,
        .mode = RMT_MODE_RX,
        .rx_config = {
            .idle_threshold = 1000 * RMT_TICK_10_US,  // 10ms无信号视为空闲
        }
    };
    ESP_ERROR_CHECK(rmt_config(&rmt_rx));
    ESP_ERROR_CHECK(rmt_driver_install(rmt_rx.channel, 1000, 0));
    
    // 创建接收队列
    receive_queue = xQueueCreate(1, sizeof(rmt_rx_done_event_data_t));
    ESP_ERROR_CHECK(rmt_register_rx_done_event_callback(
        [](rmt_channel_t channel, const rmt_rx_done_event_data_t *edata, void *user_data) {
            BaseType_t high_task_wakeup = pdFALSE;
            xQueueSendFromISR(receive_queue, edata, &high_task_wakeup);
            return high_task_wakeup;
        }, NULL, ESP_INT_FLAG_LEVEL1));
    
    return ESP_OK;
}

// 初始化红外发送
esp_err_t remote_tx_init(void) {
    rmt_config_t rmt_tx = {
        .channel = RMT_TX_CHANNEL,
        .gpio_num = RMT_TX_GPIO_NUM,
        .clk_div = RMT_CLK_DIV,
        .mode = RMT_MODE_TX,
        .tx_config = {
            .carrier_freq_hz = 38000,    // 38kHz载波
            .carrier_duty_percent = 33,  // 33%占空比
            .carrier_level = RMT_CARRIER_LEVEL_HIGH,
            .idle_level = RMT_IDLE_LEVEL_LOW,
        }
    };
    ESP_ERROR_CHECK(rmt_config(&rmt_tx));
    ESP_ERROR_CHECK(rmt_driver_install(rmt_tx.channel, 0, 0));
    return ESP_OK;
}

// 发送NEC格式红外数据
esp_err_t remote_send_nec(uint32_t address, uint32_t command) {
    rmt_item32_t items[67];  // 1个起始位 + 32位数据 + 1个停止位
    int item_num = 0;

    // 起始码
    items[item_num].duration0 = NEC_HEADER_MARK / 10;
    items[item_num].level0 = 1;
    items[item_num].duration1 = NEC_HEADER_SPACE / 10;
    items[item_num].level1 = 0;
    item_num++;

    // 发送地址 (8位 + 8位反码)
    for (int i = 0; i < 16; i++) {
        items[item_num].duration0 = NEC_BIT_MARK / 10;
        items[item_num].level0 = 1;
        
        if (address & (1 << i)) {
            items[item_num].duration1 = NEC_BIT_ONE_SPACE / 10;
        } else {
            items[item_num].duration1 = NEC_BIT_ZERO_SPACE / 10;
        }
        items[item_num].level1 = 0;
        item_num++;
    }

    // 发送命令 (8位 + 8位反码)
    for (int i = 0; i < 16; i++) {
        items[item_num].duration0 = NEC_BIT_MARK / 10;
        items[item_num].level0 = 1;
        
        if (command & (1 << i)) {
            items[item_num].duration1 = NEC_BIT_ONE_SPACE / 10;
        } else {
            items[item_num].duration1 = NEC_BIT_ZERO_SPACE / 10;
        }
        items[item_num].level1 = 0;
        item_num++;
    }

    // 停止位
    items[item_num].duration0 = NEC_BIT_MARK / 10;
    items[item_num].level0 = 1;
    items[item_num].duration1 = 0;
    items[item_num].level1 = 0;
    item_num++;

    return rmt_write_items(RMT_TX_CHANNEL, items, item_num, true);
}

// 解析NEC帧数据
bool nec_parse_frame(rmt_symbol_word_t *symbols, size_t symbol_num) {
    if (symbol_num < 34) {  // 最少需要34个符号(1+32+1)
        return false;
    }

    // 检查起始码
    if (symbols[0].duration0 < NEC_HEADER_MARK * 0.8 / 10 || 
        symbols[0].duration0 > NEC_HEADER_MARK * 1.2 / 10 ||
        symbols[0].duration1 < NEC_HEADER_SPACE * 0.8 / 10 ||
        symbols[0].duration1 > NEC_HEADER_SPACE * 1.2 / 10) {
        return false;
    }

    // 解析地址和命令
    s_nec_code_address = 0;
    s_nec_code_command = 0;

    // 解析地址 (16位)
    for (int i = 0; i < 16; i++) {
        if (symbols[i + 1].duration1 > (NEC_BIT_ONE_SPACE + NEC_BIT_ZERO_SPACE) / 2 / 10) {
            s_nec_code_address |= (1 << i);
        }
    }

    // 解析命令 (16位)
    for (int i = 0; i < 16; i++) {
        if (symbols[i + 17].duration1 > (NEC_BIT_ONE_SPACE + NEC_BIT_ZERO_SPACE) / 2 / 10) {
            s_nec_code_command |= (1 << i);
        }
    }

    ESP_LOGI(TAG, "NEC code: address=0x%04X, command=0x%04X", 
             s_nec_code_address, s_nec_code_command);
    return true;
}