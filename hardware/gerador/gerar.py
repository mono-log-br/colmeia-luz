"""Gera a biblioteca, o esquemático e o PDF de cada placa de um projeto, roda o ERC e confere as ligações.
Uso, na pasta hardware: python -X utf8 gerador/gerar.py completa (ou minima). A variável KICAD diz onde está o programa.
"""
import os
import shutil
import subprocess
import sys

sys.dont_write_bytecode = True
AQUI = os.path.dirname(os.path.abspath(__file__))
PROJETO = os.path.abspath(os.path.join(AQUI, '..', sys.argv[1]))
sys.path[:0] = [AQUI, PROJETO]
import biblioteca  # noqa: E402
import conferir  # noqa: E402
import esquematico  # noqa: E402
import projeto  # noqa: E402
from simbolos_kicad import KICAD  # noqa: E402


def kicad_cli(*argumentos):
    return subprocess.run([os.path.join(KICAD, 'bin', 'kicad-cli'), *argumentos], capture_output=True).returncode


falhou = False
for placa in projeto.PLACAS:
    pasta = os.path.join(PROJETO, placa['pasta'])
    esquema = os.path.join(pasta, 'colmeia.kicad_sch')
    os.makedirs(pasta, exist_ok=True)
    if placa['pasta']:
        shutil.copy(os.path.join(PROJETO, 'colmeia.kicad_pro'), pasta)
    biblioteca.gerar(placa['pecas'], pasta, placa.get('modelos', False))
    esquematico.gerar(placa['pecas'], placa['bandeiras'], pasta, placa['titulo'], placa['folha'], placa['largura'])
    violacoes = kicad_cli('sch', 'erc', '--severity-all', '--exit-code-violations', '-o',
                          os.path.join(pasta, 'erc.rpt'), esquema)
    if kicad_cli('sch', 'export', 'netlist', '-o', os.path.join(pasta, 'colmeia.net'), esquema):
        sys.exit('o KiCad não exportou a netlist de ' + esquema)
    print(placa['titulo'] + ': ERC ' + ('com violações, ver erc.rpt' if violacoes else 'sem erros nem avisos'), end='; ')
    erros = conferir.conferir(placa['pecas'], pasta, KICAD)
    print(''.join('  %s\n' % e for e in erros), end='')
    falhou = falhou or bool(violacoes or erros)
    kicad_cli('sch', 'export', 'pdf', '-o', os.path.join(pasta, 'esquematico.pdf'), esquema)
sys.exit(falhou)
