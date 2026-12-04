#!/usr/bin/env python3
"""Genere rapport/rapport.html puis rapport/rapport.pdf a partir de results/*.csv.

Tous les chiffres du rapport viennent des fichiers CSV : relancez
    bash scripts/bench_rle.sh && python3 rapport/generer_rapport.py
pour mettre le rapport a jour apres de nouvelles mesures.
Necessite : python3, gnuplot, firefox (voir rapport/html2pdf.py).
"""
import csv, pathlib, statistics as st, subprocess, sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import analyse                                   # noqa: E402
from analyse import resume, serie                # noqa: E402

RACINE = analyse.RACINE
DOSSIER = RACINE / "rapport"
FIG = DOSSIER / "figures"
FIG.mkdir(exist_ok=True)

BLEU, ORANGE, VERT, GRIS = "#1f5fa8", "#d9731a", "#2e8b57", "#777777"


def fr(x, nd=2):
    """Nombre au format francais (virgule decimale)."""
    return f"{x:.{nd}f}".replace(".", ",")


def ms(x, nd=2):
    return fr(x * 1e3, nd)


# ------------------------------------------------------------------ donnees
A = analyse.tableau_A()
T_SEQ_C = A[("seq", 1)]["c"][0]
T_SEQ_D = A[("seq", 1)]["d"][0]

sim = list(csv.DictReader(open(RACINE / "results" / "bench_sim_seq.csv")))
t_sim = [float(r["temps_s"]) for r in sim]
SIM_MOY, SIM_SD = st.mean(t_sim), st.stdev(t_sim)
SIM_IT, SIM_AR, SIM_BL, SIM_EN = (sim[0][k] for k in ("iterations", "arrives", "bloques", "en_route"))

c_stat, _, _, _ = serie("B", ordonnancement="static", bloc=16)
c_dyn, _, _, _ = serie("B", ordonnancement="dynamic", bloc=16)
c_gui, _, _, _ = serie("B", ordonnancement="guided", bloc=16)
c_stat1, _, _, _ = serie("B", ordonnancement="static", bloc=1)
c_dyn1, _, _, _ = serie("B", ordonnancement="dynamic", bloc=1)
c_gui1, _, _, _ = serie("B", ordonnancement="guided", bloc=1)
B_STAT, B_DYN, B_GUI = (st.mean(x) for x in (c_stat, c_dyn, c_gui))
S_DYN = T_SEQ_C / B_DYN

e4p, _, _, _ = serie("E", version="openmp-4P", ordonnancement="static")
e4e, _, _, _ = serie("E", version="openmp-4E", ordonnancement="static")
emix_s, _, _, _ = serie("E", version="openmp-4P4E", ordonnancement="static")
emix_d, _, _, _ = serie("E", version="openmp-4P4E", ordonnancement="dynamic")
E4P, E4E, EMIX_S, EMIX_D = (st.mean(x) for x in (e4p, e4e, emix_s, emix_d))

BLOCS = (1, 2, 4, 16, 64, 256, 1024)
cblocs = {}
for b in BLOCS:
    c, _, _, sel = serie("C", bloc=b)
    cblocs[b] = (*resume(c), float(sel[0]["perte_pct"]), int(sel[0]["taille_comp"]))  # (moy, min, max, perte %, octets)

D = {}
for r in analyse.LIGNES:
    if r["experience"] == "D":
        D.setdefault(int(r["largeur"]), {})[r["version"]] = float(r["comp_moy"])

TAILLE_COMP = int(next(r for r in analyse.LIGNES if r["experience"] == "A1" and r["version"] == "seq")["taille_comp"])
TAUX = 4096 * 4096 / TAILLE_COMP
NB_CONFIGS = sum(1 for r in analyse.LIGNES if r["verifie"] == "oui")
NB_ECHECS = sum(1 for r in analyse.LIGNES if r["verifie"] != "oui")
assert NB_ECHECS == 0, "des mesures ont echoue la verification : rapport non genere"

a8 = A[("openmp", 8)]
m8 = A[("mpi", 8)]
f_seq = (1 / a8["Sc"] - 1 / 8) / (1 - 1 / 8)       # fraction sequentielle apparente (Amdahl), p=8

import re                                    # noqa: E402
import analyse_sim as asim                       # noqa: E402

# ---- simulation + images (results/bench_sim.csv)
REF = {c: st.mean(asim.valeurs("S1", c, version="seq")) for c in ("t_sim", "t_img", "t_total")}


def s1(ver, p):
    sim = asim.valeurs("S1", "t_sim", version=ver, p=p)
    img = asim.valeurs("S1", "t_img", version=ver, p=p)
    tot = asim.valeurs("S1", "t_total", version=ver, p=p)
    ms_, mi_, mt_ = st.mean(sim), st.mean(img), st.mean(tot)
    return dict(sim=ms_, Ssim=REF["t_sim"] / ms_, img=mi_, lo=min(img), hi=max(img),
                Simg=REF["t_img"] / mi_, Eimg=REF["t_img"] / mi_ / p, tot=mt_, Stot=REF["t_total"] / mt_)


S1 = {("seq", 1): dict(sim=REF["t_sim"], Ssim=1.0, img=REF["t_img"], lo=min(asim.valeurs("S1", "t_img", version="seq")),
                       hi=max(asim.valeurs("S1", "t_img", version="seq")), Simg=1.0, Eimg=1.0,
                       tot=REF["t_total"], Stot=1.0)}
for _v, _ps in (("openmp", (1, 2, 4, 8, 16)), ("mpi", (1, 2, 4, 8))):
    for _p in _ps:
        S1[(_v, _p)] = s1(_v, _p)

S2 = {}
for _sch, _ch in (("static", 0), ("static", 1), ("dynamic", 0), ("dynamic", 8), ("guided", 0)):
    S2[(_sch, _ch)] = st.mean(asim.valeurs("S2", "t_img", ordonnancement=_sch, chunk=_ch))

REF_G = st.mean(asim.valeurs("S3", "t_sim", version="seq"))
S3 = {}
for _v, _ps in (("openmp", (1, 2, 4, 8)), ("mpi", (2, 4, 8))):
    for _p in _ps:
        _x = asim.valeurs("S3", "t_sim", version=_v, p=_p)
        S3[(_v, _p)] = (st.mean(_x), REF_G / st.mean(_x), min(_x), max(_x))

S4_STAT = st.mean(asim.valeurs("S4", "t_img", ordonnancement="static"))
S4_DYN = st.mean(asim.valeurs("S4", "t_img", ordonnancement="dynamic"))

S5 = {}
for _p, _t in ((8, 1), (8, 2), (8, 4), (16, 1), (16, 2)):
    _tot = asim.valeurs("S5", "t_total", version=f"openmp-sim{_t}", p=_p)
    _sim = asim.valeurs("S5", "t_sim", version=f"openmp-sim{_t}", p=_p)
    _img = asim.valeurs("S5", "t_img", version=f"openmp-sim{_t}", p=_p)
    S5[(_p, _t)] = dict(sim=st.mean(_sim), img=st.mean(_img), tot=st.mean(_tot), lo=min(_tot), hi=max(_tot),
                        S=REF["t_total"] / st.mean(_tot))

NB_CONFIGS_SIM = sum(1 for r in asim.LIGNES if r["identique"] == "oui")
assert all(r["identique"] == "oui" for r in asim.LIGNES), "une execution differe du sequentiel"

# ---- profil des phases (results/profil_phases.txt)
_txt = (RACINE / "results" / "profil_phases.txt").read_text()
_blocs = _txt.split("data/")[1:]
PROFIL = []
for _b in _blocs:
    _v = {k: float(re.search(k + r"\s+([0-9.]+) %", _b).group(1)) for k in ("compter", "proposition", "validation", "mise a jour")}
    PROFIL.append(_v)
PROF_PERF, PROF_GRAND = PROFIL
P_PAR = PROF_GRAND["proposition"] / 100                 # part parallelisable (grande instance)
AMDAHL_MAX = 1 / (1 - P_PAR)

# ------------------------------------------------------------------ graphiques
GP_STYLE = f"""
set terminal svg size 430,300 enhanced font 'Arial,11' background '#ffffff'
set encoding utf8
set border lw 1 lc rgb '#555555'
set tics textcolor rgb '#333333'
set grid ytics lc rgb '#dddddd' lw 1
set key textcolor rgb '#333333'
"""


def gnuplot(nom, script):
    sortie = subprocess.run(["gnuplot"], input=GP_STYLE + f"set output '{FIG / nom}.svg'\n" + script,
                            text=True, capture_output=True, timeout=60)
    if sortie.returncode != 0 or sortie.stderr.strip():
        raise SystemExit(f"gnuplot ({nom}) : {sortie.stderr}")


def ecrire(nom, lignes):
    (FIG / nom).write_text("\n".join(lignes) + "\n")


# Fig. 1 : acceleration (compression et decompression)
for cle, titre, ps_cle in (("c", "Compression", "Sc"), ("d", "Décompression", "Sd")):
    for ver, ps in (("openmp", (1, 2, 4, 8, 16)), ("mpi", (1, 2, 4, 8))):
        lignes = []
        t_seq = T_SEQ_C if cle == "c" else T_SEQ_D
        for p in ps:
            x = A[(ver, p)][cle]
            lignes.append(f"{p} {t_seq / x[0]:.4f} {t_seq / x[2]:.4f} {t_seq / x[1]:.4f}")
        ecrire(f"accel_{cle}_{ver}.dat", lignes)
    gnuplot(f"fig_accel_{cle}", f"""
set title '{titre} : accélération S = T_{{seq}} / T_{{par}}' textcolor rgb '#222222' font 'Arial,11'
set xlabel 'threads / processus p'
set ylabel 'accélération S'
set logscale x 2
set logscale y 2
set xrange [0.8:20]
set yrange [0.5:20]
set xtics (1,2,4,8,16)
set ytics (0.5,1,2,4,8,16)
set key left top
plot x w l lw 1.5 dt 2 lc rgb '{GRIS}' t 'idéal', \\
     '{FIG / ("accel_%s_openmp.dat" % cle)}' u 1:2:3:4 w yerrorlines lw 2 pt 7 ps 0.8 lc rgb '{BLEU}' t 'OpenMP', \\
     '{FIG / ("accel_%s_mpi.dat" % cle)}' u 1:2:3:4 w yerrorlines lw 2 pt 5 ps 0.8 lc rgb '{ORANGE}' t 'MPI'
""")

# Fig. 2 : ordonnancement (8 threads), temps moyen et min-max sur 5 lancements
ecrire("ordo.dat", [
    "static " + " ".join(f"{v * 1e3:.4f}" for v in resume(c_stat1) + resume(c_stat)),
    "dynamic " + " ".join(f"{v * 1e3:.4f}" for v in resume(c_dyn1) + resume(c_dyn)),
    "guided " + " ".join(f"{v * 1e3:.4f}" for v in resume(c_gui1) + resume(c_gui)),
])
gnuplot("fig_ordo", f"""
set title 'Ordonnancement OpenMP (8 threads)' textcolor rgb '#222222' font 'Arial,11'
set ylabel 'temps de compression (ms)'
set style data histograms
set style histogram errorbars gap 1 lw 1
set style fill solid 0.85 border -1
set boxwidth 0.9
set yrange [0:8]
set key right top
plot '{FIG / "ordo.dat"}' u 2:3:4:xtic(1) t 'blocs de 1 ligne' lc rgb '{GRIS}', \\
     '' u 5:6:7 t 'blocs de 16 lignes' lc rgb '{BLEU}'
""")

# Fig. 3 : taille de bloc (temps et perte de compacite)
ecrire("blocs.dat", [f"{b} {v[0] * 1e3:.4f} {v[1] * 1e3:.4f} {v[2] * 1e3:.4f} {v[3]:.4f}" for b, v in cblocs.items()])
gnuplot("fig_blocs", f"""
set title 'Taille de bloc (8 threads, static)' textcolor rgb '#222222' font 'Arial,11'
set xlabel 'lignes par bloc'
set ylabel 'temps de compression (ms)' textcolor rgb '{BLEU}'
set y2label 'perte de compacité (%)' textcolor rgb '{ORANGE}'
set logscale x 2
set logscale y2
set xrange [0.7:1450]
set yrange [0:9]
set y2range [0.0005:3]
set xtics (1,4,16,64,256,1024)
set ytics nomirror
set y2tics ('0,001' 0.001, '0,01' 0.01, '0,1' 0.1, '1' 1)
set key center top
plot '{FIG / "blocs.dat"}' u 1:2:3:4 w yerrorlines lw 2 pt 7 ps 0.8 lc rgb '{BLEU}' t 'temps (min–max)' axes x1y1, \\
     '' u 1:5 w lp lw 2 pt 9 ps 0.8 lc rgb '{ORANGE}' t 'perte de taille' axes x1y2
""")

# Fig. 4 : images (gauche) et simulation seule (droite)
for ver, ps in (("openmp", (1, 2, 4, 8, 16)), ("mpi", (1, 2, 4, 8))):
    ecrire(f"img_{ver}.dat", [f"{p} {S1[(ver, p)]['Simg']:.4f}" for p in ps])
    ecrire(f"simperf_{ver}.dat", [f"{p} {S1[(ver, p)]['Ssim']:.4f}" for p in ps])
for ver in ("openmp", "mpi"):
    ecrire(f"simgrand_{ver}.dat", [f"{p} {v[1]:.4f}" for (vv, p), v in S3.items() if vv == ver])
gnuplot("fig_img", f"""
set title 'Captures d’images : accélération' textcolor rgb '#222222' font 'Arial,11'
set xlabel 'threads / processus p'
set ylabel 'accélération S'
set logscale x 2
set logscale y 2
set xrange [0.8:20]
set yrange [0.5:20]
set xtics (1,2,4,8,16)
set ytics (0.5,1,2,4,8,16)
set key left top
plot x w l lw 1.5 dt 2 lc rgb '{GRIS}' t 'idéal', \\
     '{FIG / "img_openmp.dat"}' u 1:2 w lp lw 2 pt 7 ps 0.8 lc rgb '{BLEU}' t 'OpenMP (static)', \\
     '{FIG / "img_mpi.dat"}' u 1:2 w lp lw 2 pt 5 ps 0.8 lc rgb '{ORANGE}' t 'MPI'
""")
gnuplot("fig_sim", f"""
set title 'Simulation des déplacements : accélération' textcolor rgb '#222222' font 'Arial,11'
set xlabel 'threads / processus p'
set ylabel 'accélération S'
set logscale x 2
set logscale y 2
set xrange [0.8:20]
set yrange [0.125:8]
set xtics (1,2,4,8,16)
set ytics (0.125,0.25,0.5,1,2,4,8)
set key right top
plot 1 w l lw 1.5 dt 2 lc rgb '{GRIS}' t 'S = 1 (pas de gain)', \\
     '{FIG / "simperf_openmp.dat"}' u 1:2 w lp lw 2 pt 7 ps 0.8 lc rgb '{BLEU}' t 'OpenMP, 1000 robots', \\
     '{FIG / "simperf_mpi.dat"}' u 1:2 w lp lw 2 pt 5 ps 0.8 lc rgb '{ORANGE}' t 'MPI, 1000 robots', \\
     '{FIG / "simgrand_openmp.dat"}' u 1:2 w lp lw 2 dt 3 pt 6 ps 0.8 lc rgb '{BLEU}' t 'OpenMP, 100 000 robots', \\
     '{FIG / "simgrand_mpi.dat"}' u 1:2 w lp lw 2 dt 3 pt 4 ps 0.8 lc rgb '{ORANGE}' t 'MPI, 100 000 robots'
""")

# ------------------------------------------------------------------ HTML
def ligne_tableau(nom, p, x):
    c, d = x["c"], x["d"]
    return (f"<tr><td>{nom}</td><td>{p}</td>"
            f"<td>{ms(c[0])}</td><td class=pm>{ms(c[1], 1)}–{ms(c[2], 1)}</td>"
            f"<td>{fr(x['Sc'])}</td><td>{fr(x['Ec'])}</td>"
            f"<td>{ms(d[0])}</td><td>{fr(x['Sd'])}</td><td>{fr(x['Ed'])}</td></tr>")


lignes_A = [ligne_tableau("Séquentiel", 1, A[("seq", 1)])]
for ver, nom, ps in (("openmp", "OpenMP", (1, 2, 4, 8, 16)), ("mpi", "MPI", (1, 2, 4, 8))):
    for p in ps:
        lignes_A.append(ligne_tableau(nom, p, A[(ver, p)]))

lignes_D = []
for n in (512, 1024, 2048, 4096, 8192):
    d = D[n]
    fiable = n >= 2048
    cls = "" if fiable else " class=faible"
    lignes_D.append(
        f"<tr{cls}><td>{n} × {n}</td><td>{ms(d['seq'], 3)}</td>"
        f"<td>{ms(d['openmp'], 3)}</td><td>{fr(d['seq'] / d['openmp'])}</td>"
        f"<td>{ms(d['mpi'], 3)}</td><td>{fr(d['seq'] / d['mpi'])}</td>"
        f"<td>{'' if fiable else 'non interprétable'}</td></tr>")

# ---- tableaux de la simulation
def ligne_s1(nom, p, x):
    return (f"<tr><td>{nom}</td><td>{p}</td>"
            f"<td>{ms(x['sim'], 1)}</td><td>{fr(x['Ssim'])}</td>"
            f"<td>{fr(x['img'], 3)}</td><td class=pm>{fr(x['lo'], 3)}–{fr(x['hi'], 3)}</td><td>{fr(x['Simg'])}</td><td>{fr(x['Eimg'])}</td>"
            f"<td>{fr(x['tot'], 3)}</td><td>{fr(x['Stot'])}</td></tr>")


lignes_S1 = [ligne_s1("Séquentiel", 1, S1[("seq", 1)])]
for _v, _nom, _ps in (("openmp", "OpenMP", (1, 2, 4, 8, 16)), ("mpi", "MPI", (1, 2, 4, 8))):
    for _p in _ps:
        lignes_S1.append(ligne_s1(_nom, _p, S1[(_v, _p)]))

lignes_S3 = [f"<tr><td>Séquentiel</td><td>1</td><td>{fr(REF_G, 2)}</td><td>1,00</td></tr>"]
for (_v, _p), (_m, _s, _lo, _hi) in S3.items():
    lignes_S3.append(f"<tr><td>{'OpenMP' if _v == 'openmp' else 'MPI'}</td><td>{_p}</td><td>{fr(_m, 2)}</td><td>{fr(_s)}</td></tr>")

lignes_S5 = []
for (_p, _t), _x in S5.items():
    lignes_S5.append(f"<tr><td>{_p} / {_t}</td><td>{ms(_x['sim'], 0)}</td><td>{fr(_x['img'], 3)}</td>"
                     f"<td>{fr(_x['tot'], 3)}</td><td class=pm>{fr(_x['lo'], 2)}–{fr(_x['hi'], 2)}</td><td>{fr(_x['S'])}</td></tr>")

_o8, _o16, _m8 = S1[("openmp", 8)], S1[("openmp", 16)], S1[("mpi", 8)]
_best = S5[(16, 1)]

HTML = f"""<!DOCTYPE html>
<html lang="fr"><head><meta charset="utf-8">
<title>Mini-projet HPC — Rapport</title>
<style>
  body {{ font: 9pt/1.27 "Liberation Serif", "Times New Roman", serif; color:#111; margin:0; text-align:justify; hyphens:auto; }}
  h1 {{ font: bold 14.5pt "Liberation Sans", Arial, sans-serif; margin:0 0 2px; color:#12355b; text-align:left; }}
  h2 {{ font: bold 10.3pt "Liberation Sans", Arial, sans-serif; color:#12355b; margin:7px 0 2px; border-bottom:1px solid #9bb; padding-bottom:1px; text-align:left; }}
  p {{ margin:2px 0 3px; }}
  ul {{ margin:2px 0 3px; padding-left:15px; }} li {{ margin:0 0 1.5px; }}
  .entete {{ font: 8.3pt "Liberation Sans", Arial, sans-serif; color:#444; text-align:left; margin-bottom:4px; }}
  .etat {{ border:1px solid #4a8a5a; background:#eef8f0; padding:3px 7px; margin:4px 0; font-size:8.6pt; }}
  table, .fig, .duo, .flux {{ break-inside:avoid; }}
  table {{ border-collapse:collapse; font: 7.9pt "Liberation Sans", Arial, sans-serif; margin:3px auto; }}
  th, td {{ border:1px solid #aab; padding:0.5px 4px; text-align:right; }}
  th {{ background:#e8eef6; }} td:first-child, th:first-child {{ text-align:left; }}
  td.pm {{ color:#666; font-size:7pt; }}
  tr.faible td {{ color:#999; font-style:italic; }}
  .fig {{ display:flex; justify-content:center; gap:6px; margin:2px 0; }}
  .fig img {{ width:8.7cm; }}
  .duo {{ display:flex; justify-content:center; gap:14px; align-items:flex-start; }}
  .legende {{ font: 7.8pt "Liberation Sans", Arial, sans-serif; color:#333; text-align:left; margin:0 0 3px; }}
  .flux {{ display:flex; gap:4px; margin:3px 0; font: 8pt "Liberation Sans", Arial, sans-serif; }}
  .flux div {{ flex:1; border:1px solid #6a8bb5; background:#eef3fa; padding:2px 5px; text-align:left; }}
  .flux b {{ color:#12355b; }}
  code {{ font: 8pt "Liberation Mono", monospace; background:#f1f1f1; padding:0 2px; }}
  .petit {{ font-size:8pt; }}
</style></head><body>

<h1>Mini-projet HPC : simulation de coordination de robots et traitement d'images</h1>
<div class="entete">ISSAT Sousse — 3<sup>e</sup> année LISI — AU 2026/2027 — Binôme : <b>[mehdi_mhedhbi]</b> et <b>[adem_laarifi]</b><br>
Matériel : Intel Core i7-13620H (6 cœurs performants à 2 threads + 4 cœurs économes = 16 threads), 14 Go de RAM, Ubuntu (noyau 7.0), gcc 15.2.0 <code>-O2</code>, Open MPI 5.0.10, gouverneur <code>powersave</code>.</div>

<div class="etat"><b>Résumé.</b> Trois versions (séquentielle, OpenMP, MPI) de la simulation de robots, de la compression RLE et de leur intégration. Les résultats parallèles sont <b>identiques au séquentiel</b>
(empreintes de l'état final et des flux compressés comparées dans {NB_CONFIGS_SIM + NB_CONFIGS} exécutions mesurées et dans les tests). Résultat principal : les <b>captures d'images</b> s'accélèrent bien (jusqu'à ×{fr(_best['S'] and S1[('openmp', 16)]['Simg'], 1)} à 16 threads),
mais la <b>simulation des déplacements</b>, dominée par une validation séquentielle, ne s'accélère pas (borne d'Amdahl ≈ ×{fr(AMDAHL_MAX, 1)}) ; en adaptant le nombre de threads par phase on obtient ×{fr(_best['S'], 1)} sur l'application complète.</div>

<h2>1. Architecture</h2>
<p>Code C modulaire, les trois versions partageant les mêmes modules, donc le même algorithme. Paramètres dans <code>data/config*.txt</code> ; toute mesure se fait avec <code>--quiet</code> (affichage désactivé).</p>
<table>
<tr><th>Module</th><th>Rôle</th></tr>
<tr><td><code>config, grid, robot, utils</code></td><td style="text-align:left">configuration ; grille 1D ; robots ; aléatoire xorshift32 reproductible sur toute machine ; chronomètre</td></tr>
<tr><td><code>simulation, simulation_omp, simulation_mpi</code></td><td style="text-align:left">les trois phases d'une itération ; boucle OpenMP ; boucle MPI avec robot-chef</td></tr>
<tr><td><code>image, rle, rle_omp, rle_mpi</code></td><td style="text-align:left">images PGM et générateur ; RLE séquentiel (format du flux) ; OpenMP ; MPI</td></tr>
<tr><td><code>capture, capture_omp, capture_mpi</code></td><td style="text-align:left">intégration : capture et compression de l'image de chaque robot arrivé</td></tr>
</table>

<h2>2. Simulation des robots</h2>
<div class="flux">
<div><b>1. Proposition</b><br>chaque robot lit la grille (lecture seule) et propose une case → <i>parallélisable</i></div>
<div><b>2. Validation</b><br>un coordinateur applique les règles jusqu'à stabilité → <i>séquentielle</i></div>
<div><b>3. Mise à jour</b><br>grille écrite une seule fois (synchronisée)</div>
</div>
<p><b>Proposition.</b> Score par direction : 10 × distance de Manhattan restante, +5 si retour sur la case précédente (anti-aller-retour), +1 si hors de l'axe où la cible est la plus éloignée. On prend la meilleure case <i>libre</i>, sinon une case occupée qui rapproche (son occupant va peut-être partir). Obstacles et bords sont toujours refusés.
<b>Validation</b> (règles de l'énoncé, répétées jusqu'à ce qu'aucun mouvement ne soit plus annulé) : (1) conflit de destination, le plus petit identifiant avance, pour un nombre quelconque de robots ; (2) échange interdit, le plus grand identifiant reste ; (3) on n'entre pas dans une case dont l'occupant ne part pas.
La répétition est nécessaire (annuler un mouvement peut en invalider un autre) et termine, chaque passage qui change quelque chose annulant au moins un mouvement. Un robot immobile plus de K itérations devient <code>BLOQUE</code> (définitif) ; arrêt quand plus aucun robot n'est en route ou à <code>NB_ITERATIONS</code>.</p>
<p><b>OpenMP.</b> Une seule région parallèle englobe la boucle (l'équipe de threads n'est pas recréée à chaque itération) ; la proposition est un <code>omp for</code> (chaque robot écrit dans sa propre case : aucune synchronisation) ; validation et mise à jour sont dans un <code>omp single</code> : elles font interagir les robots et écrivent dans la grille partagée,
les paralléliser exigerait des verrous ou des atomiques pour un travail en O(nb). <b>MPI (bonus, robot-chef).</b> Chaque processus a une copie de la grille (scénario recréé à l'identique avec la graine) et s'occupe d'un groupe contigu de robots :
calcul local des propositions → <code>MPI_Gatherv</code> chez le rang 0 (groupes de tailles inégales) → validation par le chef → <code>MPI_Bcast</code> des positions validées → mise à jour identique sur chaque copie, sans autre échange.</p>
<p><b>Vérification.</b> 41 contrôles unitaires (trajet minimal, contournement, conflit à 3 robots avec identifiants non triés, échange, case occupée, convoi, blocage après exactement K+1 itérations, 20 graines × 30 robots avec vérification à <i>chaque</i> itération qu'aucune case ne contient deux robots, déterminisme)
et 45 contrôles de l'équivalence OpenMP ≡ séquentiel (4 configurations dont une très chargée × 6 graines × 1 à 16 threads : empreinte de l'état final, grille et compteurs identiques). Un test volontairement faussé (validation supprimée) est bien détecté. 24 exécutions MPI (1 à 8 processus, 4 configurations) donnent la même empreinte que le séquentiel.
<b>Limite :</b> l'heuristique est gloutonne, sans planification globale : un obstacle concave peut piéger un robot et les trajets ne sont pas optimaux.</p>

<h2>3. Compression RLE et intégration</h2>
<p><b>Format.</b> Couples (valeur, nombre ∈ [1, 255]) ; image découpée en <i>blocs de lignes consécutives</i>, chacun traité comme un flux linéaire. L'en-tête (signature, dimensions, lignes par bloc, taille brute et compressée de chaque bloc) donne la position de chaque bloc :
la <b>décompression parallèle</b> est possible et les écritures dans le flux final se font à des positions connues (somme préfixe).
<b>Séquence coupée à une frontière :</b> nous <i>ne fusionnons pas</i> les couples de part et d'autre ; les blocs restent indépendants (aucune communication), au prix d'un flux un peu plus grand, mesuré (fig. 3) : +{fr(cblocs[1][3], 2)} % pour 1 ligne par bloc, +{fr(cblocs[16][3], 2)} % pour 16, +{fr(cblocs[1024][3], 3)} % pour 1024 (référence : un seul bloc).</p>
<p><b>OpenMP.</b> La taille compressée d'un bloc n'est connue qu'après coup : (1) compression parallèle de chaque bloc dans sa zone de travail (<code>schedule(runtime)</code>) ; (2) somme préfixe séquentielle sur les <i>nb</i> tailles (négligeable) et écriture de l'en-tête ; (3) copie parallèle de chaque bloc à sa position finale (zones disjointes, sans synchronisation).
<b>MPI</b> (obligatoire) : groupes contigus de blocs par processus ; <code>MPI_Bcast</code> (dimensions), <code>MPI_Scatterv</code> (lignes, tailles inégales), compression locale, <code>MPI_Gatherv</code> des tailles de blocs puis <code>MPI_Gatherv</code> des octets compressés (taille variable : les déplacements viennent des tailles reçues) ;
décompression : <code>MPI_Bcast</code> de l'en-tête, <code>MPI_Scatterv</code>, <code>MPI_Allreduce</code> (une erreur chez un rang est connue de tous, sans blocage), <code>MPI_Gatherv</code>.</p>
<p><b>Intégration.</b> Un robot arrivé capture une image (graine = f(identifiant) ; hauteur de 1 à 4 fois la largeur) et la compresse. Cette charge est <b>irrégulière</b> : les robots arrivent à des itérations différentes et les images n'ont ni la même taille ni la même complexité. Les captures ne modifient pas la simulation : nous les traitons <i>après</i> la boucle, dans l'ordre d'arrivée,
ce qui donne exactement le même résultat et expose des centaines de tâches indépendantes d'un coup (traiter chaque arrivée séparément donnerait des paquets de 0 à 2 images par itération, trop petits pour amortir la synchronisation). Boucle <code>omp parallel for schedule(runtime)</code> sur les robots (chaque robot écrit son résultat dans sa case) ;
en MPI, répartition cyclique des robots entre processus puis <code>MPI_Reduce</code> du bilan.
<b>Validation.</b> Flux RLE identique octet par octet au séquentiel, aller-retour exact, 83 contrôles unitaires, 36 exécutions MPI du RLE, {NB_CONFIGS} mesures RLE et {NB_CONFIGS_SIM} mesures de simulation toutes vérifiées. AddressSanitizer/UBSan (47 exécutions) et valgrind (15 exécutions) : aucun défaut sur les versions séquentielle, OpenMP et MPI. Pour MPI, ASan plantait dès <code>MPI_Init</code> ; la cause est UCX et il faut désactiver deux composants d'Open MPI (<code>pml=ob1</code> et <code>osc=^ucx</code>). Réserves : les défauts internes d'Open MPI sont ignorés ; ThreadSanitizer n'a pas été utilisé.</p>

<h2>4. Protocole de mesure</h2>
<p>RLE : image 4096 × 4096 (16,8 Mo, graine fixe, taux de compression {fr(TAUX)} : 1), blocs de 16 lignes sauf mention contraire. Simulation : N = 1000, 1000 robots, 50 000 obstacles, 2000 itérations, 942 images de 512 × (512 à 2048) soit 617 Mo ; « grande instance » : N = 2000, 100 000 robots, 300 itérations, simulation seule.
Chaque exécution est comparée au séquentiel (empreintes). Les expériences de passage à l'échelle, d'ordonnancement, de taille de bloc et de cœurs épinglés sont répétées en <b>5 lancements indépendants</b> ; on reporte la moyenne des lancements et l'intervalle min–max (la variabilité d'un lancement à l'autre est notable sur ce processeur ; chaque lancement RLE moyenne 10 exécutions).
Les temps incluent allocations et, pour MPI, communications ; ils excluent la génération de l'image du RLE autonome. S = T<sub>seq</sub> / T<sub>par</sub>, E = S / p.</p>

<h2>5. Résultats</h2>
<table>
<tr><th rowspan=2>Version</th><th rowspan=2>p</th><th colspan=4>Compression RLE</th><th colspan=3>Décompression RLE</th></tr>
<tr><th>T (ms)</th><th>min–max</th><th>S</th><th>E</th><th>T (ms)</th><th>S</th><th>E</th></tr>
{''.join(lignes_A)}
</table>
<p class="legende"><b>Tableau 1.</b> RLE, image 4096 × 4096, blocs de 16 lignes, moyenne de 5 lancements. T<sub>seq</sub> = {ms(T_SEQ_C)} ms (compression), {ms(T_SEQ_D)} ms (décompression).</p>
<div class="fig"><img src="figures/fig_accel_c.svg"><img src="figures/fig_accel_d.svg"></div>
<p class="legende"><b>Figure 1.</b> Accélération du RLE (échelles logarithmiques ; barres = min–max des 5 lancements).</p>
<div class="fig"><img src="figures/fig_ordo.svg"><img src="figures/fig_blocs.svg"></div>
<p class="legende"><b>Figures 2 et 3.</b> RLE à 8 threads : ordonnancement (gauche) ; taille de bloc, temps et perte de compacité par rapport à un bloc unique (droite).</p>

<table>
<tr><th rowspan=2>Version</th><th rowspan=2>p</th><th colspan=2>Simulation</th><th colspan=5>Captures d'images</th><th colspan=2>Total</th></tr>
<tr><th>T (ms)</th><th>S</th><th>T (s)</th><th>min–max</th><th>S</th><th>E</th><th>T (s)</th><th>S</th></tr>
{''.join(lignes_S1)}
</table>
<p class="legende"><b>Tableau 2.</b> Simulation + images (N = 1000, 1000 robots), moyenne de 5 lancements ; captures OpenMP en <code>static</code>.</p>
<div class="fig"><img src="figures/fig_img.svg"><img src="figures/fig_sim.svg"></div>
<p class="legende"><b>Figure 4.</b> Accélération des captures d'images (gauche) et de la simulation seule (droite, deux tailles d'instance).</p>
<div class="duo">
<div><table>
<tr><th>Version</th><th>p</th><th>T (s)</th><th>S</th></tr>
{''.join(lignes_S3)}
</table><p class="legende"><b>Tableau 3.</b> Simulation de 100 000 robots (300 itérations).</p></div>
<div><table>
<tr><th>threads images / sim.</th><th>sim. (ms)</th><th>img. (s)</th><th>total (s)</th><th>min–max</th><th>S</th></tr>
{''.join(lignes_S5)}
</table><p class="legende"><b>Tableau 4.</b> OpenMP : moins de threads pour la simulation (captures en <code>dynamic</code>).</p></div>
</div>
<table>
<tr><th>Image</th><th>Séq. (ms)</th><th>OpenMP 8 (ms)</th><th>S</th><th>MPI 8 (ms)</th><th>S</th><th></th></tr>
{''.join(lignes_D)}
</table>
<p class="legende"><b>Tableau 5.</b> Compression RLE selon la taille de l'image (un lancement de 10 exécutions). Lignes grisées (≤ 1024², ≈ 1 ms ou moins) : inexploitables, trois campagnes successives ont donné des classements contradictoires (bruit, montée en fréquence du processeur, allocations).</p>

<h2>6. Analyse critique</h2>
<ul>
<li><b>Les captures d'images passent bien à l'échelle</b> : travail indépendant, sans communication pendant le calcul. OpenMP : S = {fr(_o8['Simg'])} à 8 threads, {fr(_o16['Simg'])} à 16 (hyper-threads et cœurs économes inclus, E = {fr(_o16['Eimg'])}) ; MPI : efficacité de {fr(S1[('mpi', 2)]['Eimg'])} à {fr(S1[('mpi', 4)]['Eimg'])} jusqu'à 4 processus, {fr(_m8['Eimg'])} à 8 (S = {fr(_m8['Simg'])}). La baisse à 8 tient vraisemblablement aux cœurs hétérogènes et au partage de la bande passante mémoire (non isolé).</li>
<li><b>L'ordonnancement compte, la cause est mesurée.</b> Captures à 8 threads : <code>dynamic</code> {fr(S2[('dynamic', 0)], 3)} s, <code>guided</code> {fr(S2[('guided', 0)], 3)} s, <code>static</code> {fr(S2[('static', 0)], 3)} s (le chunk change peu : {fr(S2[('static', 1)], 3)} s en <code>static,1</code>, {fr(S2[('dynamic', 8)], 3)} s en <code>dynamic,8</code>).
Les cœurs ne sont pas identiques : pour le RLE, 4 threads épinglés sur 4 cœurs performants = {ms(E4P)} ms, sur 4 cœurs économes = {ms(E4E)} ms (≈ {fr((E4E / E4P - 1) * 100, 0)} % plus lent) ; sur 4 + 4 cœurs, <code>static</code> = {ms(EMIX_S)} ms (borné par les threads lents) contre <code>dynamic</code> = {ms(EMIX_D)} ms. Même sens pour les captures épinglées : {fr(S4_STAT, 3)} s contre {fr(S4_DYN, 3)} s. <code>dynamic</code> rééquilibre la charge irrégulière ; un partage statique est dicté par le thread le plus lent.</li>
<li><b>La simulation ne s'accélère presque pas, et c'est prévisible.</b> Profil séquentiel : proposition {fr(PROF_PERF['proposition'], 0)} % / {fr(PROF_GRAND['proposition'], 0)} % du temps (instance 1000 / 100 000 robots), <b>validation {fr(PROF_PERF['validation'], 0)} % / {fr(PROF_GRAND['validation'], 0)} %</b>, mise à jour {fr(PROF_PERF['mise a jour'], 0)} % / {fr(PROF_GRAND['mise a jour'], 0)} %.
Seule la proposition est parallèle : même avec une infinité de threads, S ≤ 1/(1 − {fr(P_PAR, 2)}) ≈ {fr(AMDAHL_MAX, 2)} (Amdahl). Mesuré sur 100 000 robots : S = {fr(S3[('openmp', 2)][1])} à 2 threads (OpenMP) et {fr(S3[('mpi', 2)][1])} (MPI), puis <b>dégradation</b> (OpenMP 8 threads : {fr(S3[('openmp', 8)][1])} ; MPI 8 processus : {fr(S3[('mpi', 8)][1])}).
Sur 1000 robots l'itération passe de {fr(REF['t_sim'] / 2000 * 1e6, 0)} µs à {fr(_o8['sim'] / 2000 * 1e6, 0)} µs avec 8 threads : le travail parallèle de chaque itération est plus court que le coût des barrières (3 par itération) ; MPI, sans barrière mais avec deux collectives par itération, gagne un peu à 2–4 processus (S ≈ {fr(S1[('mpi', 4)]['Ssim'], 2)}) et perd à 8. Nous n'avons pas isolé la part exacte des barrières, des transferts de cache et de la communication.
Paralléliser la validation (verrous ou atomiques sur les cases) serait la piste pour aller plus loin.</li>
<li><b>Conséquence sur l'application complète.</b> Avec le même nombre de threads partout, OpenMP à 8 threads n'atteint que S<sub>total</sub> = {fr(_o8['Stot'])} (simulation dégradée) alors que MPI à 8 processus atteint {fr(_m8['Stot'])}. En donnant moins de threads à la simulation (<code>--sim-threads</code>, tableau 4), l'application OpenMP passe à <b>{fr(S5[(8, 1)]['S'])}</b> (8 threads pour les images, 1 pour la simulation) puis <b>{fr(_best['S'])}</b> avec 16 threads pour les images
(total {fr(_best['tot'], 3)} s contre {fr(REF['t_total'], 3)} s). Avec 4 threads pour la simulation le temps devient erratique ({fr(S5[(8, 4)]['lo'], 2)} à {fr(S5[(8, 4)]['hi'], 2)} s) : à éviter.</li>
<li><b>RLE : MPI moins performant qu'OpenMP.</b> À 8 processus S = {fr(m8['Sc'])} en compression et {fr(m8['Sd'])} en décompression, contre {fr(a8['Sc'])} et {fr(a8['Sd'])} pour OpenMP. Avec 1 processus MPI est plus lent que le séquentiel (S = {fr(A[('mpi', 1)]['Sc'])}) : l'image entière est distribuée et rassemblée (copies, même en mémoire partagée) pour un calcul par octet faible ;
la décompression rassemble 16,8 Mo pour seulement 2,7 Mo de flux. OpenMP : fraction séquentielle apparente ≈ {fr(f_seq * 100, 0)} % à p = 8 (borne globale qui regroupe allocations, somme préfixe, bande passante mémoire et hétérogénéité des cœurs, non mesurées séparément). Un banc d'essai à un seul nœud ne montre pas l'intérêt de MPI (plusieurs machines, mémoire distribuée).</li>
<li><b>Taille de bloc.</b> Entre 4 et 256 lignes le temps est stable (écarts inférieurs à la dispersion) ; il se dégrade à 1 ligne (nombreuses petites tâches, +{fr(cblocs[1][3], 1)} % de taille) et à 1024 lignes (4 blocs pour 8 threads : threads inactifs). Blocs de 16 à 256 lignes : perte ≤ 0,1 %.</li>
<li><b>Limites des mesures.</b> Une seule machine, cœurs hétérogènes, gouverneur <code>powersave</code> : dispersion de 10 à 30 % entre lancements pour p = 8. Les conclusions retenues sont celles dont l'écart dépasse cette dispersion.</li>
</ul>

<h2>7. Conclusion</h2>
<p>Les deux parties sont réalisées en séquentiel, OpenMP et MPI, avec des résultats identiques et des mesures reproductibles. Le RLE et les captures d'images se parallélisent bien (S = {fr(a8['Sc'], 1)} pour le RLE à 8 threads ; jusqu'à {fr(_o16['Simg'], 1)} pour les captures à 16 threads) ; <code>dynamic</code> est le bon choix pour la charge irrégulière sur ce processeur hybride.
Le goulot est la validation, séquentielle par nature : le gain global dépend du bon dosage des threads par phase (×{fr(_best['S'], 1)} contre ×{fr(_o8['Stot'], 1)} sans dosage). Pistes : validation parallèle, recouvrement de la simulation et des captures, essais sur plusieurs nœuds pour MPI.</p>
<p class="petit"><b>Reproduction :</b> <code>make all &amp;&amp; make test &amp;&amp; make test-mpi</code> ; <code>bash scripts/bench_rle.sh</code> ; <code>bash scripts/bench_sim.sh</code> ; <code>python3 rapport/generer_rapport.py</code>. Données : <code>results/*.csv</code>.</p>
</body></html>
"""

(DOSSIER / "rapport.html").write_text(HTML, encoding="utf-8")
print("HTML ecrit :", DOSSIER / "rapport.html")
subprocess.run([sys.executable, str(DOSSIER / "html2pdf.py"), str(DOSSIER / "rapport.html"),
                str(DOSSIER / "rapport.pdf")], check=True, timeout=180)
