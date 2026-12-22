#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui/screen_main.h"
#include "app/apps.h"
#include "radio/radio.h"
#include "radio/scan.h"
#include "radio/scanskip.h"
#include "store/channels.h"
#include "store/settings.h"
StockSettings_t gStock;
static bool s_one, s_tscan;
static uint8_t s_entry_len;
static uint8_t s_scan_map[CHANNEL_COUNT / 8u + 1u], s_scan_zone[CHANNEL_COUNT / 8u + 1u];
static ScanSkip_t s_skip;
static UiMain_t s_view;
Vfo_t gVfo;
static bool s_scan_fallback, s_mr = true, s_redraw;
static int s_ch;
static unsigned s_active, zone, flash_reads, tunes, beeps;
uint32_t gAppsUptimeMs;
static bool s_note_changed, s_peek, cw_visible;
static uint32_t s_note_ms;
static uint8_t s_dtmf_len;
static uint16_t s_timer_end_ms;
static AppTimer_t s_timer[2];
static bool cw_shown(void) { return cw_visible; }
static RadioState_t state = RADIO_RX;
static bool filled[CHANNEL_COUNT], added[CHANNEL_COUNT], member[CHANNEL_COUNT];
const uint16_t RADIO_Steps[] = {1250};
static unsigned zone_of(unsigned side) { (void)side; return zone; }
bool CHANNEL_Load(uint16_t n, Channel_t *ch) { flash_reads++; ch->rx = 14652000 + n; ch->scan = added[n]; return filled[n]; }
static bool ZONES_Has(unsigned z, unsigned n) { assert(z == 0); flash_reads++; return member[n]; }
static bool channel_set(int n) { tunes++; s_ch = n; return filled[n]; }
void RADIO_Beep(uint16_t f, uint16_t ms) { (void)f; (void)ms; beeps++; }
static bool skipped(uint32_t f) { (void)f; return false; }
static bool scan_range(uint32_t *lo, uint32_t *hi) { (void)lo; (void)hi; return false; }   /* no limits: the whole range */
static void vfo_retune(uint32_t f) { gVfo.freq = f; }
static void copy_text(char *d, const char *s, unsigned n) { snprintf(d, n, "%s", s); }
uint32_t SYSTEM_Ms(void) { return gAppsUptimeMs; }
RadioState_t RADIO_State(void) { return state; }
#ifdef RUST_HOME
#include "driver/bk4819.h"
static uint8_t af, hiss, threshold = 50;
static unsigned samples;
static bool bc_mode(const Vfo_t *v) { (void)v; return false; }
bool RADIO_Probing(void) { return false; }
bool RADIO_ProbeAm(uint32_t f) { (void)f; return RADIO_IsAm(); }
bool RADIO_IsAm(void) { return gVfo.mod == MOD_AM; }
uint16_t BK4819_ReadRegister(uint8_t reg) {
    if (reg == BK4819_REG_4F) return threshold;
    assert(reg == BK4819_REG_6F);
    samples++;
    return af;
}
uint8_t BK4819_GetNoise(void) { return hiss; }
#include "priority.h"
#endif
#include "app_scan_view.inc"

#ifdef RUST_HOME
static void burst(uint32_t freq, int ch, unsigned ms) {
    gAppsUptimeMs += ms;
    observe_signal(freq, ch, true, true, ms);
    observe_signal(freq, ch, false, true, 10);
}

static void audio_run(unsigned duration, unsigned base, unsigned span, unsigned noise, bool smart) {
    for (unsigned ms = 0; ms < duration; ms += 10) {
        gAppsUptimeMs += 10;
        af = base + (ms / 150 % 2) * span;
        hiss = noise;
        observe_signal(14652000, 0, true, smart, 10);
    }
}

static void audio_test(void) {
    const unsigned f = 14652000;
    clear_learning();
    /* Speech-like changes on a noisy signal, including six TIME holds. */
    for (unsigned i = 0; i < 6; i++) {
        audio_run(5000, 20, 16, 44, true);
        assert(s_open_track && s_open_track->sound == SOUND_VARIED && !s_dismiss);
        leave_signal(true);
        gAppsUptimeMs += 200;
    }
    audio_run(300, 20, 16, 44, true);
    observe_signal(f, 0, false, true, 10);
    ScanTrack *t = track_for(f, 0, false);
    assert(t && t->calls == 1 && !filtered(t));

    /* A clean carrier, missing/pinned readings, and ambiguity all fail open. */
    audio_run(30000, 32, 2, 9, true);
    audio_run(30000, 0, 0, 40, true);
    audio_run(30000, 28, 0, 40, true);
    audio_run(30000, 28, 7, 40, true);
    audio_run(30000, 28, 3, 127, true);
    assert(!filtered(t) && !t->steady && !s_dismiss);
    audio_run(19000, 28, 3, 40, true);
    assert(t->steady == 19);
    audio_run(1000, 20, 15, 40, true);
    assert(!t->steady && t->sound == SOUND_VARIED);
    audio_run(19990, 28, 3, 40, true);
    assert(!filtered(t) && t->steady == 19);
    audio_run(10, 28, 3, 40, true);
    assert(filtered(t) && s_dismiss);
    clear_learning();
    samples = 0;
    audio_run(30000, 28, 3, 40, false);
    gVfo.mod = MOD_AM;
    audio_run(30000, 28, 3, 40, true);
    gVfo.mod = MOD_AUTO;
    assert(!samples && !s_dismiss);
    clear_learning();
    audio_run(3000, 28, 3, 40, true);
    observe_signal(f, 0, false, true, 10);
    assert(!track_for(f, 0, false)->calls);
    clear_learning();
    puts("Smart Scan: long speech, weak signals, static, recovery, invalid readings and FM-only sampling passed");
}

static void learning_test(void) {
    audio_test();
    const unsigned f = 14652000;
    gAppsUptimeMs = UINT32_MAX - 2000u;
    burst(f, 0, 499);
    ScanTrack *t = track_for(f, 0, false);
    assert(t && !t->calls && !filtered(t) && s_dismiss);
    gAppsUptimeMs += 10001;
    burst(f, 0, 200);
    burst(f, 0, 200);
    assert(!filtered(t));
    burst(f, 0, 200);
    assert(filtered(t) && !t->calls);
    gAppsUptimeMs += NOISE_PAUSE_MS - 1;
    observe_signal(f, 0, true, true, 10);
    assert(s_dismiss && filtered(t));
    gAppsUptimeMs++;
    assert(!filtered(t));
    burst(f, 0, 200);
    assert(!filtered(t) && t->blips == 1);
    burst(f, 0, 500);
    assert(activity_weight(t) == 1 && !s_dismiss);
    for (int i = 0; i < 10; i++) burst(f, 0, 1000);
    assert(activity_weight(t) == 4);
    gAppsUptimeMs += 180000;
    assert(activity_weight(t) == 2);
    gAppsUptimeMs += 720000;
    assert(!activity_weight(t));

    clear_learning();
    for (int i = 0; i < 4; i++) {
        gAppsUptimeMs += 200;
        audio_run(5000, 35, 3, 40, true);
        leave_signal(true);
    }
    t = track_for(f, 0, false);
    assert(t && !t->calls && filtered(t) && s_dismiss);
    assert(!track_for(f, 1, false) && !track_for(f + 1, 0, false));
    clear_filters();
    assert(!filtered(t));
    audio_run(20000, 35, 3, 40, true);
    assert(filtered(t));
    observe_signal(f, 0, true, false, 700);
    observe_signal(f, 0, false, false, 10);
    assert(t->calls == 1 && !filtered(t));
    observe_signal(f, 0, true, true, 800);
    leave_signal(false);
    observe_signal(f, 0, false, true, 10);
    assert(t->calls == 1);
    for (unsigned i = 1; i <= SCAN_TRACKS; i++) burst(f + i, i, 1500);
    assert(!track_for(f, 0, false));
    clear_learning();
    assert(!track_for(f + 1, 1, false));
    puts("Smart Scan: bursts, cooldown, resume, manual override, weight decay, expiry and eviction passed");
}

static void priority_test(void) {
    learning_test();
    /* One recent call on slot 0. Every normal slot stays in sequence. */
    for (int i = 0; i < 6; i++) filled[i] = added[i] = member[i] = true;
    gAppsUptimeMs = 1000000;
    burst(14652000, 0, 900);
    ScanTrack *call = track_for(14652000, 0, false);
    gAppsUptimeMs += REPLY_MS;
    s_smart_scan = true;
    s_regular_ch = s_ch = 0;
    SCAN_Start(1, SCAN_RESUME_CARRIER, 10);
    scan_map();
    const int expected[] = {1,2,0,3,4,0,5,0,1,2,0};
    for (unsigned i = 0; i < sizeof expected / sizeof *expected; i++) {
        assert(scan_next() && s_ch == expected[i]);
    }
    /* Inside the reply window we check after just one ordinary hop. */
    s_regular_ch = s_ch = 0;
    s_regular_hops = 0;
    call->end = gAppsUptimeMs - REPLY_MS + 1;
    assert(scan_next() && s_ch == 1);
    assert(scan_next() && s_ch == 0);
    assert(scan_next() && s_ch == 2);
    assert(scan_next() && s_ch == 0);
    gAppsUptimeMs++;
    assert(scan_next() && s_ch == 3);
    assert(scan_next() && s_ch == 4);
    assert(scan_next() && s_ch == 0);
    /* Force the same set of eligible extras to measure weighting independently
       from the position of the normal scan cursor. */
    for (int i = 0; i < 3; i++) burst(14652001, 1, 900);
    gAppsUptimeMs += REPLY_MS;
    int visits = 0;
    for (int i = 0; i < 16; i++) {
        s_ch = 3;
        s_regular_hops = 2;
        assert(priority_hop(5, s_scan_map, 0, 0));
        visits += s_ch == 1;
    }
    assert(visits == 12);
    for (int i = 0; i < 3; i++) burst(14652001, 1, 200);
    s_ch = 3;
    s_regular_hops = 2;
    assert(priority_hop(5, s_scan_map, 0, 0) && s_ch == 0);
    assert(SCANSKIP_Channel(&s_skip, 0, 0, 0));
    for (int i = 0; i < 15; i++) assert(scan_next() && s_ch != 0);
    SCANSKIP_Clear(&s_skip, 0);
    for (int test = 0; test < 4; test++) {
        s_regular_ch = s_ch = 0;
        s_regular_hops = 0;
        zone = test == 3;
        member[0] = !zone;
        added[0] = test != 2;
        call->freq = 14652000 + (test == 1);
        call->end = test == 0 ? 1 : gAppsUptimeMs;
        scan_map();
        for (int i = 1; i < 6; i++) assert(scan_next() && s_ch == i);
    }
    memset(filled, 0, sizeof filled);
    memset(added, 0, sizeof added);
    memset(member, 0, sizeof member);
    s_mr = false;
    s_regular_freq = gVfo.freq = 14652000;
    s_regular_hops = 0;
    call->end = gAppsUptimeMs - REPLY_MS;
    call->ch = -1;
    call->freq = 14500000;
    assert(scan_next() && gVfo.freq == 14652500);
    assert(scan_next() && gVfo.freq == 14653750);
    assert(scan_next() && gVfo.freq == call->freq);
    assert(scan_next() && gVfo.freq == 14655000);
    s_regular_hops = 2;
    assert(!priority_hop(14656250, NULL, 14600000, 14700000));
    s_mr = true;
    s_smart_scan = false;
    puts("Smart Scan: interleaving, skip, age, changed frequency, scan flag, zone, VFO and range passed");
}
#endif

/* Independent direct-record reference to the pre-cache scan selection rules. */
static int reference(int start, int dir) {
    for (unsigned pass = 0; pass < (zone ? 2u : 1u); pass++) {
        int n = start;
        for (unsigned i = 0; i < CHANNEL_COUNT; i++) {
            n = (n + CHANNEL_COUNT + dir) % CHANNEL_COUNT;
            if (filled[n] && (added[n] || pass) && (!zone || member[n])
                && !(s_skip.map[n >> 3] & (1u << (n & 7)))) return n;
        }
    }
    return -1;
}
static void progress(void) {
    unsigned reads = flash_reads, total = 0, pos = 0;
    s_view.scan = true; s_view.scan_hold = false; s_view.entry[0] = 0;
    s_view.side[s_view.active].state = UI_STATE_IDLE;
    for (unsigned n = 0; n < CHANNEL_COUNT; n++) {
        if (!filled[n] || (!s_scan_fallback && !added[n]) || (zone && !member[n])
            || (s_skip.map[n >> 3] & (1u << (n & 7)))) continue;
        total++; pos += (int)n <= s_ch;
    }
    scan_progress(&s_view);
    assert(s_view.scan_total == total && s_view.scan_pos == pos);
    assert(flash_reads == reads);
}
int main(void) {
#ifdef RUST_HOME
    priority_test();
#endif
    /* Sparse/all lists, holes, boundary slots, zone exclusion, either direction and skips. */
    for (unsigned dense = 0; dense < 2; dense++) for (zone = 0; zone < 2; zone++) {
        SCANSKIP_Clear(&s_skip, 0);
        for (unsigned n = 0; n < CHANNEL_COUNT; n++) {
            filled[n] = dense || !(n % 7); added[n] = dense || !(n % 3);
            member[n] = dense || !(n % 2);
            if (n % 5 == 0) assert(SCANSKIP_Channel(&s_skip, n, 0, 0));
        }
        filled[998] = added[998] = member[998] = true;
        scan_map(); unsigned reads = flash_reads;
        for (int dir = -1; dir <= 1; dir += 2) {
            SCAN_Start(dir, SCAN_RESUME_CARRIER, 10); s_ch = dir < 0 ? 0 : -1;
            for (unsigned hop = 0; hop < 2 * CHANNEL_COUNT; hop++) {
                int want = reference(s_ch, dir); assert(want >= 0);
                assert(scan_next() && s_ch == want); progress();
            }
        }
        assert(flash_reads == reads); /* hot selection/progress never consult zone/record flash */
    }
    /* Fallback only when all SCAN ADD members are skipped; timer expiry returns to preferred list. */
    memset(filled, 0, sizeof filled); memset(added, 0, sizeof added); memset(member, 0, sizeof member);
    zone = 1; filled[2] = filled[210] = filled[998] = true;
    member[2] = member[210] = member[998] = true; added[210] = true;
    SCANSKIP_Clear(&s_skip, 0); scan_map(); s_ch = 0; SCAN_Start(1, SCAN_RESUME_CARRIER, 10);
    assert(scan_next() && s_ch == 210 && !s_scan_fallback); progress();
    assert(s_view.scan_total == 1 && s_view.scan_pos == 1);
    assert(SCANSKIP_Channel(&s_skip, 210, 5, 0));
    assert(scan_next() && s_ch == 998 && s_scan_fallback); progress(); assert(s_view.scan_total == 2);
    SCANSKIP_Tick(&s_skip, 301000);
    assert(scan_next() && s_ch == 210 && !s_scan_fallback); progress(); assert(s_view.scan_total == 1);
    /* All skipped/empty stops; removing skips takes effect without rebuilding. */
    for (unsigned n = 0; n < CHANNEL_COUNT; n++) assert(SCANSKIP_Channel(&s_skip, n, 0, 301000));
    assert(!scan_next() && !SCAN_Active() && beeps == 1);
    SCANSKIP_Clear(&s_skip, 301000); SCAN_Start(1, SCAN_RESUME_CARRIER, 10);
    assert(scan_next() && s_ch == 210); progress();
    memset(filled, 0, sizeof filled); scan_map(); assert(!scan_next());
    /* 999/999 and singleton, then VFO with no invented channel total. */
    zone = 0; memset(filled, 1, sizeof filled); memset(added, 1, sizeof added); scan_map();
    s_ch = 998; progress(); assert(s_view.scan_total == 999 && s_view.scan_pos == 999);
    s_mr = false; gVfo.freq = FREQ_MAX; SCAN_Start(1, SCAN_RESUME_CARRIER, 10);
    assert(scan_next() && gVfo.freq == FREQ_MIN);
    scan_progress(&s_view); assert(!s_view.scan_total && !strcmp(s_view.side[0].label, "VFO"));
#ifdef RUST_HOME
    s_view.single = true;
    s_view.side[0].label[0] = 0;
    scan_progress(&s_view);
    assert(!s_view.scan_total && s_view.home_from_khz == FREQ_MIN/100u && s_view.home_to_khz == FREQ_MAX/100u);
    s_mr = true;
    strcpy(s_view.side[0].label, "CH999");
    scan_progress(&s_view);
    assert(!s_view.home_to_khz && s_view.scan_total == 999 && !strcmp(s_view.side[0].label, "CH999"));
    s_view.single = s_mr = false;
#endif
    /* Wall-clock throttling independent of probe/candidate state, immediate RX/hold/TX/stop/redraw/resume. */
    memset(&s_view, 0, sizeof s_view); gAppsUptimeMs = 65500; assert(main_draw_due(false)); s_view.scan = true;
    gAppsUptimeMs += 99; assert(!main_draw_due(false)); gAppsUptimeMs++; assert(main_draw_due(false));
    gAppsUptimeMs++; state = RADIO_RX_OPEN; assert(main_draw_due(false)); state = RADIO_RX;
    SCAN_Tick(true); assert(SCAN_Holding() && main_draw_due(false));
    s_view.scan_hold = true; SCAN_Skip(); assert(main_draw_due(false)); s_view.scan_hold = false;
    gAppsUptimeMs++; assert(!main_draw_due(false)); state = RADIO_TX; assert(main_draw_due(false)); state = RADIO_RX;
    SCAN_Stop(); assert(main_draw_due(false)); SCAN_Start(-1, SCAN_RESUME_CARRIER, 10);
    s_view.scan = false; assert(main_draw_due(false)); s_view.scan = true;
    s_redraw = true; assert(main_draw_due(false)); s_redraw = false; gAppsUptimeMs += 100; assert(main_draw_due(false));
    SCAN_Stop(); s_view.scan = false; s_one = s_view.single = true; gAppsUptimeMs = 131060;
    s_view.side[s_active].freq = gVfo.freq;
    assert(main_draw_due(true));
    gAppsUptimeMs += 249; assert(!main_draw_due(false)); gAppsUptimeMs++; assert(main_draw_due(false));
    s_note_changed = true; assert(main_draw_due(false)); s_note_changed = false;
    s_note_ms = 500; strcpy(s_view.bottom, "STILL HERE");
    gAppsUptimeMs += 50; assert(!main_draw_due(false));
    s_note_ms = 0; s_note_changed = true; assert(main_draw_due(false)); s_note_changed = false;
    s_view.bottom[0] = 0;
    s_timer[0].on = 1;
    assert(main_draw_due(true));
    gAppsUptimeMs += 39; assert(!main_draw_due(false)); gAppsUptimeMs++; assert(main_draw_due(false));
    s_timer[0].on = 0;
    gVfo.freq++; assert(main_draw_due(false)); gVfo.freq--;
    assert(main_draw_due(true)); assert(!main_draw_due(false));
    state = RADIO_RX_OPEN; assert(main_draw_due(false));
    s_view.side[s_active].state = UI_STATE_RX;
    gAppsUptimeMs += 49; assert(!main_draw_due(false)); gAppsUptimeMs++; assert(main_draw_due(false));
    state = RADIO_RX; assert(main_draw_due(false));
    s_view.side[s_active].state = UI_STATE_IDLE;
    state = RADIO_TX; assert(main_draw_due(false)); state = RADIO_RX;
    s_redraw = true; assert(main_draw_due(false)); s_redraw = false;
    s_entry_len = 1; assert(main_draw_due(false)); s_entry_len = 0;
    s_tscan = true; assert(main_draw_due(false)); s_tscan = false;
    gStock.raw[SET_DUAL_WATCH] = 1; assert(main_draw_due(false));
    gStock.raw[SET_DUAL_WATCH] = 0; s_one = false; assert(main_draw_due(false));
    puts("scan view: list/reference parity, zone fallback, skip expiry, 999 slots, VFO, no extra hot-path flash, cadence and immediate RX passed");
}
