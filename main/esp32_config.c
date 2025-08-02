#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/event_groups.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "esp_http_server.h"
#include "cJSON.h"
#include "time.h"
#include "sys/time.h"
#include "lwip/err.h"
#include "lwip/sys.h"

// 包含项目所需的驱动头文件
#include "led.h"
#include "lcd.h"
#include "dht11.h"
#include "remote.h"
#include "relay.h"
#include "iic.h"
#include "spi.h"
#include "xl9555.h"

// 网络配置
#define AP_SSID           "ESP32S3-Config"
#define AP_PASS           "12345678"
#define AP_CHANNEL        1
#define MAX_STA_CONN      4
#define HTTP_SERVER_PORT   80

// NVS存储键名
#define NVS_WIFI_NAMESPACE "wifi_config"
#define NVS_SSID_KEY       "ssid"
#define NVS_PASS_KEY       "password"

// 时间同步相关
#define TIME_SYNC_INTERVAL 3600000  // 1小时同步一次时间
#define NTP_SERVER      "pool.ntp.org"
#define TZ_INFO         "CST-8"     // 中国标准时间

// 全局变量
static const char *TAG = "ESP32_SMART_DEVICE";
static httpd_handle_t server = NULL;
static bool wifi_connected = false;
static char wifi_ssid[32] = {0};
static char wifi_pass[64] = {0};
static char device_ip[16] = {0};
static EventGroupHandle_t s_wifi_event_group;
static const int WIFI_CONNECTED_BIT = BIT0;

// 自动化规则结构
typedef struct {
    bool valid;
    char type[5];       // "temp" 或 "humi"
    char condition[5];  // ">30" 或 "<20" 等
    char action[20];    // 动作指令
} AutoRule_t;

// 定时任务结构
typedef struct {
    bool valid;
    int relay_idx;      // 继电器编号
    char action[4];     // "on" 或 "off"
    char time_str[6];   // "HH:MM"
    char repeat[6];     // "daily" 或 "none"
} TimerTask_t;

// 全局状态变量
static AutoRule_t auto_rules[10] = {0};  // 最多10条自动化规则
static TimerTask_t timer_tasks[10] = {0};// 最多10个定时任务
static uint8_t current_temp = 0;
static uint8_t current_humi = 0;
static bool auto_ac_mode = false;
static char current_time[20] = "00:00:00";

// 网页HTML内容
static const char index_html[] = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>ESP32S3 WiFi配置</title>
    <style>
        body { font-family: Arial, sans-serif; max-width: 500px; margin: 0 auto; padding: 20px; }
        .container { text-align: center; }
        h1 { color: #333; }
        .wifi-list { text-align: left; margin: 20px 0; }
        .wifi-item { padding: 10px; border: 1px solid #ddd; margin: 5px 0; border-radius: 5px; cursor: pointer; }
        .wifi-item:hover { background-color: #f5f5f5; }
        .signal { color: #666; font-size: 0.8em; }
        form { margin-top: 30px; }
        input { width: 100%; padding: 10px; margin: 10px 0; border: 1px solid #ddd; border-radius: 5px; }
        button { background-color: #4CAF50; color: white; padding: 12px 20px; border: none; border-radius: 5px; cursor: pointer; width: 100%; font-size: 16px; }
        button:hover { background-color: #45a049; }
        .status { margin-top: 20px; padding: 10px; border-radius: 5px; display: none; }
        .success { background-color: #dff0d8; color: #3c763d; }
        .error { background-color: #f2dede; color: #a94442; }
    </style>
</head>
<body>
    <div class="container">
        <h1>ESP32S3 WiFi配置</h1>
        <p>请选择WiFi网络并输入密码</p>
        
        <div class="wifi-list" id="wifiList">
            <!-- WiFi列表将通过JavaScript动态生成 -->
        </div>
        
        <form id="configForm">
            <input type="text" id="ssid" placeholder="WiFi名称" required>
            <input type="password" id="password" placeholder="WiFi密码">
            <button type="submit">连接WiFi</button>
        </form>
        
        <div class="status" id="status"></div>
    </div>

    <script>
        // 页面加载完成后获取WiFi列表
        window.onload = function() {
            fetch('/scan')
                .then(response => response.json())
                .then(data => {
                    const wifiList = document.getElementById('wifiList');
                    data.forEach(ap => {
                        const div = document.createElement('div');
                        div.className = 'wifi-item';
                        div.innerHTML = `
                            <strong>${ap.ssid}</strong>
                            <div class="signal">信号强度: ${ap.rssi} dBm</div>
                        `;
                        div.onclick = () => {
                            document.getElementById('ssid').value = ap.ssid;
                        };
                        wifiList.appendChild(div);
                    });
                });

            // 表单提交处理
            document.getElementById('configForm').addEventListener('submit', function(e) {
                e.preventDefault();
                const ssid = document.getElementById('ssid').value;
                const password = document.getElementById('password').value;
                
                fetch('/save', {
                    method: 'POST',
                    headers: { 'Content-Type': 'application/json' },
                    body: JSON.stringify({ ssid: ssid, password: password })
                })
                .then(response => response.text())
                .then(data => {
                    const status = document.getElementById('status');
                    status.textContent = data;
                    status.style.display = 'block';
                    status.className = 'status success';
                    
                    // 5秒后刷新页面查看连接状态
                    setTimeout(() => {
                        window.location.reload();
                    }, 5000);
                })
                .catch(error => {
                    const status = document.getElementById('status');
                    status.textContent = '配置保存失败，请重试';
                    status.style.display = 'block';
                    status.className = 'status error';
                });
            });
        };
    </script>
</body>
</html>
)rawliteral";

// 连接成功页面
static const char success_html[] = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>配置成功</title>
    <style>
        body { font-family: Arial, sans-serif; text-align: center; padding: 50px; }
        .container { max-width: 500px; margin: 0 auto; }
        .success { color: #4CAF50; font-size: 24px; }
        .info { margin: 20px 0; font-size: 18px; }
        button { background-color: #4285f4; color: white; padding: 10px 20px; border: none; border-radius: 5px; cursor: pointer; }
    </style>
</head>
<body>
    <div class="container">
        <div class="success">WiFi配置成功!</div>
        <div class="info">设备已连接到网络</div>
        <div class="info">IP地址: %IP_ADDRESS%</div>
        <div class="info">您可以关闭此页面，使用控制面板连接设备</div>
        <button onclick="window.location.href='/'" style="margin-top: 20px;">重新配置</button>
    </div>
</body>
</html>
)rawliteral";

// 从NVS读取WiFi配置
static bool read_wifi_config() {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_WIFI_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGI(TAG, "NVS打开失败，没有保存的WiFi配置");
        return false;
    }

    // 读取SSID
    size_t ssid_len = sizeof(wifi_ssid);
    err = nvs_get_str(nvs_handle, NVS_SSID_KEY, wifi_ssid, &ssid_len);
    if (err != ESP_OK) {
        ESP_LOGI(TAG, "没有保存的SSID");
        nvs_close(nvs_handle);
        return false;
    }

    // 读取密码
    size_t pass_len = sizeof(wifi_pass);
    err = nvs_get_str(nvs_handle, NVS_PASS_KEY, wifi_pass, &pass_len);
    nvs_close(nvs_handle);

    if (err != ESP_OK) {
        ESP_LOGI(TAG, "没有保存的密码");
        return false;
    }

    ESP_LOGI(TAG, "读取到保存的WiFi配置: %s", wifi_ssid);
    return true;
}

// 保存WiFi配置到NVS
static bool save_wifi_config(const char *ssid, const char *password) {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_WIFI_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "无法打开NVS: %s", esp_err_to_name(err));
        return false;
    }

    // 保存SSID
    err = nvs_set_str(nvs_handle, NVS_SSID_KEY, ssid);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "保存SSID失败: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return false;
    }

    // 保存密码
    err = nvs_set_str(nvs_handle, NVS_PASS_KEY, password);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "保存密码失败: %s", esp_err_to_name(err));
        nvs_close(nvs_handle);
        return false;
    }

    // 提交更改
    err = nvs_commit(nvs_handle);
    nvs_close(nvs_handle);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS提交失败: %s", esp_err_to_name(err));
        return false;
    }

    ESP_LOGI(TAG, "WiFi配置已保存: %s", ssid);
    return true;
}

// 清除保存的WiFi配置
static void clear_wifi_config() {
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_WIFI_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err == ESP_OK) {
        nvs_erase_all(nvs_handle);
        nvs_commit(nvs_handle);
        nvs_close(nvs_handle);
        ESP_LOGI(TAG, "已清除保存的WiFi配置");
    }
}

// 扫描周围WiFi
static esp_err_t scan_wifi(void *req) {
    httpd_req_t *request = (httpd_req_t *)req;
    
    // 配置扫描参数
    wifi_scan_config_t scan_config = {
        .ssid = NULL,
        .bssid = NULL,
        .channel = 0,
        .show_hidden = true
    };

    // 开始扫描
    ESP_ERROR_CHECK(esp_wifi_scan_start(&scan_config, true));
    
    // 获取扫描结果
    uint16_t ap_count = 0;
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_num(&ap_count));
    
    wifi_ap_record_t *ap_records = malloc(sizeof(wifi_ap_record_t) * ap_count);
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&ap_count, ap_records));

    // 构建JSON响应
    char *json_response = malloc(1024 + ap_count * 128); // 预留足够空间
    strcpy(json_response, "[");
    
    for (int i = 0; i < ap_count; i++) {
        // 只添加有名称的WiFi
        if (ap_records[i].ssid[0] == '\0') continue;
        
        char ap_entry[128];
        sprintf(ap_entry, "{\"ssid\":\"%s\",\"rssi\":%d}", 
                ap_records[i].ssid, ap_records[i].rssi);
        
        if (i > 0 && json_response[strlen(json_response)-1] != '[') {
            strcat(json_response, ",");
        }
        strcat(json_response, ap_entry);
    }
    strcat(json_response, "]");

    // 发送响应
    httpd_resp_send(request, json_response, HTTPD_RESP_USE_STRLEN);
    
    // 释放资源
    free(ap_records);
    free(json_response);
    return ESP_OK;
}

// 处理根页面请求
static esp_err_t root_handler(httpd_req_t *req) {
    if (wifi_connected) {
        // 如果已连接WiFi，显示成功页面
        char response[sizeof(success_html) + 20];
        sprintf(response, success_html, device_ip);
        httpd_resp_send(req, response, HTTPD_RESP_USE_STRLEN);
    } else {
        // 否则显示配置页面
        httpd_resp_send(req, index_html, HTTPD_RESP_USE_STRLEN);
    }
    return ESP_OK;
}

// 处理保存配置请求
static esp_err_t save_handler(httpd_req_t *req) {
    char buf[128];
    ssize_t len = httpd_req_recv(req, buf, sizeof(buf)-1);
    
    if (len <= 0) {
        if (len == HTTPD_SOCK_ERR_TIMEOUT) {
            httpd_resp_send_408(req);
        }
        return ESP_FAIL;
    }
    
    buf[len] = '\0';
    
    // 解析JSON数据
    cJSON *root = cJSON_Parse(buf);
    if (!root) {
        httpd_resp_send(req, "JSON解析失败", HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }
    
    cJSON *ssid = cJSON_GetObjectItem(root, "ssid");
    cJSON *password = cJSON_GetObjectItem(root, "password");
    
    if (!ssid || !ssid->valuestring || !password) {
        cJSON_Delete(root);
        httpd_resp_send(req, "参数不完整", HTTPD_RESP_USE_STRLEN);
        return ESP_FAIL;
    }
    
    // 保存WiFi配置
    bool saved = save_wifi_config(ssid->valuestring, password->valuestring);
    cJSON_Delete(root);
    
    if (saved) {
        httpd_resp_send(req, "WiFi配置已保存，设备正在连接...", HTTPD_RESP_USE_STRLEN);
        
        // 重启WiFi连接
        esp_wifi_disconnect();
        esp_wifi_stop();
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_wifi_start();
        esp_wifi_connect();
    } else {
        httpd_resp_send(req, "保存配置失败", HTTPD_RESP_USE_STRLEN);
    }
    
    return ESP_OK;
}

// 生成系统状态的JSON响应
char* generate_status_json() {
    cJSON *root = cJSON_CreateObject();
    
    // 温湿度数据
    cJSON_AddNumberToObject(root, "temp", current_temp);
    cJSON_AddNumberToObject(root, "humi", current_humi);
    
    // 继电器状态
    cJSON *relays = cJSON_CreateArray();
    uint32_t status = relay_get_status();
    for (int i = 0; i < 30; i++) {
        cJSON_AddItemToArray(relays, cJSON_CreateNumber((status >> i) & 1));
    }
    cJSON_AddItemToObject(root, "relays", relays);
    
    // 系统信息
    cJSON_AddStringToObject(root, "time", current_time);
    cJSON_AddBoolToObject(root, "auto_ac_mode", auto_ac_mode);
    
    // 转换为字符串
    char *json_str = cJSON_PrintUnformatted(root);
    cJSON_Delete(root);
    
    return json_str;
}

// 处理GET请求 - 返回系统状态
static esp_err_t status_handler(httpd_req_t *req) {
    char *json_str = generate_status_json();
    httpd_resp_send(req, json_str, HTTPD_RESP_USE_STRLEN);
    free(json_str);
    return ESP_OK;
}

// 解析继电器控制命令
static void handle_relay_command(cJSON *params) {
    cJSON *index = cJSON_GetObjectItem(params, "index");
    cJSON *state = cJSON_GetObjectItem(params, "state");
    
    if (index && state) {
        int idx = index->valueint;
        int st = state->valueint;
        
        if (idx >= 0 && idx < 30) {
            relay_control(idx, st ? RELAY_ON : RELAY_OFF);
            ESP_LOGI(TAG, "继电器 %d 已%s", idx, st ? "开启" : "关闭");
        }
    }
    
    // 全开关控制
    cJSON *all = cJSON_GetObjectItem(params, "all");
    if (all) {
        int st = all->valueint;
        relay_control_batch(st ? 0x3FFFFFFF : 0);
        ESP_LOGI(TAG, "所有继电器已%s", st ? "开启" : "关闭");
    }
}

// 解析空调控制命令
static void handle_ac_command(cJSON *params) {
    cJSON *power = cJSON_GetObjectItem(params, "power");
    if (power) {
        remote_send_nec(0x0000, 0xBA);  // 电源命令码
        ESP_LOGI(TAG, "空调电源已切换");
    }
    
    cJSON *cool = cJSON_GetObjectItem(params, "cool");
    if (cool) {
        remote_send_nec(0x0000, 0xB8);  // 制冷命令码
        ESP_LOGI(TAG, "空调已切换到制冷模式");
    }
    
    cJSON *heat = cJSON_GetObjectItem(params, "heat");
    if (heat) {
        remote_send_nec(0x0000, 0xB9);  // 制热命令码
        ESP_LOGI(TAG, "空调已切换到制热模式");
    }
    
    cJSON *auto_mode = cJSON_GetObjectItem(params, "auto");
    if (auto_mode) {
        auto_ac_mode = auto_mode->valueint;
        ESP_LOGI(TAG, "空调自动模式已%s", auto_ac_mode ? "开启" : "关闭");
    }
    
    cJSON *temp = cJSON_GetObjectItem(params, "temp");
    if (temp) {
        // 温度调节命令处理
        ESP_LOGI(TAG, "空调温度已设置为 %d℃", temp->valueint);
    }
}

// 解析定时任务命令
static void handle_timer_command(cJSON *params) {
    cJSON *add = cJSON_GetObjectItem(params, "add");
    if (add) {
        int relay_idx = cJSON_GetObjectItem(add, "relay")->valueint;
        const char *action = cJSON_GetObjectItem(add, "action")->valuestring;
        const char *time_str = cJSON_GetObjectItem(add, "time")->valuestring;
        const char *repeat = cJSON_GetObjectItem(add, "repeat")->valuestring;
        
        // 查找空位置添加任务
        for (int i = 0; i < 10; i++) {
            if (!timer_tasks[i].valid) {
                timer_tasks[i].valid = true;
                timer_tasks[i].relay_idx = relay_idx;
                strcpy(timer_tasks[i].action, action);
                strcpy(timer_tasks[i].time_str, time_str);
                strcpy(timer_tasks[i].repeat, repeat);
                ESP_LOGI(TAG, "已添加定时任务: 继电器 %d %s 在 %s", 
                         relay_idx, action, time_str);
                break;
            }
        }
    }
    
    cJSON *del = cJSON_GetObjectItem(params, "delete");
    if (del) {
        int id = del->valueint;
        if (id >= 0 && id < 10) {
            timer_tasks[id].valid = false;
            ESP_LOGI(TAG, "已删除定时任务 %d", id);
        }
    }
}

// 解析自动化规则命令
static void handle_auto_rule_command(cJSON *params) {
    cJSON *add = cJSON_GetObjectItem(params, "add");
    if (add) {
        const char *type = cJSON_GetObjectItem(add, "type")->valuestring;
        const char *condition = cJSON_GetObjectItem(add, "condition")->valuestring;
        const char *action = cJSON_GetObjectItem(add, "action")->valuestring;
        
        // 查找空位置添加规则
        for (int i = 0; i < 10; i++) {
            if (!auto_rules[i].valid) {
                auto_rules[i].valid = true;
                strcpy(auto_rules[i].type, type);
                strcpy(auto_rules[i].condition, condition);
                strcpy(auto_rules[i].action, action);
                ESP_LOGI(TAG, "已添加自动化规则: %s%s -> %s", 
                         type, condition, action);
                break;
            }
        }
    }
    
    cJSON *del = cJSON_GetObjectItem(params, "delete");
    if (del) {
        int id = del->valueint;
        if (id >= 0 && id < 10) {
            auto_rules[id].valid = false;
            ESP_LOGI(TAG, "已删除自动化规则 %d", id);
        }
    }
}

// 处理POST请求 - 控制命令
static esp_err_t control_handler(httpd_req_t *req) {
    char buf[1024];
    ssize_t recv_size = httpd_req_recv(req, buf, sizeof(buf)-1);
    
    if (recv_size <= 0) {
        if (recv_size == HTTPD_SOCK_ERR_TIMEOUT) {
            httpd_resp_send_408(req);
        }
        return ESP_FAIL;
    }
    
    buf[recv_size] = '\0';
    cJSON *root = cJSON_Parse(buf);
    if (!root) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "解析JSON失败");
        return ESP_FAIL;
    }
    
    // 处理继电器命令
    cJSON *relay = cJSON_GetObjectItem(root, "relay");
    if (relay) {
        handle_relay_command(relay);
    }
    
    // 处理空调命令
    cJSON *ac = cJSON_GetObjectItem(root, "ac");
    if (ac) {
        handle_ac_command(ac);
    }
    
    // 处理定时任务
    cJSON *timer = cJSON_GetObjectItem(root, "timer");
    if (timer) {
        handle_timer_command(timer);
    }
    
    // 处理自动化规则
    cJSON *auto_rule = cJSON_GetObjectItem(root, "auto_rule");
    if (auto_rule) {
        handle_auto_rule_command(auto_rule);
    }
    
    cJSON_Delete(root);
    
    // 返回当前状态
    char *json_str = generate_status_json();
    httpd_resp_send(req, json_str, HTTPD_RESP_USE_STRLEN);
    free(json_str);
    
    return ESP_OK;
}

// 注册HTTP服务器路由
static httpd_handle_t start_webserver(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = WEB_SERVER_PORT;

    // 启动HTTP服务器
    if (httpd_start(&server, &config) != ESP_OK) {
        ESP_LOGE(TAG, "启动HTTP服务器失败");
        return NULL;
    }

    // 注册路由
    httpd_uri_t root = {
        .uri       = "/",
        .method    = HTTP_GET,
        .handler   = root_handler,
        .user_ctx  = NULL
    };
    httpd_register_uri_handler(server, &root);

    httpd_uri_t scan = {
        .uri       = "/scan",
        .method    = HTTP_GET,
        .handler   = scan_wifi,
        .user_ctx  = NULL
    };
    httpd_register_uri_handler(server, &scan);

    httpd_uri_t save = {
        .uri       = "/save",
        .method    = HTTP_POST,
        .handler   = save_handler,
        .user_ctx  = NULL
    };
    httpd_register_uri_handler(server, &save);

    // 状态查询接口
    httpd_uri_t status = {
        .uri       = "/status",
        .method    = HTTP_GET,
        .handler   = status_handler,
        .user_ctx  = NULL
    };
    httpd_register_uri_handler(server, &status);
    
    // 控制命令接口
    httpd_uri_t control = {
        .uri       = "/control",
        .method    = HTTP_POST,
        .handler   = control_handler,
        .user_ctx  = NULL
    };
    httpd_register_uri_handler(server, &control);

    return server;
}

// 停止HTTP服务器
static void stop_webserver(void) {
    if (server) {
        httpd_stop(server);
    }
}

// WiFi事件处理
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_connected = false;
        ESP_LOGI(TAG, "WiFi连接断开，尝试重连...");
        esp_wifi_connect();
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        
        // 更新LCD显示
        lcd_fill(0, 60, 240, 80, WHITE);
        lcd_show_string(10, 60, 240, 16, 16, "WiFi连接断开", RED);
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        sprintf(device_ip, "%d.%d.%d.%d", 
                IP2STR(&event->ip_info.ip));
        ESP_LOGI(TAG, "获取IP地址: %s", device_ip);
        wifi_connected = true;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        
        // 更新LCD显示
        lcd_fill(0, 60, 240, 80, WHITE);
        lcd_show_string(10, 60, 240, 16, 16, "WiFi已连接", GREEN);
        lcd_fill(0, 80, 240, 100, WHITE);
        lcd_show_string(10, 80, 240, 16, 16, device_ip, BLUE);
    }
}

// 初始化WiFi为STA模式(连接现有网络)
static void wifi_init_sta(void) {
    s_wifi_event_group = xEventGroupCreate();
    
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {0};
    strlcpy((char*)wifi_config.sta.ssid, wifi_ssid, sizeof(wifi_config.sta.ssid));
    strlcpy((char*)wifi_config.sta.password, wifi_pass, sizeof(wifi_config.sta.password));

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi STA模式初始化完成，正在连接: %s", wifi_ssid);
}

// 初始化WiFi为AP模式(创建热点)
static void wifi_init_ap(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = AP_SSID,
            .ssid_len = strlen(AP_SSID),
            .password = AP_PASS,
            .max_connection = MAX_STA_CONN,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK
        },
    };

    if (strlen(AP_PASS) == 0) {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "WiFi AP模式初始化完成");
    ESP_LOGI(TAG, "AP名称: %s, 密码: %s", AP_SSID, AP_PASS);
    
    // 在LCD上显示AP信息
    lcd_show_string(10, 60, 240, 16, 16, "请连接WiFi配置", RED);
    lcd_show_string(10, 80, 240, 16, 16, AP_SSID, BLUE);
    lcd_show_string(10, 100, 240, 16, 16, "密码: 12345678", BLUE);
    lcd_show_string(10, 120, 240, 16, 16, "连接后访问: 192.168.4.1", GREEN);
}

// 初始化NTP时间同步
static void time_sync_init(void) {
    // 设置时区
    setenv("TZ", TZ_INFO, 1);
    tzset();
    
    // 初始化SNTP
    sntp_setoperatingmode(SNTP_OPMODE_POLL);
    sntp_setservername(0, (char*)NTP_SERVER);
    sntp_init();
    
    // 等待时间同步
    time_t now = 0;
    struct tm timeinfo = {0};
    int retry = 0;
    const int retry_count = 10;
    
    while (sntp_get_sync_status() == SNTP_SYNC_STATUS_RESET && ++retry < retry_count) {
        ESP_LOGI(TAG, "等待时间同步... (%d/%d)", retry, retry_count);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        time(&now);
    }
    
    localtime_r(&now, &timeinfo);
    strftime(current_time, sizeof(current_time), "%H:%M:%S", &timeinfo);
}

// 更新当前时间
void update_current_time() {
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    strftime(current_time, sizeof(current_time), "%H:%M:%S", &timeinfo);
}

// 温湿度读取任务
void dht11_task(void *arg) {
    while (1) {
        uint8_t temp, humi;
        if (dht11_read_data(&temp, &humi) == 0) {
            current_temp = temp;
            current_humi = humi;
            
            // 更新LCD显示
            char buf[20];
            sprintf(buf, "Temp: %d C", temp);
            lcd_fill(80, 60, 180, 80, WHITE);
            lcd_show_string(80, 60, 100, 16, 16, buf, GREEN);
            
            sprintf(buf, "Humi: %d %%", humi);
            lcd_fill(80, 80, 180, 100, WHITE);
            lcd_show_string(80, 80, 100, 16, 16, buf, GREEN);
        }
        
        vTaskDelay(2000 / portTICK_PERIOD_MS);
    }
}

// 检查自动化规则
void check_auto_rules() {
    for (int i = 0; i < 10; i++) {
        if (!auto_rules[i].valid) continue;
        
        // 温度规则
        if (strcmp(auto_rules[i].type, "temp") == 0) {
            float threshold = atof(auto_rules[i].condition + 1);
            bool condition_met = false;
            
            if (auto_rules[i].condition[0] == '>') {
                condition_met = (current_temp > threshold);
            } else if (auto_rules[i].condition[0] == '<') {
                condition_met = (current_temp < threshold);
            }
            
            if (condition_met) {
                // 执行动作
                if (strstr(auto_rules[i].action, "relay") != NULL) {
                    int idx, state;
                    if (sscanf(auto_rules[i].action, "relay%d_on", &idx) == 1) {
                        relay_control(idx, RELAY_ON);
                    } else if (sscanf(auto_rules[i].action, "relay%d_off", &idx) == 1) {
                        relay_control(idx, RELAY_OFF);
                    }
                } else if (strstr(auto_rules[i].action, "ir_") != NULL) {
                    // 红外控制
                    if (strcmp(auto_rules[i].action, "ir_power") == 0) {
                        remote_send_nec(0x0000, 0xBA);
                    }
                }
                
                ESP_LOGI(TAG, "触发规则 %d: %s%s, 执行 %s", 
                        i+1, auto_rules[i].type, auto_rules[i].condition, auto_rules[i].action);
            }
        }
        // 湿度规则
        else if (strcmp(auto_rules[i].type, "humi") == 0) {
            float threshold = atof(auto_rules[i].condition + 1);
            bool condition_met = false;
            
            if (auto_rules[i].condition[0] == '>') {
                condition_met = (current_humi > threshold);
            } else if (auto_rules[i].condition[0] == '<') {
                condition_met = (current_humi < threshold);
            }
            
            if (condition_met) {
                // 执行动作（类似温度规则）
                ESP_LOGI(TAG, "触发规则 %d: %s%s, 执行 %s", 
                        i+1, auto_rules[i].type, auto_rules[i].condition, auto_rules[i].action);
            }
        }
    }
}

// 检查定时任务
void check_timer_tasks() {
    update_current_time();
    
    // 提取当前小时和分钟
    char current_hhmm[6];
    strncpy(current_hhmm, current_time, 5);
    current_hhmm[5] = '\0';
    
    for (int i = 0; i < 10; i++) {
        if (!timer_tasks[i].valid) continue;
        
        if (strcmp(timer_tasks[i].time_str, current_hhmm) == 0) {
            // 执行任务
            int state = (strcmp(timer_tasks[i].action, "on") == 0) ? RELAY_ON : RELAY_OFF;
            relay_control(timer_tasks[i].relay_idx, state);
            
            ESP_LOGI(TAG, "执行定时任务 %d: 继电器 %d %s", 
                    i+1, timer_tasks[i].relay_idx, timer_tasks[i].action);
            
            // 如果不是每天重复，则标记为无效
            if (strcmp(timer_tasks[i].repeat, "none") == 0) {
                timer_tasks[i].valid = false;
            }
        }
    }
}

// 自动化控制任务
void auto_control_task(void *arg) {
    while (1) {
        // 检查自动化规则
        check_auto_rules();
        
        // 检查定时任务
        check_timer_tasks();
        
        // 空调自动模式
        if (auto_ac_mode && current_temp != 0) {
            if (current_temp > 26) {
                // 温度过高，开启制冷
                remote_send_nec(0x0000, 0xB8);  // 制冷命令
                ESP_LOGI(TAG, "自动模式: 开启制冷");
            } else if (current_temp < 22) {
                // 温度过低，开启制热
                remote_send_nec(0x0000, 0xB9);  // 制热命令
                ESP_LOGI(TAG, "自动模式: 开启制热");
            }
        }
        
        // 更新时间显示
        lcd_fill(150, 10, 230, 30, WHITE);
        lcd_show_string(150, 10, 80, 16, 16, current_time, RED);
        
        vTaskDelay(10000 / portTICK_PERIOD_MS);  // 每10秒检查一次
    }
}

// 红外接收任务
void ir_receive_task(void *arg) {
    rmt_symbol_word_t raw_symbols[64];
    rmt_receive_config_t rx_cfg = {
        .signal_range_min_ns = 1250,
        .signal_range_max_ns = 12000000
    };
    ESP_ERROR_CHECK(rmt_receive(rx_channel, raw_symbols, sizeof(raw_symbols), &rx_cfg));

    while (1) {
        rmt_rx_done_event_data_t rx_data;
        if (xQueueReceive(receive_queue, &rx_data, pdMS_TO_TICKS(1000)) == pdPASS) {
            if (nec_parse_frame(raw_symbols, rx_data.num_symbols)) {
                char buf[30];
                sprintf(buf, "IR: Cmd=0x%04X", s_nec_code_command);
                lcd_fill(10, 110, 150, 130, WHITE);
                lcd_show_string(10, 110, 140, 16, 16, buf, BLUE);
                
                // 重新开始接收
                ESP_ERROR_CHECK(rmt_receive(rx_channel, raw_symbols, sizeof(raw_symbols), &rx_cfg));
            }
        }
        
        led_toggle();
        vTaskDelay(100 / portTICK_PERIOD_MS);
    }
}

// 主函数
void app_main(void) {
    // 初始化NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // 初始化硬件
    led_init();
    i2c_obj_t i2c0_master = iic_init(I2C_NUM_0);
    spi2_init();
    xl9555_init(i2c0_master);
    lcd_init();
    remote_rx_init();
    remote_tx_init();
    dht11_init();
    relay_init();

    // 初始化LCD显示
    lcd_clear(WHITE);
    lcd_show_string(30, 10, 240, 16, 16, "ESP32S3 智能控制", RED);
    lcd_show_string(30, 30, 240, 16, 16, "系统启动中...", RED);

    // 读取保存的WiFi配置
    bool has_config = read_wifi_config();

    if (has_config) {
        // 如果有保存的配置，尝试连接
        lcd_show_string(10, 60, 240, 16, 16, "连接WiFi中...", BLUE);
        wifi_init_sta();
    } else {
        // 否则创建AP等待配置
        wifi_init_ap();
        // 启动Web服务器
        start_webserver();
    }

    // 初始化NTP时间同步
    time_sync_init();

    // 等待WiFi连接
    if (has_config) {
        xEventGroupWaitBits(s_wifi_event_group, WIFI_CONNECTED_BIT, false, true, portMAX_DELAY);
    }
    
    // 启动HTTP服务器（如果还没启动）
    if (server == NULL) {
        start_webserver();
        ESP_LOGI(TAG, "HTTP服务器已启动，端口: %d", WEB_SERVER_PORT);
        lcd_show_string(10, 50, 220, 16, 16, "Server running: 80", BLUE);
    }

    // 创建任务
    xTaskCreate(dht11_task, "dht11_task", 2048, NULL, 5, NULL);
    xTaskCreate(auto_control_task, "auto_control_task", 4096, NULL, 5, NULL);
    xTaskCreate(ir_receive_task, "ir_receive_task", 4096, NULL, 5, NULL);

    // 主循环
    while (1) {
        // 闪烁LED表示系统运行中
        led_toggle();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}