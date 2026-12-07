#!/usr/bin/env python3
"""Host test of the actual patched GATT service and search callback."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(sys.argv[1])
s=(root/"firmware/ble/ble_central.c").read_text()
a=s.index("void user_client_report_search_result(")
b=s.index("void user_client_report_data_callback(",a)
callback=s[a:b]
a=s.index("/* Pocket FX: perform vendor GATT operations")
b=s.index("static void ble_host(void)",a)
service=s[a:b]
pre=r'''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
enum { HS_IDLE, HS_DISCOVERING, HS_UP };
enum { WG_GATT_IDLE, WG_GATT_WAIT_SEARCH, WG_GATT_SEARCH, WG_GATT_WAIT_CCC, WG_GATT_RETRY_CCC, WG_GATT_DONE };
enum { BLE_SDK_ATT_OP_WRITE=5 };
static struct { int want; struct {int st,dropping,mismatch;} s[2]; } hs;
static struct { uint16_t con,midi,fml;int nfail; } sl[2];
static uint8_t search_ram[512],wg_gatt_phase,disc_slot,role_now,role_want,want=1,ctrl_up;
static uint32_t wg_gatt_at,wg_gatt_results,wg_midi_rx,now;
static int searches,writes,disconnects,inits,write_rc,search_rc;
static uint32_t code;
static const char *error;
typedef struct {struct {uint16_t uuid16,value_handle;uint8_t uuid128[16];} characteristic;} search_result_t;
static int ble_is_midi_char(uint8_t *u){return u[0]==1;}
static int ble_is_fml_char(uint8_t *u){return u[0]==2;}
static uint32_t core_ms(void){return now;}
static void set_err(const char *s,uint32_t c){error=s;code=c;}
static void ble_slot_failed(uint32_t i){assert(i<2);}
static void ble_op_disconnect(uint16_t h){assert(h==12);++disconnects;}
static void user_client_init(uint16_t h,uint8_t*p,uint16_t n){assert(h==12 && n==512 && p[0]==0);++inits;}
static int ble_op_search_profile_all(void){++searches;return search_rc;}
static int ble_op_multi_att_send_data(uint16_t h,uint16_t a,void*p,uint16_t n,uint32_t op){
    assert(h==12 && a==8 && n==2 && ((uint8_t*)p)[0]==1 && op==5);++writes;return write_rc;
}
'''
main=r'''
static void start(void){
    hs.want=1;hs.s[0].st=HS_DISCOVERING;hs.s[0].mismatch=hs.s[0].dropping=0;
    sl[0].con=12;sl[0].midi=0;wg_midi_rx=wg_gatt_results=0;
    wg_gatt_phase=WG_GATT_WAIT_SEARCH;wg_gatt_at=now+300;
}
int main(void){
    start();search_ram[0]=255;
    user_client_report_search_result((search_result_t*)-1);assert(!disconnects);
    now=299;wg_gatt_service(now);assert(!searches);
    now=300;wg_gatt_service(now);assert(searches==1&&inits==1);
    search_result_t r={0};r.characteristic.uuid128[0]=1;r.characteristic.value_handle=7;
    user_client_report_search_result(&r);user_client_report_search_result((search_result_t*)-1);
    assert(!writes && wg_gatt_phase==WG_GATT_WAIT_CCC);
    now=399;wg_gatt_service(now);assert(!writes);
    now=400;wg_gatt_service(now);assert(writes==1 && hs.s[0].st==HS_UP && ctrl_up);
    now=1600;wg_gatt_service(now);assert(writes==2);
    now=9999;wg_gatt_service(now);assert(writes==2 && !disconnects);
    start();now+=300;wg_gatt_service(now);user_client_report_search_result(&r);
    user_client_report_search_result(0);now+=100;wg_gatt_service(now);assert(writes==3);
    wg_midi_rx=1;now+=1200;wg_gatt_service(now);assert(writes==3);
    start();hs.s[0].mismatch=1;now+=1000;wg_gatt_service(now);assert(searches==2);
    hs.s[0].mismatch=0;wg_gatt_service(now);
    r.characteristic.uuid128[0]=0;user_client_report_search_result(&r);
    user_client_report_search_result(0);assert(disconnects==1 && code==1 && !strcmp(error,"NO BLE-MIDI SERVICE"));
    start();now+=300;wg_gatt_service(now);r.characteristic.uuid128[0]=1;
    user_client_report_search_result(&r);user_client_report_search_result(0);
    write_rc=3;now+=100;wg_gatt_service(now);assert(disconnects==2 && code==3);
    puts("PASS: deferred GATT, stale completion ignored, bounded CCC retry, cancellation, failure guard");
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"test.c";p.write_text(pre+callback+service+main)
    exe=Path(d)/"test"
    subprocess.run(["cc","-std=c99","-Wall","-Wextra","-Werror",str(p),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
