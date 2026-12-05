import re, lst, m68k
NONCODE = set('dc dcb ds string day even incbin include if else endif rept endm opt inform equ org rs set macro mexit fail cnop align list nolist shortcall'.split())
def code_lines(L, lo, hi):
    out = []
    for i, (addr, text, macro, val) in enumerate(L):
        if not (lo <= addr < hi): continue
        t = text.split(';')[0]
        m = re.match(r'^(?:[A-Za-z_.@][\w.@]*:?)?\s+([A-Za-z]+)(\.[bwlsBWLS])?\b', t)
        if not m: continue
        mn = m.group(1).lower()
        if mn in NONCODE: continue
        if val is not None: continue
        out.append((addr, text.strip(), macro))
    return out
