#!/usr/bin/env python3
"""scan-noreturn.py ELF: calls the compiler treated as never returning (the code after the call's
delay slot is a literal pool or another function), to targets that do return. GCC does that on
undefined behaviour it can see (e.g. a non-void function without a return): the call then falls
into data, as KhiCAS's color8() did in plots (an illegal instruction)."""
import re, subprocess, sys, os

NORETURN = re.compile(r"abort|exit|_Exit|longjmp|panic|terminate|__cxa_|__stack_chk_fail|"
                      r"unreachable|trap|throw|__assert|start2|gint_osmenu|cg_fatal|"
                      r"__builtin|unexpected|setjmp", re.I)
tc = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "toolchain", "bin")
out = subprocess.run([os.path.join(tc, "sh-elf-objdump"), "-d", "-C", sys.argv[1]],
                     capture_output=True, text=True, check=True).stdout

func, insns, report = None, [], []
def flush():
    if not insns:
        return
    pool = set()
    for a, txt in insns:
        m = re.search(r"mov\.[lw]\s+([0-9a-f]+) <", txt)
        if m:
            pool.add(int(m.group(1), 16))
    addrs = [a for a, _ in insns]
    for k, (a, txt) in enumerate(insns):
        m = re.match(r"(jsr|bsr|bsrf)\s+(\S+(?: <.*>)?)", txt)
        if not m:
            continue
        nxt = a + 4                      # after the delay slot
        end_of_func = k + 2 >= len(insns)
        if not (nxt in pool or end_of_func):
            continue
        target = m.group(2)
        reg = re.match(r"@(r\d+)", target)
        if reg:                          # who loaded that register last
            for b, t in reversed(insns[:k]):
                mm = re.match(r"mov\.l\s+.*?,%s\s*!\s*\S+\s+<(.*)>" % reg.group(1), t)
                if mm:
                    target = "<" + mm.group(1) + ">"
                    break
                if re.search(r",%s\b" % reg.group(1), t):
                    break
        # real calls go to a function's start; data (jump tables: 0x0038xxxx words decode
        # as ldtlb + bsr) and unresolved registers are left out
        if k and insns[k-1][1].startswith("ldtlb"):
            continue
        name = re.search(r"<(.*)>$", target)
        if not name or re.search(r"\+0x[0-9a-f]+$", name.group(1)):
            if not reg:
                continue
            if target.startswith("@"):
                continue
        target = name.group(1) if name else target
        if not NORETURN.search(target):
            report.append(f"{a:08x} {func}: {m.group(1)} {target}")

for line in out.splitlines():
    m = re.match(r"^([0-9a-f]+) <(.*)>:$", line)
    if m:
        flush()
        func, insns = m.group(2), []
        continue
    m = re.match(r"^\s+([0-9a-f]+):\s+(?:[0-9a-f]{2} ){2}\s*\t(.*)$", line)
    if m and func:
        insns.append((int(m.group(1), 16), m.group(2).strip()))
flush()
print("\n".join(report) if report else "no suspicious no-return calls")
