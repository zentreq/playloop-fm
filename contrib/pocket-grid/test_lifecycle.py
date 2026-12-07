#!/usr/bin/env python3
"""Compile the actual extracted estimator and role state machine, not copies."""
from pathlib import Path
import subprocess,sys,tempfile
root=Path(sys.argv[1])
s=(root/"app/pl_seq.c").read_text()
a=s.index("static struct {\n    uint8_t live;")
b=s.index("/* the time of the step after this one",a)
seq=s[a:b]
s=(root/"firmware/ble/ble_central.c").read_text()
a=s.index("static void ble_role_apply(void)")
b=s.index("static int ble_slot_listed",a)
role=s[a:b]
pre=r'''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define PL_POOL
static struct {int sync;} SET={5};
static struct {int bpm;} S={120};
static struct {uint32_t tick_count,next_sample;int playing;} Q;
static uint32_t now;
static float eng_sr(void){return 44100.0f;}
static uint32_t eng_now(void){return now;}
static void seq_start(void){Q.playing=1;Q.tick_count=0;}
static void seq_stop(void){Q.playing=0;}
'''
rolepre=r'''
enum {BLE_OFF,BLE_STARTING,BLE_IDLE,BLE_ADVERTISING,BLE_SUBSCRIBED};
enum {BV_NONE,BV_ADV_ON,BV_ADV_OFF,BV_DROP};
enum {BLE_SDK_ADV_IND=0,BLE_SDK_ADV_CHANNEL_ALL=7};
static uint8_t role_now=1,role_want=0,want=1;
static int st=BLE_SUBSCRIBED,host_idle=1,disconnects,advertises;
static uint16_t con_handle=12;
static uint8_t BLE_ADV_DATA[3],BLE_RSP_DATA[3];
static uint32_t core_ms(void){return now;}
static int ble_host_idle(void){return host_idle;}
static int ble_linked(void){return con_handle!=0;}
static int ble_dev_step(int w,int s){
    if(w)return s==BLE_IDLE?BV_ADV_ON:BV_NONE;
    return s==BLE_ADVERTISING?BV_ADV_OFF:s==BLE_SUBSCRIBED?BV_DROP:BV_NONE;
}
static void ble_op_disconnect(uint16_t h){assert(h==12);++disconnects;}
static void ble_op_adv_enable(int n){advertises=n;}
static void ble_op_set_adv_param(int a,int b,int c){(void)a;(void)b;(void)c;}
static void ble_op_set_adv_data(int n,uint8_t*p){(void)n;(void)p;}
static void ble_op_set_rsp_data(int n,uint8_t*p){(void)n;(void)p;}
'''
main=r'''
int main(void){
    /* 120 then reconnect at 100, old estimator deliberately invalidated. */
    seq_ble_clock_reset();seq_clock_in(0xfa,now);
    for(unsigned i=0;i<48;i++){now=1000+i*919;seq_clock_in(0xf8,now);}
    assert(seq_ext_bpm()>119 && seq_ext_bpm()<121);
    now+=441000;seq_ble_clock_reset();assert(seq_ext_bpm()==0);
    seq_clock_in(0xfc,now);assert(!Q.playing);seq_clock_in(0xfa,now);
    for(unsigned i=0;i<48;i++){now+=1102;seq_clock_in(0xf8,now);}
    assert(seq_ext_bpm()>99 && seq_ext_bpm()<101);
    SET.sync=3;float usb=seq_ext_bpm();seq_ble_clock_reset();assert(seq_ext_bpm()==usb);
    /* Only device teardown sends a disconnect; no role switch while linked. */
    now=100;for(int i=0;i<10;i++){ble_role_apply();ble_dev();now+=10;}
    assert(disconnects==1 && role_now==1);
    con_handle=0;st=BLE_IDLE;ble_role_apply();ble_dev();
    now+=249;ble_role_apply();assert(role_now==1);
    now++;ble_role_apply();assert(role_now==0);
    /* Central->peripheral must also wait for scan/slot teardown. */
    role_want=1;host_idle=0;now+=1000;ble_role_apply();assert(role_now==0);
    host_idle=1;ble_role_apply();now+=250;ble_role_apply();assert(role_now==1);
    ble_dev();assert(advertises && st==BLE_ADVERTISING);
    puts("PASS: real clock estimator reacquires at 100 BPM; USB unchanged; role teardown single command and quiet interval");
    return 0;
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"test.c";p.write_text(pre+seq+rolepre+role+main)
    exe=Path(d)/"test"
    subprocess.run(["cc","-std=c99","-Wall","-Wextra","-Werror",str(p),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
