#pragma once

#include <stdint.h>
#include "esp_http_server.h"

typedef esp_err_t (*http_handler_t)(httpd_req_t *req);

void hub_webserver_init(void);
void hub_webserver_register_endpoint(const char *uri, httpd_method_t method, http_handler_t handler);
void hub_webserver_start(void);
void hub_webserver_stop(void);

// Built-in handlers
esp_err_t webserver_ws_handler(httpd_req_t *req);
