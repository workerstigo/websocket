#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_system.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "lwip/sockets.h"
#include "lwip/inet.h"

#define TAG "DC_MOTOR_AP"

// GPIO 定義
#define GPIO8  8   // LED
#define GPIO14 14  // Motor1 A+
#define GPIO15 15  // Motor1 A-
#define GPIO18 18  // Motor1 B+
#define GPIO19 19  // Motor1 B-


#define GPIO20 20  // Motor1 A+
#define GPIO21 21  // Motor1 A-
#define GPIO4 4    // Motor1 B+
#define GPIO5 5    // Motor1 B-

// Wi-Fi 熱點設定
#define WIFI_AP_SSID     "ESP32_Motor_AP"
#define WIFI_AP_PASS     "12345678"
#define WIFI_AP_CHANNEL  1
#define WIFI_MAX_CONN    2

// ========== GPIO FUNCTION ==========
void configGPIO(int val)
{
    esp_rom_gpio_pad_select_gpio(val);
    gpio_set_direction(val, GPIO_MODE_OUTPUT);
    gpio_set_level(val, 0);
}

void dead_time()
{
    gpio_set_level(GPIO14, 0);
    gpio_set_level(GPIO15, 0);
    gpio_set_level(GPIO18, 0);
    gpio_set_level(GPIO19, 0);
    gpio_set_level(GPIO8, 0);

    gpio_set_level(GPIO4, 0);
    gpio_set_level(GPIO5, 0);
    gpio_set_level(GPIO21, 0);
    gpio_set_level(GPIO20, 0);
}

void dc_motor1(int state)
{
    int high_1 = 0, low_1 = 0, high_2 = 0, low_2 = 0;
    int high2_1 = 0, low2_1 = 0, high2_2 = 0, low2_2 = 0;

    switch (state) {
        case 0: break;                 // Stop
        case 1: high_1 = 1; low_2 = 1; break;  // Forward
        case 2: high_1 = 1; low_1 = 1; break;  // Reverse
        case 3: high_2 = 1; low_2 = 1; break;  // Forward
        case 4: high_2 = 1; low_1 = 1; break;
    }

    gpio_set_level(GPIO14, high_1);
    gpio_set_level(GPIO15, low_1);
    gpio_set_level(GPIO18, high_2);
    gpio_set_level(GPIO19, low_2);

    gpio_set_level(GPIO4, high_1);
    gpio_set_level(GPIO5, low_1);
    gpio_set_level(GPIO20, high_2);
    gpio_set_level(GPIO21, low_2);
}

// ========== TCP SERVER ==========
void tcp_server_task(void *pvParameters)
{
    int listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (listen_sock < 0) {
        ESP_LOGE(TAG, "Unable to create socket: errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    struct sockaddr_in server_addr;
    server_addr.sin_family = AF_INET;
    server_addr.sin_addr.s_addr = INADDR_ANY;
    server_addr.sin_port = htons(3333);

    if (bind(listen_sock, (struct sockaddr *)&server_addr, sizeof(server_addr)) < 0) {
        ESP_LOGE(TAG, "Socket bind failed: errno %d", errno);
        close(listen_sock);
        vTaskDelete(NULL);
        return;
    }

    if (listen(listen_sock, 1) < 0) {
        ESP_LOGE(TAG, "Listen failed: errno %d", errno);
        close(listen_sock);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "TCP server started on port 3333");
    ESP_LOGI(TAG, "Connect to Wi-Fi SSID: %s (password: %s)", WIFI_AP_SSID, WIFI_AP_PASS);
    ESP_LOGI(TAG, "Default IP: 192.168.4.1");

    while (1) {
        struct sockaddr_in source_addr;
        socklen_t addr_len = sizeof(source_addr);
        int sock = accept(listen_sock, (struct sockaddr *)&source_addr, &addr_len);
        if (sock < 0) {
            ESP_LOGE(TAG, "Accept failed: errno %d", errno);
            continue;
        }

        char addr_str[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &source_addr.sin_addr, addr_str, sizeof(addr_str));
        ESP_LOGI(TAG, "Client connected from %s", addr_str);

        char rx_buffer[128];
        while (1) {
            int len = recv(sock, rx_buffer, sizeof(rx_buffer) - 1, 0);
            if (len <= 0) {
                ESP_LOGI(TAG, "Client disconnected");
                break;
            }

            rx_buffer[len] = 0;
            ESP_LOGI(TAG, "Received: %s", rx_buffer);

            if (strcmp(rx_buffer, "M1F") == 0) {
                dc_motor1(1);
                ESP_LOGI(TAG, "Motor1 Forward");
            } else if (strcmp(rx_buffer, "M1R") == 0) {
                dc_motor1(2);
                ESP_LOGI(TAG, "Motor1 Reverse");
            } else if (strcmp(rx_buffer, "M1S") == 0) {
                dc_motor1(0);
                ESP_LOGI(TAG, "Motor1 Stop");
            } 
            
              else if (strcmp(rx_buffer, "M2F") == 0) {
                dc_motor1(3);
                ESP_LOGI(TAG, "Motor2 Forward");
            } else if (strcmp(rx_buffer, "M2R") == 0) {
                dc_motor1(4);
                ESP_LOGI(TAG, "Motor2 Reverse");
            }  else if (strcmp(rx_buffer, "M2S") == 0) {
                dc_motor1(0);
                ESP_LOGI(TAG, "Motor2 Stop");
            } 

            send(sock, "OK\n", 3, 0);
        }
        close(sock);
    }
}

// ========== Wi-Fi SoftAP 初始化 ==========
static void wifi_init_softap(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    wifi_config_t wifi_config = {
        .ap = {
            .ssid = WIFI_AP_SSID,
            .ssid_len = strlen(WIFI_AP_SSID),
            .channel = WIFI_AP_CHANNEL,
            .password = WIFI_AP_PASS,
            .max_connection = WIFI_MAX_CONN,
            .authmode = WIFI_AUTH_WPA_WPA2_PSK
        },
    };
    if (strlen(WIFI_AP_PASS) == 0) {
        wifi_config.ap.authmode = WIFI_AUTH_OPEN;
    }

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());

    ESP_LOGI(TAG, "Wi-Fi AP started. SSID:%s Password:%s", WIFI_AP_SSID, WIFI_AP_PASS);
}

// ========== MAIN ==========
void app_main(void)
{
    printf("DC Motor1 SoftAP TCP Control\n");

    esp_chip_info_t chip_info;
    uint32_t flash_size;
    esp_chip_info(&chip_info);
    esp_flash_get_size(NULL, &flash_size);

    printf("ESP32 chip with %d cores, flash %" PRIu32 " MB\n",
           chip_info.cores, flash_size / (1024 * 1024));

    configGPIO(GPIO8);
    configGPIO(GPIO14);
    configGPIO(GPIO15);
    configGPIO(GPIO18);
    configGPIO(GPIO19);

    configGPIO(GPIO4);
    configGPIO(GPIO5);
    configGPIO(GPIO20);
    configGPIO(GPIO21);

    dead_time();

    ESP_ERROR_CHECK(nvs_flash_init());
    wifi_init_softap();

    xTaskCreate(tcp_server_task, "tcp_server", 4096, NULL, 5, NULL);
}
