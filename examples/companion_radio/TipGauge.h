#pragma once

// Tipping-bucket precipitation gauge (reed switch between TIP_GAUGE_PIN and GND).
// Each tip briefly closes the switch, pulling the pin LOW against the internal pull-up.
// Only compiled when TIP_GAUGE_PIN is defined (see env Xiao_S3_WIO_companion_radio_ble_tipgauge).

#include <Arduino.h>

#ifdef TIP_GAUGE_PIN

// Minimum time between accepted tips. Closures inside this window are contact bounce / ringing.
#ifndef TIP_LOCKOUT_MS
  #define TIP_LOCKOUT_MS 250
#endif

// The switch must read open continuously this long before it is considered released.
#ifndef TIP_RELEASE_MS
  #define TIP_RELEASE_MS 20
#endif

// A closure must still read LOW after this many microseconds to count (rejects short noise spikes).
#ifndef TIP_CONFIRM_US
  #define TIP_CONFIRM_US 2000
#endif

// Switch closed longer than this is a sensing error (stuck switch, shorted cable, bucket jammed on magnet).
#ifndef TIP_STUCK_MS
  #define TIP_STUCK_MS 5000
#endif

// Pending events kept while the message to the destination node is waiting. Oldest dropped on overflow.
#ifndef TIP_QUEUE_SIZE
  #define TIP_QUEUE_SIZE 16
#endif

#define TIP_EVENT_TIP     1    // sent as v0_tip=0001
#define TIP_EVENT_ERROR  -7    // sent as v0_tip=-0007

class TipGauge {
public:
  void begin();
  void loop();

  bool hasEvents() const { return _count > 0; }
  int16_t peekEvent() const { return _queue[_head]; }
  void popEvent();

  uint32_t getTipCount() const { return _total_tips; }      // since boot, for diagnostics only
  uint32_t getDroppedCount() const { return _dropped; }

private:
  enum State : uint8_t { OPEN, CLOSED, STUCK };

  void push(int16_t ev);
  void setWakeOnLow(bool on_low);
  bool releaseConfirmed(bool level_high, uint32_t now);

  State _state = OPEN;
  bool _has_tipped = false;
  uint32_t _last_tip_ms = 0;
  uint32_t _closed_since = 0;
  bool _high_pending = false;
  uint32_t _high_since = 0;

  int16_t _queue[TIP_QUEUE_SIZE];
  uint8_t _head = 0;
  uint8_t _count = 0;
  uint32_t _total_tips = 0;
  uint32_t _dropped = 0;
};

#endif
