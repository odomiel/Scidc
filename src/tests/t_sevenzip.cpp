// ======================================================================
// util::sevenzip -- SC7-Archive (Scidc2go) lesen und schreiben.
//
// Drei Richtungen:
//
//   * Fremde Archive: die beiden Testdateien aus Scidc2go, mit 7-Zip
//     erzeugt -- eines solid, eines mit Unterordner. Sie muessen Byte
//     fuer Byte die Datenbank liefern, die neben ihnen liegt.
//   * Eigene Archive: Umlauf ueber create() und extract(), mit einer
//     leeren Datei (die hat im 7z-Format keinen Strom und laeuft ueber
//     kEmptyStream/kEmptyFile) und einem Namen mit Umlaut (UTF-16 im
//     Kopf).
//   * Praeparierte Archive: Namen mit "..", doppelte Namen, verfaelschte
//     Daten, abgeschnittene Dateien. Dafuer wird ein eigenes Archiv im
//     Kopf umgeschrieben und dessen CRCs neu berechnet -- sonst wiese
//     schon die Kopfpruefung es ab, und der Fall belegte nichts.
//
// Dass ein Archiv dieses Schreibers auch von *anderen* Lesern angenommen
// wird, kann diese Reihe nicht zeigen; das ist beim Einbau mit
// libarchive nachgemessen (CHANGELOG 26.12.05-b1).
// ======================================================================

#include "t_assert.h"
#include "t_sevenzip_data.h"

#include "u_sevenzip.h"

#include "lzma/7zCrc.h"

#include "m_string.h"
#include "m_vector.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <dirent.h>
#include <sys/stat.h>

using namespace util;

namespace {

typedef sevenzip::StringList StringList;


struct TempDir
{
	TempDir()
	{
		char const* tmp = getenv("TMPDIR");
		m_path.assign(tmp && *tmp ? tmp : "/tmp");
		m_path.append("/dbtest-7z-XXXXXX");
		if (!mkdtemp(m_path.data()))
			m_path.clear();
	}

	~TempDir() { remove(m_path); }

	static void remove(mstl::string const& dir)
	{
		if (dir.empty())
			return;

		if (DIR* d = opendir(dir))
		{
			while (struct dirent* e = readdir(d))
			{
				mstl::string name(e->d_name);

				if (name == "." || name == "..")
					continue;

				mstl::string path(dir + "/" + name);
				struct stat st;

				if (lstat(path, &st) == 0 && S_ISDIR(st.st_mode))
					remove(path);
				else
					unlink(path);
			}

			closedir(d);
		}

		rmdir(dir);
	}

	mstl::string operator/(char const* name) const { return m_path + "/" + name; }

	mstl::string m_path;
};


bool
writeFile(mstl::string const& path, void const* data, size_t size)
{
	FILE* fp = fopen(path, "wb");

	if (!fp)
		return false;

	bool ok = fwrite(data, 1, size, fp) == size;
	return fclose(fp) == 0 && ok;
}


mstl::string
readFile(mstl::string const& path)
{
	mstl::string result;
	FILE* fp = fopen(path, "rb");

	if (fp)
	{
		char buf[4096];
		size_t n;

		while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
			result.append(buf, n);

		fclose(fp);
	}

	return result;
}


bool
sameContent(mstl::string const& path, void const* data, size_t size)
{
	mstl::string s(readFile(path));
	return s.size() == size && memcmp(s.data(), data, size) == 0;
}


unsigned
countFiles(mstl::string const& dir)
{
	unsigned n = 0;

	if (DIR* d = opendir(dir))
	{
		while (struct dirent* e = readdir(d))
		{
			if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0)
				++n;
		}

		closedir(d);
	}

	return n;
}


bool
fileExists(mstl::string const& path)
{
	struct stat st;
	return stat(path, &st) == 0;
}


uint64_t
getLE(mstl::string const& s, size_t pos, unsigned n)
{
	uint64_t v = 0;

	for (unsigned i = n; i > 0; --i)
		v = (v << 8) | static_cast<unsigned char>(s[pos + i - 1]);

	return v;
}


void
putLE(mstl::string& s, size_t pos, uint64_t v, unsigned n)
{
	for (unsigned i = 0; i < n; ++i, v >>= 8)
		s[pos + i] = char(v & 0xff);
}


/// Ersetzt im Namensbereich des Kopfes einen UTF-16-Namen durch einen
/// gleich langen und rechnet beide CRCs neu. Liefert false, wenn der Name
/// nicht genau einmal vorkommt.
bool
renameInHeader(mstl::string& archive, char const* from, char const* to)
{
	size_t len = strlen(from);

	if (strlen(to) != len || archive.size() < 32)
		return false;

	uint64_t offset = getLE(archive, 12, 8);
	uint64_t size = getLE(archive, 20, 8);
	size_t start = 32 + size_t(offset);

	if (start + size != archive.size())
		return false;

	mstl::string needle, repl;

	for (size_t i = 0; i < len; ++i)
	{
		needle.append(from[i]); needle.append('\0');
		repl.append(to[i]); repl.append('\0');
	}

	size_t found = mstl::string::npos;
	unsigned count = 0;

	for (size_t i = start; i + needle.size() <= archive.size(); ++i)
	{
		if (memcmp(archive.data() + i, needle.data(), needle.size()) == 0)
		{
			found = i;
			++count;
		}
	}

	if (count != 1)
		return false;

	memcpy(archive.data() + found, repl.data(), repl.size());
	putLE(archive, 28, CrcCalc(archive.data() + start, size_t(size)), 4);
	putLE(archive, 8, CrcCalc(archive.data() + 12, 20), 4);
	return true;
}


bool
hasEntry(sevenzip::Entries const& entries, char const* name)
{
	for (unsigned i = 0; i < entries.size(); ++i)
	{
		if (entries[i].name == name)
			return true;
	}

	return false;
}


/// Packt zwei kleine PGN-Dateien mit den Namen a und b in ein Archiv und
/// liefert dessen Bytes.
mstl::string
packTwo(TempDir const& tmp, char const* a, char const* b, char const* textA, char const* textB)
{
	mstl::string pa(tmp / a), pb(tmp / b), arc(tmp / "two.sc7"), error;

	writeFile(pa, textA, strlen(textA));
	writeFile(pb, textB, strlen(textB));

	StringList files;
	files.push_back(pa);
	files.push_back(pb);

	if (!sevenzip::create(arc, files, error))
		return mstl::string();

	mstl::string result(readFile(arc));
	unlink(pa); unlink(pb); unlink(arc);
	return result;
}

} // namespace


// --- Archive von Scidc2go ---------------------------------------------

TEST(SevenZip, the_solid_archive_of_scidc2go_yields_the_si5_database)
{
	TempDir tmp;
	mstl::string arc(tmp / "s5.sc7"), error;
	CHECK(writeFile(arc, Data_s5_sc7, sizeof(Data_s5_sc7)));

	sevenzip::Entries entries;
	CHECK(sevenzip::list(arc, entries, error));
	CHECK_EQ(error, "");
	CHECK(hasEntry(entries, "s5.si5"));
	CHECK(hasEntry(entries, "s5.sg5"));
	CHECK(hasEntry(entries, "s5.sn5"));

	StringList files;
	CHECK(sevenzip::findDatabase(entries, files, error));
	CHECK_EQ(long(files.size()), 3);
	if (files.size() == 3)
	{
		CHECK_EQ(files[0], "s5.si5");	// Hauptdatei zuerst
		CHECK_EQ(files[1], "s5.sg5");
		CHECK_EQ(files[2], "s5.sn5");
	}

	mstl::string out(tmp / "out");
	mkdir(out, 0700);
	CHECK(sevenzip::extract(arc, out, files, error));
	CHECK_EQ(error, "");
	CHECK(sameContent(out + "/s5.si5", Data_s5_si5, sizeof(Data_s5_si5)));
	CHECK(sameContent(out + "/s5.sg5", Data_s5_sg5, sizeof(Data_s5_sg5)));
	CHECK(sameContent(out + "/s5.sn5", Data_s5_sn5, sizeof(Data_s5_sn5)));
	CHECK_EQ(long(countFiles(out)), 3);	// keine Zwischendateien
}


TEST(SevenZip, the_folder_in_the_archive_of_scidc2go_is_ignored)
{
	TempDir tmp;
	mstl::string arc(tmp / "sample.sc7"), error;
	CHECK(writeFile(arc, Data_sample_sc7, sizeof(Data_sample_sc7)));

	sevenzip::Entries entries;
	CHECK(sevenzip::list(arc, entries, error));
	CHECK(hasEntry(entries, "sample.pgn"));
	CHECK(!hasEntry(entries, "partien/sample.pgn"));
	CHECK(!hasEntry(entries, "partien"));	// der Ordner selbst

	StringList files;
	CHECK(sevenzip::findDatabase(entries, files, error));
	CHECK_EQ(long(files.size()), 1);

	mstl::string out(tmp / "out");
	mkdir(out, 0700);
	CHECK(sevenzip::extract(arc, out, files, error));
	CHECK(sameContent(out + "/sample.pgn", Data_sample_pgn, sizeof(Data_sample_pgn)));
	CHECK(!fileExists(out + "/partien"));
}


// --- Eigene Archive ---------------------------------------------------

TEST(SevenZip, a_round_trip_keeps_every_byte)
{
	TempDir tmp;
	mstl::string src(tmp / "src"), out(tmp / "out"), arc(tmp / "db.sc7"), error;
	mkdir(src, 0700);
	mkdir(out, 0700);

	// Gross genug fuer mehrere LZMA2-Teilstuecke, schlecht komprimierbar.
	mstl::string big;
	uint32_t x = 12345;
	for (unsigned i = 0; i < 300000; ++i)
	{
		x = x*1103515245u + 12345u;
		big.append(char((x >> 16) & (i % 7 == 0 ? 0xff : 0x0f)));
	}

	char const* umlaut = "Sch\xc3\xa4" "fer.si5";	// "Schaefer" mit ae als UTF-8

	StringList files;
	files.push_back(src + "/" + umlaut);
	files.push_back(src + "/Sch\xc3\xa4" "fer.sg5");
	files.push_back(src + "/Sch\xc3\xa4" "fer.sn5");

	CHECK(writeFile(files[0], big.data(), big.size()));
	CHECK(writeFile(files[1], "", 0));
	CHECK(writeFile(files[2], "names", 5));

	CHECK(sevenzip::create(arc, files, error));
	CHECK_EQ(error, "");
	CHECK_EQ(long(countFiles(tmp.m_path)), 3);	// src, out, db.sc7 -- keine Zwischendatei

	mstl::string bytes(readFile(arc));
	CHECK(bytes.size() > 32 && memcmp(bytes.data(), "7z\xbc\xaf\x27\x1c", 6) == 0);

	sevenzip::Entries entries;
	CHECK(sevenzip::list(arc, entries, error));
	CHECK_EQ(long(entries.size()), 3);
	CHECK(hasEntry(entries, umlaut));

	for (unsigned i = 0; i < entries.size(); ++i)
	{
		if (entries[i].name == "Sch\xc3\xa4" "fer.sg5")
			CHECK_EQ(long(entries[i].size), 0);
	}

	StringList found;
	CHECK(sevenzip::findDatabase(entries, found, error));
	CHECK_EQ(long(found.size()), 3);
	CHECK(sevenzip::extract(arc, out, found, error));
	CHECK_EQ(error, "");

	CHECK(sameContent(out + "/" + umlaut, big.data(), big.size()));
	CHECK(sameContent(out + "/Sch\xc3\xa4" "fer.sg5", "", 0));
	CHECK(sameContent(out + "/Sch\xc3\xa4" "fer.sn5", "names", 5));
	CHECK_EQ(long(countFiles(out)), 3);
}


TEST(SevenZip, create_replaces_an_existing_archive)
{
	TempDir tmp;
	mstl::string arc(tmp / "x.sc7"), pgn(tmp / "x.pgn"), error;
	CHECK(writeFile(arc, "old", 3));
	CHECK(writeFile(pgn, "1. e4 *\n", 8));

	StringList files;
	files.push_back(pgn);
	CHECK(sevenzip::create(arc, files, error));

	sevenzip::Entries entries;
	CHECK(sevenzip::list(arc, entries, error));
	CHECK(hasEntry(entries, "x.pgn"));
}


TEST(SevenZip, create_rejects_two_files_with_the_same_name)
{
	TempDir tmp;
	mstl::string a(tmp / "a"), b(tmp / "b"), arc(tmp / "x.sc7"), error;
	mkdir(a, 0700);
	mkdir(b, 0700);
	CHECK(writeFile(a + "/x.pgn", "*\n", 2));
	CHECK(writeFile(b + "/x.pgn", "*\n", 2));

	StringList files;
	files.push_back(a + "/x.pgn");
	files.push_back(b + "/x.pgn");
	CHECK(!sevenzip::create(arc, files, error));
	CHECK(error.find("duplicate") != mstl::string::npos);
	CHECK(!fileExists(arc));
	CHECK_EQ(long(countFiles(tmp.m_path)), 2);
}


// --- Datenbank erkennen -----------------------------------------------

TEST(SevenZip, find_database_follows_the_order_of_the_format_description)
{
	sevenzip::Entries e(4);
	e[0].name = "a.pgn";
	e[1].name = "b.sci";
	e[2].name = "b.scg";
	e[3].name = "b.scn";

	StringList files;
	mstl::string error;
	CHECK(sevenzip::findDatabase(e, files, error));
	CHECK(files.size() == 3 && files[0] == "b.sci");	// sci vor pgn

	e[2].name = "c.scg";	// anderer Basisname
	CHECK(!sevenzip::findDatabase(e, files, error));
	CHECK(error.find("b.scg") != mstl::string::npos);
	CHECK(files.empty());

	sevenzip::Entries none(2);
	none[0].name = "readme.txt";
	none[1].name = "x.ssc";
	CHECK(!sevenzip::findDatabase(none, files, error));
	CHECK(error.find("no database") != mstl::string::npos);
}


// --- Praeparierte Archive ---------------------------------------------

TEST(SevenZip, a_name_climbing_out_of_the_folder_stays_inside)
{
	TempDir tmp;
	mstl::string bytes(packTwo(tmp, "zzzzzzz.pgn", "other.pgn", "1. d4 *\n", "1. c4 *\n"));
	CHECK(!bytes.empty());
	CHECK(renameInHeader(bytes, "zzzzzzz.pgn", "../../x.pgn"));

	mstl::string arc(tmp / "evil.sc7"), out(tmp / "out"), error;
	mkdir(out, 0700);
	CHECK(writeFile(arc, bytes.data(), bytes.size()));

	sevenzip::Entries entries;
	CHECK(sevenzip::list(arc, entries, error));
	CHECK(hasEntry(entries, "x.pgn"));
	CHECK(!hasEntry(entries, "../../x.pgn"));

	StringList files;
	files.push_back("x.pgn");
	CHECK(sevenzip::extract(arc, out, files, error));
	CHECK(sameContent(out + "/x.pgn", "1. d4 *\n", 8));
	CHECK(!fileExists(tmp / "x.pgn"));

	// Auch ein Pfad, den der Aufrufer selbst hineinreicht, wird abgewiesen.
	files.clear();
	files.push_back("../x.pgn");
	CHECK(!sevenzip::extract(arc, out, files, error));
	CHECK(!fileExists(tmp / "x.pgn"));
}


TEST(SevenZip, a_name_that_is_only_dots_is_dropped)
{
	TempDir tmp;
	mstl::string bytes(packTwo(tmp, "zz", "y.pgn", "x", "*\n"));
	CHECK(renameInHeader(bytes, "zz", ".."));

	mstl::string arc(tmp / "dots.sc7"), error;
	CHECK(writeFile(arc, bytes.data(), bytes.size()));

	sevenzip::Entries entries;
	CHECK(sevenzip::list(arc, entries, error));
	CHECK_EQ(long(entries.size()), 1);
	CHECK(hasEntry(entries, "y.pgn"));
}


TEST(SevenZip, the_first_of_two_equal_names_wins)
{
	TempDir tmp;
	mstl::string bytes(packTwo(tmp, "x.pgn", "y.pgn", "first\n", "second\n"));
	CHECK(renameInHeader(bytes, "y.pgn", "x.pgn"));

	mstl::string arc(tmp / "twice.sc7"), out(tmp / "out"), error;
	mkdir(out, 0700);
	CHECK(writeFile(arc, bytes.data(), bytes.size()));

	sevenzip::Entries entries;
	CHECK(sevenzip::list(arc, entries, error));
	CHECK_EQ(long(entries.size()), 1);

	StringList files;
	files.push_back("x.pgn");
	CHECK(sevenzip::extract(arc, out, files, error));
	CHECK(sameContent(out + "/x.pgn", "first\n", 6));
}


TEST(SevenZip, corrupt_data_is_reported_and_leaves_nothing_behind)
{
	TempDir tmp;
	mstl::string text;
	for (unsigned i = 0; i < 2000; ++i)
		text.append("1. e4 e5 2. Nf3 Nc6 *\n");

	mstl::string bytes(packTwo(tmp, "x.pgn", "y.pgn", text, "*\n"));
	CHECK(bytes.size() > 64);

	// Ein Byte mitten im ersten gepackten Strom; der Kopf bleibt heil.
	bytes[40] = char(bytes[40] ^ 0x55);

	mstl::string arc(tmp / "bad.sc7"), out(tmp / "out"), error;
	mkdir(out, 0700);
	CHECK(writeFile(arc, bytes.data(), bytes.size()));

	sevenzip::Entries entries;
	CHECK(sevenzip::list(arc, entries, error));	// das Verzeichnis ist noch lesbar

	StringList files;
	files.push_back("y.pgn");	// heil
	files.push_back("x.pgn");	// verfaelscht
	CHECK(!sevenzip::extract(arc, out, files, error));
	CHECK(!error.empty());
	CHECK_EQ(long(countFiles(out)), 0);	// auch y.pgn nicht, keine Zwischendatei
}


TEST(SevenZip, a_truncated_archive_is_rejected)
{
	TempDir tmp;
	mstl::string bytes(packTwo(tmp, "x.pgn", "y.pgn", "1. e4 *\n", "*\n"));
	mstl::string arc(tmp / "short.sc7"), error;

	CHECK(writeFile(arc, bytes.data(), bytes.size() - 5));

	sevenzip::Entries entries;
	CHECK(!sevenzip::list(arc, entries, error));
	CHECK(!error.empty());

	CHECK(writeFile(arc, "PK\3\4 not a 7z archive", 22));
	CHECK(!sevenzip::list(arc, entries, error));
	CHECK(error.find("not a 7z archive") != mstl::string::npos);
}

// vi:set ts=3 sw=3:
