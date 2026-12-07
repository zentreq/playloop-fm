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
