
#include "esp_event.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "nvs_flash.h"


#include "esp_log.h"
static const char* TAG = "DHT22";

static volatile bool wifi_ready = false;
static void wifi_event_handler(void* arg, esp_event_base_t event_base,
                              int32_t event_id, void* event_data) {
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "Wi-Fi disconnected, retrying...");
        esp_wifi_connect();
        wifi_ready = false;
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        char ip_str[16];
        esp_ip4_addr_t ip_addr = event->ip_info.ip;
        snprintf(ip_str, sizeof(ip_str), IPSTR, IP2STR(&ip_addr));
        ESP_LOGI(TAG, "Wi-Fi connected, got IP: %s", ip_str);
        wifi_ready = true;
    }
}
#include "esp_http_client.h"
#include "esp_crt_bundle.h"

// Telegram Bot cấu hình (điền token/chat_id của bạn)
#define TELEGRAM_TOKEN "5916130133:AAH1Yz4KX1gX1gX1gX1gX1gX1gX1gX1gX1g"
#define TELEGRAM_CHAT_ID "-1001946226543"

// Hàm gửi cảnh báo Telegram (non-blocking)
typedef struct {
    char message[256];
} telegram_alert_param_t;



void telegram_alert_task(void *param) {
    telegram_alert_param_t *alert = (telegram_alert_param_t *)param;
    char safe_msg[256];
    // Encode message for URL (chỉ encode ký tự đặc biệt cơ bản)
    int j = 0;
    for (int i = 0; alert->message[i] && j < sizeof(safe_msg) - 4; ++i) {
        char c = alert->message[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~' || c == ' ' || c == '\n') {
            if (c == ' ') safe_msg[j++] = '+';
            else if (c == '\n') { safe_msg[j++] = '%'; safe_msg[j++] = '0'; safe_msg[j++] = 'A'; }
            else safe_msg[j++] = c;
        } else {
            snprintf(&safe_msg[j], 4, "%%%02X", (unsigned char)c);
            j += 3;
        }
    }
    safe_msg[j] = 0;

    char url[512];
    snprintf(url, sizeof(url),
        "https://api.telegram.org/bot%s/sendMessage?chat_id=%s&text=%s",
        TELEGRAM_TOKEN, TELEGRAM_CHAT_ID, safe_msg);

    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_GET,
        .timeout_ms = 4000,
        .disable_auto_redirect = true,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    ESP_LOGI(TAG, "Sending Telegram alert: %s", alert->message);
    esp_err_t err = esp_http_client_perform(client);
    int status = -1;
    if (err == ESP_OK) {
        status = esp_http_client_get_status_code(client);
        ESP_LOGI(TAG, "Telegram alert sent successfully, HTTP status: %d", status);
    } else {
        ESP_LOGE(TAG, "Telegram alert failed: %s", esp_err_to_name(err));
        status = esp_http_client_get_status_code(client);
        ESP_LOGW(TAG, "HTTP status (if any): %d", status);
    }
    esp_http_client_cleanup(client);
    free(alert);
    vTaskDelete(NULL);
}

void send_telegram_alert(const char* message) {
    if (!wifi_ready) return;
    telegram_alert_param_t *param = malloc(sizeof(telegram_alert_param_t));
    if (!param) return;
    snprintf(param->message, sizeof(param->message), "%s", message);
    xTaskCreate(telegram_alert_task, "telegram_alert_task", 4096, param, 5, NULL);
}
#include "esp_heap_caps.h"
#include <stdio.h>

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"

#include "esp_timer.h"
#include "rom/ets_sys.h"


// Cấu trúc dữ liệu DHT22
typedef struct {
    float temperature;
    float humidity;
    bool valid;
} dht22_data_t;

// Biến lưu dữ liệu DHT22 mới nhất
static dht22_data_t latest_data = {0};
static bool data_ready = false;

// Biến lưu giá trị MQ135 mới nhất
#include "driver/adc.h"
static int mq135_value = 0;

// Hàm đọc MQ135 (ADC1_CHANNEL_0 = GPIO36, bạn chỉnh lại nếu dùng chân khác)
void read_mq135() {
    adc1_config_width(ADC_WIDTH_BIT_12);
    adc1_config_channel_atten(ADC1_CHANNEL_0, ADC_ATTEN_DB_11);
    mq135_value = adc1_get_raw(ADC1_CHANNEL_0);
}

// Handler cho web server (trả về HTML)
#include "esp_wifi.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "esp_netif.h"


// Wi-Fi cấu hình
#define WIFI_SSID      "Le Thanh T2"
#define WIFI_PASS      "12345678"

static void wifi_init_sta(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS,
        },
    };

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Wi-Fi STA connecting to SSID:%s password:%s", WIFI_SSID, WIFI_PASS);
}

// Định nghĩa chân GPIO cho DHT22
#define DHT22_PIN GPIO_NUM_4

// Hàm delay microsecond chính xác
static void delay_us(uint32_t us) {
    uint32_t start = esp_timer_get_time();
    while ((esp_timer_get_time() - start) < us) {
        // Busy wait
    }
}

// Hàm đọc dữ liệu từ DHT22
static dht22_data_t read_dht22(void) {
    dht22_data_t result = {0};
    uint8_t data[5] = {0};
    uint32_t bit_time[40];
    
    // Bước 1: Gửi tín hiệu bắt đầu
    gpio_set_direction(DHT22_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(DHT22_PIN, 0);  // LOW
    vTaskDelay(pdMS_TO_TICKS(20));  // Giữ LOW 20ms
    
    gpio_set_level(DHT22_PIN, 1);  // HIGH
    delay_us(30);  // Giữ HIGH 30us
    
    // Bước 2: Chuyển sang chế độ đọc
    gpio_set_direction(DHT22_PIN, GPIO_MODE_INPUT);
    
    // Bước 3: Chờ phản hồi từ DHT22
    // Chờ DHT22 kéo xuống LOW (80us)
    uint32_t timeout = 1000;
    while (gpio_get_level(DHT22_PIN) == 1 && timeout--) {
        delay_us(1);
    }
    if (timeout == 0) {
        ESP_LOGE(TAG, "DHT22 không phản hồi - timeout chờ LOW");
        return result;
    }
    
    // Chờ DHT22 kéo lên HIGH (80us)
    timeout = 1000;
    while (gpio_get_level(DHT22_PIN) == 0 && timeout--) {
        delay_us(1);
    }
    if (timeout == 0) {
        ESP_LOGE(TAG, "DHT22 không phản hồi - timeout chờ HIGH");
        return result;
    }
    
    // Chờ DHT22 kéo xuống LOW để bắt đầu truyền dữ liệu
    timeout = 1000;
    while (gpio_get_level(DHT22_PIN) == 1 && timeout--) {
        delay_us(1);
    }
    if (timeout == 0) {
        ESP_LOGE(TAG, "DHT22 không bắt đầu truyền dữ liệu");
        return result;
    }
    
    // Bước 4: Đọc 40 bit dữ liệu
    for (int i = 0; i < 40; i++) {
        // Chờ bit bắt đầu (LOW 50us)
        timeout = 1000;
        while (gpio_get_level(DHT22_PIN) == 0 && timeout--) {
            delay_us(1);
        }
        if (timeout == 0) {
            ESP_LOGE(TAG, "Timeout đọc bit %d - chờ HIGH", i);
            return result;
        }
        
        // Đo thời gian HIGH để xác định bit 0 hay 1
        uint32_t start_time = esp_timer_get_time();
        timeout = 1000;
        while (gpio_get_level(DHT22_PIN) == 1 && timeout--) {
            delay_us(1);
        }
        if (timeout == 0) {
            ESP_LOGE(TAG, "Timeout đọc bit %d - chờ LOW", i);
            return result;
        }
        
        bit_time[i] = esp_timer_get_time() - start_time;
        
        // Nếu thời gian HIGH > 40us thì là bit 1, ngược lại là bit 0
        if (bit_time[i] > 40) {
            data[i / 8] |= (1 << (7 - (i % 8)));
        }
    }
    
    // Bước 5: Kiểm  tra checksum
    uint8_t checksum = data[0] + data[1] + data[2] + data[3];
    if (checksum != data[4]) {
        ESP_LOGE(TAG, "Checksum không đúng: tính toán=%d, nhận=%d", checksum, data[4]);
        return result;
    }
    
    // Bước 6: Chuyển đổi dữ liệu
    // DHT22: 16 bit độ ẩm + 16 bit nhiệt độ + 8 bit checksum
    uint16_t humidity_raw = (data[0] << 8) | data[1];
    uint16_t temperature_raw = (data[2] << 8) | data[3];
    
    result.humidity = humidity_raw / 10.0f;
    
    // Kiểm tra bit dấu của nhiệt độ
    if (temperature_raw & 0x8000) {
        result.temperature = -((temperature_raw & 0x7FFF) / 10.0f);
    } else {
        result.temperature = temperature_raw / 10.0f;
    }
    
    result.valid = true;
    
    ESP_LOGI(TAG, "Dữ liệu thô: H=%04X T=%04X C=%02X", humidity_raw, temperature_raw, data[4]);
    
    return result;
}

// Task chính đọc DHT22
void dht22_task(void *pvParameter) {
    ESP_LOGI(TAG, "Bắt đầu đọc dữ liệu DHT22 trên GPIO %d", DHT22_PIN);
    // Cấu hình GPIO
    gpio_reset_pin(DHT22_PIN);
    gpio_set_direction(DHT22_PIN, GPIO_MODE_OUTPUT);
    gpio_set_level(DHT22_PIN, 1);  // Mặc định HIGH
    TickType_t last_report = 0;
    const TickType_t report_interval = pdMS_TO_TICKS(5 * 60 * 1000); // 5 phút
    bool first_report_sent = false;
    static bool test_sent = false;
    TickType_t last_temp_alert = 0;
    const TickType_t temp_alert_interval = pdMS_TO_TICKS(5000); // 5 giây
    while (1) {
        dht22_data_t data = read_dht22();
        if (data.valid) {
            ESP_LOGI(TAG, "=== DHT22 Data ===");
            ESP_LOGI(TAG, "Temperature: %.1f°C", data.temperature);
            ESP_LOGI(TAG, "Humidity: %.1f%%", data.humidity);
            ESP_LOGI(TAG, "==================");
            latest_data = data;
            data_ready = true;
        } else {
            ESP_LOGE(TAG, "Lỗi đọc dữ liệu DHT22!");
            data_ready = false;
        }
        read_mq135(); // Đọc MQ135 mỗi chu kỳ
        ESP_LOGI(TAG, "MQ135 ADC value: %d", mq135_value);

        // Gửi cảnh báo MQ135 nếu vượt ngưỡng (giữ nguyên logic cũ)
        if (mq135_value > 3000) {
            send_telegram_alert("[ESP32] MQ135 ALERT: Air quality high!");
        }

        // Gửi cảnh báo nhiệt độ vượt ngưỡng liên tục mỗi 5s khi >50°C, dừng khi hạ
        if (latest_data.valid && latest_data.temperature > 50.0f) {
            TickType_t now_temp = xTaskGetTickCount();
            if ((now_temp - last_temp_alert) >= temp_alert_interval) {
                send_telegram_alert("[ESP32] Temperature ALERT: Over 50C!");
                last_temp_alert = now_temp;
            }
        } else {
            last_temp_alert = xTaskGetTickCount(); // reset timer để tránh gửi ngay khi vừa vượt lại
        }

        // Gửi thử một tin nhắn đơn giản khi có Wi-Fi (chỉ gửi 1 lần)
        if (!test_sent && wifi_ready) {
            send_telegram_alert("test");
            test_sent = true;
        }
        // Gửi thông tin định kỳ mỗi 5 phút, gửi ngay lần đầu khi có Wi-Fi
        TickType_t now = xTaskGetTickCount();
        if (!first_report_sent && wifi_ready) {
            char msg[128];
            snprintf(msg, sizeof(msg), "[ESP32] Periodic report:\nTemp: %.1f°C\nHumidity: %.1f%%\nMQ135: %d", latest_data.temperature, latest_data.humidity, mq135_value);
            send_telegram_alert(msg);
            last_report = now;
            first_report_sent = true;
        } else if (first_report_sent && (now - last_report) >= report_interval) {
            char msg[128];
            snprintf(msg, sizeof(msg), "[ESP32] Periodic report:\nTemp: %.1f°C\nHumidity: %.1f%%\nMQ135: %d", latest_data.temperature, latest_data.humidity, mq135_value);
            send_telegram_alert(msg);
            last_report = now;
        }

        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}


void app_main(void) {
    ESP_LOGI(TAG, "=== ESP32 DHT22 Temperature & Humidity Sensor ===");
    ESP_LOGI(TAG, "Version: 1.0");
    ESP_LOGI(TAG, "GPIO Pin: %d", DHT22_PIN);

    // Khởi tạo NVS cho Wi-Fi
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Khởi tạo Wi-Fi STA
    wifi_init_sta();
    // Tạo task đọc DHT22
    xTaskCreate(dht22_task, "dht22_task", 4096, NULL, 5, NULL);
}
