; Early cc65 startup for the MEGA65 port.
;
; cc65's mega65 CRT intentionally leaves $01 alone, so BASIC/KERNAL ROMs are
; still mapped when initlib and zerobss run.  This constructor runs before BSS
; is cleared: it selects all-RAM mode ($34), which makes the full BSS visible,
; and disables hardware IRQs because the KERNAL vectors are no longer mapped.
; Platform code calls RUNIRQ() explicitly from renderFrame().

; Modern cc65 assembles the 45GS02 directly.  The fallback path uses an older
; ca65 whose C64 target cannot select 45GS02; the instructions below are plain
; 6502, so the C65's 4510 mode assembles them for that toolchain.
.ifdef MEGA65_TARGET
.setcpu "45GS02"
.else
.setcpu "4510"
.endif

.export _m65_early_setup
.constructor _m65_early_setup, 15

.segment "CODE"

.proc _m65_early_setup: near
    sei
    lda     $01
    and     #$F8
    ora     #$04
    sta     $01
    rts
.endproc
