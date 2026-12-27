"""Adapt two pinned SDK sources in build/ for the optional RMG cartridge.

RMG 0.9.2 can deliver a coprocessor exception during the VI handler while
a controller transfer is in progress. Saving the FPU on entry avoids that
nested exception altogether. The RSP queue uses the hooks in rmg_rsp.inc.
"""
import sys
from pathlib import Path


def eager_handler(source):
    enter = source.index("\ninterrupt:\n")
    ticks = source.index("\t# Update the 64-bit tick counter", enter)
    switch = source.index("\nthread_schedule_from_interrupt:\n", ticks)
    finish = source.index("\tjal finalize_exception_frame", switch)
    if ("\tand t0, ~SR_CU1" not in source[enter:ticks]
            or "\tjal save_fpu_regs" not in source[switch:finish]
            or "\nsave_fpu_regs:" not in source[finish:]
            or "\nend_interrupt:" not in source[finish:]):
        raise ValueError("Expected the libdragon interrupt handler from tools/bootstrap.sh")
    # The scheduler must keep the original saved registers. Saving them a
    # second time after a handler could overwrite them with temporary data.
    return source[:enter] + """
interrupt:
    mfc0 t0, C0_SR
    or t0, SR_CU1
    mtc0 t0, C0_SR
    jal save_fpu_regs
    move a0, sp

""" + source[ticks:switch] + "\nthread_schedule_from_interrupt:\n" + source[finish:]


def rsp_queue(source):
    """Preserve queue allocation, scheduling and recording in the SDK."""
    def replace(text, key, value):
        if text.count(key) != 1:
            raise ValueError(f"Unexpected rspq.c at {key!r}. Use tools/bootstrap.sh.")
        return text.replace(key, value)

    decl = "static void rspq_flush_internal(void);"
    source = replace(source, decl, decl + '\n#include "rmg_rsp.inc"')
    start = "    __rsp_run_async(0);"
    source = replace(source, start, start + "\n    MEMORY_BARRIER();\n    rmg_idle_pc = *SP_PC;")
    source = replace(source, "if ((status & SP_STATUS_HALTED) &&",
                     "if ((*SP_PC == rmg_idle_pc) &&")
    # SIG2 is owned by Mupen. Only our ordered DMA increments the ID.
    at = source.index("    // Check if a syncpoint was reached by RSP.")
    source = source[:at] + source[source.index("    if (status & SP_STATUS_SIG0)", at):]
    for marker, call in [("    // Tell the RSP to wake up because", "rmg_flush()"),
                         ("    // To create a syncpoint,", "return rmg_syncpoint()")]:
        begin = source.index(marker)
        end = source.index("\n}", begin)
        source = source[:begin] + "    " + call + ";" + source[end:]
    return source


if __name__ == "__main__":
    path, out = map(Path, sys.argv[1:])
    adapt = {"inthandler.S": eager_handler, "rspq.c": rsp_queue}[path.name]
    out.write_bytes(adapt(path.read_text(encoding="utf-8")).encode("utf-8"))
