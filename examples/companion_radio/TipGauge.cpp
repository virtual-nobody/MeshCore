#include "TipGauge.h"

#ifdef TIP_GAUGE_PIN

#if defined(ESP32)
  #include <driver/gpio.h>
  #include <esp_sleep.h>
#endif

void TipGauge::begin() {
  pinMode(TIP_GAUGE_PIN, INPUT_PULLUP);   // ESP32-S3 internal pull-up (~45k); reed switch pulls to GND

#if defined(ESP32)
  // Keep the active (input + pull-up) configuration while in light sleep.
  gpio_sleep_sel_dis((gpio_num_t)TIP_GAUGE_PIN);
  // Wake the MCU from PowerSaving auto light sleep when the switch closes.
  esp_sleep_enable_gpio_wakeup();
#endif

  // If the switch is already closed at boot, treat it as a closure in progress (not a tip).
  if (digitalRead(TIP_GAUGE_PIN) == LOW) {
    _state = CLOSED;
    _closed_since = millis();
    setWakeOnLow(false);
  } else {
    _state = OPEN;
    setWakeOnLow(true);
  }
  Serial.printf("TipGauge: pin %d, lockout %d ms, stuck %d ms\r\n", TIP_GAUGE_PIN, TIP_LOCKOUT_MS, TIP_STUCK_MS);
}

// Wake on the opposite of the current state, so a long closure never keeps the CPU awake.
void TipGauge::setWakeOnLow(bool on_low) {
#if defined(ESP32)
  gpio_wakeup_enable((gpio_num_t)TIP_GAUGE_PIN, on_low ? GPIO_INTR_LOW_LEVEL : GPIO_INTR_HIGH_LEVEL);
#endif
}

bool TipGauge::releaseConfirmed(bool level_high, uint32_t now) {
  if (!level_high) {
    _high_pending = false;           // still closed (or ringing) - restart the release timer
    return false;
  }
  if (!_high_pending) {
    _high_pending = true;
    _high_since = now;
    return false;
  }
  return (now - _high_since) >= TIP_RELEASE_MS;
}

void TipGauge::loop() {
  uint32_t now = millis();
  bool high = digitalRead(TIP_GAUGE_PIN) == HIGH;

  switch (_state) {
    case OPEN:
      if (high) break;
      delayMicroseconds(TIP_CONFIRM_US);                 // reject very short noise spikes
      if (digitalRead(TIP_GAUGE_PIN) == HIGH) break;

      now = millis();
      _state = CLOSED;
      _closed_since = now;
      _high_pending = false;
      setWakeOnLow(false);

      if (!_has_tipped || (now - _last_tip_ms) >= TIP_LOCKOUT_MS) {
        _has_tipped = true;
        _last_tip_ms = now;
        _total_tips++;
        push(TIP_EVENT_TIP);
        Serial.printf("TipGauge: tip #%lu\r\n", (unsigned long)_total_tips);
      }   // else: bounce/ringing inside the filtering interval - ignored
      break;

    case CLOSED:
      if (releaseConfirmed(high, now)) {
        _state = OPEN;
        setWakeOnLow(true);
      } else if (!high && (now - _closed_since) >= TIP_STUCK_MS) {
        _state = STUCK;
        push(TIP_EVENT_ERROR);
        Serial.printf("TipGauge: ERROR switch closed > %d ms\r\n", TIP_STUCK_MS);
      }
      break;

    case STUCK:
      if (releaseConfirmed(high, now)) {
        _state = OPEN;
        _last_tip_ms = now;          // treat release like a tip time, so release ringing isn't counted
        _has_tipped = true;
        setWakeOnLow(true);
        Serial.println("TipGauge: switch released after error");
      }
      break;
  }
}

void TipGauge::push(int16_t ev) {
  if (_count == TIP_QUEUE_SIZE) {    // full: drop oldest
    _head = (_head + 1) % TIP_QUEUE_SIZE;
    _count--;
    _dropped++;
  }
  _queue[(_head + _count) % TIP_QUEUE_SIZE] = ev;
  _count++;
}

void TipGauge::popEvent() {
  if (_count == 0) return;
  _head = (_head + 1) % TIP_QUEUE_SIZE;
  _count--;
}

#endif
