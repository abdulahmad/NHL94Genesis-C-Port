# pcsnames.inc for the boot screen: the templates' own jerseys, base first (meta3.pkl from gen5/gen6). Usage: names.py DIR...
import pickle, sys, os
for d in sys.argv[1:] or [os.environ.get('PCS_OUT','')]:
    m = pickle.load(open(os.path.join(d, 'meta3.pkl'), 'rb'))
    names = [T['names'][0].upper() for T in m['TPL']]
    open(os.path.join(d, 'pcsnames.inc'), 'w').write("PcsTplNames\tdc.b\t'%s',0\t;the templates' own jerseys, base first\n\teven\n" % ','.join(names))
    print(d, names)
