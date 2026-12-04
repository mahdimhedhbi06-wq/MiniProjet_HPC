"""Agrege results/bench_rle.csv : moyenne des lancements independants, min-max, speedup, efficacite."""
import csv, statistics as st, pathlib

RACINE = pathlib.Path(__file__).resolve().parent.parent
LIGNES = list(csv.DictReader(open(RACINE / "results" / "bench_rle.csv")))


def serie(lettre, **filtre):
    """Valeurs de comp_moy / decomp_moy sur les lancements de l'experience 'lettre'."""
    sel = [r for r in LIGNES if r["experience"].rstrip("0123456789") == lettre
           and all(r[k] == str(v) for k, v in filtre.items())]
    return ([float(r["comp_moy"]) for r in sel], [float(r["decomp_moy"]) for r in sel],
            [float(r["comp_sd"]) for r in sel], sel)


def resume(valeurs):
    return st.mean(valeurs), min(valeurs), max(valeurs)


def tableau_A():
    """Passage a l'echelle : {(version, p): dict}."""
    sc, sd, _, _ = serie("A", version="seq")
    ts_c, ts_d = st.mean(sc), st.mean(sd)
    sortie = {("seq", 1): dict(c=resume(sc), d=resume(sd), Sc=1.0, Sd=1.0, Ec=1.0, Ed=1.0)}
    for ver, ps in (("openmp", (1, 2, 4, 8, 16)), ("mpi", (1, 2, 4, 8))):
        for p in ps:
            c, d, _, _ = serie("A", version=ver, p=p)
            mc, md = st.mean(c), st.mean(d)
            sortie[(ver, p)] = dict(c=resume(c), d=resume(d), Sc=ts_c / mc, Sd=ts_d / md,
                                    Ec=ts_c / mc / p, Ed=ts_d / md / p)
    return sortie


if __name__ == "__main__":
    A = tableau_A()
    for (v, p), x in A.items():
        print(f"A {v:6s} p={p:2d} comp {x['c'][0]*1e3:6.2f} ms [{x['c'][1]*1e3:5.2f}-{x['c'][2]*1e3:5.2f}] "
              f"S={x['Sc']:.2f} E={x['Ec']:.2f} | decomp {x['d'][0]*1e3:6.2f} ms S={x['Sd']:.2f} E={x['Ed']:.2f}")
    print("\nB ordonnancement (8 threads), moyenne des 5 lancements [min-max]")
    for b in (1, 16):
        for s in ("static", "dynamic", "guided"):
            c, _, _, _ = serie("B", ordonnancement=s, bloc=b)
            m, lo, hi = resume(c)
            print(f"  bloc {b:2d} {s:8s} {m*1e3:5.2f} ms [{lo*1e3:5.2f}-{hi*1e3:5.2f}]")
    print("\nC taille de bloc (8 threads static) : temps moyen des 5 lancements [min-max], taille, perte")
    for b in (1, 2, 4, 16, 64, 256, 1024):
        c, _, _, sel = serie("C", bloc=b)
        m, lo, hi = resume(c)
        print(f"  bloc {b:4d} {m*1e3:5.2f} ms [{lo*1e3:5.2f}-{hi*1e3:5.2f}] taille {sel[0]['taille_comp']} perte {sel[0]['perte_pct']} %")
    print("\nE coeurs P / E (threads epingles)")
    for ver, sched in (("openmp-4P", "static"), ("openmp-4E", "static"), ("openmp-4P4E", "static"), ("openmp-4P4E", "dynamic")):
        c, _, _, _ = serie("E", version=ver, ordonnancement=sched)
        m, lo, hi = resume(c)
        print(f"  {ver:12s} {sched:8s} {m*1e3:5.2f} ms [{lo*1e3:5.2f}-{hi*1e3:5.2f}]")
    print("\nD taille du probleme (1 lancement, 10 executions)")
    for n in (512, 1024, 2048, 4096, 8192):
        vals = {}
        for r in LIGNES:
            if r["experience"] == "D" and int(r["largeur"]) == n:
                vals[r["version"]] = float(r["comp_moy"])
        print(f"  {n:5d} seq {vals['seq']*1e3:7.3f} omp {vals['openmp']*1e3:7.3f} (S={vals['seq']/vals['openmp']:.2f}) "
              f"mpi {vals['mpi']*1e3:7.3f} (S={vals['seq']/vals['mpi']:.2f}) ms")
