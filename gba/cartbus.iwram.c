// The cartridge bus timing. Retail games run the ROM at 3/1 wait states with
// the prefetch buffer (WAITCNT 0x4317), and this port needs that speed for
// its 60 frames a second. But some flash carts and reproduction carts are too
// slow for it: set blindly at start-up, the program fetches wrong
// instructions and hangs before its first picture (a white screen).
//
// So it's tested first. This is ARM code in IWRAM, so a cart that can't keep
// up only returns wrong data here and can't crash it: the program in ROM is
// checksummed at the power-on timing, then at the fast timing four more
// times, and any difference keeps the slow, safe timing. Holding SELECT at
// power-on skips the test and keeps the safe timing, for a cart that passes
// but still misbehaves (the test reads data; instruction fetches through the
// prefetch buffer could still go wrong).
#include <stdint.h>
#include "gba_hw.h"
#include "cartbus.h"

extern const uint32_t __rom_end[];  // the end of the program in ROM (gba.ld)

enum {
  kWaitFast = 0x4317,  // ROM 3/1 wait states with prefetch, SRAM 8
  kWaitSafe = 0x0003,  // ROM 4/2 (the power-on timing), no prefetch, SRAM 8
};

int g_cart_timing;

static inline uint32_t Mix(uint32_t sum, uint32_t v) {
  return ((sum << 1) | (sum >> 31)) + v;
}

// The program's first 128 KB word by word (the bus's sequential accesses),
// then 4096 halfwords and bytes from scattered places in its first 64 KB
// (its non-sequential ones).
__attribute__((noinline)) static uint32_t RomSum(void) {
  uint32_t sum = 0;
  const volatile uint32_t *p = (const volatile uint32_t *)0x08000000;
  uint32_t last = (uint32_t)__rom_end & ~15u;
  if (last > 0x08020000) last = 0x08020000;
  const volatile uint32_t *end = (const volatile uint32_t *)last;
  for (; p < end; p += 4) {
    sum = Mix(sum, p[0]);
    sum = Mix(sum, p[1]);
    sum = Mix(sum, p[2]);
    sum = Mix(sum, p[3]);
  }
  uint32_t x = 0x13579bdf;
  for (int i = 0; i < 4096; i++) {
    x = x * 1664525u + 1013904223u;
    uint32_t a = 0x08000000 + ((x >> 12) & 0xfffe);
    sum = Mix(sum, *(const volatile uint16_t *)a);
    sum = Mix(sum, *(const volatile uint8_t *)(a ^ 1));
  }
  return sum;
}

int CartTimingSetup(void) {
  if (!(REG_KEYINPUT & KEY_SELECT)) {   // held: a 0 bit
    REG_WAITCNT = kWaitSafe;
    return g_cart_timing = kCartTimingSelect;
  }
  uint32_t reference = RomSum();        // at the power-on timing
#ifdef SMAS_CART_TIMING_TEST_FAIL
  reference ^= 1;                       // a test build: act as a cart that fails
#endif
  REG_WAITCNT = kWaitFast;
  for (int i = 0; i < 4; i++) {
    if (RomSum() != reference) {
      REG_WAITCNT = kWaitSafe;
      return g_cart_timing = kCartTimingFailed;
    }
  }
  return g_cart_timing = kCartTimingFast;
}
