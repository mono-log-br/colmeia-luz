"""Leitor/escritor minimo de S-expressions do KiCad."""
import re

_TOKEN = re.compile(r'\s*(?:(\()|(\))|("(?:[^"\\]|\\.)*")|([^\s()"]+))')


class Sym(str):
    """Atomo sem aspas (palavra-chave ou numero)."""


def parse(text):
    stack, cur, pos = [], [], 0
    while True:
        m = _TOKEN.match(text, pos)
        if not m or m.end() == pos:
            break
        pos = m.end()
        lp, rp, qs, atom = m.groups()
        if lp:
            stack.append(cur)
            cur = []
        elif rp:
            done = cur
            cur = stack.pop()
            cur.append(done)
        elif qs is not None:
            cur.append(qs[1:-1].replace('\\"', '"').replace('\\\\', '\\'))
        elif atom is not None:
            cur.append(Sym(atom))
    return cur[0] if len(cur) == 1 else cur


def dump(node, indent=0):
    pad = '\t' * indent
    if isinstance(node, list):
        if not node:
            return '()'
        simple = all(not isinstance(x, list) for x in node)
        if simple and len(node) < 12:
            return '(' + ' '.join(_atom(x) for x in node) + ')'
        head = [_atom(x) for x in node if not isinstance(x, list)]
        out = '(' + ' '.join(head)
        for x in node:
            if isinstance(x, list):
                out += '\n' + pad + '\t' + dump(x, indent + 1)
        return out + '\n' + pad + ')'
    return _atom(node)


def _atom(x):
    if isinstance(x, Sym):
        return str(x)
    if isinstance(x, bool):
        return 'yes' if x else 'no'
    if isinstance(x, (int, float)):
        s = ('%.4f' % x).rstrip('0').rstrip('.')
        return '0' if s in ('-0', '') else s
    return '"' + str(x).replace('\\', '\\\\').replace('"', '\\"') + '"'


def find(node, key):
    for x in node:
        if isinstance(x, list) and x and x[0] == key:
            return x
    return None


def find_all(node, key):
    return [x for x in node if isinstance(x, list) and x and x[0] == key]
