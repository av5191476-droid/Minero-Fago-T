#!/usr/bin/env python3
"""Estación de tierra de la sonda Fago T. Solo usa la biblioteca estándar.

  estacion.py orden  --salida ordenes.bin [--contador N] INSTANTE ORDEN [args] [, INSTANTE ORDEN ...]
  estacion.py lee    telemetria.bin [--csv estado.csv]
  estacion.py autoprueba

Órdenes: nada | arma | modo NOMBRE | recupera | aborta | param NOMBRE VALOR | diferida SEGUNDO modo NOMBRE
La clave se lee de FAGO_CLAVE (64 dígitos hex). Sin ella usa la de ensayo, que solo abre el simulador."""
import csv, hashlib, hmac, os, struct, subprocess, sys, tempfile
SCID, APID_ORDEN = 0x1F4, 0x181
MODOS = ['SEGURO','CRUCERO','DESCENSO','AGARRE','PERFORA','SALTO','ABORTO','COMPLETA']
BROCA = ['ESPERA','PERFORA','RETROCEDE','EXTRAE','SEGURO']
PARAM = ['vel_desc','vel_contacto','agarre_min','margen_agarre','par_max','prof_fin','desliz_max','broca_max_c','carga_pausa','carga_reanuda','carga_seguro','meta_kg','salto_m','inclina_max','vlat_max']
EVENTO = {1:'arranque',2:'reinicio',3:'modo',4:'orden aceptada',5:'orden rechazada',6:'sensor',7:'aborto',8:'agarre firme (N)',9:'agarre insuficiente (N)',10:'pozo terminado (mm)',11:'atasco',12:'pie resbala (mm)',13:'energía',14:'calefactor de reserva',15:'temperatura fuera de límite',16:'bodega llena (kg)'}
def clave():
    h = os.environ.get('FAGO_CLAVE')
    return bytes.fromhex(h) if h else b'CLAVE-DE-ENSAYO-NO-USAR-EN-VUELO'
def crc16(d):
    c = 0xFFFF
    for x in d:
        c ^= x << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c
def trama_tc(contador, op, datos=b''):
    cuerpo = struct.pack('>IB', contador, op) + datos
    cab = struct.pack('>HHH', 0x1800 | APID_ORDEN, 0xC000 | (contador & 0xFF), len(cuerpo) + 16 - 1)
    paq = cab + cuerpo; paq += hmac.new(clave(), paq, hashlib.sha256).digest()[:16]
    t = struct.pack('>HHB', 0x2000 | SCID, len(paq) + 7 - 1, 0) + paq
    return t + struct.pack('>H', crc16(t))
def codifica(a):
    n = a[0]
    if n == 'nada': return 1, b''
    if n == 'modo': return 2, bytes([MODOS.index(a[1].upper())])
    if n == 'param': return 3, struct.pack('>Bf', PARAM.index(a[1]), float(a[2]))
    if n == 'arma': return 4, b''
    if n == 'recupera': return 5, b''
    if n == 'aborta': return 6, b''
    if n == 'diferida':
        op, d = codifica(a[2:]); return 7, struct.pack('>IB', int(a[1]), op) + d
    raise SystemExit(f'orden desconocida: {n}')
def paquetes(flujo):
    """Reensambla paquetes que cruzan tramas. Ante CRC malo o hueco, espera al siguiente inicio."""
    buf, sinc, prev, malas = b'', False, None, 0
    for i in range(0, len(flujo) - 255, 256):
        t = flujo[i:i+256]
        if crc16(t) != 0: malas += 1; sinc = False; buf = b''; continue
        c, fhp, d = t[3], struct.unpack('>H', t[4:6])[0] & 0x7FF, t[6:254]
        if prev is not None and c != (prev + 1) & 255: sinc = False; buf = b''
        prev = c
        if not sinc:
            if fhp == 0x7FF: continue
            d = d[fhp:]; sinc = True
        buf += d
        while len(buf) >= 6:
            ap, sec, l = struct.unpack('>HHH', buf[:6])
            if len(buf) < l + 7: break
            if ap & 0x7FF != 0x7FF: yield ap & 0x7FF, sec & 0x3FFF, buf[6:l+7]
            buf = buf[l+7:]
    if malas: print(f'{malas} tramas con CRC malo descartadas', file=sys.stderr)
F = '>IBBBBihHHHHHHHhHHHBB10h'
def estado(d):
    v = struct.unpack(F, d); k = ['t','modo','broca','pozos','abortos','alt_m','vz_ms','inclina_grados','carga','genera_W','agarre_N','empuje_N','par_Nm','prof_m','avance','mineral_kg','ord_ok','ord_mal','calef_A','calef_B']
    e = dict(zip(k, v)); e['modo'] = MODOS[e['modo']]; e['broca'] = BROCA[e['broca']]
    for c, f in dict(alt_m=1e3, vz_ms=1e3, inclina_grados=100, carga=1e3, agarre_N=10, empuje_N=10, par_Nm=100, prof_m=1e3, avance=1e3, mineral_kg=10).items(): e[c] /= f
    for i, x in enumerate(v[20:]): e[f'T{i}'] = x / 10
    return e
def lee(archivo, salida=None, callado=False):
    es, ev = [], []
    for ap, _, d in paquetes(open(archivo, 'rb').read()):
        if ap == 0x101: es.append(estado(d))
        elif ap == 0x102: ev.append(struct.unpack('>IiB', d))
    if not callado:
        for t, x, i in ev: print(f'{t:>8} s  {EVENTO.get(i, i)}: {MODOS[x] if i in (2, 3) else x}')
        print(f'{len(es)} estados, {len(ev)} eventos. Último:', {k: es[-1][k] for k in ('t','modo','mineral_kg','pozos','carga')})
    if salida and es:
        with open(salida, 'w', newline='') as f: w = csv.DictWriter(f, es[0]); w.writeheader(); w.writerows(es)
    return es, ev
def ordenes(args, salida, contador):
    with open(salida, 'wb') as f:
        for g in ' '.join(args).split(','):
            a = g.split(); op, d = codifica(a[1:]); t = trama_tc(contador, op, d); contador += 1
            f.write(struct.pack('>IH', int(a[0]), len(t)) + t)
def autoprueba():
    """Python manda, el software de vuelo en C obedece, Python lee la telemetría."""
    d = tempfile.mkdtemp(); o, t = d + '/o.bin', d + '/t.bin'
    ordenes('1010 param meta_kg 60 , 1020 modo descenso , 1030 arma , 1035 modo descenso'.split(), o, 1)
    subprocess.run(['./sonda', '--ordenes', o, '--tm', t], check=True, stdout=subprocess.DEVNULL)
    es, ev = lee(t, callado=True); u = es[-1]; ids = [i for _, _, i in ev]
    P = [('la orden sin armar se rechaza y las otras tres entran', u['ord_ok'] == 3 and u['ord_mal'] == 1),
         ('la misión termina con la meta de 60 kg cambiada desde tierra', u['modo'] == 'COMPLETA' and 60 <= u['mineral_kg'] < 110),
         ('no se pierde ningún estado', all(b['t'] - a['t'] in (9, 10, 11) for a, b in zip(es, es[1:]))),
         ('llegan los eventos de agarre, pozo y bodega llena', {8, 10, 16} <= set(ids))]
    b = bytearray(open(t, 'rb').read()); b[256*40+100] ^= 4; open(t, 'wb').write(b); e2, _ = lee(t, callado=True)
    P.append(('con una trama dañada se pierde poco y se resincroniza', 0 < len(es) - len(e2) < 12 and e2[-1] == u))
    for q, r in P: print('ok ' if r else 'MAL', q)
    return all(r for _, r in P)
if __name__ == '__main__':
    a = sys.argv[1:]
    def opc(n, d=None):
        if n in a: i = a.index(n); v = a[i+1]; del a[i:i+2]; return v
        return d
    if a[:1] == ['orden']: s, c = opc('--salida', 'ordenes.bin'), int(opc('--contador', '1')); ordenes(a[1:], s, c)
    elif a[:1] == ['lee']: s = opc('--csv'); lee(a[1], s)
    elif a[:1] == ['autoprueba']: sys.exit(0 if autoprueba() else 1)
    else: print(__doc__)
