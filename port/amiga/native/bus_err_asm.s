| Bus error asm thunk dla mmu.library AddContextHook (MADTAG_CODE).
| Wołane z supervisor mode, a0 = struct ExceptionData *.
| Zachowuje regs i woła C handler bus_err_c_handler(a0).

    .text
    .globl bus_err_asm_entry
    .globl _bus_err_asm_entry
    .globl bus_err_c_handler
    .globl _bus_err_c_handler

_bus_err_asm_entry:
bus_err_asm_entry:
    movem.l %a2-%a6/%d2-%d7,%sp@-
    move.l  %a0,%sp@-
    jsr     _bus_err_c_handler
    addq.l  #4,%sp
    movem.l %sp@+,%a2-%a6/%d2-%d7
    | wymagane przez mmu.library (MADTAG_CODE):
    | handler zgłasza "obsłużone, inne hooki pomiń" przez d0=0 i Z=1.
    moveq   #0,%d0
    rts

| --- Trap handler taska (tc_TrapCode) ---------------------------------
| Exec wchodzi tu w supervisor: (sp)=numer trapu (long), 4(sp)=SR, 6(sp)=PC,
| 10(sp)=format/wektor. Obsługujemy tylko 8 (privilege violation) –
| instrukcje uprzywilejowane kodu MD (move usp, move #,sr, stop, rte...).
| Inne trapy oddajemy poprzedniemu tc_TrapCode (stos nietknięty).
    .globl _us_trap_entry
    .globl _us_trap_c
    .globl _g_us_old_trapcode
    .globl _g_us_trap_armed
| Gunstar 11.12.2026 (Amiga 1): skoki „do starego handlera” były `1f`, a od 30.11.2026 pierwsza
| etykieta `1:` w dół to `rte` w _us_rte_maybe_yield – RTE z numerem pułapki na wierzchu stosu
| (SR = 0, PC = numer<<16|SR): skok w przypadkowe miejsce, „Program failed” pod ekranem gry, reset.
| Teraz osobna etykieta i zapis pułapki (_g_us_foreign_*: liczba, ostatni numer, PC, SR; puls / log).
_us_trap_entry:
    tst.l   _g_us_trap_armed
    beq.w   .Lus_trap_old                  | nie w kodzie gry → stary handler
    cmpi.l  #8,(%sp)
    bne.w   .Lus_trap_old                  | tylko privilege violation; reszta
                                       | (w tym trace/bus error używane
                                       | wewnętrznie przez mmu.library) → stary
    movem.l %d0-%d7/%a0-%a6,-(%sp)     | 60 B
    movea.l %sp,%a0                    | a0 = regs d0-d7,a0-a6
    lea     64(%sp),%a1                | a1 = ramka wyjątku (SR,PC,fmt)
    move    %usp,%a2                   | a2 = USP gry (a7 w user mode)
    move.l  60(%sp),%d0                | numer trapu/wektora
    move.l  %d0,-(%sp)
    move.l  %a2,-(%sp)
    move.l  %a1,-(%sp)
    move.l  %a0,-(%sp)
    jsr     _us_trap_c                 | d0 = nowy USP
    lea     16(%sp),%sp
    movea.l %d0,%a2
    move    %a2,%usp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    addq.l  #4,%sp                     | zdejmij numer trapu
    bra     _us_rte_maybe_yield        | (sp) = ramka wyjątku

| --- Powrót do gry z ewentualnym oddaniem procesora (30.11.2026) --------
| Gra przy zmianach scen tysiące razy pod rząd wpada w nasze obsługi w trybie
| nadzorcy; przerwanie, które w tym czasie budzi zadanie o wyższym priorytecie
| (dźwięk, tykacz), trafia w supervisor i Exec odkłada przełączenie, a nasze
| RTE wraca prosto do gry – przestoje 100-320 ms i przerwy Pauli. Co
| _g_yield_n-te wyjście z obsługi wracamy przez _us_yield_stub (user mode):
| Forbid()+Permit() wykonuje odłożone przełączenie. Oryginalne PC na stos gry.
| Wejście: (sp) = SR.w, 2(sp) = PC.l ramki wyjątku; wszystkie rejestry gry.
    .globl _us_rte_maybe_yield
    .globl _g_yield_cnt
    .globl _g_yield_n
    .globl _g_yield_done
_us_rte_maybe_yield:
    subq.l  #1,_g_yield_cnt
    bgt.s   1f
    move.l  _g_yield_n,_g_yield_cnt
    tst.l   _g_yield_n
    beq.s   1f                         | NOYIELD: _g_yield_n = 0
    btst    #5,(%sp)                   | powrót do supervisora? nie ruszamy
    bne.s   1f
    move.l  %a0,-(%sp)                 | ramka teraz od 4(sp), PC w 6(sp)
    move    %usp,%a0
    move.l  6(%sp),-(%a0)              | oryginalne PC na stos gry
    move    %a0,%usp
    move.l  #_us_yield_stub,6(%sp)
    movea.l (%sp)+,%a0
    addq.l  #1,_g_yield_done
1:  rte

| Wstawka w trybie użytkownika: zachowuje CCR i rejestry, Forbid/Permit, rts
| do oryginalnego PC. $4 w kontekście gry = ExecBase (strona-cień).
    .globl _us_yield_stub
_us_yield_stub:
    move.w  %ccr,-(%sp)
    movem.l %d0-%d1/%a0-%a1/%a6,-(%sp)
    movea.l 4.w,%a6
    jsr     -132(%a6)                  | Forbid
    jsr     -138(%a6)                  | Permit – wykonuje odłożone przełączenie
    movem.l (%sp)+,%d0-%d1/%a0-%a1/%a6
    move.w  (%sp)+,%ccr
    rts
    .globl _g_us_foreign_n
    .globl _g_us_foreign_vec
    .globl _g_us_foreign_pc
    .globl _g_us_foreign_sr
    .globl _g_us_foreign_armed
    .globl _g_us_foreign_regs
    .globl _g_us_foreign_usp
    .globl _g_us_foreign_stk
.Lus_trap_old:
    tst.l   _g_us_foreign_n                | pierwsza pułapka: rejestry gry, USP i 32 słowa stosu gry
    bne.s   .Lus_trap_rec_done
    movem.l %d0-%d7/%a0-%a6,_g_us_foreign_regs
    move    %usp,%a0
    move.l  %a0,_g_us_foreign_usp
    move.l  %a0,%d0
    btst    #0,%d0
    bne.s   .Lus_trap_rec_regs             | nieparzysty USP – stosu nie czytamy
    lea     _g_us_foreign_stk,%a1
    moveq   #31,%d0
.Lus_trap_rec_loop:
    move.l  (%a0)+,(%a1)+
    dbra    %d0,.Lus_trap_rec_loop
.Lus_trap_rec_regs:
    movem.l _g_us_foreign_regs,%d0-%d7/%a0-%a6
.Lus_trap_rec_done:
    addq.l  #1,_g_us_foreign_n
    move.l  (%sp),_g_us_foreign_vec
    move.l  6(%sp),_g_us_foreign_pc
    move.w  4(%sp),_g_us_foreign_sr+2
    move.l  _g_us_trap_armed,_g_us_foreign_armed
    move.l  _g_us_old_trapcode,-(%sp)
    rts                                | skok do starego handlera, stos jak był

    .data
    .even
_g_us_foreign_n:     .long 0
_g_us_foreign_vec:   .long 0
_g_us_foreign_pc:    .long 0
_g_us_foreign_sr:    .long 0
_g_us_foreign_armed: .long 0
_g_us_foreign_usp:   .long 0
_g_us_foreign_regs:  .space 60
_g_us_foreign_stk:   .space 128
    .text

| --- void us_call_on_stack(void (*fn)(void), void *stack_top) ---------
| Przełącza SP na prywatny stos i woła fn. Powrót tylko gdy fn wróci.
    .globl _us_call_on_stack
    .globl _g_us_c_sp
| void us_game_jump(void (*pc)(void), void *sp): RESET gry – nowy stos gry i skok
| pod pc (zwykle $200), bez powrotu. Wołane z łatki czekania na klatkę (kod zadania
| gry w jego kontekście MMU), nie z wyjątku (Esc w misji, 30.11.2026).
    .globl _us_game_jump
_us_game_jump:
    movea.l 4(%sp),%a0
    movea.l 8(%sp),%a1
    movea.l %a1,%sp
    jmp     (%a0)

_us_call_on_stack:
    movea.l 4(%sp),%a0
    movea.l 8(%sp),%a1
    move.l  %sp,_g_us_c_sp
    movea.l %a1,%sp
    jsr     (%a0)
    movea.l _g_us_c_sp,%sp
    rts

| --- EXDF_CALL rutyna zrzutu śladu: biblioteka NIE chroni rejestrów,
|     a po powrocie ponawia instrukcję – zachowaj wszystko. -------------
    .globl _us_trace_flush_asm
    .globl _us_trace_flush_user
_us_trace_flush_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    jsr     _us_trace_flush_user
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts

| --- Szybki handler wektora 2 (bus error) – przed mmu.library ---------
| Stos przy wejściu: ramka 060 format 4: SR.w, PC.l, fmt.w, EA.l, FSLW.l.
| Tylko gdy g_us_trap_armed i fault z user mode (bit S w SR ramki = 0);
| inaczej skok do starego handlera ze stosem nietkniętym.
| C: ULONG us_fast_bus_c(regs, frame, usp, &handled) → nowy USP
| (0xFFFFFFFF = nieobsłużone: rejestry przywracane z kopii, stary handler).
    .globl _us_fast_bus_entry
    .globl _us_fast_bus_c
    .globl _g_us_old_vec2
_us_fast_bus_entry:
    tst.l   _g_us_trap_armed
    beq.s   9f
    btst    #5,(%sp)                   | SR: bit 13 = S (w bajcie górnym bit 5)
    bne.s   9f
    movem.l %d0-%d7/%a0-%a6,-(%sp)     | 60 B – kopia rejestrów (modyfikowana przez C)
    movea.l %sp,%a0                    | regs
    lea     60(%sp),%a1                | ramka
    move    %usp,%a2
    subq.l  #4,%sp                     | int handled
    movea.l %sp,%a3
    move.l  %a3,-(%sp)
    move.l  %a2,-(%sp)
    move.l  %a1,-(%sp)
    move.l  %a0,-(%sp)
    jsr     _us_fast_bus_c
    lea     16(%sp),%sp
    move.l  (%sp)+,%d1                 | handled
    tst.l   %d1
    beq.s   8f
    movea.l %d0,%a2
    move    %a2,%usp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    bra     _us_rte_maybe_yield        | (sp) = ramka formatu 4, PC w 2(sp)
8:  movem.l (%sp)+,%d0-%d7/%a0-%a6     | nieobsłużone: rejestry jak przed C
9:  move.l  _g_us_old_vec2,-(%sp)
    rts

| --- ustawienie wektora 2 w tablicy VBR (Supervisor) ------------------
| ULONG us_set_vec2_super(void): wpisuje _g_us_new_vec2 do VBR+8, zwraca stary
    .globl _us_set_vec2_super
    .globl _g_us_new_vec2
_us_set_vec2_super:
    movec   %vbr,%a0
    move.l  8(%a0),%d0
    move.l  _g_us_new_vec2,8(%a0)
    rte

| --- HAL: czekanie na klatkę zamiast spinlocka gry ---------------------
| Wstawiane w kopii ROM-u pod $7D26 jako `jsr _us_hal_wait_asm.l ; nop`.
| d0 = docelowa wartość licznika klatek ($FF2EF8). Zachowuje rejestry.
    .globl _us_hal_wait_asm
    .globl _us_hal_wait_c
_us_hal_wait_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    move.l  %d0,-(%sp)
    jsr     _us_hal_wait_c
    addq.l  #4,%sp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts

| --- HAL: czekanie na flagę klatki $FF0420 bit 0 (zamiast btst/beq) ----
    .globl _us_hal_waitflag_asm
    .globl _us_hal_waitflag_c
_us_hal_waitflag_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    move.l  60(%sp),-(%sp)          | adres powrotu do gry = które miejsce czeka (ekran)
    jsr     _us_hal_waitflag_c
    addq.l  #4,%sp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts

| --- SoR2: czekanie na klatkę → HAL (2.12.2026) ------------------------------
| $1A4E / $1A6C: zamiast `tst.b $FC10.w ; bne.b *-4` (6 B) jsr tutaj. Na stosie gry nad naszym
| adresem powrotu leży adres powrotu wywołującego $1A18 / $1A5E (d1 zdjęte w $1A3A) – które
| miejsce czeka. sor2_hal_wait_c(adres) śpi do VBlanku, aż $FC10 = 0. Rejestry zachowane;
| CCR po powrocie jak po `tst.b $FC10` = 0 (Z = 1) – gra dalej go nie używa ($1A54 clr.w).
| --- Gunstar Heroes (10.12.2026, game/gh_game.h) ------------------------------
| $434 (przez trampolinę $C0): pętla główna → gh_hal_idle_c (sen do VBlanku, render). Rejestry zachowane.
    .globl _gh_hal_idle_asm
    .globl _gh_hal_idle_c
_gh_hal_idle_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    jsr     _gh_hal_idle_c
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts
| $C2A `move.b #1,$F704.w` → gh_snap_c(a6, 0) (wpisuje $F704 sam); $BEA → gh_snap_c(a6, 1), potem
| `move.w #$2300,sr` (pułapka – wirtualny SR jak w grze) i `bsr.w $C88` z gry.
| Gunstar: zadania pętli głównej czekają na obsłużenie zlecenia DMA w VBlanku (`tst.b $F754.w ; bne.b *-4`,
| 5 miejsc, GH_WAIT_F754_SITES). Tu: dopóki flaga ≠ 0 – sen do VBlanku w HAL-u (jak $434). Na końcu Z = 1
| jak po wyjściu z pętli w grze.
    .globl _gh_wait_f754_asm
_gh_wait_f754_asm:
1:  tst.b   0xFFFFF754
    beq.b   2f
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    jsr     _gh_hal_idle_c
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    bra.b   1b
2:  rts
    .globl _gh_snap_asm
    .globl _gh_snap2_asm
    .globl _gh_snap_c
_gh_snap_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    pea     0.w
    move.l  %a6,-(%sp)
    jsr     _gh_snap_c
    addq.l  #8,%sp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts
_gh_snap2_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    pea     1.w
    move.l  %a6,-(%sp)
    jsr     _gh_snap_c
    addq.l  #8,%sp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    move.w  #0x2300,%sr
    jsr     0x00000C88
    rts
| $3196 PlaySound (d0.b) → us_gh_snd_c(d0); po powrocie Z = 0 dla komendy ≠ 0 (jak move.b d0,$F80A.w).
    .globl _gh_snd_asm
    .globl _us_gh_snd_c
_gh_snd_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    moveq   #0,%d1
    move.b  %d0,%d1
    move.l  %d1,-(%sp)
    jsr     _us_gh_snd_c
    addq.l  #4,%sp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    tst.b   %d0
    rts

/* Gunstar Heroes $1B86 (DMA kafelków z listy): a1 = wskaźnik z flagą w górnym bajcie (np. $090C88F4).
   68000 widzi 24 bity, 68060 cały adres – obcięcie do 24 bitów, potem trzy zastąpione rozkazy gry. */
    .globl _gh_dma_a1_asm
_gh_dma_a1_asm:
    move.l  %a1,%d1
    andi.l  #0x00FFFFFF,%d1
    movea.l %d1,%a1
    move.w  (%a1)+,%d1
    move.w  %d0,%d7
    rol.w   #2,%d7
    rts

/* Gunstar Heroes: rasteryzer kostki Treasure (kod gry w RAM-ie $FFFF2212-$23EB, kopia z ROM $6318C) zmienia
   sam siebie (rozkaz pod $FFFF2320 move.l / and.l d2,(a6)+, czytany też jako dane pod $2354) – w RAM-ie z cache
   68060 błędnie. Kopia z ROM-u gracza w Fast RAM-ie z bajtem trybu _gh_rast_mode zamiast samomodyfikacji robi
   gh_rast_build() w main_native.c (od wydania 0.01 port nie zawiera kodu gry); _gh_rast_code = jej adres.
   Wołane z $FFFF2128 (jsr _gh_rast_pair; 5 × nop) zamiast „lea $9100.w,a5; bsr $2212; lea $9110.w,a5;
   bsr $2212”. */
    .globl _gh_rast_pair, _gh_rast_mode
_gh_rast_pair:
    tst.b   _gh_rast_cap                | GHRASTDUMP: stan przy wejściu i wyjściu (diagnostyka)
    beq.b   R_pair
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    pea     0.w
    jsr     _gh_rast_hook
    addq.l  #4,%sp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    bsr.w   R_pair
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    pea     1.w
    jsr     _gh_rast_hook
    addq.l  #4,%sp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts
R_pair:
    lea     0xFFFF9100,%a5
    pea     R_pair2(%pc)                | powrót
    move.l  _gh_rast_code,-(%sp)
    rts                                 | skok do kopii rasteryzera (bez rejestru)
R_pair2:
    lea     0xFFFF9110,%a5
    move.l  _gh_rast_code,-(%sp)
    rts                                 | drugi raz: jej rts wraca do wołającego R_pair

    .data
_gh_rast_mode:
    .byte   0
    .globl _gh_rast_cap
_gh_rast_cap:
    .byte   0
    .even
    .text

    .globl _sor2_hal_wait_asm
    .globl _sor2_hal_wait_c
_sor2_hal_wait_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    move.l  64(%sp),-(%sp)          | adres powrotu wywołującego $1A18 / $1A5E
    jsr     _sor2_hal_wait_c
    addq.l  #4,%sp
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts

| Kopia klatki do VRAM przez MOVE16 (Warp RTG Developer notes, rozdz. 5):
| void us_copy_rows16(const void *src, void *dst, ULONG bytesPerRow,
|                     ULONG rows, ULONG dstModulo)
| src wiersze ciągiem, dst co dstModulo; bytesPerRow wielokrotność 64;
| src, dst, dstModulo wielokrotności 16. Tylko 68040/68060.
| MOVE16 (a0)+,(a2)+ jako słowa $F620,$A000 (asembler przy -m68020-60).
    .globl _us_copy_rows16
_us_copy_rows16:
    movem.l %d2-%d3/%a2,-(%sp)
    move.l  16(%sp),%a0
    move.l  20(%sp),%a1
    move.l  24(%sp),%d0
    move.l  28(%sp),%d1
    move.l  32(%sp),%d2
    lsr.l   #6,%d0
1:  move.l  %a1,%a2
    move.l  %d0,%d3
2:  .word   0xF620,0xA000
    .word   0xF620,0xA000
    .word   0xF620,0xA000
    .word   0xF620,0xA000
    subq.l  #1,%d3
    bne.s   2b
    add.l   %d2,%a1
    subq.l  #1,%d1
    bne.s   1b
    movem.l (%sp)+,%d2-%d3/%a2
    rts

| Ta sama pętla na fladze $FF12FA bit 0 (lot, $6E70; 30.11.2026).
    .globl _us_hal_waitflag2_asm
    .globl _us_hal_waitflag2_c
_us_hal_waitflag2_asm:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    jsr     _us_hal_waitflag2_c
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts

| --- API dźwięku gry: zamiast $1135A (jmp tu z kopii ROM-u) -------------
| d0.w = funkcja, d1-d4 argumenty. Zwraca d0 = wynik (0), C=0 (tst.l).
    .globl _us_snd_api_asm
    .globl _us_snd_api_c
_us_snd_api_asm:
    movem.l %d1-%d7/%a0-%a6,-(%sp)
    move.l  %d4,-(%sp)
    move.l  %d3,-(%sp)
    move.l  %d2,-(%sp)
    move.l  %d1,-(%sp)
    move.l  %d0,-(%sp)
    jsr     _us_snd_api_c
    lea     20(%sp),%sp
    movem.l (%sp)+,%d1-%d7/%a0-%a6
    tst.l   %d0
    rts

| --- Serwer przerwania VERTB: próbkowanie PC przerwanego kodu ----------
| Exec woła serwer z zachowanymi d0/d1/a0/a1/a5/a6; ramka wyjątku CPU leży
| wyżej na stosie supervisora. Przekazujemy wskaźnik stosu do C, które
| szuka pary [SR z S=0][PC < 2 MB]. Zwraca Z=1 (d0=0): przerwanie nie nasze.
    .globl _us_vertb_server
    .globl _us_pc_sample_c
_us_vertb_server:
    movem.l %d2-%d7/%a2-%a4,-(%sp)
    lea     36(%sp),%a0
    move.l  %a0,-(%sp)
    jsr     _us_pc_sample_c
    addq.l  #4,%sp
    movem.l (%sp)+,%d2-%d7/%a2-%a4
    moveq   #0,%d0
    rts

| --- VBR przez Supervisor(): wołane w supervisor, kończy RTE ----------
    .globl _us_get_vbr_super
_us_get_vbr_super:
    movec   %vbr,%d0
    rte

| --- Exec task exception stub (timer watchdog) ------------------------
| Exec woła tc_ExceptCode w user mode w kontekście naszego taska:
| d0 = sygnały wyjątku, a1 = tc_ExceptData, a6 = SysBase.
| Wołamy us_wd_except_c(d0); zwykle nie wraca (longjmp). Jeśli wróci,
| zwracamy d0=0 = nie włączaj ponownie tych sygnałów jako wyjątków.
    .globl _us_wd_except_asm
    .globl us_wd_except_asm
    .globl _us_wd_except_c

_us_wd_except_asm:
us_wd_except_asm:
    movem.l %d1-%d7/%a0-%a6,%sp@-
    move.l  %d0,%sp@-
    jsr     _us_wd_except_c            | d0 = sygnały do ponownego włączenia
    addq.l  #4,%sp
    movem.l %sp@+,%d1-%d7/%a0-%a6
    rts

| --- Wywołanie procedury przerwania gry (VBlank) z ramką 68000 ----------
| void us_vblank_call(ULONG handler, ULONG sr_word)
| Na stosie gry: [SR.w][PC.l=1f] jak przy wejściu w przerwanie na 68000.
| Procedura kończy RTE → trap → emulacja zdejmuje ramkę i wraca do 1f.
    .globl _us_vblank_call
_us_vblank_call:
    movem.l %d0-%d7/%a0-%a6,-(%sp)     | 60 B
    movea.l 64(%sp),%a0                | handler
    move.l  68(%sp),%d0                | SR (dolne 16 bitów)
    pea     1f(%pc)                    | PC ramki = powrót
    move.w  %d0,-(%sp)                 | SR ramki
    jmp     (%a0)
1:  movem.l (%sp)+,%d0-%d7/%a0-%a6
    rts
