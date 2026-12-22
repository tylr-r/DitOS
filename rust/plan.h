#ifndef DITOS_PLAN_H
#define DITOS_PLAN_H
#include <stdint.h>
#include <stdbool.h>

enum { PROFILES = 6, PRESETS = 6, CUSTOM = 2, BANDS = PRESETS + CUSTOM, BAND_STEPS = 5 };
typedef struct { uint32_t lo, hi; } Limits;
typedef struct {
	Limits custom[CUSTOM];
	char name[CUSTOM][9];
	uint8_t step[BANDS], mask, adaptive;
} BandPlan;

typedef struct { uint32_t lo, hi, step; } SweepRange;
typedef struct {
	SweepRange ranges[BANDS];
	uint32_t next;
	uint8_t index, budget, turn, adaptive;
} Sweep;
uint32_t sweep_next(Sweep *s, const uint32_t recent[8]);
extern const uint16_t band_steps[BAND_STEPS];
extern const char *const step_labels[BAND_STEPS];
const char *plan_name(const BandPlan *p, unsigned i);
Limits plan_limits(const BandPlan *p, unsigned i);
void plan_load(BandPlan *p);
bool plan_save(const BandPlan *p);
const char *plan_command(const char *args, char *reply);
/* Slots are 1..PROFILES. Slot zero belongs to the rust09 active plan. */
typedef struct { BandPlan plan; char name[9]; } Profile;
bool profile_load(unsigned slot, Profile *profile);
bool profile_save(unsigned slot, const Profile *profile); /* NULL clears a slot */
const char *profile_command(const char *args, char *reply);
bool plan_busy(void);
#endif
