#!/usr/bin/env python3
"""Exercise the actual foreground flash-program loop with a mocked NOR writer."""
from pathlib import Path
import os, subprocess, sys, tempfile
root = Path(sys.argv[1]).resolve()
source = (root / "firmware/playloop/fm1_main.c").read_text()
start = source.index("int plat_flash_prog(")
end = source.index("\n}\n", start) + 3
fn = source[start:end]
assert "bounce[32]" in fn
harness = r"""
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
static int flash_ok = 1;
static uint8_t image[4096], data[4096];
static unsigned calls, fail_at, irq_off;
static uint32_t sector_off(int s) { return (uint32_t)s * 4096u; }
#define FL_XDATA_OK(a,n) ((a) < 24u*4096u && (n) <= 24u*4096u-(a))
#define FL_FAR(f) f
#define FM1_TICKS_PER_US 1u
static uint32_t irq_save(void) { assert(!irq_off); irq_off=1; return 0; }
static void irq_restore(uint32_t f) { (void)f; assert(irq_off); irq_off=0; }
static uint32_t fm1_ticks(void) { return 0; }
static void chunk_learn(uint32_t t) { (void)t; }
static int fl_prog_ram(uint32_t a,const uint8_t *p,uint32_t n,uint32_t *took) {
    assert(irq_off && n && n<=32 && (a&31u)+n<=32 && (a&255u)+n<=256);
    assert(a+n<=sizeof image);
    *took=0;
    ++calls;
    if (fail_at && calls==fail_at) return -3;
    memcpy(image+a,p,n);
    return 0;
}
"""
main = r"""
int main(void) {
    for(unsigned i=0;i<sizeof data;i++) data[i]=(uint8_t)(i*13u+7u);
    for(unsigned off=0;off<256;off++) {
        unsigned lengths[]={0,1,31,32,33,255,256,257,4096-off};
        for(unsigned j=0;j<sizeof lengths/sizeof lengths[0];j++) {
            unsigned n=lengths[j];
            memset(image,0xff,sizeof image); calls=0;
            assert(plat_flash_prog(0,off,data,n)==0);
            assert(!memcmp(image+off,data,n));
            for(unsigned k=0;k<off;k++) assert(image[k]==0xff);
            for(unsigned k=off+n;k<sizeof image;k++) assert(image[k]==0xff);
            assert(!irq_off);
        }
    }
    calls=0; fail_at=2;
    assert(plat_flash_prog(0,0,data,100)==-3 && calls==2 && !irq_off);
    assert(plat_flash_prog(-1,0,data,1)==-1);
    assert(plat_flash_prog(0,4090,data,7)==-1);
    puts("PASS: actual 32-byte flash loop, alignment, boundaries, and error propagation");
    return 0;
}
"""
with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp)/"test.c"
    path.write_text(harness+fn+main)
    exe=Path(tmp)/"test"
    subprocess.run([os.environ.get("CC","cc"),"-std=c99","-Wall","-Wextra","-Werror","-fsanitize=undefined","-fno-sanitize-recover=all",str(path),"-o",str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
