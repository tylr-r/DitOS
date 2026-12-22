/* Smart Scan observes squelch edges independently of Activity's merged rows.
 * Use uptime only. Nothing here is saved to flash. */
#define SCAN_TRACKS 12u
#define NOISE_PAUSE_MS 60000u
#define STATIC_SECONDS 20u
#define REPLY_MS 12000u
#define RECENT_MS 900000u

/* The emulator reads these codes from the running firmware. */
enum { SOUND_UNKNOWN, SOUND_VARIED, SOUND_STATIC, SOUND_FILTERED };
typedef struct {
	uint32_t freq, seen, end;  /* last observation and last completed call */
	int16_t ch;
	uint16_t carry;            /* open time before a timed hop */
	uint8_t calls, blips;
	uint8_t sound, steady;       /* last verdict and consecutive static windows */
} ScanTrack;
_Static_assert(sizeof(ScanTrack) == 20, "update emulator scan telemetry");
static ScanTrack s_tracks[SCAN_TRACKS];
static ScanTrack *s_open_track;
static uint32_t s_open_ms;
static bool s_dismiss;

static bool filtered(const ScanTrack *t)
{
	return t->sound == SOUND_FILTERED && gAppsUptimeMs - t->seen < NOISE_PAUSE_MS;
}

static ScanTrack *track_for(uint32_t freq, int ch, bool create)
{
	ScanTrack *old = s_tracks;
	for (unsigned i = 0; i < SCAN_TRACKS; i++) {
		ScanTrack *t = &s_tracks[i];
		if (t->freq == freq && t->ch == ch) return t;
		if (!t->freq || (old->freq && gAppsUptimeMs - t->seen > gAppsUptimeMs - old->seen))
			old = t;
	}
	if (!create) return 0;
	*old = (ScanTrack){.freq = freq, .ch = (int16_t)ch};
	return old;
}

static void clear_filters(void)
{
	for (unsigned i = 0; i < SCAN_TRACKS; i++) {
		s_tracks[i].sound = SOUND_UNKNOWN;
		s_tracks[i].steady = 0;
		s_tracks[i].blips = 0;
		s_tracks[i].carry = 0;
	}
}

static void clear_learning(void)
{
	for (unsigned i = 0; i < SCAN_TRACKS; i++) s_tracks[i] = (ScanTrack){0};
	s_open_track = 0;
	s_dismiss = false;
}

/* Fade a busy channel after each three minutes of silence. */
static unsigned activity_weight(const ScanTrack *t)
{
	uint32_t age = gAppsUptimeMs - t->end;
	if (!t->calls || age >= RECENT_MS) return 0;
	unsigned weight = t->calls >> (age / 180000u);
	return weight ? weight : 1;
}

/* Read the AF envelope, not RF strength. FM speech can have constant RSSI.
 * These are prototype thresholds. Require both signs of static and fail open
 * on an unsupported, pinned, or ambiguous amplitude reading. */
typedef struct {
	unsigned ms;
	uint8_t samples, low, high, noisy, limit;
	bool invalid;
} SoundWindow;
static SoundWindow s_sound;

static bool steady_static(ScanTrack *t, unsigned tick)
{
	s_sound.ms += tick;
	if (s_sound.ms < 50u) return false;
	s_sound.ms %= 50u;
	if (!s_sound.samples) {
		if (RADIO_Probing() ? RADIO_ProbeAm(t->freq) :
		    (gVfo.mod == MOD_USB || RADIO_IsAm() || bc_mode(&gVfo))) return false;
		unsigned threshold = BK4819_ReadRegister(BK4819_REG_4F) & 127u;
		s_sound.limit = (uint8_t)(threshold * 3u / 4u);
		s_sound.invalid = !threshold || threshold == 127u;
		s_sound.low = 127;
		s_sound.high = s_sound.noisy = 0;
	}
	uint8_t level = BK4819_ReadRegister(BK4819_REG_6F) & 127u;
	uint8_t noise = BK4819_GetNoise();
	if (!level || level == 127u || noise == 127u) s_sound.invalid = true;
	if (noise >= s_sound.limit) s_sound.noisy++;
	if (level < s_sound.low) s_sound.low = level;
	if (level > s_sound.high) s_sound.high = level;
	if (++s_sound.samples < 20u) return false;
	s_sound.samples = 0;

	unsigned span = s_sound.high - s_sound.low;
	if (!s_sound.invalid && span > 0 && span <= 4u && s_sound.noisy >= 18u) {
		t->sound = SOUND_STATIC;
		return ++t->steady >= STATIC_SECONDS;
	}
	t->sound = !s_sound.invalid && span >= 9u ? SOUND_VARIED : SOUND_UNKNOWN;
	t->steady = 0;
	return false;
}

/* A TIME resume is not the end of a transmission. Bridge brief trips around
 * the scan list, but never count a retune or a PTT interruption as a call. */
static void leave_signal(bool timed)
{
	if (timed && s_open_track) {
		s_open_track->carry = (uint16_t)s_open_ms;
		s_open_track->seen = gAppsUptimeMs;
	}
	s_open_track = 0;
}

static void observe_signal(uint32_t freq, int ch, bool open, bool smart, unsigned tick)
{
	ScanTrack *t = s_open_track;
	uint32_t now = gAppsUptimeMs;
	s_dismiss = false;
	if (t && (t->freq != freq || t->ch != ch)) s_open_track = t = 0;
	if (!t) {
		if (!open) return;
		t = track_for(freq, ch, true);
		if (smart && filtered(t)) {
			s_dismiss = true;
			return;
		}
		s_open_track = t;
		s_open_ms = smart && now - t->seen <= 3000u ? t->carry : 0;
		if (!s_open_ms) {
			t->steady = 0;
			t->sound = SOUND_UNKNOWN;
		}
		s_sound = (SoundWindow){0};
		t->carry = 0;
	}
	if (open) {
		if (s_open_ms < 500u) s_open_ms += tick;
		if (!smart || !steady_static(t, tick)) return;
	} else if (s_open_ms < 500u) {
		s_dismiss = smart;   /* no two-second wait after a click */
		if (now - t->seen > 10000u) t->blips = 0;
		if (++t->blips < 3) {
			t->seen = now;
			s_open_track = 0;
			return;
		}
	} else {
		/* A shorter stretch of confirmed static should not earn extra visits. */
		if (t->steady >= 2u) {
			t->seen = now;
			t->steady = 0;
			t->sound = SOUND_UNKNOWN;
			s_open_track = 0;
			return;
		}
		unsigned weight = activity_weight(t);
		t->calls = (uint8_t)(weight < 4 ? weight + 1 : 4);
		t->end = t->seen = now;
		t->blips = 0;
		t->sound = SOUND_UNKNOWN;
		t->steady = 0;
		s_open_track = 0;
		return;
	}
	/* Repeated clicks or sustained static. Do not give it extra visits. */
	t->sound = SOUND_FILTERED;
	t->steady = 0;
	t->seen = now;
	t->calls = t->blips = 0;
	s_dismiss = smart;
	s_open_track = 0;
}
