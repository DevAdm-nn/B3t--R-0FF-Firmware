#include "hub_webserver.h"
#include "esp_log.h"
#include "cJSON.h"
#include <string.h>

static const char *TAG = "WEB";
static httpd_handle_t server = NULL;
static int ws_fd = -1;

static esp_err_t root_handler(httpd_req_t *req) {
    // Serve index.html from SPIFFS
    httpd_resp_set_type(req, "text/html");
    httpd_resp_send(req, 
        "<!DOCTYPE html>"
        "<html><head><title>HYDRA Hub</title>"
        "<meta name='viewport' content='width=device-width, initial-scale=1'>"
        "<style>"
        "body{font-family:Arial;margin:0;padding:20px;background:#1a1a2e;color:#fff}"
        ".card{background:#16213e;border-radius:10px;padding:20px;margin:10px 0}"
        "button{background:#e94560;border:none;padding:15px 30px;color:#fff;border-radius:5px;cursor:pointer}"
        "h1{color:#e94560}"
        "</style></head>"
        "<body>"
        "<h1>HYDRA Hub P4</h1>"
        "<div class='card'>"
        "<h2>Security Status</h2>"
        "<p id='security'>DISARMED</p>"
        "<button onclick='toggleSecurity()'>Toggle Security</button>"
        "</div>"
        "<div class='card'>"
        "<h2>Radar</h2>"
        "<canvas id='radar' width='240' height='240'></canvas>"
        "</div>"
        "<div class='card'>"
        "<h2>Firmware</h2>"
        "<ul id='firmwares'></ul>"
        "</div>"
        "<script>"
        "const ws=new WebSocket('ws://'+location.host+'/ws');"
        "ws.onmessage=e=>{const d=JSON.parse(e.data);if(d.type==='radar')drawRadar(d);};"
        "function drawRadar(d){const c=document.getElementById('radar').getContext('2d');"
        "c.fillStyle='#000';c.fillRect(0,0,240,240);"
        "c.strokeStyle='#0f0';c.beginPath();c.arc(120,120,30,0,6.28);c.stroke();"
        "c.beginPath();c.arc(120,120,60,0,6.28);c.stroke();"
        "c.beginPath();c.arc(120,120,90,0,6.28);c.stroke();}"
        "function toggleSecurity(){fetch('/api/security/toggle',{method:'POST'});}"
        "fetch('/api/firmware/list').then(r=>r.json()).then(d=>{"
        "document.getElementById('firmwares').innerHTML=d.firmwares.map(f=>\`<li>\${f}</li>\`).join('');});"
        "</script></body></html>", -1);
    return ESP_OK;
}

static esp_err_t ws_handler(httpd_req_t *req) {
    if (req->method == HTTP_GET) {
        ws_fd = httpd_req_to_sockfd(req);
        ESP_LOGI(TAG, "WebSocket connected: fd=%d", ws_fd);
        return ESP_OK;
    }

    httpd_ws_frame_t ws_pkt;
    uint8_t buf[128] = {0};

    memset(&ws_pkt, 0, sizeof(httpd_ws_frame_t));
    ws_pkt.payload = buf;
    ws_pkt.type = HTTPD_WS_TYPE_TEXT;

    esp_err_t ret = httpd_ws_recv_frame(req, &ws_pkt, sizeof(buf));
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "WS receive failed");
        return ret;
    }

    ESP_LOGI(TAG, "WS received: %s", ws_pkt.payload);

    return ESP_OK;
}

void hub_webserver_init(void) {
    ESP_LOGI(TAG, "Web server initializing...");

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = 80;
    config.max_uri_handlers = 16;

    if (httpd_start(&server, &config) == ESP_OK) {
        // Register root handler
        httpd_uri_t root_uri = {
            .uri = "/",
            .method = HTTP_GET,
            .handler = root_handler,
            .user_ctx = NULL
        };
        httpd_register_uri_handler(server, &root_uri);

        // Register WebSocket
        httpd_uri_t ws_uri = {
            .uri = "/ws",
            .method = HTTP_GET,
            .handler = ws_handler,
            .user_ctx = NULL,
            .is_websocket = true
        };
        httpd_register_uri_handler(server, &ws_uri);

        ESP_LOGI(TAG, "Web server ready on port 80");
    }
}

void hub_webserver_register_endpoint(const char *uri, httpd_method_t method, http_handler_t handler) {
    if (!server) return;

    httpd_uri_t uri_handler = {
        .uri = uri,
        .method = method,
        .handler = handler,
        .user_ctx = NULL
    };
    httpd_register_uri_handler(server, &uri_handler);
    ESP_LOGI(TAG, "Registered: %s", uri);
}

void hub_webserver_start(void) {
    ESP_LOGI(TAG, "Web server started");
}

void hub_webserver_stop(void) {
    if (server) {
        httpd_stop(server);
        server = NULL;
    }
}

esp_err_t webserver_ws_handler(httpd_req_t *req) {
    return ws_handler(req);
}
