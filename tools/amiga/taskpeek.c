/* taskpeek – diagnostyka zawieszeń (Gunstar Heroes, 11.12.2026).
   taskpeek [nazwa_zadania | $adres [liczba_słów]] | taskpeek MEM adres_hex [bajtów]
   - lista zadań: nazwa, stan, SigWait/SigRecvd/SigExcept, SPReg, granice stosu;
   - stos wskazanego zadania od SPReg (słowa 32-bit, także przesunięte o 2);
   - moduły ROM (ResModules) i adresy funkcji wszystkich bibliotek / urządzeń
     ("lib nazwa LVO adres") – do rozpoznania adresów powrotu ze stosu.
   Budowa: m68k-amigaos-gcc -O1 -noixemul -o taskpeek taskpeek.c */
#include <exec/types.h>
#include <exec/execbase.h>
#include <exec/tasks.h>
#include <exec/resident.h>
#include <dos/dosextens.h>
#include <proto/exec.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

extern struct ExecBase *SysBase;

static void show_task(struct Task *t)
{
    printf("task %-28s %08lx stan %d pri %d czeka %08lx ma %08lx exc %08lx sp %08lx stos %08lx-%08lx\n",
           t->tc_Node.ln_Name ? t->tc_Node.ln_Name : "?", (ULONG)t, (int)t->tc_State, (int)t->tc_Node.ln_Pri,
           t->tc_SigWait, t->tc_SigRecvd, t->tc_SigExcept, (ULONG)t->tc_SPReg,
           (ULONG)t->tc_SPLower, (ULONG)t->tc_SPUpper);
}

int main(int argc, char **argv)
{
    if (argc > 2 && strcmp(argv[1], "MEM") == 0) {      /* taskpeek MEM adres [bajtów] – zrzut pamięci */
        UBYTE *a = (UBYTE *)strtoul(argv[2], NULL, 16);
        int nb = argc > 3 ? atoi(argv[3]) : 64;
        for (int i = 0; i < nb; i += 16) {
            printf("%08lx:", (ULONG)(a + i));
            for (int j = 0; j < 16; j++) printf(" %02x", a[i + j]);
            printf("  ");
            for (int j = 0; j < 16; j++) putchar(a[i + j] >= 32 && a[i + j] < 127 ? a[i + j] : '.');
            printf("\n");
        }
        return 0;
    }
    const char *want = argc > 1 ? argv[1] : NULL;
    int words = argc > 2 ? atoi(argv[2]) : 256;
    struct Task *tlist[128]; int nt = 0;
    static ULONG copy[2048]; int ncopy = 0; struct Task *found = NULL; ULONG spv = 0, upper = 0;

    Disable();
    tlist[nt++] = SysBase->ThisTask;
    for (struct Node *n = SysBase->TaskReady.lh_Head; n->ln_Succ && nt < 128; n = n->ln_Succ) tlist[nt++] = (struct Task *)n;
    for (struct Node *n = SysBase->TaskWait.lh_Head; n->ln_Succ && nt < 128; n = n->ln_Succ) tlist[nt++] = (struct Task *)n;
    if (want) for (int i = 0; i < nt; i++)
        if ((want[0] == '$' && (ULONG)tlist[i] == strtoul(want + 1, NULL, 16)) ||
            (want[0] != '$' && tlist[i]->tc_Node.ln_Name && strcmp(tlist[i]->tc_Node.ln_Name, want) == 0)) {
            found = tlist[i]; spv = (ULONG)found->tc_SPReg; upper = (ULONG)found->tc_SPUpper;
            if (words > 2048) words = 2048;
            for (ncopy = 0; ncopy < words; ncopy++) {
                ULONG a = spv + ncopy * 4;
                if (upper && a + 4 > upper) break;
                copy[ncopy] = *(ULONG *)a;
            }
            break;
        }
    Enable();

    for (int i = 0; i < nt; i++) show_task(tlist[i]);
    if (found) {
        printf("sigalloc %08lx flags %02x type %d\n", found->tc_SigAlloc, (int)found->tc_Flags, (int)found->tc_Node.ln_Type);
        if (found->tc_Node.ln_Type == NT_PROCESS) {
            struct Process *pr = (struct Process *)found;
            printf("proces IoErr %ld WindowPtr %08lx MsgPort sigbit %d CLI %08lx\n", pr->pr_Result2, (ULONG)pr->pr_WindowPtr,
                   (int)pr->pr_MsgPort.mp_SigBit, (ULONG)pr->pr_CLI);
        }
        printf("stos %s od %08lx (%d słów)\n", want, spv, ncopy);
        for (int i = 0; i < ncopy; i++) printf("s %08lx %08lx\n", spv + i * 4, copy[i]);
    } else if (want) printf("brak zadania %s\n", want);

    ULONG *rm = (ULONG *)SysBase->ResModules;
    while (rm && *rm) {
        if (*rm & 0x80000000UL) { rm = (ULONG *)(*rm & 0x7FFFFFFFUL); continue; }
        struct Resident *r = (struct Resident *)*rm;
        printf("res %s %08lx koniec %08lx\n", r->rt_Name ? r->rt_Name : "?", (ULONG)r, (ULONG)r->rt_EndSkip);
        rm++;
    }
    struct List *ls[2] = { &SysBase->LibList, &SysBase->DeviceList };
    Forbid();
    for (int q = 0; q < 2; q++)
        for (struct Node *n = ls[q]->lh_Head; n->ln_Succ; n = n->ln_Succ) {
            struct Library *lb = (struct Library *)n;
            int nv = lb->lib_NegSize / 6;
            for (int v = 1; v <= nv && v < 2000; v++) {
                UWORD *jv = (UWORD *)((UBYTE *)lb - 6 * v);
                if (jv[0] == 0x4EF9) printf("lib %s %d %08lx\n", n->ln_Name ? n->ln_Name : "?", v, *(ULONG *)(jv + 1));
            }
        }
    Permit();
    return 0;
}
