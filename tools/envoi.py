# SPDX-License-Identifier: MPL-2.0
"""Les messages USB qui envoient des samples et un projet a la FM-1, au format FM1_USB_SEND de l'emulateur.
envoi.py ENTREE SORTIE [--debut MS] [--pas MS] [--fin N] [--faux-crc]
ENTREE : un fichier enregistre par la page (SQP1 : projet et samples), une banque (SQB1) ou un projet seul (SQT).
Ecrit l'heure de la fin, puis une ligne par fichier : ce que la FM-1 repond quand elle a tout garde.
La page fait la meme chose par Web MIDI."""
import argparse, struct, sys, zlib


def contenu(o):
    """les fichiers a envoyer : (numero sur la FM-1, octets) ; les samples d'abord"""
    p = b""
    if o[:4] == b"SQP1" and len(o) > 8:
        n = struct.unpack_from("<I", o, 4)[0]
        p, o = o[8:8 + n], o[8 + n:]
    elif o[:3] == b"SQT":
        p, o = o, b""
    r = ([(0, o)] if o[:4] == b"SQB1" and len(o) > 4 else []) + ([(1, p)] if p[:3] == b"SQT" else [])
    if not r:
        raise SystemExit("ce fichier ne vient pas de la page SINETEK")
    return r


def trame(cmd, corps):
    m = bytes([0, 0x59, cmd, len(corps) & 255, len(corps) >> 8, 0]) + corps + bytes([~sum(corps) & 255])
    acc = nb = 0
    out = bytearray([0xF0])
    for b in m:
        acc |= b << nb
        nb += 8
        while nb >= 7:
            out.append(acc & 127)
            acc >>= 7
            nb -= 7
    if nb:
        out.append(acc & 127)
    out.append(0xF7)
    return bytes(out)


def main():
    p = argparse.ArgumentParser()
    p.add_argument("entree"), p.add_argument("sortie")
    p.add_argument("--debut", type=int, default=1500)
    p.add_argument("--pas", type=int, default=30)
    p.add_argument("--fin", type=int, default=0, help="n'envoyer que N morceaux, sans conclure")
    p.add_argument("--faux-crc", action="store_true")
    a = p.parse_args()
    t, repond = [trame(0x60, b"")], []
    for i, b in contenu(open(a.entree, "rb").read()):
        crc = zlib.crc32(b) ^ (1 if a.faux_crc else 0)
        t += [trame(0x61, struct.pack("<BH", 0, i)), trame(0x61, struct.pack("<BHII", 3, i, len(b), crc))]
        m = [trame(0x61, struct.pack("<BHI", 4, i, o) + b[o:o + 512]) for o in range(0, len(b), 512)]
        t += m[:a.fin] if a.fin else m + [trame(0x61, struct.pack("<BH", 5, i)), trame(0x61, struct.pack("<BH", 2, i))]
        repond.append(trame(0x61, struct.pack("<BBHII", 2, 0, i, len(b), crc)).hex(" "))
    with open(a.sortie, "w", encoding="ascii") as f:
        f.write(";".join(f"{a.debut + i * a.pas}:{x.hex().upper()}" for i, x in enumerate(t)))
    print(a.debut + len(t) * a.pas)
    print("\n".join(repond))


main()
