#include "plan.h"
#include "app/apps.h"
#include "driver/extflash.h"
#include "store/channels.h"
#include "radio/radio.h"

/* Same indices as manual spectrum zoom for the first three steps. */
const uint16_t band_steps[BAND_STEPS] = {500,1250,2500,625,1000};
const char *const step_labels[BAND_STEPS] = {"5","12.5","25","6.25","10"};
static const char *const names[PRESETS] = {"AIRBAND","2 METER","MARINE","VHF","70 CM","GMRS"};
static const Limits presets[PRESETS] = {
	{11800000,13700000}, {14400000,14800000}, {15600000,16200000},
	{15000000,17400000}, {42000000,45000000}, {46200000,46800000}
};
static const BandPlan defaults = {
	{{14640000,14660000}, {44900000,45000000}}, {"CUSTOM 1","CUSTOM 2"},
	{2,0,2,1,1,1,0,1}, 0x32, 1
};

const char *plan_name(const BandPlan *p, unsigned i)
{
	return i < PRESETS ? names[i] : p->name[i - PRESETS];
}

Limits plan_limits(const BandPlan *p, unsigned i)
{
	return i < PRESETS ? presets[i] : p->custom[i - PRESETS];
}

static bool valid(const BandPlan *p)
{
	if (!p->mask || p->adaptive > 1) return false;
	for (unsigned i = 0; i < BANDS; i++)
		if (p->step[i] >= BAND_STEPS) return false;
	for (unsigned i = 0; i < CUSTOM; i++) {
		uint32_t l = p->custom[i].lo, h = p->custom[i].hi;
		if (!FREQ_OK(l) || !FREQ_OK(h) || l >= h || (l <= FREQ_GAP_LO && h >= FREQ_GAP_HI))
			return false;
		bool nonblank = false, ended = false;
		for (unsigned j = 0; j < 9; j++) {
			char c = p->name[i][j];
			if (!c) { ended = true; continue; }
			if (ended) return false;
			const char *a = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./+#*()";
			while (*a && *a != c) a++;
			if (!*a) return false;
			if (c != ' ') nonblank = true;
		}
		if (!ended || !nonblank) return false;
	}
	return true;
}

/* Two adjacent records in the existing user settings sector. Save both
 * together to avoid a second sector erase. No scan activity is persisted. */
#define PLAN_AT (STORE_LO + 16u * 32u)
typedef struct { BandPlan plan; uint32_t check; uint8_t reserved[16]; } Record;
_Static_assert(sizeof(Record) == 64 && sizeof(BandPlan) == 44, "band settings layout");

static uint32_t checksum(const BandPlan *p)
{
	const uint8_t *data = (const uint8_t *)p;
	uint32_t sum = 0x424E4401u; /* BND, format 1 */
	for (unsigned i = 0; i < sizeof *p; i++) sum = sum * 33u + data[i];
	return sum;
}

void plan_load(BandPlan *p)
{
	Record r;
	if (gAppsFlashOk) {
		EXTFLASH_Read(PLAN_AT, (uint8_t *)&r, sizeof r);
		if (r.check == checksum(&r.plan) && valid(&r.plan)) {
			*p = r.plan;
			return;
		}
	}
	*p = defaults;
}

bool plan_save(const BandPlan *p)
{
	if (!valid(p)) return false;
	BandPlan old;
	plan_load(&old);
	unsigned i = 0;
	while (i < sizeof old && ((uint8_t *)&old)[i] == ((const uint8_t *)p)[i]) i++;
	if (i == sizeof old) return true;
#if SETTINGS_ENABLE_SAVE
	Record r = {*p, checksum(p), {0}};
	return gAppsFlashOk && STORE_PutPair(PLAN_AT, (const uint8_t *)&r) == 0;
#else
	return false;
#endif
}

/* One bounded request for all fields. The host verifies a fresh read. */
const char *plan_command(const char *args, char *reply)
{
	static const char hex[] = "0123456789ABCDEF";
	BandPlan p;
	uint8_t *data = (uint8_t *)&p;
	if (*args) {
		if (plan_busy()) return "stop scanning and return to Home first";
		for (unsigned i = 0; i < sizeof p * 2; i++) {
			unsigned d = 0;
			while (d < 16 && hex[d] != *args) d++;
			if (d == 16) return "bad band data";
			args++;
			if (i & 1) data[i/2] |= d;
			else data[i/2] = d << 4;
		}
		if (*args || !valid(&p)) return "invalid band plan";
		if (!plan_save(&p)) return "could not save bands";
	}
	plan_load(&p);
	for (unsigned i = 0; i < sizeof p; i++) {
		*reply++ = hex[data[i] >> 4];
		*reply++ = hex[data[i] & 15];
	}
	*reply = 0;
	return 0;
}
