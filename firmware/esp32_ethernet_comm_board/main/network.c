/*
 * network.c - The ESP32's Ethernet controller and the LAN87xx chip next to it.
 *
 * ESP-IDF documentation: "Ethernet", "ESP-NETIF", "System Time".
 */
#include "network.h"

#include <stdlib.h>
#include <time.h>

#include "esp_check.h"
#include "esp_eth.h"
#include "esp_eth_phy_lan87xx.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_sntp.h"

/* Olimex ESP32-GATEWAY, revision F or newer */
#define MDC_PIN     23
#define MDIO_PIN    18
#define PHY_ADDRESS 0
#define CLOCK_PIN   17      /* the ESP32 makes the 50 MHz for the chip */
#define POWER_PIN   5       /* high = the chip has power */

static volatile bool have_address;

/* The driver reconnects by itself. We only remember how things are. */
static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == IP_EVENT && id == IP_EVENT_ETH_GOT_IP) {
        const ip_event_got_ip_t *event = data;
        ESP_LOGI("network", "address " IPSTR, IP2STR(&event->ip_info.ip));
        have_address = true;
    } else if ((base == IP_EVENT && id == IP_EVENT_ETH_LOST_IP) ||
               (base == ETH_EVENT && id == ETHERNET_EVENT_DISCONNECTED)) {
        ESP_LOGW("network", "no connection");
        have_address = false;
    }
}

/* MAC: the controller inside the ESP32. PHY: the chip that drives the cable. */
static esp_eth_handle_t start_driver(void)
{
    eth_mac_config_t mac_config = ETH_MAC_DEFAULT_CONFIG();
    eth_esp32_emac_config_t emac_config = ETH_ESP32_EMAC_DEFAULT_CONFIG();
    emac_config.smi_gpio.mdc_num = MDC_PIN;
    emac_config.smi_gpio.mdio_num = MDIO_PIN;
    emac_config.clock_config.rmii.clock_mode = EMAC_CLK_OUT;
    emac_config.clock_config.rmii.clock_gpio = CLOCK_PIN;

    /* The ESP32 cannot reach the chip's reset pin, but it can switch the chip's power. Used
     * as a reset pin, this needs time: 500 ms off, because a capacitor (22 uF, 10 kohm) keeps
     * the power on for a while, then 100 ms to start. */
    eth_phy_config_t phy_config = ETH_PHY_DEFAULT_CONFIG();
    phy_config.phy_addr = PHY_ADDRESS;
    phy_config.reset_gpio_num = POWER_PIN;
    phy_config.hw_reset_assert_time_us = 500 * 1000;
    phy_config.post_hw_reset_delay_ms = 100;

    esp_eth_config_t config = ETH_DEFAULT_CONFIG(esp_eth_mac_new_esp32(&emac_config, &mac_config),
                                                 esp_eth_phy_new_lan87xx(&phy_config));
    esp_eth_handle_t driver = NULL;
    ESP_ERROR_CHECK(esp_eth_driver_install(&config, &driver));
    return driver;
}

void network_start(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(ETH_EVENT, ESP_EVENT_ANY_ID, on_event, NULL));

    /* Connect the driver to the TCP/IP software. DHCP is part of the default settings. */
    esp_eth_handle_t driver = start_driver();
    esp_netif_config_t netif_config = ESP_NETIF_DEFAULT_ETH();
    esp_netif_t *netif = esp_netif_new(&netif_config);
    ESP_ERROR_CHECK(esp_netif_attach(netif, esp_eth_new_netif_glue(driver)));
    ESP_ERROR_CHECK(esp_eth_start(driver));

    /* Asks for the time in the background, again and again. */
    setenv("TZ", CONFIG_GREENHOUSE_TIME_ZONE, 1);
    tzset();
    esp_sntp_config_t time_config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    ESP_ERROR_CHECK(esp_netif_sntp_init(&time_config));
}

bool network_up(void)
{
    return have_address;
}

int32_t network_local_s(void)
{
    time_t now = time(NULL);
    if (now < 1700000000) {     /* November 2023. The clock starts in 1970. */
        return -1;
    }
    struct tm local;
    localtime_r(&now, &local);
    return local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
}
