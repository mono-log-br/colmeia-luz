"""Le simbolos das bibliotecas do KiCad: copia achatada (extends resolvido) e posicao dos pinos."""
import copy
import os
from sexpr import parse, find, find_all, Sym

KICAD = os.environ.get('KICAD') or os.path.expanduser('~/AppData/Local/Programs/KiCad/10.0')
SYMDIR = os.path.join(KICAD, 'share', 'kicad', 'symbols')
EXTRA_DIRS = []   # pastas com bibliotecas do projeto (procuradas antes das do KiCad)
_cache = {}


def _lib(name):
    if name not in _cache:
        path = next((os.path.join(d, name + '.kicad_sym') for d in EXTRA_DIRS
                     if os.path.exists(os.path.join(d, name + '.kicad_sym'))),
                    os.path.join(SYMDIR, name + '.kicad_sym'))
        with open(path, encoding='utf-8') as f:
            tree = parse(f.read())
        _cache[name] = {s[1]: s for s in find_all(tree, 'symbol')}
    return _cache[name]


def symbol(lib_id):
    """Simbolo com 'extends' resolvido, renomeado para 'Lib:Nome' (formato de lib_symbols)."""
    lib, name = lib_id.split(':')
    syms = _lib(lib)
    s = copy.deepcopy(syms[name])
    ext = find(s, 'extends')
    if ext:
        parent = copy.deepcopy(syms[ext[1]])
        own_props = {p[1]: p for p in find_all(s, 'property')}
        merged = [Sym('symbol'), name]
        for item in parent[2:]:
            if isinstance(item, list) and item[0] == 'property' and item[1] in own_props:
                merged.append(own_props.pop(item[1]))
            elif isinstance(item, list) and item[0] == 'symbol':
                sub = copy.deepcopy(item)
                sub[1] = sub[1].replace(ext[1], name, 1)
                merged.append(sub)
            else:
                merged.append(item)
        merged.extend(own_props.values())
        s = merged
    s[1] = lib_id
    return s


def pins(lib_id, unit=1):
    """{numero: (x, y, angulo, nome)} em coordenadas da biblioteca (y para cima)."""
    s = symbol(lib_id)
    out = {}
    for sub in find_all(s, 'symbol'):
        u = int(str(sub[1]).rsplit('_', 2)[-2])
        if u not in (0, unit):
            continue
        for p in find_all(sub, 'pin'):
            at = find(p, 'at')
            num = find(p, 'number')[1]
            nm = find(p, 'name')[1]
            out[num] = (float(at[1]), float(at[2]), float(at[3]) if len(at) > 3 else 0.0, nm, str(p[1]))
    return out


if __name__ == '__main__':
    import sys
    for lid in sys.argv[1:]:
        print(lid)
        for k, v in sorted(pins(lid).items(), key=lambda kv: kv[0]):
            print('  ', k, v)
