#!/usr/bin/env python3
"""Test the actual USB realtime routing branch, extracted from the firmware."""
from pathlib import Path
import tempfile,subprocess,sys
s=(Path(sys.argv[1])/"firmware/playloop/fm1_main.c").read_text()
a=s.index("        if ((p & 15u) == 0xFu)")
b=s.index("        if (!wg_mode",a)
branch=s[a:b]
pre=r'''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define FS_HZ 44100
static struct {int sync;} SET;
static uint32_t fm1_ms=20, calls, status, stamp;
static uint32_t eng_now(void){return 10000;}
static void seq_clock_in(uint8_t st,uint32_t at){++calls;status=st;stamp=at;}
static void test(uint32_t p,uint32_t at){
    do {
'''
post=r'''
    } while(0);
}
int main(void){
    SET.sync=5;test(0xf80fu,10);test(0xfa0fu,10);assert(calls==0);
    SET.sync=3;test(0xf80fu,10);assert(calls==1&&status==0xf8&&stamp==9559);
    test(0xfc0fu,10);assert(calls==2&&status==0xfc);
    SET.sync=0;test(0xf80fu,10);assert(calls==3);
    puts("PASS: actual USB realtime branch isolates BT IN while preserving original USB timing");
}
'''
with tempfile.TemporaryDirectory() as d:
    p=Path(d)/"test.c";p.write_text(pre+branch+post)
    exe=Path(d)/"test"
    subprocess.run(["cc","-std=c99","-Wall","-Wextra","-Werror",str(p),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
