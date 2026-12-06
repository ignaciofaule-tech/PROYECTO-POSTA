#include "driver/gpio.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_http_client.h"
#include "nvs_flash.h"
#include "esp_netif.h"
#include "string.h"
#include "esp_crt_bundle.h"

#define WIFI_SSID "Nombre Red"
#define WIFI_PASS "Contraseña Red"
#define WEBHOOK_URL "Webhook Url"

#include <netdb.h> //#
#include <sys/socket.h> //#
#include "esp_netif.h" //#

static bool wifi_conectado = false;
bool mensaje_inicio_enviado = false;




//#########################
void probar_dns(void){ 

    struct addrinfo hints = {0};
    struct addrinfo *res = NULL;

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    ESP_LOGI("DNS", "Intentando resolver discord.com");

    int error = getaddrinfo(
        "discord.com",
        "443",
        &hints,
        &res
    );

    if(error == 0){

        ESP_LOGI("DNS", "Resolucion correcta");

        freeaddrinfo(res);

    } else {

        ESP_LOGE("DNS", "Error resolviendo dominio: %d", error);
    }
}
void mostrar_dns(void)
{
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");

    if (netif == NULL) {
        ESP_LOGE("DNS", "No se encontro la interfaz WiFi");
        return;
    }

    esp_netif_dns_info_t dns_info;

    esp_err_t err = esp_netif_get_dns_info(
        netif,
        ESP_NETIF_DNS_MAIN,
        &dns_info
    );

    if (err == ESP_OK) {
        ESP_LOGI("DNS", "Servidor DNS: " IPSTR,
                 IP2STR(&dns_info.ip.u_addr.ip4));
    } else {
        ESP_LOGE("DNS", "No se pudo obtener DNS: %s",
                 esp_err_to_name(err));
    }
}














adc_oneshot_unit_handle_t adc_ini() {
    adc_oneshot_unit_handle_t adc_handle;
    adc_oneshot_unit_init_cfg_t init_config = {
    .unit_id = ADC_UNIT_1,
    };
    adc_oneshot_new_unit(&init_config, &adc_handle);
    adc_oneshot_chan_cfg_t config = {
        .bitwidth = ADC_BITWIDTH_DEFAULT,
        .atten = ADC_ATTEN_DB_12,
    };
    adc_oneshot_config_channel( 
        adc_handle,
        ADC_CHANNEL_1,
        &config
    );
    return adc_handle;
}

int adc_lectura(adc_oneshot_unit_handle_t adc_handle){
    int lectura;
    adc_oneshot_read(
        adc_handle,
        ADC_CHANNEL_1,
        &lectura
    );
    return lectura;
}
void espera(int tiempo){
    vTaskDelay(pdMS_TO_TICKS(tiempo));
}
void escribe_promedio(int promedio){
    printf("Promedio: %d\n", promedio);
}
esp_err_t enviar_mensaje(const char *mensaje)
{
    if (!wifi_conectado) {
        ESP_LOGW("WIFI", "Sin conexión, no se envía el mensaje");
        return ESP_FAIL;
    }

    esp_http_client_config_t config = {
        .url = WEBHOOK_URL,
        .method = HTTP_METHOD_POST,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };

    esp_http_client_handle_t cliente = esp_http_client_init(&config);

    if (cliente == NULL) {
        return ESP_FAIL;
    }

    esp_http_client_set_header(
        cliente,
        "Content-Type",
        "application/json"
    );

    esp_http_client_set_post_field(
        cliente,
        mensaje,
        strlen(mensaje)
    );

    esp_err_t error = esp_http_client_perform(cliente);

    esp_http_client_cleanup(cliente);

    return error;
}
static void wifi_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data)
{
    if (event_base == WIFI_EVENT) {

        switch (event_id) {

            case WIFI_EVENT_STA_START:
                ESP_LOGI("WIFI", "WiFi iniciado");
                esp_wifi_connect();
                break;

            case WIFI_EVENT_STA_CONNECTED:
                ESP_LOGI("WIFI", "Conectado al router");
                break;

            case WIFI_EVENT_STA_DISCONNECTED:
                wifi_event_sta_disconnected_t *evento =
                    (wifi_event_sta_disconnected_t *) event_data;

                ESP_LOGW("WIFI", "Desconectado. Motivo: %d", evento->reason);

                wifi_conectado = false;
                esp_wifi_connect();
                break;
        }
    }

    else if (event_base == IP_EVENT) {

        switch (event_id) {

            case IP_EVENT_STA_GOT_IP:
                ESP_LOGI("WIFI", "IP obtenida correctamente");
                wifi_conectado = true;
                mostrar_dns();
                if (!mensaje_inicio_enviado){
                    if(enviar_mensaje("{\"content\":\"@everyone Sistema de monitoreo de gas activo\"}") == ESP_OK){
                        mensaje_inicio_enviado=true;
                    }
                }
                break;
        }
    }
}

void wifi_init(void){

    nvs_flash_init();

    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);

    // Registro de eventos
    esp_event_handler_register(
        WIFI_EVENT,
        ESP_EVENT_ANY_ID,
        &wifi_event_handler,
        NULL
    );

    esp_event_handler_register(
        IP_EVENT,
        IP_EVENT_STA_GOT_IP,
        &wifi_event_handler,
        NULL
    );

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = WIFI_SSID,
            .password = WIFI_PASS
        },
    };

    esp_wifi_set_mode(WIFI_MODE_STA);

    esp_wifi_set_config(
        WIFI_IF_STA,
        &wifi_config
    );

    esp_wifi_start();


    esp_netif_t *netif =
    esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");

    esp_netif_dns_info_t dns_info = {0};

    dns_info.ip.type = ESP_IPADDR_TYPE_V4;
    dns_info.ip.u_addr.ip4.addr = esp_ip4addr_aton("8.8.8.8");

    esp_err_t err = esp_netif_set_dns_info(
        netif,
        ESP_NETIF_DNS_MAIN,
        &dns_info
    );

    ESP_LOGI("DNS", "Configuracion DNS: %s",
            esp_err_to_name(err));
    }
void send_alarma(int gas){
    char mensaje[100];

    sprintf(mensaje,
        "{\"content\":\"@everyone ¡ALERTA DE GAS! valor: %d\"}",
        gas
    );

    enviar_mensaje(mensaje);
}
void send_desalarma(int gas)
{
    char mensaje[100];

    sprintf(mensaje,
        "{\"content\":\"@everyone ¡FUGA ELIMINADA! valor: %d\"}",
        gas
    );

    enviar_mensaje(mensaje);
}

extern void detector(void);
void app_main(void) {
    wifi_init();
    detector();
}
