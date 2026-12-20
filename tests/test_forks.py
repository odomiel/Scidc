"""Lage 1: Ueberwachung der Originale der drei Tk-Forks (tools/check-forks.py).

Seit 26.12.20-b20. Geprueft wird ohne Netz: der gesichtete Stand in
tools/fork-upstreams.json, der Aufruf aus build-appimage.sh und die
Relevanzbewertung an synthetischen Diffs. Die Bewertung ist eine Vorauswahl;
was hier festgehalten wird, sind die Faelle, an denen sie bei der Eichung
gegen echte Upstream-Commits (TreeCtrl, Tkhtml3) zuerst danebenlag:
RCS-Kennungen in jedem alten CVS-Commit, im Fork kommentierte Zeilen,
anders geklammerte und nur neu eingerueckte Zeilen.
"""

import importlib.util
import json
import os
import re
import tempfile
import unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def lade():
    spec = importlib.util.spec_from_file_location(
        "check_forks", os.path.join(ROOT, "tools", "check-forks.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


CF = lade()

FORK = """\
#include "html.h"
static const char rcsid[] = "$Id: demo.c,v 1.2 2009/05/17 fork $";

int
Demo(int n, char *zOrig)
{
    assert(n == strlen(zOrig));
    n += 11;  /* im Fork kommentiert */
    z = (char *)HtmlAlloc("temp", n);
    sprintf(z, "%s {width:0}", zOrig);
    while ((pEntry = Tcl_FirstHashEntry(p, &sSearch))) {
        CssCachedSearch *pCache = (CssCachedSearch *)Tcl_GetHashValue(pEntry);
        if (pCache) {
            HtmlFree(pCache->apNode);
            HtmlFree(pCache);
        }
        Tcl_DeleteHashEntry(pEntry);
    }
    result = DoSomethingImportant(interp, objv[2], argInfo);
    tree->flags |= TREE_DIRTY_DISPLAY; // im Fork nachgezogen
    return result;
}
"""

RCS_HUNK = """\
@@ -2,7 +2,7 @@
 #include "html.h"
-static const char rcsid[] = "$Id: demo.c,v 1.5 2007/07/16 upstream $";
+static const char rcsid[] = "$Id: demo.c,v 1.6 2007/10/27 upstream $";

"""


class TestStand(unittest.TestCase):
    """tools/fork-upstreams.json: der gesichtete Stand je Quelle."""

    def setUp(self):
        self.state = CF.load_state()

    def test_alle_drei_forks_sind_ueberwacht(self):
        forks = {q["fork"] for q in self.state["quellen"].values()}
        self.assertEqual(forks, {"src/tk/text", "src/tk/treectrl", "src/tk/html"})

    def test_eintraege_sind_vollstaendig(self):
        for name, q in self.state["quellen"].items():
            with self.subTest(quelle=name):
                self.assertTrue(os.path.isdir(os.path.join(ROOT, q["fork"])), q["fork"])
                self.assertRegex(q["repo"], r"^[\w.-]+/[\w.-]+$")
                self.assertTrue(q["branch"])
                self.assertRegex(q["gesichtet"], r"^[0-9a-f]{40}$")
                self.assertRegex(q["datum"], r"^\d{4}-\d{2}-\d{2}$")

    def test_tagespruefung_ruft_es_auf(self):
        with open(os.path.join(ROOT, "build-appimage.sh"), encoding="utf-8") as f:
            text = f.read()
        block = text[text.index("UPDATE_STAMP="):text.index('echo "$UPDATE_TODAY"')]
        self.assertIn("tools/check-forks.py", block)
        self.assertRegex(block, r"check-forks\.py \|\| true")


class TestBewertung(unittest.TestCase):

    def test_geaenderter_code_steht_im_fork(self):
        patch = """\
@@ -10,3 +10,3 @@
     z = (char *)HtmlAlloc("temp", n);
-    sprintf(z, "%s {width:0}", zOrig);
+    snprintf(z, n, "%s {width:0}", zOrig);
"""
        self.assertEqual(CF.classify_patch(patch, FORK), "anwendbar")

    def test_schon_drin_trotz_kommentar_im_fork(self):
        patch = """\
@@ -236,3 +236,3 @@
     assert(n == strlen(zOrig));
-    n += 14;
+    n += 11;
"""
        self.assertEqual(CF.classify_patch(patch, FORK), "schon drin")

    def test_schon_drin_trotz_zeilenkommentar_im_fork(self):
        patch = """\
@@ -18,3 +18,3 @@
     result = DoSomethingImportant(interp, objv[2], argInfo);
-    tree->flags |= TREE_DIRTY_ITEMS;
+    tree->flags |= TREE_DIRTY_DISPLAY;
"""
        self.assertEqual(CF.classify_patch(patch, FORK), "schon drin")

    def test_rcs_kennung_zaehlt_nicht(self):
        patch = RCS_HUNK + """\
@@ -236,3 +236,3 @@
     assert(n == strlen(zOrig));
-    n += 14;
+    n += 11;
"""
        self.assertEqual(CF.classify_patch(patch, FORK), "schon drin")

    def test_neu_eingerueckt_und_anders_geklammert(self):
        patch = RCS_HUNK + """\
@@ -100,8 +100,10 @@
         CssCachedSearch *pCache = (CssCachedSearch *)Tcl_GetHashValue(pEntry);
-        HtmlFree(pCache->apNode);
-        HtmlFree(pCache);
+\tif( pCache ){
+\t  HtmlFree(pCache->apNode);
+\t  HtmlFree(pCache);
+\t}
         Tcl_DeleteHashEntry(pEntry);
"""
        self.assertEqual(CF.classify_patch(patch, FORK), "schon drin")

    def test_fork_hat_anderen_code(self):
        patch = """\
@@ -50,3 +50,3 @@
     int spanCount = Item_GetSpans(tree, item, spans);
-    memset(spans, 0, sizeof(int) * count);
+    memset(spans, 0, sizeof(int) * (count + 1));
"""
        self.assertEqual(CF.classify_patch(patch, FORK), "abgewichen")

    def test_nur_rcs_kennung_ist_nicht_anwendbar(self):
        self.assertEqual(CF.classify_patch(RCS_HUNK, FORK), "abgewichen")

    def test_einfuegen_an_bekannter_stelle(self):
        patch = """\
@@ -18,2 +18,4 @@
     result = DoSomethingImportant(interp, objv[2], argInfo);
+    if (result != TCL_OK) {
+        CleanupAfterFailure(interp);
+    }
     tree->flags |= TREE_DIRTY_DISPLAY;
"""
        self.assertEqual(CF.classify_patch(patch, FORK), "anwendbar")


class TestDateien(unittest.TestCase):

    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        os.makedirs(os.path.join(self.tmp.name, "fork", "sub"))
        with open(os.path.join(self.tmp.name, "fork", "sub", "demo.c"), "w") as f:
            f.write(FORK)
        self.files = CF.fork_files("fork", root=self.tmp.name)

    def tearDown(self):
        self.tmp.cleanup()

    def test_ohne_gegenstueck(self):
        for fn in ("win/tkWinDemo.c", "macosx/demo.m", "tests/demo.test", "hv3/hv3.tcl"):
            with self.subTest(datei=fn):
                self.assertEqual(CF.classify_file({"filename": fn, "patch": "@@"}, self.files),
                                 "ohne Gegenstueck")

    def test_gegenstueck_nach_dateiname_in_unterverzeichnis(self):
        e = {"filename": "generic/demo.c",
             "patch": "@@ -1 +1 @@\n-    n += 11;\n+    n += 12;\n"}
        self.assertEqual(CF.classify_file(e, self.files), "anwendbar")

    def test_zu_grosser_diff_wird_gemeldet(self):
        self.assertEqual(CF.classify_file({"filename": "src/demo.c"}, self.files), "Diff zu gross")


class TestFehlerbehebung(unittest.TestCase):

    def test_nachrichten(self):
        for msg, erwartet in [
                ("Fixed Brian Griffin's 1-in-a-million crash.", True),
                ("Fix a crash caused by an !important qualifier", True),
                ("Prevent segfault in css.c", True),
                ("Refactor workflow to build Tcl and Tk 9 from source", False),
                ("Update README\n\nfixes typo", False),     # nur die erste Zeile zaehlt
        ]:
            with self.subTest(msg=msg):
                self.assertEqual(CF.is_fix(msg), erwartet)


if __name__ == "__main__":
    unittest.main()
