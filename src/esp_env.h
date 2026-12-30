// Wi-Fi, HTTP and clock of the ESP32 for OctoClient.
#pragma once
#include "octo_client.h"
#include "ui.h"

class EspEnv : public Env {
 public:
  void begin();
  WallClock clock();
  int http(const char *method, const std::string &path, const char *json, uint32_t timeoutMs, Sink sink) override;
  uint32_t ms() override;
  void sleep(uint32_t ms) override;
  int minutes() override;
  void log(const char *line) override;
  void reconnect() override;
};
