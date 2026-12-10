/* mdns_service.h - announce the board as  http://<name>.local  on your network. */
#ifndef MDNS_SERVICE_H
#define MDNS_SERVICE_H

#include "esp_err.h"

esp_err_t mdns_service_start(const char *name);
esp_err_t mdns_service_rename(const char *name);

#endif
