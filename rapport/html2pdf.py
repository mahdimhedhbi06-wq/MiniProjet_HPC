#!/usr/bin/env python3
"""Convertit une page HTML en PDF avec Firefox (mode headless + protocole Marionette).
Aucune dependance Python externe.

Usage : python3 rapport/html2pdf.py rapport/rapport.html rapport/rapport.pdf
"""
import base64, json, os, pathlib, shutil, socket, subprocess, sys, tempfile, time

PORT = 2828


class Marionette:
    def __init__(self, port):
        self.sock = socket.create_connection(("127.0.0.1", port), timeout=60)
        self.n = 0
        self._recv()                       # message d'accueil du serveur

    def _recv(self):
        tete = b""
        while not tete.endswith(b":"):
            tete += self.sock.recv(1)
        taille = int(tete[:-1])
        donnees = b""
        while len(donnees) < taille:
            donnees += self.sock.recv(taille - len(donnees))
        return json.loads(donnees)

    def cmd(self, nom, params=None):
        self.n += 1
        msg = json.dumps([0, self.n, nom, params or {}]).encode()
        self.sock.sendall(str(len(msg)).encode() + b":" + msg)
        while True:
            rep = self._recv()
            if rep[0] == 1 and rep[1] == self.n:
                if rep[2]:
                    raise RuntimeError(f"{nom} : {rep[2]}")
                return rep[3]


def main(src, dst):
    src = pathlib.Path(src).resolve()
    dst = pathlib.Path(dst).resolve()
    # Firefox (snap) ne lit que les dossiers visibles du dossier personnel.
    profil = pathlib.Path.home() / "snap" / "firefox" / "common" / "profil-rapport"
    shutil.rmtree(profil, ignore_errors=True)
    profil.mkdir(parents=True)
    proc = subprocess.Popen(
        ["firefox", "--headless", "--marionette", "--no-remote", "--profile", str(profil)],
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    try:
        for _ in range(100):
            try:
                m = Marionette(PORT)
                break
            except OSError:
                time.sleep(0.3)
        else:
            raise SystemExit("Firefox n'a pas demarre")
        m.cmd("WebDriver:NewSession", {"capabilities": {}})
        m.cmd("WebDriver:Navigate", {"url": src.as_uri()})
        time.sleep(1.0)                    # laisse finir le rendu des images SVG
        res = m.cmd("WebDriver:Print", {
            "background": True,
            "page": {"width": 21.0, "height": 29.7},
            "margin": {"top": 1.4, "bottom": 1.4, "left": 1.6, "right": 1.6},
            "shrinkToFit": False,
        })
        dst.write_bytes(base64.b64decode(res["value"]))
        try:
            m.cmd("Marionette:Quit")
        except Exception:
            pass
    finally:
        proc.terminate()
        try:
            proc.wait(10)
        except subprocess.TimeoutExpired:
            proc.kill()
        shutil.rmtree(profil, ignore_errors=True)
    print(f"PDF ecrit : {dst} ({dst.stat().st_size} octets)")


if __name__ == "__main__":
    if len(sys.argv) != 3:
        raise SystemExit(__doc__)
    main(sys.argv[1], sys.argv[2])
