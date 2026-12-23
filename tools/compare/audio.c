// Test-only handshake between miniaudio's mixer thread and the Blood test.
#include <stdatomic.h>

static atomic_uint callbacks;
void ref_audio_seen(unsigned int bit) { atomic_fetch_or(&callbacks, bit); }
unsigned int ref_audio_mask(void) { return atomic_load(&callbacks); }
