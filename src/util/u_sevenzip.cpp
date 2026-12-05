// ======================================================================
// util::sevenzip -- 7z-Archive lesen und schreiben, fuer SC7.
//
// Aufbau eines hier geschriebenen Archivs (7zFormat.txt aus dem LZMA SDK):
//
//   SignatureHeader   32 Byte: Kennung, Version 0.4, Zeiger auf den Kopf
//   gepackte Stroeme  je Datei mit Inhalt ein LZMA2-Strom
//   Header            unkomprimiert: Stroeme, Ordner (= Bloecke), CRCs,
//                     Dateinamen (UTF-16LE), Aenderungszeiten
//
// Jede Datei bildet einen eigenen Block (nicht solid), wie Scidc2go es
// schreibt. Leere Dateien haben keinen Strom und werden ueber
// kEmptyStream/kEmptyFile gefuehrt.
// ======================================================================

// ======================================================================
// Copyright: (C) 2026 Mirik
// ======================================================================

// ======================================================================
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// ======================================================================

#include "u_sevenzip.h"

#include "lzma/7z.h"
#include "lzma/7zCrc.h"
#include "lzma/Alloc.h"
#include "lzma/Lzma2Enc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>

using namespace util;
using namespace util::sevenzip;

namespace {

// Eintraege im Kopf (7zFormat.txt, "Property IDs").
enum
{
	kEnd						= 0x00,
	kHeader					= 0x01,
	kMainStreamsInfo		= 0x04,
	kFilesInfo				= 0x05,
	kPackInfo				= 0x06,
	kUnPackInfo				= 0x07,
	kSubStreamsInfo		= 0x08,
	kSize						= 0x09,
	kCRC						= 0x0a,
	kFolder					= 0x0b,
	kCodersUnPackSize		= 0x0c,
	kEmptyStream			= 0x0e,
	kEmptyFile				= 0x0f,
	kName						= 0x11,
	kMTime					= 0x14,
};

unsigned char const Signature[6]	= { '7', 'z', 0xbc, 0xaf, 0x27, 0x1c };
unsigned char const MethodLzma2	= 0x21;

// Scidc2go schreibt mit Stufe 4 und 4 MiB. Hier Stufe 5 mit 16 MiB: der
// Packer braucht damit gut 200 MB, der Entpacker (auch auf dem Telefon)
// nur das Woerterbuch. Kleinere Dateien verkleinern es von selbst
// (reduceSize).
int const		Level				= 5;
UInt32 const	DictSize			= UInt32(16) << 20;

size_t const	InBufSize		= size_t(1) << 18;


void
initCrc()
{
	static bool done = false;

	if (!done)
	{
		CrcGenerateTable();
		done = true;
	}
}


char const*
describe(SRes res)
{
	switch (res)
	{
		case SZ_ERROR_DATA:			return "corrupt data";
		case SZ_ERROR_MEM:			return "out of memory";
		case SZ_ERROR_CRC:			return "CRC error";
		case SZ_ERROR_UNSUPPORTED:	return "unsupported compression method or encrypted archive";
		case SZ_ERROR_PARAM:			return "invalid parameter";
		case SZ_ERROR_INPUT_EOF:	return "unexpected end of archive";
		case SZ_ERROR_OUTPUT_EOF:	return "output buffer overflow";
		case SZ_ERROR_READ:			return "read error";
		case SZ_ERROR_WRITE:			return "write error";
		case SZ_ERROR_ARCHIVE:		return "corrupt archive";
		case SZ_ERROR_NO_ARCHIVE:	return "not a 7z archive";
	}

	return "unknown error";
}


void
setError(mstl::string& error, mstl::string const& what, char const* reason)
{
	error.assign(what);
	error.append(": ");
	error.append(reason);
}


mstl::string
basename(mstl::string const& path)
{
	mstl::string::size_type n = path.rfind('/');
	return n == mstl::string::npos ? path : path.substr(n + 1);
}


mstl::string
joinPath(mstl::string const& dir, mstl::string const& name)
{
	if (dir.empty())
		return name;

	mstl::string result(dir);

	if (result.back() != '/')
		result.append('/');
	result.append(name);
	return result;
}


mstl::string
dirname(mstl::string const& path)
{
	mstl::string::size_type n = path.rfind('/');

	if (n == mstl::string::npos)
		return ".";
	if (n == 0)
		return "/";
	return path.substr(0, n);
}


void
appendUtf8(mstl::string& s, uint32_t c)
{
	if (c < 0x80)
	{
		s.append(char(c));
	}
	else if (c < 0x800)
	{
		s.append(char(0xc0 | (c >> 6)));
		s.append(char(0x80 | (c & 0x3f)));
	}
	else if (c < 0x10000)
	{
		s.append(char(0xe0 | (c >> 12)));
		s.append(char(0x80 | ((c >> 6) & 0x3f)));
		s.append(char(0x80 | (c & 0x3f)));
	}
	else
	{
		s.append(char(0xf0 | (c >> 18)));
		s.append(char(0x80 | ((c >> 12) & 0x3f)));
		s.append(char(0x80 | ((c >> 6) & 0x3f)));
		s.append(char(0x80 | (c & 0x3f)));
	}
}


// UTF-16 aus dem Archiv nach UTF-8. Einzelne Ersatzzeichenhaelften sind
// Verfaelschung und werden zu U+FFFD.
mstl::string
fromUtf16(UInt16 const* s, size_t len)
{
	mstl::string result;

	for (size_t i = 0; i < len; ++i)
	{
		uint32_t c = s[i];

		if (c >= 0xd800 && c <= 0xdbff && i + 1 < len && s[i + 1] >= 0xdc00 && s[i + 1] <= 0xdfff)
			c = 0x10000 + ((c - 0xd800) << 10) + (s[++i] - 0xdc00);
		else if (c >= 0xd800 && c <= 0xdfff)
			c = 0xfffd;

		appendUtf8(result, c);
	}

	return result;
}


// UTF-8 nach UTF-16LE fuer den Kopf, mit abschliessender Null. Liefert
// false bei ungueltigem UTF-8.
bool
appendUtf16(mstl::string& out, mstl::string const& s)
{
	unsigned char const* p = reinterpret_cast<unsigned char const*>(s.c_str());
	unsigned char const* e = p + s.size();

	while (p < e)
	{
		uint32_t c = *p++;
		unsigned more;

		if (c < 0x80)					more = 0;
		else if ((c & 0xe0) == 0xc0)	{ more = 1; c &= 0x1f; }
		else if ((c & 0xf0) == 0xe0)	{ more = 2; c &= 0x0f; }
		else if ((c & 0xf8) == 0xf0)	{ more = 3; c &= 0x07; }
		else								return false;

		if (unsigned(e - p) < more)
			return false;

		for (unsigned k = 0; k < more; ++k)
		{
			if ((*p & 0xc0) != 0x80)
				return false;
			c = (c << 6) | (*p++ & 0x3f);
		}

		if (c > 0x10ffff || (c >= 0xd800 && c <= 0xdfff))
			return false;

		if (c >= 0x10000)
		{
			c -= 0x10000;
			uint32_t hi = 0xd800 + (c >> 10);
			uint32_t lo = 0xdc00 + (c & 0x3ff);
			out.append(char(hi & 0xff)); out.append(char(hi >> 8));
			out.append(char(lo & 0xff)); out.append(char(lo >> 8));
		}
		else
		{
			out.append(char(c & 0xff));
			out.append(char(c >> 8));
		}
	}

	out.append('\0');
	out.append('\0');
	return true;
}


// Nur der Dateiname zaehlt; '/' und '\' trennen beide.
mstl::string
entryName(mstl::string const& path)
{
	mstl::string::size_type n = path.size();

	while (n > 0 && path[n - 1] != '/' && path[n - 1] != '\\')
		--n;

	return path.substr(n);
}


bool
usableName(mstl::string const& name)
{
	return !name.empty() && name != "." && name != "..";
}


// --- Lesen ------------------------------------------------------------

struct FileInStream
{
	ISeekInStream	vt;
	FILE*				fp;
};


SRes
fileRead(ISeekInStreamPtr pp, void* buf, size_t* size)
{
	FILE* fp = reinterpret_cast<FileInStream const*>(pp)->fp;

	if (*size == 0)
		return SZ_OK;

	*size = fread(buf, 1, *size, fp);
	return ferror(fp) ? SZ_ERROR_READ : SZ_OK;
}


SRes
fileSeek(ISeekInStreamPtr pp, Int64* pos, ESzSeek origin)
{
	FILE* fp = reinterpret_cast<FileInStream const*>(pp)->fp;
	int whence;

	switch (origin)
	{
		case SZ_SEEK_SET:	whence = SEEK_SET; break;
		case SZ_SEEK_CUR:	whence = SEEK_CUR; break;
		case SZ_SEEK_END:	whence = SEEK_END; break;
		default:				return SZ_ERROR_PARAM;
	}

	if (fseeko(fp, off_t(*pos), whence) != 0)
		return SZ_ERROR_READ;

	*pos = Int64(ftello(fp));
	return SZ_OK;
}


class Reader
{
public:

	Reader()
		:m_buf(0)
		,m_outBuf(0)
		,m_outBufSize(0)
		,m_blockIndex(0xffffffff)
	{
		m_in.vt.Read = fileRead;
		m_in.vt.Seek = fileSeek;
		m_in.fp = 0;
		SzArEx_Init(&m_db);
	}

	~Reader()
	{
		ISzAlloc_Free(&g_Alloc, m_outBuf);
		SzArEx_Free(&m_db, &g_Alloc);
		::free(m_buf);
		if (m_in.fp)
			fclose(m_in.fp);
	}

	bool open(mstl::string const& path, mstl::string& error)
	{
		initCrc();

		if (!(m_in.fp = fopen(path, "rb")))
		{
			setError(error, path, strerror(errno));
			return false;
		}

		if (!(m_buf = static_cast<Byte*>(::malloc(InBufSize))))
		{
			setError(error, path, describe(SZ_ERROR_MEM));
			return false;
		}

		LookToRead2_CreateVTable(&m_look, False);
		m_look.realStream = &m_in.vt;
		m_look.buf = m_buf;
		m_look.bufSize = InBufSize;
		LookToRead2_INIT(&m_look);

		SRes res = SzArEx_Open(&m_db, &m_look.vt, &g_Alloc, &g_Alloc);

		if (res != SZ_OK)
		{
			setError(error, path, describe(res));
			return false;
		}

		return true;
	}

	void entries(Entries& result)
	{
		mstl::vector<UInt16> buf;

		result.clear();

		for (UInt32 i = 0; i < m_db.NumFiles; ++i)
		{
			if (SzArEx_IsDir(&m_db, i))
				continue;

			size_t len = SzArEx_GetFileNameUtf16(&m_db, i, 0);
			buf.resize(len + 1);
			SzArEx_GetFileNameUtf16(&m_db, i, &buf[0]);

			size_t n = 0;
			while (n < len && buf[n] != 0)
				++n;

			mstl::string name(entryName(fromUtf16(&buf[0], n)));

			if (!usableName(name))
				continue;

			bool seen = false;

			for (unsigned k = 0; k < result.size() && !seen; ++k)
				seen = result[k].name == name;

			if (!seen)
			{
				Entry& e = result.push_back();
				e.name = name;
				e.size = SzArEx_GetFileSize(&m_db, i);
				e.index = i;
			}
		}
	}

	SRes extract(unsigned index, Byte const*& data, size_t& size)
	{
		size_t offset = 0;
		size = 0;

		SRes res = SzArEx_Extract(	&m_db,
											&m_look.vt,
											index,
											&m_blockIndex,
											&m_outBuf,
											&m_outBufSize,
											&offset,
											&size,
											&g_Alloc,
											&g_Alloc);

		data = m_outBuf ? m_outBuf + offset : 0;
		return res;
	}

private:

	FileInStream	m_in;
	CLookToRead2	m_look;
	CSzArEx			m_db;
	Byte*				m_buf;
	Byte*				m_outBuf;
	size_t			m_outBufSize;
	UInt32			m_blockIndex;
};


mode_t
fileMode()
{
	mode_t mask = umask(0);
	umask(mask);
	return 0666 & ~mask;
}


bool
writeAll(int fd, Byte const* data, size_t size)
{
	while (size > 0)
	{
		ssize_t n = ::write(fd, data, size);

		if (n < 0)
		{
			if (errno == EINTR)
				continue;
			return false;
		}

		data += n;
		size -= size_t(n);
	}

	return true;
}


// --- Schreiben --------------------------------------------------------

struct OutStream
{
	ISeqOutStream	vt;
	FILE*				fp;
	uint64_t			written;
};


size_t
outWrite(ISeqOutStreamPtr pp, void const* buf, size_t size)
{
	OutStream* p = const_cast<OutStream*>(reinterpret_cast<OutStream const*>(pp));
	size_t n = fwrite(buf, 1, size, p->fp);
	p->written += n;
	return n;
}


struct InStream
{
	ISeqInStream	vt;
	FILE*				fp;
	UInt32			crc;
	uint64_t			read;
};


SRes
inRead(ISeqInStreamPtr pp, void* buf, size_t* size)
{
	InStream* p = const_cast<InStream*>(reinterpret_cast<InStream const*>(pp));

	if (*size == 0)
		return SZ_OK;

	*size = fread(buf, 1, *size, p->fp);

	if (ferror(p->fp))
		return SZ_ERROR_READ;

	p->crc = CrcUpdate(p->crc, buf, *size);
	p->read += *size;
	return SZ_OK;
}


class Buffer
{
public:

	void byte(unsigned b) { m_data.append(char(b & 0xff)); }

	void uint32(uint32_t v)
	{
		for (unsigned i = 0; i < 4; ++i, v >>= 8)
			byte(v);
	}

	void uint64(uint64_t v)
	{
		for (unsigned i = 0; i < 8; ++i, v >>= 8)
			byte(unsigned(v));
	}

	// Zahl in der variablen Laenge von 7z: die fuehrenden Einsen des ersten
	// Bytes geben die Zahl der Folgebytes an (7zOut.cpp, WriteNumber).
	void number(uint64_t v)
	{
		unsigned first = 0;
		unsigned mask = 0x80;
		unsigned i;

		for (i = 0; i < 8; ++i)
		{
			if (v < (uint64_t(1) << (7*(i + 1))))
			{
				first |= unsigned(v >> (8*i));
				break;
			}

			first |= mask;
			mask >>= 1;
		}

		byte(first);

		for ( ; i > 0; --i, v >>= 8)
			byte(unsigned(v));
	}

	void bits(mstl::vector<unsigned char> const& v)
	{
		unsigned b = 0;
		unsigned mask = 0x80;

		for (unsigned i = 0; i < v.size(); ++i)
		{
			if (v[i])
				b |= mask;

			if ((mask >>= 1) == 0)
			{
				byte(b);
				b = 0;
				mask = 0x80;
			}
		}

		if (mask != 0x80)
			byte(b);
	}

	void append(mstl::string const& s) { m_data.append(s); }

	unsigned char const* data() const	{ return reinterpret_cast<unsigned char const*>(m_data.data()); }
	size_t size() const						{ return m_data.size(); }

private:

	mstl::string m_data;
};


struct Item
{
	mstl::string	path;
	mstl::string	name;
	uint64_t			size;
	uint64_t			mtime;		// FILETIME: 100 ns seit 1601
	uint64_t			packSize;
	UInt32			crc;
	unsigned			prop;
};


bool
encode(OutStream& out, Item& item, mstl::string& error)
{
	FILE* fp = fopen(item.path, "rb");

	if (!fp)
	{
		setError(error, item.path, strerror(errno));
		return false;
	}

	CLzma2EncHandle enc = Lzma2Enc_Create(&g_Alloc, &g_BigAlloc);

	if (!enc)
	{
		fclose(fp);
		setError(error, item.path, describe(SZ_ERROR_MEM));
		return false;
	}

	CLzma2EncProps props;
	Lzma2EncProps_Init(&props);
	props.lzmaProps.level = Level;
	props.lzmaProps.dictSize = DictSize;
	props.lzmaProps.reduceSize = item.size;

	InStream in;
	in.vt.Read = inRead;
	in.fp = fp;
	in.crc = CRC_INIT_VAL;
	in.read = 0;

	uint64_t start = out.written;
	SRes res = Lzma2Enc_SetProps(enc, &props);

	if (res == SZ_OK)
	{
		Lzma2Enc_SetDataSize(enc, item.size);
		item.prop = Lzma2Enc_WriteProperties(enc);
		res = Lzma2Enc_Encode2(enc, &out.vt, 0, 0, &in.vt, 0, 0, 0);
	}

	Lzma2Enc_Destroy(enc);
	fclose(fp);

	if (res != SZ_OK)
	{
		setError(error, item.path, describe(res));
		return false;
	}

	// Waehrend des Packens veraendert -- das Archiv stimmte nicht mehr mit
	// der Datenbank ueberein, die der Benutzer zu packen meinte.
	if (in.read != item.size)
	{
		setError(error, item.path, "file changed while packing");
		return false;
	}

	item.crc = CRC_GET_DIGEST(in.crc);
	item.packSize = out.written - start;
	return true;
}


void
buildHeader(Buffer& h, mstl::vector<Item> const& items)
{
	mstl::vector<Item const*> streams;
	mstl::vector<unsigned char> emptyStream;

	for (unsigned i = 0; i < items.size(); ++i)
	{
		emptyStream.push_back(items[i].size == 0);
		if (items[i].size > 0)
			streams.push_back(&items[i]);
	}

	h.byte(kHeader);

	if (!streams.empty())
	{
		h.byte(kMainStreamsInfo);

		h.byte(kPackInfo);
		h.number(0);
		h.number(streams.size());
		h.byte(kSize);
		for (unsigned i = 0; i < streams.size(); ++i)
			h.number(streams[i]->packSize);
		h.byte(kEnd);

		h.byte(kUnPackInfo);
		h.byte(kFolder);
		h.number(streams.size());
		h.byte(0);	// nicht ausgelagert
		for (unsigned i = 0; i < streams.size(); ++i)
		{
			h.number(1);					// ein Kodierer
			h.byte(0x20 | 1);				// mit Eigenschaften, Kennung 1 Byte lang
			h.byte(MethodLzma2);
			h.number(1);					// Laenge der Eigenschaften
			h.byte(streams[i]->prop);
		}
		h.byte(kCodersUnPackSize);
		for (unsigned i = 0; i < streams.size(); ++i)
			h.number(streams[i]->size);
		h.byte(kEnd);

		h.byte(kSubStreamsInfo);
		h.byte(kCRC);
		h.byte(1);	// alle vorhanden
		for (unsigned i = 0; i < streams.size(); ++i)
			h.uint32(streams[i]->crc);
		h.byte(kEnd);

		h.byte(kEnd);
	}

	h.byte(kFilesInfo);
	h.number(items.size());

	if (streams.size() < items.size())
	{
		Buffer b;
		b.bits(emptyStream);
		h.byte(kEmptyStream);
		h.number(b.size());
		h.append(mstl::string(reinterpret_cast<char const*>(b.data()), b.size()));

		// Jeder Eintrag ohne Strom ist eine leere Datei, kein Verzeichnis.
		mstl::vector<unsigned char> emptyFile(items.size() - streams.size(), true);
		Buffer f;
		f.bits(emptyFile);
		h.byte(kEmptyFile);
		h.number(f.size());
		h.append(mstl::string(reinterpret_cast<char const*>(f.data()), f.size()));
	}

	mstl::string names;
	for (unsigned i = 0; i < items.size(); ++i)
		appendUtf16(names, items[i].name);	// in create() schon geprueft

	h.byte(kName);
	h.number(names.size() + 1);
	h.byte(0);	// nicht ausgelagert
	h.append(names);

	h.byte(kMTime);
	h.number(2 + 8*items.size());
	h.byte(1);	// alle vorhanden
	h.byte(0);	// nicht ausgelagert
	for (unsigned i = 0; i < items.size(); ++i)
		h.uint64(items[i].mtime);

	h.byte(kEnd);	// kFilesInfo
	h.byte(kEnd);	// kHeader
}

} // namespace


bool
sevenzip::list(mstl::string const& archive, Entries& result, mstl::string& error)
{
	Reader reader;

	if (!reader.open(archive, error))
		return false;

	reader.entries(result);
	return true;
}


bool
sevenzip::extract(mstl::string const& archive,
						mstl::string const& dir,
						StringList const& names,
						mstl::string& error)
{
	Reader reader;

	if (!reader.open(archive, error))
		return false;

	Entries entries;
	reader.entries(entries);

	mstl::vector<unsigned> indices;

	for (unsigned i = 0; i < names.size(); ++i)
	{
		unsigned k = 0;

		while (k < entries.size() && entries[k].name != names[i])
			++k;

		if (k == entries.size() || !usableName(entryName(names[i])) || entryName(names[i]) != names[i])
		{
			setError(error, archive, "missing file in archive: ");
			error.append(names[i]);
			return false;
		}

		indices.push_back(entries[k].index);
	}

	// Erst alles unter Zwischennamen schreiben, dann umbenennen: scheitert
	// die dritte Datei, sind die ersten beiden noch nicht ersetzt.
	StringList temps;
	mode_t mode = fileMode();
	bool ok = true;

	for (unsigned i = 0; i < indices.size() && ok; ++i)
	{
		Byte const* data;
		size_t size;
		SRes res = reader.extract(indices[i], data, size);

		if (res != SZ_OK)
		{
			setError(error, archive, describe(res));
			ok = false;
			break;
		}

		mstl::string temp(joinPath(dir, "." + names[i] + ".XXXXXX"));
		int fd = mkstemp(temp.data());

		if (fd < 0)
		{
			setError(error, joinPath(dir, names[i]), strerror(errno));
			ok = false;
			break;
		}

		temps.push_back(temp);

		if (!writeAll(fd, data, size) || fchmod(fd, mode) != 0)
		{
			setError(error, temp, strerror(errno));
			ok = false;
		}

		if (::close(fd) != 0 && ok)
		{
			setError(error, temp, strerror(errno));
			ok = false;
		}
	}

	for (unsigned i = 0; i < temps.size() && ok; ++i)
	{
		mstl::string target(joinPath(dir, names[i]));

		if (::rename(temps[i], target) != 0)
		{
			setError(error, target, strerror(errno));
			ok = false;
		}
		else
		{
			temps[i].clear();
		}
	}

	for (unsigned i = 0; i < temps.size(); ++i)
	{
		if (!temps[i].empty())
			::unlink(temps[i]);
	}

	return ok;
}


bool
sevenzip::create(mstl::string const& archive, StringList const& files, mstl::string& error)
{
	initCrc();

	if (files.empty())
	{
		setError(error, archive, "nothing to pack");
		return false;
	}

	mstl::vector<Item> items;

	for (unsigned i = 0; i < files.size(); ++i)
	{
		struct stat st;

		if (::stat(files[i], &st) != 0)
		{
			setError(error, files[i], strerror(errno));
			return false;
		}

		if (!S_ISREG(st.st_mode))
		{
			setError(error, files[i], "not a regular file");
			return false;
		}

		Item& item = items.push_back();
		item.path = files[i];
		item.name = basename(files[i]);
		item.size = uint64_t(st.st_size);
		item.mtime = (uint64_t(st.st_mtime) + 11644473600ull)*10000000ull
						+ uint64_t(st.st_mtim.tv_nsec/100);
		item.packSize = 0;
		item.crc = 0;
		item.prop = 0;

		mstl::string probe;

		if (!usableName(item.name) || !appendUtf16(probe, item.name))
		{
			setError(error, files[i], "unusable file name");
			return false;
		}

		for (unsigned k = 0; k < i; ++k)
		{
			if (items[k].name == item.name)
			{
				setError(error, files[i], "duplicate file name");
				return false;
			}
		}
	}

	mstl::string temp(joinPath(dirname(archive), "." + basename(archive) + ".XXXXXX"));
	int fd = mkstemp(temp.data());

	if (fd < 0)
	{
		setError(error, archive, strerror(errno));
		return false;
	}

	OutStream out;
	out.vt.Write = outWrite;
	out.fp = fdopen(fd, "wb");
	out.written = 0;

	if (!out.fp)
	{
		setError(error, archive, strerror(errno));
		::close(fd);
		::unlink(temp);
		return false;
	}

	bool ok = true;
	unsigned char start[32];
	memset(start, 0, sizeof(start));

	if (fwrite(start, 1, sizeof(start), out.fp) != sizeof(start))
	{
		setError(error, temp, strerror(errno));
		ok = false;
	}

	for (unsigned i = 0; i < items.size() && ok; ++i)
	{
		if (items[i].size > 0)
			ok = encode(out, items[i], error);
	}

	if (ok)
	{
		Buffer header;
		buildHeader(header, items);

		uint64_t nextHeaderOffset = out.written;

		if (fwrite(header.data(), 1, header.size(), out.fp) != header.size())
		{
			setError(error, temp, strerror(errno));
			ok = false;
		}
		else
		{
			Buffer tail;
			tail.uint64(nextHeaderOffset);
			tail.uint64(header.size());
			tail.uint32(CrcCalc(header.data(), header.size()));

			Buffer sig;
			for (unsigned i = 0; i < sizeof(Signature); ++i)
				sig.byte(Signature[i]);
			sig.byte(0);	// Version 0.4
			sig.byte(4);
			sig.uint32(CrcCalc(tail.data(), tail.size()));

			if (	fseeko(out.fp, 0, SEEK_SET) != 0
				|| fwrite(sig.data(), 1, sig.size(), out.fp) != sig.size()
				|| fwrite(tail.data(), 1, tail.size(), out.fp) != tail.size()
				|| fflush(out.fp) != 0
				|| fsync(fileno(out.fp)) != 0
				|| fchmod(fileno(out.fp), fileMode()) != 0)
			{
				setError(error, temp, strerror(errno));
				ok = false;
			}
		}
	}

	if (fclose(out.fp) != 0 && ok)
	{
		setError(error, temp, strerror(errno));
		ok = false;
	}

	if (ok && ::rename(temp, archive) != 0)
	{
		setError(error, archive, strerror(errno));
		ok = false;
	}

	if (!ok)
		::unlink(temp);

	return ok;
}


bool
sevenzip::findDatabase(Entries const& entries, StringList& files, mstl::string& error)
{
	// Reihenfolge und Pflichtdateien aus docs/sc7.md von Scidc2go.
	static char const* const Formats[][3] =
	{
		{ "si5", "sg5", "sn5" },
		{ "si4", "sg4", "sn4" },
		{ "si3", "sg3", "sn3" },
		{ "sci", "scg", "scn" },
		{ "pgn", 0, 0 },
	};

	files.clear();
	error.clear();

	for (unsigned f = 0; f < sizeof(Formats)/sizeof(Formats[0]); ++f)
	{
		mstl::string suffix(".");
		suffix.append(Formats[f][0]);

		for (unsigned i = 0; i < entries.size(); ++i)
		{
			mstl::string const& name = entries[i].name;

			if (name.size() <= suffix.size() || name.substr(name.size() - suffix.size()) != suffix)
				continue;

			mstl::string base(name.substr(0, name.size() - suffix.size()));

			files.push_back(name);

			for (unsigned k = 1; k < 3 && Formats[f][k]; ++k)
			{
				mstl::string want(base + "." + Formats[f][k]);
				bool found = false;

				for (unsigned j = 0; j < entries.size() && !found; ++j)
					found = entries[j].name == want;

				if (!found)
				{
					files.clear();
					error.assign("missing file in archive: ");
					error.append(want);
					return false;
				}

				files.push_back(want);
			}

			return true;
		}
	}

	error.assign("archive contains no database");
	return false;
}

// vi:set ts=3 sw=3:
