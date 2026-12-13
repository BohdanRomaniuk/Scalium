#include "shared.h"

Shared shared;

namespace {

// Holds the lock for as long as the object lives.
class Locked {
 public:
  explicit Locked(SemaphoreHandle_t lock) : lock_(lock) { xSemaphoreTake(lock_, portMAX_DELAY); }
  ~Locked() { xSemaphoreGive(lock_); }
  Locked(const Locked&) = delete;
  Locked& operator=(const Locked&) = delete;

 private:
  SemaphoreHandle_t lock_;
};

}  // namespace

void Shared::begin(const stairs::Settings& settings) {
  lock_ = xSemaphoreCreateMutex();
  settings_ = settings;
}

stairs::Settings Shared::settings() {
  Locked guard(lock_);
  return settings_;
}

void Shared::setSettings(const stairs::Settings& settings) {
  Locked guard(lock_);
  settings_ = settings;
  ++settingsVersion_;
}

Status Shared::status() {
  Locked guard(lock_);
  return status_;
}

void Shared::setStatus(const Status& status) {
  Locked guard(lock_);
  status_ = status;
}
