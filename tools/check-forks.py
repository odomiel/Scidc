#!/usr/bin/env python3
# ======================================================================
# Prueft, ob sich an den Originalen der drei geforkten Tk-Widgets etwas
# geaendert hat, und bewertet, ob die Aenderungen fuer den Fork in Betracht
# kommen:
#
#   src/tk/text      <- tcltk/tk, Zweig revised_text (TIP 466, Gregor Cramer)
#   src/tk/treectrl  <- tcltk-depot/tktreectrl
#   src/tk/html      <- olebole/tkhtml3 (Spiegel des ruhenden Originals)
#                       Andereoo/TkinterWeb-Tkhtml (gepflegter Fork, Tk 9)
#
# Der zuletzt gesichtete Stand je Quelle steht in tools/fork-upstreams.json.
# Gemeldet wird alles danach - bis es mit --quittieren als gesichtet
# eingetragen ist. Ein Lauf kostet eine GitHub-Abfrage je Quelle (compare).
#
# Relevanz, je geaenderter Datei des Originals:
#   ohne Gegenstueck  der Dateiname kommt im Fork nicht vor (Windows, macOS,
#                     Bau, Tests, Hv3 ...) - nicht relevant
#   schon drin        die hinzugefuegten Zeilen stehen schon im Fork
#   anwendbar         die Zeilen, die das Original aendert, stehen im Fork -
#                     die Aenderung trifft Code, den wir haben: ANSEHEN
#   abgewichen        weder noch - der Fork hat an der Stelle anderen Code
# Dazu wird jeder Commit nach seiner Nachricht als Fehlerbehebung markiert
# (fix, crash, leak, segfault ...). Die Bewertung ist eine Vorauswahl,
# kein Urteil: "anwendbar" heisst nachsehen, nicht uebernehmen.
#
# Aufrufe:
#   python3 tools/check-forks.py                  Bericht, endet immer mit 0
#   python3 tools/check-forks.py -v               mit allen Commits und Dateien
#   python3 tools/check-forks.py --quittieren [Q] Stand von Q (oder allen)
#                                                 als gesichtet eintragen
#   python3 tools/check-forks.py --commit Q SHA   einen einzelnen Commit von Q
#                                                 bewerten (auch rueckwirkend);
#                                                 statt SHA auch eine gespeicherte
#                                                 Antwort der API (JSON-Datei)
#
# Wird von build-appimage.sh beim ersten Build des Tages aufgerufen, nach
# tools/check-updates.py. $GITHUB_TOKEN wird benutzt, wenn gesetzt (hoehere
# Ratengrenze), sonst ohne Anmeldung.
# ======================================================================

import json
import os
import re
import sys
import urllib.error
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STATE = os.path.join(ROOT, "tools", "fork-upstreams.json")
TIMEOUT = 30

FIX_WORDS = re.compile(
    r"\b(fix\w*|crash\w*|leak\w*|segfault\w*|overflow\w*|overrun\w*|"
    r"null|uninit\w*|assert\w*|bug\w*|corrupt\w*|use[- ]after[- ]free|"
    r"double[- ]free|out[- ]of[- ]bounds|memory)\b", re.I)

# Zeilen, die fuer den Abgleich nichts besagen (nach norm(), also ohne Leerraum);
# dazu die RCS-Kennungen, die jeder alte CVS-Commit mitaendert
TRIVIAL = re.compile(r"^[{}();,]*$|^(else|break;|return;|\*/|/\*|\*)$")
RCS = re.compile(r"\$(Id|Header|Revision)[:$]")

SHARE = 0.6     # Anteil der Zeilen, ab dem "steht im Fork" gilt


# --- Zustand ----------------------------------------------------------

def load_state(path=STATE):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def save_state(state, path=STATE):
    with open(path, "w", encoding="utf-8") as f:
        json.dump(state, f, indent=2, ensure_ascii=False)
        f.write("\n")


# --- GitHub -----------------------------------------------------------

def api(path):
    headers = {"Accept": "application/vnd.github+json",
               "User-Agent": "scidc-fork-check"}
    token = os.environ.get("GITHUB_TOKEN")
    if token:
        headers["Authorization"] = "Bearer " + token
    req = urllib.request.Request("https://api.github.com" + path, headers=headers)
    try:
        with urllib.request.urlopen(req, timeout=TIMEOUT) as r:
            return json.load(r)
    except urllib.error.HTTPError as e:
        return {"_fehler": "HTTP %d" % e.code}
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError, OSError) as e:
        return {"_fehler": str(e)}


# --- Bewertung --------------------------------------------------------

def fork_files(fork_dir, root=ROOT):
    """Basisname -> Liste der Pfade im Fork."""
    out = {}
    base = os.path.join(root, fork_dir)
    for dp, _, fns in os.walk(base):
        for fn in fns:
            out.setdefault(fn, []).append(os.path.join(dp, fn))
    return out


def norm(line):
    """Ohne Kommentare und ohne jeden Leerraum: ein im Fork kommentierter oder
    anders geklammerter Ausdruck ("if( p ){" gegen "if (p) {") gilt als gleich."""
    line = re.sub(r"/\*.*?\*/", "", line)
    line = re.sub(r"//.*$", "", line)
    return re.sub(r"\s+", "", line)


def significant(lines):
    return [l for l in (norm(x) for x in lines) if len(l) >= 6 and not TRIVIAL.match(l) and not RCS.search(l)]


def hunks(patch):
    """Zerlegt einen Unified-Diff in (entfernt, hinzugefuegt, Kontext, vorn, hinten):
    vorn/hinten = Zahl der Zeilen vor der ersten bzw. nach der letzten
    aussagekraeftigen Kontextzeile - so weit darf die Aenderung ausserhalb der
    vom Kontext bezeichneten Stelle liegen."""
    out, cur = [], None
    for line in patch.split("\n"):
        if line.startswith("@@"):
            cur = ([], [], [], [])
            out.append(cur)
        elif cur is None:
            continue
        elif line[:1] in ("-", "+", " "):
            cur[3].append(line)
            cur[{"-": 0, "+": 1, " ": 2}[line[0]]].append(line[1:])
    res = []
    for removed, added, context, seq in out:
        sig = [i for i, l in enumerate(seq) if l[0] == " " and significant([l[1:]])]
        lead = sig[0] if sig else len(seq)
        trail = len(seq) - 1 - sig[-1] if sig else len(seq)
        res.append((removed, added, context, lead, trail))
    return res


def share(lines, have):
    lines = significant(lines)
    if not lines:
        return None
    return sum(1 for l in lines if l in have) / len(lines)


def locate(context, positions, nlines, width, lines=None, changed=(), lead=5, trail=5):
    """Sucht die Stelle des Hunks im Fork ueber seine Kontextzeilen: das Fenster
    der Breite 'width', das die meisten verschiedenen Kontextzeilen enthaelt.
    Gleichstand (derselbe Kontext an zwei Stellen, gemessen an TreeCtrl
    283413c: InvalidateWhitespace und DblBufWinDirty) entscheidet die Zahl der
    geaenderten Zeilen des Hunks - alt oder neu -, die im Fenster stehen.
    Liefert (von, bis) oder None, wenn weniger als die Haelfte gefunden wird."""
    ctx = list(dict.fromkeys(significant(context)))
    if not ctx:
        return None
    hits = sorted((p, i) for i, l in enumerate(ctx) for p in positions.get(l, ()))
    top, cands, lo, count = 0, [], 0, {}
    for hi in range(len(hits)):
        count[hits[hi][1]] = count.get(hits[hi][1], 0) + 1
        while hits[hi][0] - hits[lo][0] > width:
            k = hits[lo][1]
            count[k] -= 1
            if not count[k]:
                del count[k]
            lo += 1
        if len(count) > top:
            top, cands = len(count), []
        if len(count) == top:
            cands.append((max(0, hits[lo][0] - lead - 1), min(nlines, hits[hi][0] + trail + 2)))
    if top < max(1, (len(ctx) + 1) // 2):
        return None
    if lines is None or len(cands) == 1:
        return cands[0]
    want = set(changed)
    return max(cands, key=lambda w: len(want & set(lines[w[0]:w[1]])))


def classify_patch(patch, fork_text):
    """Bewertet einen Diff gegen den Text der Fork-Datei.
    Liefert 'schon drin', 'anwendbar' oder 'abgewichen'.

    Gesucht wird an der Stelle, die die Kontextzeilen des Hunks im Fork
    bezeichnen, nicht in der ganzen Datei: eine allgemeine Zeile wie
    "if (nodePtr) {" steht irgendwo immer, und eine Suche ueber die ganze
    Datei hielt deshalb eine fehlende Korrektur fuer "schon drin" (gemessen an
    revised_text 3558b31ca). Ohne auffindbaren Kontext gilt die ganze Datei."""
    lines = [norm(l) for l in fork_text.split("\n")]
    whole = set(lines)
    positions = {}
    for i, l in enumerate(lines):
        positions.setdefault(l, []).append(i)
    hs = hunks(patch)
    if not hs:
        return "abgewichen"
    votes = []
    for removed, added, context, lead, trail in hs:
        # Nur neu eingerueckte Zeilen stehen auf beiden Seiten - sie besagen nichts
        r_set, a_set = set(significant(removed)), set(significant(added))
        removed = [l for l in removed if norm(l) not in a_set]
        added = [l for l in added if norm(l) not in r_set]
        width = 2 * (len(removed) + len(added) + len(context)) + 20
        where = locate(context, positions, len(lines), width, lines,
                       significant(removed) + significant(added), lead, trail)
        have = set(lines[where[0]:where[1]]) if where else whole
        a = share(added, have)
        r = share(removed, have)
        c = share(context, whole)
        if a is not None and a >= SHARE and (r is None or r < SHARE):
            votes.append("schon drin")
        elif r is not None and r >= SHARE:
            votes.append("anwendbar")
        elif r is None and a is not None and c is not None and c >= SHARE:
            votes.append("anwendbar")      # reines Hinzufuegen an bekannter Stelle
        elif a is None and r is None:
            continue                       # nichts Aussagekraeftiges im Hunk
        else:
            votes.append("abgewichen")
    if not votes:
        return "abgewichen"
    if "anwendbar" in votes:
        return "anwendbar"
    if all(v == "schon drin" for v in votes):
        return "schon drin"
    if "schon drin" in votes and "abgewichen" not in votes:
        return "schon drin"
    return "abgewichen"


def classify_file(entry, files):
    """entry: Dateieintrag aus der GitHub-API (filename, patch, status)."""
    name = os.path.basename(entry["filename"])
    paths = files.get(name)
    if not paths:
        return "ohne Gegenstueck"
    patch = entry.get("patch")
    if patch is None:
        return "Diff zu gross"
    best = "abgewichen"
    for p in paths:
        try:
            with open(p, "rb") as f:
                text = f.read().decode("utf-8", "replace")
        except OSError:
            continue
        v = classify_patch(patch, text)
        if v == "anwendbar":
            return v
        if v == "schon drin":
            best = v
    return best


def is_fix(message):
    return bool(FIX_WORDS.search(message.split("\n")[0]))


# --- Bericht ----------------------------------------------------------

ORDER = ["anwendbar", "Diff zu gross", "abgewichen", "schon drin", "ohne Gegenstueck"]


def evaluate(src, data, files):
    commits = data.get("commits", [])
    verdicts = [(f["filename"], classify_file(f, files)) for f in data.get("files", [])]
    return commits, verdicts


def print_source(name, src, commits, verdicts, verbose, head=None):
    counts = {k: 0 for k in ORDER}
    for _, v in verdicts:
        counts[v] += 1
    fixes = [c for c in commits if is_fix(c["commit"]["message"])]
    relevant = counts["anwendbar"] + counts["Diff zu gross"]
    mark = "!" if relevant else " "
    print(f"  {mark} {name} ({src['repo']}, {src['branch']}): {len(commits)} neue Commits, "
          f"davon {len(fixes)} Fehlerbehebungen")
    print("      Dateien: " + ", ".join(f"{counts[k]} {k}" for k in ORDER if counts[k]))
    show = commits if verbose else fixes
    for c in show[:40]:
        msg = c["commit"]["message"].split("\n")[0][:72]
        flag = "FIX " if is_fix(c["commit"]["message"]) else "    "
        print(f"      {flag}{c['sha'][:10]} {c['commit']['committer']['date'][:10]} {msg}")
    if len(show) > 40:
        print(f"      ... und {len(show) - 40} weitere")
    for fn, v in sorted(verdicts, key=lambda x: ORDER.index(x[1])):
        if verbose or v in ("anwendbar", "Diff zu gross"):
            print(f"      {v:17s} {fn}")


def report(state, verbose=False):
    print("--- Originale der geforkten Widgets ---")
    any_new = False
    for name, src in state["quellen"].items():
        files = fork_files(src["fork"])
        head = api(f"/repos/{src['repo']}/commits/{src['branch']}")
        if "_fehler" in head or "sha" not in head:
            print(f"  ? {name}: nicht erreichbar ({head.get('_fehler', 'unbekannt')})")
            continue
        if head["sha"] == src["gesichtet"]:
            print(f"    {name}: unveraendert seit {src['datum']}")
            continue
        any_new = True
        data = api(f"/repos/{src['repo']}/compare/{src['gesichtet']}...{head['sha']}")
        if "_fehler" in data:
            print(f"  ? {name}: Vergleich fehlgeschlagen ({data['_fehler']})")
            continue
        commits, verdicts = evaluate(src, data, files)
        print_source(name, src, commits, verdicts, verbose)
    if any_new:
        print("")
        print("  Gesichtet? Eintragen mit: python3 tools/check-forks.py --quittieren [Quelle]")
    print("")


def acknowledge(state, which):
    changed = False
    for name, src in state["quellen"].items():
        if which and name not in which:
            continue
        head = api(f"/repos/{src['repo']}/commits/{src['branch']}")
        if "sha" not in head:
            print(f"  ? {name}: nicht erreichbar, nicht eingetragen")
            continue
        if head["sha"] != src["gesichtet"]:
            src["gesichtet"] = head["sha"]
            src["datum"] = head["commit"]["committer"]["date"][:10]
            changed = True
        print(f"    {name}: gesichtet bis {src['gesichtet'][:10]} ({src['datum']})")
    if changed:
        save_state(state)
        print("  tools/fork-upstreams.json aktualisiert - mitcommitten.")


def single_commit(state, name, sha):
    src = state["quellen"][name]
    if os.path.isfile(sha):            # gespeicherte API-Antwort, ohne Netz
        with open(sha, encoding="utf-8") as f:
            data = json.load(f)
    else:
        data = api(f"/repos/{src['repo']}/commits/{sha}")
    if "_fehler" in data:
        print(f"  ? {data['_fehler']}")
        return 1
    files = fork_files(src["fork"])
    verdicts = [(f["filename"], classify_file(f, files)) for f in data.get("files", [])]
    print(f"  {data['sha'][:10]} {data['commit']['message'].splitlines()[0][:72]}")
    for fn, v in sorted(verdicts, key=lambda x: ORDER.index(x[1])):
        print(f"      {v:17s} {fn}")
    return 0


def main(argv):
    state = load_state()
    if argv[:1] == ["--quittieren"]:
        acknowledge(state, argv[1:])
        return 0
    if argv[:1] == ["--commit"] and len(argv) == 3:
        return single_commit(state, argv[1], argv[2])
    report(state, verbose="-v" in argv)
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
