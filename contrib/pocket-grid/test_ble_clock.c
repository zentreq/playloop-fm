#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#include "ble_midi.h"
#include "ble_clock.h"
static uint32_t count, ts[8], pkt[8];
static void out(void *ctx,uint32_t p){
    ble_midi_t *m=ctx;assert(count<8);ts[count]=m->rx_ts;pkt[count++]=p;
}
int main(void){
    ble_midi_t m;ble_midi_reset(&m);
    /* 8170,8190,18 ms: packet low-bit rollover AND full 13-bit rollover. */
    const uint8_t p[]={0xbf,0xea,0xf8,0xfe,0xf8,0x92,0xf8};
    ble_midi_parse(&m,p,sizeof p,out,&m);
    assert(count==3 && ts[0]==(0x8000u|8170u) && ts[1]==(0x8000u|8190u) && ts[2]==(0x8000u|18u));
    assert(pkt[0]==0xf80f && pkt[1]==pkt[0] && pkt[2]==pkt[0]);
    wg_clock_t c={0};
    uint32_t at=wg_clock_at(&c,8170,10000,100,44100);
    assert(wg_clock_at(&c,8190,10000,100,44100)==at+882);
    assert(wg_clock_at(&c,18,10000,100,44100)==at+1764);
    /* 120 BPM with quantized sender ms and irregular delivery batches. */
    c.valid=0;
    for(uint32_t i=0;i<1200;i++){
        uint32_t ms=i*500u/24u, arrival=((i/3u)*1500u/24u)+60u;
        uint32_t a=wg_clock_at(&c,(ms+8000u)&8191u,arrival*441u/10u,arrival,44100);
        assert(a==2646u+ms*441u/10u);
    }
    assert(wg_clock_at(&c,0xffffffffu,999,40000,44100)==999 && !c.valid);
    assert(wg_clock_at(&c,100,1234,40001,44100)==1234);
    puts("PASS: actual BLE parser, 13-bit rollover, batched timestamps, 44.1 kHz fractional carry, reset");
    return 0;
}
