// The cartridge bus timing, tested at start-up (see cartbus.iwram.c).
#pragma once

enum {
  kCartTimingFast = 1,    // 3/1 wait states with prefetch: the cart kept up
  kCartTimingFailed = 2,  // the cart returned different data: the safe timing
  kCartTimingSelect = 3,  // SELECT held at power-on: the safe timing
};

// Sets WAITCNT; returns which of the above. Call with interrupts and DMA
// off, before anything runs from ROM at speed.
int CartTimingSetup(void);
extern int g_cart_timing;
