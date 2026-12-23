#!/usr/bin/env python3
"""Siembra errores en el código, uno a la vez, y comprueba que las pruebas los detectan."""
import shutil, subprocess, sys, tempfile
M = [('broca.c','param(P_MARGEN_AGARRE) > E.agarre_N','0.5f > E.agarre_N','no frenar por agarre'),
 ('broca.c','E.desliz_mm > param(P_DESLIZ_MAX)','E.desliz_mm > 1e9f','ignorar un pie que resbala'),
 ('broca.c','s->par_Nm > param(P_PAR_MAX)','s->par_Nm > 1e9f','ignorar atascos'),
 ('sensores.c','if (n == 3) {','if (n == 3 && b[0] > 1e9f) {','no usar la mediana'),
 ('navegacion.c','0.5f * F_MAX','8.0f * F_MAX','frenar tarde'),
 ('navegacion.c','2.0f * wn * wn * s * E.s.q[i + 1]','-2.0f * wn * wn * s * E.s.q[i + 1]','signo de actitud invertido'),
 ('termico.c','> 12000u','> 4000000000u','no usar el calefactor de reserva'),
 ('mision.c','if (!E.alt_ok)                                   { aborta(1); }','if (E.ciclo == 0u) { aborta(1); }','no abortar sin altímetro'),
 ('mision.c','!E.s.nav_ok && E.alt_m < 20.0f','E.ciclo == 0u','no abortar sin navegación'),
 ('mision.c','if (E.intentos >= 3u)','if (E.intentos >= 200u)','no cambiar de sitio'),
 ('ordenes.c','if (c <= ultimo)','if (c == 0u)','aceptar órdenes repetidas'),
 ('ordenes.c','if (dif_firma != 0u)','if (dif_firma != 0u && n == 0u)','no mirar la firma'),
 ('ordenes.c','<= 60u; armado = false','<= 6000u; armado = false','armado que no caduca'),
 ('nucleo.c','if (g.modo != M_SEGURO && E.contactos >= 4u)','if (g.modo == 99u)','no recuperar tras un reinicio')]
def fallos(d):
    c = subprocess.run('make AVISOS=-std=c99 todo >/dev/null 2>&1 || echo NOCOMPILA; ./pruebas/unidad | grep ^MAL; ./sonda --campana | grep ^MAL', shell=True, cwd=d, capture_output=True, text=True)
    if 'NOCOMPILA' in c.stdout: sys.exit('un mutante no compila')
    return [l.split('  ')[0].strip() for l in c.stdout.splitlines()]
def copia(): d = tempfile.mkdtemp() + '/p'; shutil.copytree('.', d, ignore=shutil.ignore_patterns('obj', 'sonda*', 'unidad')); return d
if fallos(copia()): sys.exit('la versión sana ya falla: arreglar eso primero')
det = 0
for f, a, b, n in M:
    d = copia(); p = f'{d}/vuelo/src/{f}'; s = open(p).read(); assert a in s, n
    open(p, 'w').write(s.replace(a, b, 1)); r = fallos(d); det += bool(r); print('detectado' if r else 'ESCAPA   ', n, '->', r[0] if r else '')
print(det, 'de', len(M)); sys.exit(det != len(M))
