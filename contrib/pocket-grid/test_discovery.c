/* Tests the real patched advertising parser and actual wireless_service.c.
 * Radio and GATT callbacks are simulated; no physical RF claims. */
#include <assert.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include "ble_api.h"
#include "ble_scan.h"
#include "pl_wireless.h"
#define pl_memcpy memcpy
#define pl_memcmp memcmp
#define BT_OUT_Q 32u
static uint32_t fm1_ms,bt_out_w,bt_out_r,bt_out_q[BT_OUT_Q];
static uint8_t bt_out_on,bt_pad_up,host_on,host_want,bt_ok=1,bt_want=1,bt_started;
static struct {int usb_only,sync;} SET={5,0};
static ble_scan_t scan;
static ble_ui_slot_t slot;
static int scanning,targets,resets,events,clock_events,attempts;
static uint32_t incoming, mock_fatal;
static int have_incoming;
static uint32_t irq_save(void){return 0;}
static void irq_restore(uint32_t f){(void)f;}
static void grid_pad_link_reset(void){++resets;}
static void grid_event(uint8_t st,uint8_t a,uint8_t b){assert(st==0x99&&a==48&&b==100);++events;}
static uint32_t eng_now(void){return 0;}
static int clock_resets;
static void seq_ble_clock_reset(void){if(SET.sync==5)++clock_resets;}
static float eng_sr(void){return 44100.0f;}
static void seq_clock_in(uint8_t st,uint32_t now){(void)st;(void)now;++clock_events;}
static int bt_is_fm1(const char *n){return !strncmp(n,"FOMAJAM",7);}
static void g_fmt(char *out,int n,const char *fmt,...){va_list v;va_start(v,fmt);vsnprintf(out,(size_t)n,fmt,v);va_end(v);}
static int plat_bt_state(void){return slot.st==BLE_UI_LS_UP?4:slot.st!=BLE_UI_LS_IDLE?3:2;}
static int device_role;
static ble_status_t device_status=BLE_STATUS_ADVERTISING;
static int sent;
static uint32_t epoch;
uint32_t ble_midi_link_epoch(void){return epoch;}
void ble_ui_role(int device){device_role=device;}
uint32_t ble_ui_role_now(void){return (uint32_t)device_role;}
ble_status_t ble_get_status(void){return device_status;}
void ble_user_start(void){}
void ble_service(void){}
void ble_ui_slot_target(uint32_t i,const uint8_t a[6],uint32_t t){
    static const uint8_t z[6];
    assert(i==0);if(memcmp(a,z,6)){++targets;++attempts;}
    memcpy(slot.addr,a,6);slot.type=(uint8_t)t;
}
void ble_ui_scan_want(int on){scanning=on;}
uint32_t ble_ui_scan_reports(void){return scan.reports;}
int ble_ui_scan_active(void){return scanning!=0;}
uint32_t ble_ui_attempts(void){return (uint32_t)attempts;}
uint32_t ble_ui_fatal(uint32_t *h,uint32_t *f){*h=12000;*f=1;return mock_fatal;}
const char *ble_last_error(uint32_t *code){*code=0;return "";}
uint32_t ble_ui_devs(void){uint8_t i[BLE_SCAN_MAX];return ble_scan_sorted(&scan,i);}
int ble_ui_dev(uint32_t i,ble_ui_dev_t *out){
    uint8_t ids[BLE_SCAN_MAX];if(i>=ble_scan_sorted(&scan,ids))return 0;
    const ble_dev_t *d=&scan.dev[ids[i]];
    memcpy(out->addr,d->addr,6);out->type=d->addr_type;out->midi=d->midi;out->rssi=d->rssi;
    memcpy(out->name,d->name,24);out->seen_ms=d->seen_ms;return 1;
}
int ble_ui_slot(uint32_t i,ble_ui_slot_t *out){assert(i==0);*out=slot;return 1;}
uint32_t ble_midi_rx_drops(void){return 0;}
uint32_t ble_pad_rx_count(uint32_t *raw){*raw=0;return 0;}
int ble_midi_take(uint32_t *p){if(!have_incoming)return 0;*p=incoming;have_incoming=0;return 1;}
static uint32_t mock_ts=0xffffffffu;
int ble_midi_take_timed(uint32_t *p,uint32_t *ts){*ts=mock_ts;return ble_midi_take(p);}
void ble_midi_out_pkt(uint32_t p){assert(device_role==1 && p==0xf80fu);++sent;}
#include "wireless_service.c"
static const uint8_t uuid[]={0x00,0xC7,0xC4,0x4E,0xE3,0x6C,0x51,0xA7,0x33,0x4B,0xE8,0xED,0x5A,0x0E,0xB8,0x03};
static const uint8_t star[]={15,9,'S','T','A','R','R','Y','P','A','D',' ','M','I','N','I'};
static const uint8_t pocket[]={15,9,'S','M','C','-','P','A','D',' ','P','o','c','k','e','t'};
static const uint8_t a[6]={1,2,3,4,5,6}, b[6]={2,2,3,4,5,6};
static void packet(void){incoming=9u|(0x99u<<8)|(48u<<16)|(100u<<24);have_incoming=1;}
int main(void){
    ble_dev_t *d;
    uint8_t data[20]={19,0x21};memcpy(data+2,uuid,16);
    ble_scan_report(&scan,a,0,-30,data,sizeof data,100);
    assert(scan.dev[0].midi);
    ble_scan_report(&scan,a,0,-29,star,sizeof star,200);
    d=&scan.dev[0];assert(d->midi&&!strcmp(d->name,"STARRYPAD MINI"));
    ble_scan_clear(&scan);
    /* Name-only advertisement, actual bug candidate. */
    fm1_ms=4000;bt_service();assert(scanning==2&&targets==0);
    fm1_ms=5200;ble_scan_report(&scan,a,0,-30,star,sizeof star,fm1_ms);
    bt_service();assert(targets==1&&wg_selected&&!bt_pad_up);
    assert(!strcmp(bt_pad_detail(),"pad found"));
    assert(strstr(bt_pad_why(),"try 1"));
    slot.st=BLE_UI_LS_DISCOVERING;strcpy(slot.name,"STARRYPAD MINI");
    packet();bt_service();assert(!events&&!bt_pad_up);
    assert(!strcmp(bt_pad_detail(),"MIDI discovery"));
    slot.st=BLE_UI_LS_UP;packet();bt_service();assert(events==1&&bt_pad_up);
    assert(!strcmp(bt_pad_detail(),"STARRYPAD MINI"));
    assert(!strcmp(bt_pad_why(),"press pad rx0 raw0"));
    slot.st=BLE_UI_LS_IDLE;int old=resets;bt_service();assert(!bt_pad_up&&resets>old);
    assert(!clock_events);
    /* Fresh, multiple recognized advertisements must not auto-select. */
    bt_want=0;bt_service();ble_scan_clear(&scan);slot.st=BLE_UI_LS_IDLE;
    bt_want=1;fm1_ms=10000;bt_service();
    fm1_ms=11200;ble_scan_report(&scan,a,0,-30,star,sizeof star,fm1_ms);
    ble_scan_report(&scan,b,0,-32,data,sizeof data,fm1_ms);
    ble_scan_report(&scan,b,0,-32,pocket,sizeof pocket,fm1_ms);
    bt_service();assert(wg_many&&targets==1&&!bt_pad_up);
    /* A failed discovery is not automatically repeated. */
    bt_want=0;bt_service();ble_scan_clear(&scan);bt_want=1;
    fm1_ms=20000;bt_service();fm1_ms=21200;
    ble_scan_report(&scan,a,0,-30,star,sizeof star,fm1_ms);
    bt_service();assert(targets==2);
    slot.st=BLE_UI_LS_DISCOVERING;bt_service();
    slot.st=BLE_UI_LS_IDLE;bt_service();assert(wg_block==1&&!scanning);
    fm1_ms=22400;ble_scan_report(&scan,a,0,-30,star,sizeof star,fm1_ms);
    bt_service();assert(targets==2&&!scanning&&!bt_pad_up);
    assert(!strcmp(bt_pad_detail(),"MIDI failed"));
    /* Simulate a new boot with the SDK's retained fatal record. */
    bt_want=0;bt_service();wg_fault_checked=0;mock_fatal=1;bt_started=0;
    bt_want=1;bt_service();assert(wg_block==2&&!bt_started);
    assert(!strcmp(bt_pad_detail(),"last BT crash"));
    assert(!strcmp(bt_pad_why(),"fatal 1 h12000 a1"));
    /* The actual service switches to the peripheral for clock modes. */
    bt_want=0;bt_service();mock_fatal=0;wg_fault_checked=0;
    SET.usb_only=0;SET.sync=5;bt_want=1;
    bt_service();assert(device_role==1 && !scanning && !bt_pad_up);
    device_status=BLE_STATUS_CONNECTED;
    incoming=0xf80fu;have_incoming=1;bt_service();
    assert(clock_events==1 && !bt_out_on && wg_f8==1 && wg_f8_ts==0);
    int reset_before=clock_resets;
    ++epoch;bt_service();assert(clock_resets==reset_before+1 && wg_f8==0 && wg_f8_ts==0);
    bt_service();assert(clock_resets==reset_before+1);
    device_status=BLE_STATUS_ADVERTISING;bt_service();
    assert(clock_resets==reset_before+2);
    device_status=BLE_STATUS_CONNECTED;++epoch;bt_service();
    assert(clock_resets==reset_before+3);
    incoming=0xf80fu;have_incoming=1;mock_ts=0;bt_service();
    assert(wg_f8==1 && wg_f8_ts==1);
    incoming=0xfa0fu;have_incoming=1;bt_service();
    assert(wg_f8==1 && wg_f8_ts==1);
    SET.sync=4;bt_service();assert(bt_out_on);
    bt_out_q[0]=0xf80fu;bt_out_r=0;bt_out_w=1;bt_service();assert(sent==1);
    device_status=BLE_STATUS_ADVERTISING;bt_service();assert(!bt_out_on);
    SET.usb_only=5;SET.sync=0;bt_service();assert(device_role==0 && !bt_out_on);
    puts("PASS: central regression and peripheral clock routing");
    return 0;
}
