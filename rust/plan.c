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

static bool valid_name(const char name[9])
{
	bool nonblank = false, ended = false;
	for (unsigned j = 0; j < 9; j++) {
		char c = name[j];
		if (!c) { ended = true; continue; }
		if (ended) return false;
		const char *a = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-./+#*()";
		while (*a && *a != c) a++;
		if (!*a) return false;
		if (c != ' ') nonblank = true;
	}
	return ended && nonblank;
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
		if (!valid_name(p->name[i])) return false;
	}
	return true;
}

/* Two adjacent records in the existing user settings sector. Save both
 * together to avoid a second sector erase. No scan activity is persisted. */
#define PLAN_AT (STORE_LO + 16u * 32u)
/* Slot zero keeps rust09's checksum and byte layout. Each independent saved
 * copy includes the name and slot number in its checksum. */
typedef struct { BandPlan plan; uint32_t check; char name[9]; uint8_t reserved[7]; } Record;
_Static_assert(sizeof(Record) == 64 && sizeof(BandPlan) == 44, "band settings layout");
_Static_assert(PLAN_AT + (PROFILES + 1) * sizeof(Record) <= STORE_HI, "profiles exceed settings");

static uint32_t checksum(unsigned slot, const Record *r)
{
	const uint8_t *data = (const uint8_t *)&r->plan;
	uint32_t sum = 0x424E4401u + slot;
	for (unsigned i = 0; i < sizeof r->plan; i++) sum = sum * 33u + data[i];
	if (slot)
		for (unsigned i = 0; i < sizeof r->name; i++) sum = sum * 33u + r->name[i];
	return sum;
}

static bool read_record(unsigned slot, Record *r)
{
	if (!gAppsFlashOk || slot > PROFILES) return false;
	EXTFLASH_Read(PLAN_AT + slot * sizeof *r, (uint8_t *)r, sizeof *r);
	return r->check == checksum(slot, r) && valid(&r->plan) && (!slot || valid_name(r->name));
}

static bool write_record(unsigned slot, const Record *r)
{
#if SETTINGS_ENABLE_SAVE
	if (!gAppsFlashOk || slot > PROFILES) return false;
	uint32_t at = PLAN_AT + slot * sizeof *r;
	Record old;
	EXTFLASH_Read(at, (uint8_t *)&old, sizeof old);
	for (unsigned i = 0; i < sizeof old; i++)
		if (((const uint8_t *)r)[i] != ((uint8_t *)&old)[i])
			return STORE_PutPair(at, (const uint8_t *)r) == 0;
	return true;
#else
	(void)slot;
	(void)r;
	return false;
#endif
}

void plan_load(BandPlan *p)
{
	Record r;
	*p = read_record(0, &r) ? r.plan : defaults;
}

bool plan_save(const BandPlan *p)
{
	if (!valid(p)) return false;
	BandPlan old;
	plan_load(&old);
	unsigned i = 0;
	while (i < sizeof old && ((uint8_t *)&old)[i] == ((const uint8_t *)p)[i]) i++;
	if (i == sizeof old) return true;
	Record r = {.plan = *p};
	r.check = checksum(0, &r);
	return write_record(0, &r);
}

bool profile_load(unsigned slot, Profile *p)
{
	Record r;
	if (!slot || !read_record(slot, &r)) return false;
	p->plan = r.plan;
	for (unsigned i = 0; i < sizeof p->name; i++) p->name[i] = r.name[i];
	return true;
}

bool profile_save(unsigned slot, const Profile *p)
{
	if (!slot || slot > PROFILES) return false;
	Record r = {0};
	if (p) {
		if (!valid_name(p->name) || !valid(&p->plan) || p->name[0] == ' ') return false;
		unsigned end = 0;
		while (p->name[end]) end++;
		if (p->name[end-1] == ' ') return false;
		r.plan = p->plan;
		for (unsigned i = 0; i < sizeof r.name; i++) r.name[i] = p->name[i];
		r.check = checksum(slot, &r);
	}
	return write_record(slot, &r);
}

static const char hex[] = "0123456789ABCDEF";
static const char *decode(const char *args, void *dst, unsigned size)
{
	uint8_t *data = dst;
	for (unsigned i = 0; i < size * 2; i++) {
		unsigned d = 0;
		while (d < 16 && hex[d] != *args) d++;
		if (d == 16) return 0;
		args++;
		if (i & 1) data[i/2] |= d;
		else data[i/2] = d << 4;
	}
	return args;
}

static char *encode(char *reply, const void *src, unsigned size)
{
	const uint8_t *data = src;
	for (unsigned i = 0; i < size; i++) {
		*reply++ = hex[data[i] >> 4];
		*reply++ = hex[data[i] & 15];
	}
	*reply = 0;
	return reply;
}

static const char busy[] = "stop scanning and return to Home first";

const char *plan_command(const char *args, char *reply)
{
	BandPlan p;
	if (*args) {
		if (plan_busy()) return busy;
		const char *end = decode(args, &p, sizeof p);
		if (!end || *end || !valid(&p)) return "invalid band plan";
		if (!plan_save(&p)) return "could not save bands";
	}
	plan_load(&p);
	encode(reply, &p, sizeof p);
	return 0;
}

/* !profile N [16 name digits + 88 plan digits, or - to delete].
 * The longest reply including the monitor prefix is 115 bytes plus NUL. */
const char *profile_command(const char *args, char *reply)
{
	if (*args < '1' || *args > '0' + PROFILES) return "invalid slot";
	unsigned slot = *args++ - '0';
	Profile p;
	if (*args) {
		if (plan_busy()) return busy;
		if (*args++ != ' ') return "invalid slot";
		bool clear = args[0] == '-' && !args[1];
		if (!clear) {
			const char *end = decode(args, p.name, 8);
			p.name[8] = 0;
			if (!end || !(end = decode(end, &p.plan, sizeof p.plan)) || *end ||
			    !valid_name(p.name) || !valid(&p.plan)) return "invalid profile";
		}
		if (!profile_save(slot, clear ? 0 : &p)) return "profile write failed";
	}
	*reply++ = '0' + slot;
	*reply++ = ' ';
	if (profile_load(slot, &p))
		encode(encode(reply, p.name, 8), &p.plan, sizeof p.plan);
	else {
		*reply++ = '-';
		*reply = 0;
	}
	return 0;
}
