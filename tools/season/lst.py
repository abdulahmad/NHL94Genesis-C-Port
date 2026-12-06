"""Parse a SNASM listing: lines (addr, text, macro) and symbols."""
import re
def parse(path):
    out = []
    for l in open(path, encoding='latin1'):
        l = l.rstrip('\n').rstrip('\r')
        if len(l) < 8 or not re.match(r'[0-9A-F]{8}', l[:8]): continue
        addr = int(l[:8], 16)
        val = None
        m = re.match(r'[0-9A-F]{8} =([0-9A-F]{8})', l)
        if m: val = int(m.group(1), 16)
        macro = len(l) > 34 and l[34] == 'M'
        text = l[36:] if len(l) > 36 else ''
        out.append((addr, text, macro, val))
    return out
def symbols(lines):
    labels, equs = {}, {}
    for addr, text, macro, val in lines:
        if macro: continue
        m = re.match(r'([A-Za-z_]\w*)\b(.*)', text)
        if not m: continue
        name, rest = m.group(1), m.group(2)
        r = rest.split(';')[0].strip()
        if val is not None and re.match(r'(?i)(equ|rs|=|set)\b', r):
            equs.setdefault(name, val)
        elif re.match(r'^:?\s*$', r) or (r and not re.match(r'(?i)(equ|rs|=|set|macro)\b', r)):
            if re.match(r'(?i)(equ|rs|=|set|macro)', r): continue
            labels.setdefault(name, addr)
    return labels, equs
