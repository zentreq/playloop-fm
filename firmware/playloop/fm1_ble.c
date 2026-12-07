/* SPDX-License-Identifier: GPL-3.0-only
 * PlayLoop FM: Bluetooth MIDI, the platform's side (only in the --ble build, PLAYLOOP_BLE=1; fm1_main.c includes it).
 * The Bluetooth unit (firmware/ble) is Hortator's BLE MIDI by DEADACTIVE, built on Felucca by Leo Kuroshita, as
 * ORBIT 0.10.B (dspaudio) ports it behind ble_api.h; here with Hortator's host role back on.
 * PlayLoop FM is the central: it looks for another FM-1 that shows up as a BLE-MIDI device (FOMAJAM, another
 * PlayLoop FM), connects by itself, and connects again whenever the link drops. Over the link: MIDI clock, start and
 * stop, both ways (Sync BT OUT sends them, BT IN follows them). Nothing is saved: the address is new at every start
 * (the other side keeps no pairing), the radio trim is looked up in the flash at every start. */
#include "ble_api.h"

/* ---- MIDI out: one producer (the audio interrupt), one consumer (the main loop) */
#define BT_OUT_Q 32u
#define BT_CLOCK_ROOM 8u                     /* clocks stop at 8 queued: a busy loop builds no stale clock backlog */
static uint32_t bt_out_q[BT_OUT_Q] __attribute__((section(".bt_bss")));
static volatile uint32_t bt_out_w, bt_out_r, bt_out_drops;
static volatile uint8_t bt_out_on;           /* linked */

static void bt_out_isr(uint32_t pkt)
{
    uint32_t used = bt_out_w - bt_out_r;
    if (!bt_out_on) return;
    if (used >= BT_OUT_Q || ((pkt & 0xFFFFu) == 0xF80Fu && used >= BT_CLOCK_ROOM)) { bt_out_drops++; return; }
    bt_out_q[bt_out_w % BT_OUT_Q] = pkt & ~0xF0u;   /* cable 0 */
    RING_PUBLISH();
    bt_out_w++;
}

/* ---- the radio trim and the address: kept in RAM only (see above) */
static uint8_t bt_rf[68] __attribute__((section(".bt_bss")));
static uint8_t bt_rf_valid, bt_addr[6], bt_addr_valid;

/* ---- the platform callbacks (ble_api.h) */
#include "ble/ble_vm.c"
static uint32_t bt_ms(void) { return fm1_ms; }
static void bt_wdt(void) { fm1_wdt_feed(); }
static void bt_reboot(void) { fm1_reboot(); for (;;) ; }
static void bt_audio_stop(void) { fm1_audio_stop(); }
static void bt_irq_attach(uint32_t n, void (*h)(void), uint32_t prio)
{
    fm1_guard_unlock_top();                  /* the vector table sits in the write-protected top */
    fm1_irq_attach(n, h, prio);
    fm1_guard_lock_top();
}
static void bt_irq_mask(uint32_t n) { fm1_irq_mask(n); }
static void bt_irq_unmask(uint32_t n) { fm1_irq_unmask(n); }
static uint32_t bt_irq_is_masked(uint32_t n) { return !(FM1_ICFG(n) & (1u << ((n & 7u) * 4u))); }
static void bt_stack_window(void) { fm1_guard_stack_floor((uint32_t)(uintptr_t)_bt_lo); }   /* the task stacks there */
static int bt_flash_read(uint32_t off, void *buf, uint32_t n)   /* the stock config store's area only */
{
    if (!flash_ok || !buf || !n || off < 0xE5000u || off >= 0xFC000u || n > 0xFC000u - off) return -1;
    return ota_fread(off, buf, n);
}
static int bt_rf_get(uint8_t rec[68])
{
    if (!bt_rf_valid || !ble_vm_rf_ok(bt_rf)) return 0;
    pl_memcpy(rec, bt_rf, 68);
    return 1;
}
static void bt_rf_keep(const uint8_t rec[68])
{
    if (ble_vm_rf_ok(rec)) {
        pl_memcpy(bt_rf, rec, 68);
        bt_rf_valid = 1;
    }
}
static void bt_mac(uint8_t addr[6])          /* a random static address, new at every start */
{
    if (!bt_addr_valid) {
        uint32_t i, x = fm1_ticks() ^ fm1_ms * 2654435761u;
        for (i = 0; i < 68u; i++) x = (x ^ bt_rf[i]) * 16777619u;
        for (i = 0; i < 6u; i++) {
            x = x * 1103515245u + 12345u;
            bt_addr[i] = (uint8_t)(x >> 16);
        }
        bt_addr[0] |= 0xC0u;
        bt_addr[5] |= 0xC0u;
        bt_addr_valid = 1;
    }
    pl_memcpy(addr, bt_addr, 6);
}

static uint8_t bt_ok;                         /* bound: the build can do Bluetooth on this FM-1 */
static uint8_t bt_want, bt_started;

/* at power-on, before the audio starts: the stock trim (a flash scan), else recovery values; then bind (binding
 * never starts the radio) */
static void bt_bind(void)
{
    static const ble_platform_t platform = {
        bt_ms, bt_wdt, bt_reboot, bt_audio_stop, bt_irq_attach, bt_irq_mask, bt_irq_unmask, bt_irq_is_masked,
        bt_stack_window, bt_flash_read, bt_mac, bt_rf_get, bt_rf_keep
    };
    uint8_t buf[512], rec[68];                /* (at power-on: on the stack) */
    uint32_t off, i;
    int scanned = 1;
    if (!flash_ok) return;
    for (off = 0xE5000u; off < 0xFC000u; off += sizeof buf - 71u) {   /* overlapping windows: no record split */
        uint32_t n = 0xFC000u - off < sizeof buf ? 0xFC000u - off : sizeof buf;
        fm1_wdt_feed();
        if (bt_flash_read(off, buf, n)) { scanned = 0; break; }
        for (i = 0; i + 72u <= n; i++)
            if (ble_vm_rf_trim(buf + i, 72, rec)) bt_rf_keep(rec);
        if (n < sizeof buf) break;
    }
    if (scanned && !bt_rf_get(rec)) {        /* no stock trim left (another firmware's data on it): recovery values */
        ble_vm_rf_fallback(rec);
        bt_rf_keep(rec);
    }
    bt_mac(rec);
    bt_ok = (uint8_t)ble_configure(&platform);
}

/* the other FM-1: a BLE-MIDI device with one of these names (FOMAJAM "FOMAJAM 1A2B", another
 * PlayLoop FM's Bluetooth build does not advertise) */
static int bt_is_fm1(const char *n)
{
    static const char *const P[1] = {"FOMAJAM"};
    int k, i;
    for (k = 0; k < 1; k++) {
        for (i = 0; P[k][i] && n[i] == P[k][i]; i++) ;
        if (!P[k][i]) return 1;
    }
    return 0;
}

/* Pocket FX: BLE sender clock timeline. No change to USB or MIDI payloads. */
typedef struct {
    uint32_t at, last_local;
    uint16_t last_ts, fraction;
    uint8_t valid;
} wg_clock_t;
_Static_assert(sizeof(wg_clock_t)<=16, "clock state must fit pool headroom");
static uint32_t wg_clock_at(wg_clock_t *c,uint32_t ts,uint32_t now,uint32_t ms,uint32_t sr)
{
    uint32_t dt=(ts-c->last_ts)&8191u;
    /* Re-anchor after long silence, missing timestamps, or sender jumps.
     * Timestamp zero is valid, including wrap at 8192 ms. */
    if (ts>8191u || !c->valid || ms-c->last_local>1000u || dt>1000u) {
        c->valid=(uint8_t)(ts<=8191u);
        c->at=now;c->fraction=0;
    } else {
        uint32_t n=dt*sr+c->fraction;
        c->at+=n/1000u;c->fraction=n%1000u;
        /* Bound clock-domain drift or a sender reset. Do not clamp normal
         * per-packet jitter; doing so would reintroduce arrival timing. */
        int32_t err=(int32_t)(now-c->at);
        if (err>(int32_t)(sr/2u) || err<-(int32_t)(sr/2u)) {
            c->at=now;c->fraction=0;
        }
    }
    c->last_ts=ts;c->last_local=ms;
    return c->at;
}

static wg_clock_t wg_clock __attribute__((section(".pool")));
static uint32_t wg_epoch,wg_f8,wg_f8_ts;
static uint8_t wg_clock_link;
/* Main-loop BLE controller policy. Slot 0 can be a clock peer OR a pad,
 * never both. This deliberately does not implement BLE LED transmission. */
static uint8_t wg_role, wg_selected, wg_many, wg_addr[6], wg_type;
static uint32_t wg_scan_at, wg_lost_at, wg_rx_drops, wg_report_base;
static uint8_t wg_seen, wg_midi_seen, wg_matches, wg_discovering, wg_block;
static uint32_t wg_prev_fatal,wg_prev_heap,wg_prev_fails;
static uint8_t wg_fault_checked;
static void wg_clear(void)
{
    static const uint8_t zero[6];
    if (bt_pad_up || wg_role==2) grid_pad_link_reset();
    wg_clock.valid=0;wg_clock_link=0;wg_f8=wg_f8_ts=0;seq_ble_clock_reset();
    bt_pad_up=0;wg_selected=0;wg_many=0;wg_role=0;
    wg_seen=wg_midi_seen=wg_matches=wg_discovering=wg_block=0;wg_report_base=ble_ui_scan_reports();
    ble_ui_slot_target(0,zero,0);
    ble_ui_scan_want(0);
    {
        uint32_t f=irq_save();bt_out_on=0;bt_out_r=bt_out_w;irq_restore(f);
    }
}
static const char *bt_pad_detail(void)
{
    static ble_ui_slot_t slot;
    (void)ble_ui_slot(0,&slot);
    if (bt_pad_up) {slot.name[23]=0;return slot.name;}
    if (wg_block==2) return "last BT crash";
    if (wg_block) return "MIDI failed";
    if (wg_many) return "multiple pads";
    switch (plat_bt_state()) {
    case 1:return "radio starting";
    case 3:return slot.st==BLE_UI_LS_DISCOVERING?"MIDI discovery":"connecting";
    case 5:return "radio failed";
    default:return wg_selected?"pad found":ble_ui_scan_active()?"scanning":"scan waiting";
    }
}
static const char *bt_pad_why(void)
{
    static char msg[32];
    uint32_t code=0;
    const char *err=ble_last_error(&code);
    if (bt_pad_up) {
        uint32_t raw,rx=ble_pad_rx_count(&raw);
        if (!rx) {
            g_fmt(msg,sizeof msg,"press pad rx%d raw%d",(int)rx,(int)raw);
            return msg;
        }
        return "";
    }
    if (wg_block==2) {
        g_fmt(msg,sizeof msg,"fatal %d h%d a%d",(int)wg_prev_fatal,(int)wg_prev_heap,(int)wg_prev_fails);
        return msg;
    }
    if (wg_block) {
        if (err && *err) g_fmt(msg,sizeof msg,"%s %d",err,(int)code);
        else g_fmt(msg,sizeof msg,"GATT lost r%d",(int)ble_ui_attempts());
        return msg;
    }
    if (wg_many) return "turn other pads off";
    if (wg_selected || plat_bt_state()==5) {
        if (err && *err) g_fmt(msg,sizeof msg,"%s %d",err,(int)code);
        else g_fmt(msg,sizeof msg,"try %d r%d",(int)ble_ui_attempts(),(int)(ble_ui_scan_reports()-wg_report_base));
    } else g_fmt(msg,sizeof msg,"r%d n%d m%d p%d",(int)(ble_ui_scan_reports()-wg_report_base),
                 (int)wg_seen,(int)wg_midi_seen,(int)wg_matches);
    return msg;
}
static void bt_service(void)
{
    static const uint8_t zero[6];
    uint32_t pkt,budget=BT_OUT_Q;
    ble_ui_slot_t sl={0};
    int role=bt_want?(wg_mode(SET.usb_only)?2:1):0,up=0,has=0;
    if (!bt_ok) return;
    if (role!=wg_role) {
        wg_clear();wg_role=(uint8_t)role;wg_scan_at=fm1_ms;wg_rx_drops=ble_midi_rx_drops();
    }
    if (role==2 && !wg_fault_checked) {
        wg_fault_checked=1;
        wg_prev_fatal=ble_ui_fatal(&wg_prev_heap,&wg_prev_fails);
        if (wg_prev_fatal) wg_block=2;
    }
    /* A retained SDK fault is shown before another attempt. Exit to BOTH
     * then reselect BT DRUM for an explicit retry. No automatic reboot loop. */
    if (wg_block==2) {ble_service();return;}
    if (bt_want && !bt_started && fm1_ms>2000u) {
        ble_ui_role(role==1);ble_user_start();bt_started=1;
    }
    /* Test-only: clock modes advertise; pad modes remain central.
     * Request the role every pass, including live mode changes. The existing
     * stack drains the old link and applies the role only when idle. */
    if (bt_started && role) ble_ui_role(role==1);
    ble_service();
    if (!bt_started || !role) return;
    if (role==1) {
        up=ble_ui_role_now()==1 && ble_get_status()==BLE_STATUS_CONNECTED;
        {
            uint32_t f=irq_save();
            bt_out_on=(uint8_t)(up && SET.sync==4);
            if (!bt_out_on) bt_out_r=bt_out_w;
            irq_restore(f);
        }
        uint32_t epoch=ble_midi_link_epoch();
        int following=up && SET.sync==5;
        if (wg_clock_link!=following || wg_epoch!=epoch) {
            wg_clock.valid=0;wg_f8=wg_f8_ts=0;seq_ble_clock_reset();
            wg_clock_link=(uint8_t)following;wg_epoch=epoch;
        }
        if (!following) wg_clock.valid=0;
        if (!up) return;
        uint32_t ts;
        for (unsigned i=0;i<32 && ble_midi_take_timed(&pkt,&ts);++i)
            if (SET.sync==5 && (pkt&15u)==15u) {
                uint8_t st=(uint8_t)(pkt>>8);
                if (st==0xf8u) {
                    ++wg_f8;
                    if (ts<=8191u) ++wg_f8_ts;
                }
                if (st==0xf8u || st==0xfau || st==0xfbu || st==0xfcu)
                    seq_clock_in(st,wg_clock_at(&wg_clock,ts,eng_now(),fm1_ms,(uint32_t)eng_sr()));
            }
        while (SET.sync==4 && budget--) {
            int got;
            uint32_t f=irq_save();
            got=bt_out_r!=bt_out_w;
            if (got) {pkt=bt_out_q[bt_out_r%BT_OUT_Q];bt_out_r++;}
            irq_restore(f);
            if (!got) break;
            ble_midi_out_pkt(pkt);
        }
        return;
    }
    if (ble_ui_role_now()!=0) return;
    if (!ble_ui_slot(0,&sl)) return;
    sl.name[23]=0;
    has=wg_selected;
    /* Ignore an old link until the scheduler has disconnected it. */
    up=has && sl.st==BLE_UI_LS_UP && !pl_memcmp(sl.addr,wg_addr,6) && sl.type==wg_type &&
       (role==2?wg_peer(sl.name):bt_is_fm1(sl.name));
    if (up) {wg_lost_at=fm1_ms;wg_discovering=0;}
    if (role==2 && has && sl.st==BLE_UI_LS_DISCOVERING) wg_discovering=1;
    if (role==2 && wg_discovering && sl.st==BLE_UI_LS_IDLE) {
        /* Stop before the vendor scheduler retries an incomplete GATT exchange. */
        wg_block=1;wg_discovering=0;wg_selected=0;has=0;
        ble_ui_slot_target(0,zero,0);ble_ui_scan_want(0);grid_pad_link_reset();
    }
    if (wg_block) {ble_ui_scan_want(0);return;}
    if (!up && has && fm1_ms-wg_lost_at>30000u) {
        ble_ui_slot_target(0,zero,0);wg_selected=0;has=0;wg_scan_at=fm1_ms;
    }
    if (!has && sl.st==BLE_UI_LS_IDLE && fm1_ms-wg_scan_at>=1000u) {
        ble_ui_dev_t d,chosen;
        uint32_t i,n=ble_ui_devs(),count=0;
        wg_scan_at=fm1_ms; /* bound scan-list enumeration to once per second */
        wg_seen=wg_midi_seen=wg_matches=0;
        for (i=0;i<n;++i) {
            if (!ble_ui_dev(i,&d) || fm1_ms-d.seen_ms>5000u) continue;
            d.name[23]=0;
            ++wg_seen;
            if (d.midi) ++wg_midi_seen;
            if (role==2?wg_candidate(d.name,d.midi):(d.midi && bt_is_fm1(d.name))) {
                if (!count) chosen=d;
                ++count;
            }
        }
        wg_matches=(uint8_t)count;
        wg_many=(uint8_t)(role==2 && count>1);
        if (count && !wg_many) {
            pl_memcpy(wg_addr,chosen.addr,6);wg_type=chosen.type;wg_selected=1;has=1;
            ble_ui_slot_target(0,wg_addr,wg_type);wg_lost_at=fm1_ms;
        }
    }
    ble_ui_scan_want(up?0:has?1:2);
    {
        int pad_up=role==2 && up && !host_on && !host_want;
        if (bt_pad_up!=pad_up) {grid_pad_link_reset();bt_pad_up=(uint8_t)pad_up;}
        if (wg_rx_drops!=ble_midi_rx_drops()) {
            wg_rx_drops=ble_midi_rx_drops();
            if (role==2) {
                grid_pad_link_reset();
                /* The core ring has 64 entries. Discard its incomplete batch. */
                unsigned i;for(i=0;i<64 && ble_midi_take(&pkt);++i){}
            }
        }
    }
    {
        uint32_t f=irq_save();
        bt_out_on=(uint8_t)(role==1 && up);
        if (!bt_out_on) bt_out_r=bt_out_w;
        irq_restore(f);
    }
    /* Bounded work and no message echo. BLE input is in the main loop. */
    {
        unsigned i;
        for (i=0;i<32 && ble_midi_take(&pkt);++i) {
            if (bt_pad_up && wg_packet(pkt))
                grid_event((uint8_t)(pkt>>8),(uint8_t)(pkt>>16),(uint8_t)(pkt>>24));
            else if (role==1 && up && SET.sync==5 && (pkt&15u)==15u)
                seq_clock_in((uint8_t)(pkt>>8),eng_now());
        }
    }
    while (role==1 && up && budget--) {
        int got;
        uint32_t f=irq_save();
        got=bt_out_r!=bt_out_w;
        if (got) {pkt=bt_out_q[bt_out_r%BT_OUT_Q];bt_out_r++;}
        irq_restore(f);
        if (!got) break;
        ble_midi_out_pkt(pkt);
    }
}

/* ---- the app's side (pl_ui.h) */
int plat_bt_avail(void) { return bt_ok; }
void plat_bt_enable(int on)
{
    if (!bt_ok || (on != 0) == bt_want) return;
    bt_want = (uint8_t)(on != 0);
    if (!bt_want && bt_started) {
        wg_clear();
        ble_user_stop();
        bt_started = 0;                      /* (on again: ble_user_start wants the links back) */
    }
}
int plat_bt_state(void)                      /* 0 off, 1 starting, 2 looking, 3 connecting, 4 connected, 5 failed */
{
    ble_ui_slot_t sl;
    if (!bt_ok || !bt_want) return 0;
    switch (ble_get_status()) {
    case BLE_STATUS_FAILED: return 5;
    case BLE_STATUS_OFF: case BLE_STATUS_STOPPING: return 0;
    default: break;
    }
    if (!wg_mode(SET.usb_only)) {
        if (ble_ui_role_now()!=1) return 1;
        switch (ble_get_status()) {
        case BLE_STATUS_CONNECTED: return 4;
        case BLE_STATUS_ADVERTISING: return 2;
        default: return 1;
        }
    }
    if (!ble_ui_slot(0, &sl)) return 1;
    if (sl.st == BLE_UI_LS_UP) return 4;
    if (sl.st != BLE_UI_LS_IDLE) return 3;
    return ble_started() ? 2 : 1;
}
const char *plat_bt_peer(void)
{
    static ble_ui_slot_t sl;
    if (!wg_mode(SET.usb_only)) {
        static char clock_msg[24];
        if (!bt_ok || !bt_want || ble_ui_role_now()!=1 || ble_get_status()!=BLE_STATUS_CONNECTED) return "";
        if (SET.sync!=5) return "BLE host";
        g_fmt(clock_msg,sizeof clock_msg,"F8%d T%d",(int)(wg_f8%100000u),(int)(wg_f8_ts%100000u));
        return clock_msg;
    }
    if (!bt_ok || !ble_ui_slot(0, &sl) || sl.st != BLE_UI_LS_UP) return "";
    sl.name[23] = 0;
    return sl.name;
}
