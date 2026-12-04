#!/usr/bin/env python3
"""Interface graphique (tkinter) pour lancer les tests du projet.

    python3 tests/gui_tests.py                 fenetre interactive
    python3 tests/gui_tests.py --cli           sans fenetre : lance tout, affiche un resume
    python3 tests/gui_tests.py --cli unit asan-mpi   seulement certaines suites
    python3 tests/gui_tests.py --autorun       fenetre qui lance tout et se ferme a la fin

Prerequis : python3-tk (sudo apt install python3-tk).
Chaque suite est une commande ; elle est reussie si son code retour est 0.
"""
import os
import queue
import re
import subprocess
import sys
import threading
import time

RACINE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

# (identifiant, groupe, libelle, commande)
SUITES = [
    ("unit",        "Fonctionnel", "Tests unitaires (simulation, RLE, OpenMP = séquentiel)", ["make", "-s", "test"]),
    ("mpi",         "Fonctionnel", "Tests MPI (RLE + simulation, 1 à 8 processus)",           ["make", "-s", "test-mpi"]),
    ("asan-unit",   "AddressSanitizer + UBSan", "Tests unitaires",                            ["bash", "tests/test_asan.sh", "unit"]),
    ("asan-omp",    "AddressSanitizer + UBSan", "OpenMP (1 à 8 threads)",                     ["bash", "tests/test_asan.sh", "omp"]),
    ("asan-mpi",    "AddressSanitizer + UBSan", "MPI (1 à 8 processus)",                      ["bash", "tests/test_asan.sh", "mpi"]),
    ("vg-seq",      "Valgrind", "Séquentiel",                                                 ["bash", "tests/test_valgrind.sh", "seq"]),
    ("vg-omp",      "Valgrind", "OpenMP",                                                     ["bash", "tests/test_valgrind.sh", "omp"]),
    ("vg-mpi",      "Valgrind", "MPI",                                                        ["bash", "tests/test_valgrind.sh", "mpi"]),
]

RE_BILAN = re.compile(r"(\d+) (?:verifications|executions), (\d+) echec")


def environnement():
    env = dict(os.environ)
    env["PATH"] = os.path.expanduser("~/.local/bin") + os.pathsep + env.get("PATH", "")
    return env


def executer(suite, ligne_cb=None):
    """Lance une suite. Retourne dict(code, total, echecs, duree, sortie)."""
    t0 = time.time()
    sortie = []
    try:
        p = subprocess.Popen(suite[3], cwd=RACINE, env=environnement(), stdout=subprocess.PIPE,
                             stderr=subprocess.STDOUT, text=True, errors="replace")
        for ligne in p.stdout:
            sortie.append(ligne)
            if ligne_cb:
                ligne_cb(ligne.rstrip("\n"))
        code = p.wait()
    except OSError as e:
        sortie.append(f"Impossible de lancer la commande : {e}\n")
        code = 127
    texte = "".join(sortie)
    bilans = RE_BILAN.findall(texte)
    return {"code": code, "total": sum(int(a) for a, _ in bilans),
            "echecs": sum(int(b) for _, b in bilans), "duree": time.time() - t0, "sortie": texte}


def statut(r):
    if r["code"] == 77:
        return "ignoré"
    return "réussi" if r["code"] == 0 and r["echecs"] == 0 else "échec"


def mode_cli(ids):
    choisies = [s for s in SUITES if not ids or s[0] in ids]
    if not choisies:
        print("Suites connues :", ", ".join(s[0] for s in SUITES))
        return 2
    mauvais = 0
    for s in choisies:
        r = executer(s)
        st = statut(r)
        mauvais += st == "échec"
        print(f"{st:8} {s[0]:10} {s[2]}  [{r['total']} tests, {r['echecs']} échec(s), {r['duree']:.1f} s]")
        if st == "échec":
            print("".join("    " + l for l in r["sortie"].splitlines(True)[-25:]))
    print(f"\n{len(choisies)} suites, {mauvais} en échec")
    return 1 if mauvais else 0


def mode_gui(autorun):
    import tkinter as tk
    from tkinter import ttk

    racine = tk.Tk()
    racine.title("Tests - Mini-projet HPC")
    racine.geometry("1050x650")
    resultats = {}
    etat = {"en_cours": False}
    file_ev = queue.Queue()

    haut = ttk.Frame(racine, padding=8); haut.pack(fill="x")
    btn_tout = ttk.Button(haut, text="Tout lancer"); btn_tout.pack(side="left")
    btn_sel = ttk.Button(haut, text="Lancer la sélection"); btn_sel.pack(side="left", padx=6)
    resume = tk.Label(haut, text="Prêt.", font=("TkDefaultFont", 13, "bold"), anchor="w")
    resume.pack(side="left", padx=12)
    barre = ttk.Progressbar(racine, maximum=len(SUITES)); barre.pack(fill="x", padx=8)

    corps = ttk.PanedWindow(racine, orient="horizontal"); corps.pack(fill="both", expand=True, padx=8, pady=8)
    arbre = ttk.Treeview(corps, columns=("etat", "info"), selectmode="extended", height=14)
    arbre.heading("#0", text="Suite"); arbre.heading("etat", text="État"); arbre.heading("info", text="Détail")
    arbre.column("#0", width=330); arbre.column("etat", width=70, anchor="center"); arbre.column("info", width=130)
    arbre.tag_configure("ok", foreground="#1a7f37"); arbre.tag_configure("ko", foreground="#cf222e")
    arbre.tag_configure("ign", foreground="#9a6700"); arbre.tag_configure("run", foreground="#0550ae")
    arbre.tag_configure("groupe", font=("TkDefaultFont", 10, "bold"))
    corps.add(arbre, weight=1)
    journal = tk.Text(corps, wrap="word", font=("TkFixedFont", 9)); corps.add(journal, weight=2)
    journal.tag_configure("ok", foreground="#1a7f37"); journal.tag_configure("ko", foreground="#cf222e", font=("TkFixedFont", 9, "bold"))
    journal.tag_configure("titre", foreground="#0550ae", font=("TkFixedFont", 9, "bold"))

    groupe = None
    for sid, g, lib, _ in SUITES:
        if g != groupe:
            groupe = g
            arbre.insert("", "end", iid="g:" + g, text=g, open=True, tags=("groupe",))
        arbre.insert("g:" + g, "end", iid=sid, text=lib, values=("○", ""))
    arbre.selection_set([s[0] for s in SUITES])

    def ecrire(texte, tag=None):
        journal.insert("end", texte + "\n", tag or ())
        journal.see("end")

    def tag_ligne(l):
        return "ko" if l.startswith("ECHEC") else "ok" if l.startswith("OK") else None

    def travail(suites):
        for i, s in enumerate(suites):
            file_ev.put(("debut", s))
            r = executer(s, lambda l: file_ev.put(("ligne", l)))
            file_ev.put(("fin", s, r, i + 1))
        file_ev.put(("tout", suites))

    def lancer(suites):
        if etat["en_cours"] or not suites:
            return
        etat["en_cours"] = True
        btn_tout.state(["disabled"]); btn_sel.state(["disabled"])
        journal.delete("1.0", "end"); barre["value"] = 0
        for s in suites:
            arbre.item(s[0], values=("○", ""), tags=())
        threading.Thread(target=travail, args=(suites,), daemon=True).start()

    def pompe():
        try:
            while True:
                ev = file_ev.get_nowait()
                if ev[0] == "debut":
                    arbre.item(ev[1][0], values=("...", "en cours"), tags=("run",))
                    ecrire("=== " + ev[1][2] + " ===", "titre")
                elif ev[0] == "ligne":
                    ecrire(ev[1], tag_ligne(ev[1]))
                elif ev[0] == "fin":
                    s, r = ev[1], ev[2]
                    resultats[s[0]] = r
                    st = statut(r)
                    arbre.item(s[0], tags=({"réussi": "ok", "échec": "ko", "ignoré": "ign"}[st],),
                               values=({"réussi": "OK", "échec": "ECHEC", "ignoré": "ignoré"}[st],
                                       f"{r['total']} tests, {r['duree']:.1f} s" if st != "ignoré" else "valgrind absent"))
                    barre["value"] = ev[3]
                else:
                    suites = ev[1]
                    etat["en_cours"] = False
                    btn_tout.state(["!disabled"]); btn_sel.state(["!disabled"])
                    mauvais = [s for s in suites if statut(resultats[s[0]]) == "échec"]
                    total = sum(resultats[s[0]]["total"] for s in suites)
                    if mauvais:
                        resume.config(text=f"{len(mauvais)} suite(s) en échec sur {len(suites)}", fg="#cf222e")
                    else:
                        resume.config(text=f"Tout est réussi : {len(suites)} suites, {total} tests", fg="#1a7f37")
                    if autorun:
                        print(resume.cget("text"), flush=True)
                        racine.after(100, racine.destroy)
                        etat["code"] = 1 if mauvais else 0
        except queue.Empty:
            pass
        racine.after(80, pompe)

    def afficher(_):
        sel = arbre.selection()
        if etat["en_cours"] or len(sel) != 1 or sel[0] not in resultats:
            return
        journal.delete("1.0", "end"); ecrire("=== " + sel[0] + " ===", "titre")
        for l in resultats[sel[0]]["sortie"].splitlines():
            ecrire(l, tag_ligne(l))

    arbre.bind("<<TreeviewSelect>>", afficher)
    btn_tout.config(command=lambda: lancer(list(SUITES)))
    btn_sel.config(command=lambda: lancer([s for s in SUITES if s[0] in arbre.selection()]))
    racine.after(80, pompe)
    if autorun:
        racine.after(300, lambda: lancer(list(SUITES)))
    racine.mainloop()
    return etat.get("code", 0)


if __name__ == "__main__":
    args = sys.argv[1:]
    if args and args[0] == "--cli":
        sys.exit(mode_cli(args[1:]))
    sys.exit(mode_gui("--autorun" in args))
