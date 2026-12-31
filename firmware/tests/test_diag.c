#include "dash_diag_record.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    dash_diag_record_t pending={.schema=DASH_DIAG_SCHEMA,.stage=DASH_DIAG_SPLASH_EXIT,.pending=1,.heap_internal=123,.elf_sha={42}};
    dash_diag_seal(&pending);assert(dash_diag_valid(&pending));
    dash_diag_record_t panic=pending,out;
    panic.flags=DASH_DIAG_PANIC;panic.depth=2;panic.pc[0]=0x42000000;panic.sp[0]=0x3fc88800;
    dash_diag_seal(&panic);
    assert(dash_diag_recover(&pending,&panic,4,&out));
    assert(out.flags==DASH_DIAG_PANIC && out.depth==2 && out.reset_reason==4 && out.pc[0]==0x42000000 && dash_diag_valid(&out));
    panic.elf_sha[0]=99;dash_diag_seal(&panic);
    assert(dash_diag_recover(&pending,&panic,4,&out));
    assert(!out.flags && out.elf_sha[0]==42 && out.stage==DASH_DIAG_SPLASH_EXIT);
    panic.elf_sha[0]=42;dash_diag_seal(&panic);panic.pc[0]^=1;
    assert(!dash_diag_valid(&panic));
    assert(dash_diag_recover(&pending,&panic,4,&out) && !out.flags);
    assert(!dash_diag_recover(NULL,&panic,4,&out));
    panic=pending;panic.flags=DASH_DIAG_PANIC;panic.depth=DASH_DIAG_FRAMES+1;dash_diag_seal(&panic);assert(!dash_diag_valid(&panic));
    panic.depth=1;dash_diag_seal(&panic);panic.magic=0;assert(!dash_diag_valid(&panic));
    pending.pending=0;dash_diag_seal(&pending);assert(!dash_diag_recover(&pending,NULL,4,&out));
    panic=pending;panic.flags=DASH_DIAG_PANIC;panic.depth=1;dash_diag_seal(&panic);
    assert(dash_diag_recover(NULL,&panic,4,&out) && out.depth==1);
    puts("Diagnostic record integrity, panic preference and rollback checkpoint tests passed");
}
