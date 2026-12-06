#include "pl_wireless.h"
#include <assert.h>
#include <stdio.h>
#define PKT(st,a,b) (((st)>>4)|((uint32_t)(st)<<8)|((uint32_t)(a)<<16)|((uint32_t)(b)<<24))
int main(void)
{
    assert(wg_mode(5)&&wg_mode(6)&&!wg_mode(3)&&!wg_mode(4));
    assert(wg_drum(4)&&wg_drum(6)&&!wg_drum(5));
    assert(wg_usb_mode(5)==0&&wg_usb_mode(6)==0&&wg_usb_mode(4)==3&&wg_usb_mode(2)==2);
    assert(wg_peer("SMC-PAD Pocket")&&wg_peer("STARRYPAD MINI")&&wg_peer("Donner Starrypad Mini"));
    assert(wg_peer("Pocket Grid")&&!wg_peer("SINCO")&&!wg_peer("SMC-PAD")&&!wg_peer("FOMAJAM"));
    assert(!wg_peer("SMC-PAD PocketFake")&&!wg_peer(""));
    assert(wg_candidate("STARRYPAD MINI",0)&&wg_candidate("starrypad mini",0));
    assert(!wg_candidate("STARRYPAD MINI Fake",0)&&!wg_candidate("SMC-PAD Pocket",0));
    assert(!wg_candidate("random MIDI",1)&&wg_candidate("SMC-PAD Pocket",1));
    for(int n=36;n<=51;n++){
        assert(wg_packet(PKT(0x99,n,127)));assert(wg_packet(PKT(0x99,n,0)));
        assert(wg_packet(PKT(0x89,n,64)));assert(wg_packet(PKT(0xa9,n,42)));
    }
    assert(wg_packet(PKT(0xd9,32,0)));
    assert(!wg_packet(PKT(0x99,35,127))&&!wg_packet(PKT(0x99,52,127)));
    assert(!wg_packet(PKT(0x90,48,127))&&!wg_packet(PKT(0xbf,112,80)));
    assert(!wg_packet(PKT(0xf8,0,0))&&!wg_packet(PKT(0x99,48,255)));
    puts("PASS: wireless mode, name boundary, MIDI allow-list");
}
