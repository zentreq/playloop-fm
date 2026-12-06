/* SPDX-License-Identifier: GPL-3.0-only
 * Explicit controller mode: BLE MIDI notes are not clock or USB-host traffic. */
#ifndef PL_WIRELESS_H
#define PL_WIRELESS_H
#include <stdint.h>
static inline int wg_mode(int mode) { return mode==5 || mode==6; }
static inline int wg_drum(int mode) { return mode==4 || mode==6; }
static inline int wg_usb_mode(int mode) { return wg_mode(mode)?0:mode==4?3:mode; }
static inline char wg_lower(char c) { return c>='A' && c<='Z'?(char)(c+('a'-'A')):c; }
static inline int wg_prefix(const char *n,const char *prefix)
{
    while (*prefix && *n && wg_lower(*n)==wg_lower(*prefix)) { ++n; ++prefix; }
    return !*prefix && (!*n || *n==' ' || *n=='-' || *n=='_' || *n=='(');
}
/* Not an authentication mechanism. Never connect to a generic SINCO or
 * unknown controller. Exact live advertisement names still need validation. */
static inline int wg_peer(const char *n)
{
    return wg_prefix(n,"SMC-PAD Pocket") || wg_prefix(n,"SMC PAD Pocket") ||
           wg_prefix(n,"SINCO SMC-PAD Pocket") || wg_prefix(n,"Starrypad Mini") ||
           wg_prefix(n,"Donner Starrypad Mini") || wg_prefix(n,"Pocket Grid") ||
           wg_prefix(n,"JP-Mini") || wg_prefix(n,"Jamjum Pocket");
}
/* The owner saw exactly STARRYPAD MINI in macOS MIDI Studio. A named
 * advertisement can lack a UUID list; only this confirmed name may proceed
 * to GATT discovery without the advertising MIDI flag. Not authentication. */
static inline int wg_exact_starry(const char *n)
{
    const char *p="STARRYPAD MINI";
    while (*n && *p && wg_lower(*n)==wg_lower(*p)) {++n;++p;}
    return !*n && !*p;
}
static inline int wg_candidate(const char *n,int midi)
{
    return wg_exact_starry(n) || (midi && wg_peer(n));
}
/* Stock performance only, on channel 10. Deliberately do not accept CC or
 * SysEx until a managed BLE LED transport is separately implemented. */
static inline int wg_packet(uint32_t pkt)
{
    unsigned st=(pkt>>8)&255u, d1=(pkt>>16)&255u, d2=(pkt>>24)&255u, cin=pkt&15u;
    if ((st&15u)!=9 || cin!=(st>>4) || d1>127 || d2>127) return 0;
    if (st==0xd9) return 1;
    return (st==0x89 || st==0x99 || st==0xa9) && d1>=36 && d1<=51;
}
#endif
