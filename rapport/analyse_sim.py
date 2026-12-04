"""Agrege results/bench_sim.csv (5 lancements par configuration)."""
import csv, statistics as st, pathlib

RACINE = pathlib.Path(__file__).resolve().parent.parent
LIGNES = list(csv.DictReader(open(RACINE / "results" / "bench_sim.csv")))


def valeurs(prefixe, champ, **filtre):
    sel = [r for r in LIGNES if r["experience"].rsplit("_", 1)[0] == prefixe
           and all(r[k] == str(v) for k, v in filtre.items())]
    return [float(r[champ]) for r in sel]


def resume(v):
    return st.mean(v), min(v), max(v)


if __name__ == "__main__":
    print("== S1 perf : moyenne des 5 lancements [min-max] ==")
    ref = {c: st.mean(valeurs("S1", c, version="seq")) for c in ("t_sim", "t_img", "t_total")}
    print(f"seq   sim {ref['t_sim']*1e3:7.1f} ms | img {ref['t_img']:.3f} s | total {ref['t_total']:.3f} s")
    for ver, ps in (("openmp", (1, 2, 4, 8, 16)), ("mpi", (1, 2, 4, 8))):
        for p in ps:
            s = valeurs("S1", "t_sim", version=ver, p=p); i = valeurs("S1", "t_img", version=ver, p=p)
            t = valeurs("S1", "t_total", version=ver, p=p)
            ms, mi, mt = st.mean(s), st.mean(i), st.mean(t)
            print(f"{ver:6s} p={p:2d} sim {ms*1e3:7.1f} ms (S={ref['t_sim']/ms:4.2f}) | img {mi:.3f} s [{min(i):.3f}-{max(i):.3f}] S={ref['t_img']/mi:5.2f} E={ref['t_img']/mi/p:4.2f} | total {mt:.3f} s S={ref['t_total']/mt:5.2f}")
    print("\n== S2 ordonnancement des captures (8 threads) ==")
    for sch, chunk in (("static", 0), ("static", 1), ("dynamic", 0), ("dynamic", 8), ("guided", 0)):
        i = valeurs("S2", "t_img", ordonnancement=sch, chunk=chunk)
        m, lo, hi = resume(i)
        print(f"{sch:8s} chunk={chunk} img {m:.3f} s [{lo:.3f}-{hi:.3f}] S={ref['t_img']/m:.2f}")
    print("\n== S3 grande instance (simulation seule) ==")
    rg = st.mean(valeurs("S3", "t_sim", version="seq"))
    print(f"seq {rg:.3f} s [{min(valeurs('S3','t_sim',version='seq')):.3f}-{max(valeurs('S3','t_sim',version='seq')):.3f}]")
    for ver, ps in (("openmp", (1, 2, 4, 8)), ("mpi", (2, 4, 8))):
        for p in ps:
            s = valeurs("S3", "t_sim", version=ver, p=p)
            m, lo, hi = resume(s)
            print(f"{ver:6s} p={p} {m:.3f} s [{lo:.3f}-{hi:.3f}] S={rg/m:.2f}")
    print("\n== S4 coeurs 4P+4E epingles : captures ==")
    for sch in ("static", "dynamic"):
        i = valeurs("S4", "t_img", ordonnancement=sch)
        m, lo, hi = resume(i)
        print(f"{sch:8s} img {m:.3f} s [{lo:.3f}-{hi:.3f}]")
