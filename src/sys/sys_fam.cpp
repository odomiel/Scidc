// ======================================================================
// Author : $Author$
// Version: $Revision: 994 $
// Date   : $Date: 2013-10-31 10:10:47 +0000 (Thu, 31 Oct 2013) $
// Url    : $URL$
// ======================================================================

// ======================================================================
// Copyright: (C) 2012-2013 Gregor Cramer
// ======================================================================

// ======================================================================
// This program is free software; you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation; either version 2 of the License, or
// (at your option) any later version.
// ======================================================================

#include "sys_fam.h"
#include "sys_file.h"

#include "m_hash.h"
#include "m_vector.h"
#include "m_exception.h"

#include "sys_compat_tcl9.h"
#include <tcl.h>

using namespace sys;


namespace {

#define PathDelim '/'

struct Request;

struct Monitor
{
	Monitor(FileAlterationMonitor* fam, unsigned states, Request& request)
		:m_fam(fam)
		,m_states(states)
		,m_request(&request)
		,m_lastId(-1)
	{
	}

	bool operator==(FileAlterationMonitor const* fam) { return m_fam == fam; }

	void signalChanged(unsigned id, char const* filename) const;
	void signalDeleted(unsigned id, char const* filename) const;
	void signalCreated(unsigned id, char const* filename) const;
	void signalUnmounted(unsigned id, char const* filename) const;

	void checkId(int id) const;

	static bool isSupported();

	FileAlterationMonitor* m_fam;
	unsigned m_states;
	Request* m_request;
	mutable int m_lastId;
};


struct Request
{
	typedef mstl::vector<Monitor> MonitorList;

	Request() :m_isDir(false), m_data(0), m_id(0) {}

	mstl::string	m_path;
	bool				m_isDir;
	void*				m_data;
	int				m_id;

	MonitorList m_monitorList;
};


void
Monitor::checkId(int id) const
{
	if (m_lastId != id)
	{
		++m_request->m_id;
		m_lastId = id;
		m_fam->signalId(m_request->m_id, m_request->m_path);
	}
}


void
Monitor::signalChanged(unsigned id, char const* filename) const
{
	checkId(id);

	if (m_request->m_isDir && *filename)
		m_fam->signalChanged(m_request->m_id, m_request->m_path + PathDelim + filename);
	else
		m_fam->signalChanged(m_request->m_id, m_request->m_path);
}


void
Monitor::signalDeleted(unsigned id, char const* filename) const
{
	checkId(id);

	if (m_request->m_isDir && *filename)
		m_fam->signalDeleted(m_request->m_id, m_request->m_path + PathDelim + filename);
	else
		m_fam->signalDeleted(m_request->m_id, m_request->m_path);
}


void
Monitor::signalCreated(unsigned id, char const* filename) const
{
	checkId(id);

	if (m_request->m_isDir && *filename)
		m_fam->signalCreated(m_request->m_id, m_request->m_path + PathDelim + filename);
	else
		m_fam->signalCreated(m_request->m_id, m_request->m_path);
}


void
Monitor::signalUnmounted(unsigned id, char const* filename) const
{
	checkId(id);

	if (m_request->m_isDir && *filename)
		m_fam->signalUnmounted(m_request->m_id, m_request->m_path + PathDelim + filename);
	else
		m_fam->signalUnmounted(m_request->m_id, m_request->m_path);
}


bool
Monitor::isSupported()
{
#if defined(HAVE_INOTIFY)
	return true;
#else
	return false;
#endif
}

} // namespace


// Nur Linux: inotify, sonst ein leerer Rueckfall. Bis 26.12.19-b13 standen
// hier noch Zweige fuer Windows und macOS (beide nur "#error"), fuer libfam
// (die Erkennung in configure ist auskommentiert, der Zweig war unerreichbar)
// und ein abgeschalteter dnotify-Zweig ("&& 0", "not yet working").
#if defined(HAVE_INOTIFY) /////////////////////////////////////////////

#include "m_hash.h"

#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <cerrno>
#include <sys/ioctl.h>

#ifdef SYS_INOTIFY
# include "sys_inotify.h"
#else
# include <sys/inotify.h>
#endif

namespace {

struct InotifyRequest
{
	InotifyRequest(int wd) :m_wd(wd), m_ref(0) {}

	int		m_wd;
	unsigned	m_ref;
};

union InotifyEvent
{
	InotifyEvent(char* buf) :p(buf) {}

	bool operator<(InotifyEvent const& ev) { return p < ev.p; }

	union
	{
		struct inotify_event* e;
		char* p;
	};

	InotifyEvent next() { return InotifyEvent(p + sizeof(struct inotify_event) + e->len); }
};

} // namespace

typedef mstl::hash<int,Request*> InotifyMap;

static int inotifyFD			= -1;
static int inotifyRefCount	= 0;
static int inotifyId			= 0;

static InotifyMap inotifyMap;


static void
inotifyHandler(ClientData clientData, int)
{
	M_ASSERT(inotifyFD != -1);

	int size = 0;

	if (ioctl(inotifyFD, FIONREAD, &size) == -1)
	{
		fprintf(stderr, "ioctl error(%d): %s\n", errno, strerror(errno));
		return;
	}

	char*	eventBuf	= new char[size];
	int	nbytes	= read(inotifyFD, eventBuf, size);

	if (nbytes == -1 && errno != EINVAL)
	{
		fprintf(stderr, "inotify error(%d): %s\n", errno, strerror(errno));
		return;
	}

	InotifyEvent event(eventBuf);
	InotifyEvent last(eventBuf + nbytes);

	while (event < last)
	{
		Request* const* req = inotifyMap.find(event.e->wd);

		if (req)
		{
			Request::MonitorList const& mlist = (*req)->m_monitorList;

			for (unsigned i = 0; i < mlist.size(); ++i)
			{
				if (!(event.e->mask & IN_IGNORED))
				{
					Monitor const& m = mlist[i];

					mstl::string path(event.e->name, event.e->len);

					if (event.e->mask & IN_UNMOUNT)
					{
						m.signalUnmounted(inotifyId, path);
					}
					else
					{
						if (event.e->mask & (IN_ISDIR & (IN_DELETE_SELF | IN_MOVE_SELF)))
							m.signalDeleted(inotifyId, path);

						if (event.e->mask & (IN_DELETE | IN_MOVED_TO))
							m.signalDeleted(inotifyId, path);
						if (event.e->mask & (IN_CREATE | IN_MOVED_FROM))
							m.signalCreated(inotifyId, path);
						if (event.e->mask & IN_ATTRIB)
							m.signalChanged(inotifyId, path);
					}
				}
			}
		}

		event = event.next();
	}

	delete [] eventBuf;
	++inotifyId;
}


static bool
initFAM(mstl::string& error)
{
	if (inotifyFD == -1)
	{
		inotifyFD = inotify_init1(IN_NONBLOCK);

		if (inotifyFD == -1)
		{
			switch (errno)
			{
				case EINVAL: error.assign("inotify_init1(): invalid value"); break;
				case EMFILE: error.assign("inotify_init1(): user limit exceeded"); break;
				case ENFILE: error.assign("inotify_init1(): system limit exceeded"); break;
				case ENOMEM: error.assign("inotify_init1(): out of memory"); break;
			}

			return false;
		}

		Tcl_CreateFileHandler(inotifyFD, TCL_READABLE, inotifyHandler, 0);
	}

	++inotifyRefCount;
	return true;
}


static void
closeFAM()
{
	if (inotifyFD != -1)
	{
		if (--inotifyRefCount == 0)
		{
			Tcl_DeleteFileHandler(inotifyFD);

			for (InotifyMap::const_iterator i = inotifyMap.begin(); i != inotifyMap.end(); ++i)
			{
				InotifyRequest* r = (InotifyRequest*)(i->second->m_data);
				inotify_rm_watch(inotifyFD, r->m_wd);
				delete r;
			}

			inotifyMap.clear();
			close(inotifyFD);
			inotifyFD = -1;
		}
	}
}


static bool
monitorFAM(mstl::string const& path, Request& req, file::Type type, unsigned states, mstl::string& error)
{
	M_ASSERT(inotifyFD != -1);

	if (req.m_data == 0)
	{
		unsigned mask = 0;

		switch (int(type))
		{
			case file::Directory:
				if (states & FileAlterationMonitor::StateChanged)
					mask |= IN_CREATE | IN_DELETE | IN_MODIFY | IN_MOVED_FROM | IN_MOVED_TO;
				if (states & FileAlterationMonitor::StateDeleted)
					mask |= IN_DELETE_SELF | IN_MOVE_SELF;
				if (states & FileAlterationMonitor::StateCreated)
					mask |= IN_CREATE;
				break;

			case file::RegularFile:
				if (states & FileAlterationMonitor::StateChanged)
					mask |= IN_ATTRIB | IN_MODIFY;
				if (states & FileAlterationMonitor::StateDeleted)
					mask |= IN_MOVE_SELF | IN_DELETE_SELF;
				break;
		}

		int wd = inotify_add_watch(inotifyFD, path, mask);

		if (wd == -1)
		{
			switch (errno)
			{
				case EACCES:	error.assign("notify_add_watch(): read access not permitted"); break;
				case EBADF:		error.assign("notify_add_watch(): file descriptor not valid"); break;
				case EFAULT:	error.assign("notify_add_watch(): corrupted memory"); break;
				case EINVAL:	error.assign("notify_add_watch(): invalid arguments"); break;
				case ENOENT:	error.assign("notify_add_watch(): path does not exists"); break;
				case ENOMEM:	error.assign("notify_add_watch(): out of memory"); break;
				case ENOSPC:	error.assign("notify_add_watch(): user limit exceeded"); break;
				default:			error.format("notify_add_watch(): unexpected error %d", errno); break;
			}

			return false;
		}

		req.m_data = new InotifyRequest(wd);
		inotifyMap.insert_unique(wd, &req);
	}

	++((InotifyRequest*)req.m_data)->m_ref;
	return true;
}


static void
cancelMonitorFAM(Request& req)
{
	if (inotifyFD != -1 && req.m_data)
	{
		InotifyRequest* r = (InotifyRequest*)(req.m_data);

		M_ASSERT(r->m_ref > 0);

		if (--r->m_ref == 0)
		{
			inotifyMap.remove(r->m_wd);
			inotify_rm_watch(inotifyFD, r->m_wd);
			delete r;
			req.m_data = 0;
		}
	}
}

#else //////////////////////////////////////////////////////////////////

static bool
initFAM(mstl::string& error)
{
	error.assign("don't have any FAM service");
	return false;
}


static void closeFAM() {}


static bool
monitorFAM(mstl::string const&, Request&, file::Type, unsigned, mstl::string&)
{
	return false;
}


static void cancelMonitorFAM(Request& req) {}

#endif /////////////////////////////////////////////////////////////////

#include "m_algorithm.h"

namespace { typedef mstl::hash<mstl::string, Request> ReqMap; }

static ReqMap reqMap;


FileAlterationMonitor::FileAlterationMonitor()
{
	m_valid = ::initFAM(m_error);
};


FileAlterationMonitor::~FileAlterationMonitor() noexcept
{
	if (!m_valid)
		return;

	mstl::vector<mstl::string const*> keyList;

	for (::ReqMap::const_iterator i = ::reqMap.begin(); i != ::reqMap.end(); ++i)
	{
		::Request& req = const_cast< ::Request&>(i->second);
		::Request::MonitorList& mlist = req.m_monitorList;

		::Request::MonitorList::reverse_iterator k = mlist.rbegin();
		::Request::MonitorList::reverse_iterator e = mlist.rend();

		for ( ; k != e; ++k)
		{
			if (k->m_fam == this)
			{
				::cancelMonitorFAM(req);
				mlist.erase(k);
			}
		}

		if (mlist.empty())
			keyList.push_back(&i->second.m_path);
	}

	for (unsigned i = 0; i < keyList.size(); ++i)
		::reqMap.remove(*keyList[i]);

	::closeFAM();
};


bool
FileAlterationMonitor::add(mstl::string const& path, unsigned states)
{
	M_REQUIRE(valid());

	if (states == 0)
		return true;

	file::Type type = file::type(path);

	if (type != file::RegularFile && type != file::Directory)
		return false;

	if (type == file::RegularFile && states == StateCreated)
		return false;

	Request& req = ::reqMap.find_or_insert(path, Request());

	if (mstl::find(req.m_monitorList.begin(), req.m_monitorList.end(), this) != req.m_monitorList.end())
		return true;

	if (!monitorFAM(path, req, type, states, m_error))
	{
		if (req.m_monitorList.empty())
			::reqMap.remove(path);

		return false;
	}

	req.m_monitorList.push_back(::Monitor(this, states, req));
	req.m_path.assign(path);
	req.m_isDir = (type == file::Directory);

	return true;
}


void
FileAlterationMonitor::remove(mstl::string const& path)
{
	M_REQUIRE(valid());

	Request* req = const_cast<Request*>(::reqMap.find(path));

	if (req)
	{
		::Request::MonitorList& mlist(req->m_monitorList);
		::Request::MonitorList::iterator i(mstl::find(mlist.begin(), mlist.end(), this));

		if (i != mlist.end())
		{
			::cancelMonitorFAM(*req);
			mlist.erase(i);

			if (mlist.empty())
				::reqMap.remove(path);
		}
	}
}


bool
FileAlterationMonitor::isSupported()
{
	return Monitor::isSupported();
}

// vi:set ts=3 sw=3:
