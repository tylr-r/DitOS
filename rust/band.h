#ifndef LOCAL_BAND_H
#define LOCAL_BAND_H
#include <stdint.h>
#include <stdbool.h>

/* Local spectrum app and the foreground scanner share the same filters. */
typedef struct { uint32_t ms, probes, rechecks, candidates; } SweepStats;
SweepStats BAND_Stats(void);
typedef struct { uint32_t ticks, scan_ms, draw_ms, max_tick_ms; } SweepTiming;
SweepTiming BAND_Timing(void);
bool BAND_Active(void);
void BAND_StartScan(void);  /* once the spectrum app owns the probe */
bool BAND_Limits(uint32_t *lo, uint32_t *hi);
bool BAND_Blocked(uint32_t f);
bool BAND_Signal(uint32_t f, bool open);
void BAND_Release(void);
void BAND_Skip(uint32_t f);
void BAND_Restore(void);
#endif
