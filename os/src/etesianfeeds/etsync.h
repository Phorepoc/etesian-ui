// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etsync.h -- the account of a server that keeps the feeds, their stories and what is read or starred: FreshRSS (its Google Reader interface), Nextcloud News (v1-3), Tiny Tiny RSS, and the list of
// feeds a Cloud Companion shares. TSync says what to ask the server next and reads the answers; the asking itself is not done here. Plain C++ without a library, so that the same file is tested on
// the host (tests/sync_test.cpp). An answer is text from a stranger: every output has a fixed size.
#ifndef ETSYNC_H
#define ETSYNC_H

#include "etfeedparse.h"

namespace EtFeed
{

// a value inside a JSON text
struct TJson
	{
	TJson() : p(0), e(0) {}
	TJson(const char* aText, int aLength) : p(aText), e(aText + aLength) { Blank(p, e); }
	char Kind() const { return p < e ? *p : 0; }			// { [ " or the first character of a number or a word

	// the members of an object, the values of an array: aAt starts as TJson() and is where the last one ended. false: no more
	bool Next(TJson& aAt, TJson& aName, TJson& aValue) const
		{
		const bool object = Kind() == '{';
		if (!object && Kind() != '[')
			return false;
		const char* q = aAt.p ? aAt.p : p + 1;
		Blank(q, e);
		if (aAt.p)
			{
			if (q >= e || *q != ',')
				return false;
			Blank(++q, e);
			}
		if (q >= e || *q == ']' || *q == '}')
			return false;
		if (object)
			{
			const char* const x = *q == '"' ? Skip(q, e) : 0;
			if (!x)
				return false;
			aName.p = q;
			aName.e = x;
			q = x;
			Blank(q, e);
			if (q >= e || *q != ':')
				return false;
			Blank(++q, e);
			}
		const char* const x = Skip(q, e);
		if (!x)
			return false;
		aValue.p = q;
		aValue.e = x;
		aAt.p = x;
		return true;
		}
	bool Next(TJson& aAt, TJson& aValue) const
		{
		TJson name;
		return Next(aAt, name, aValue);
		}
	bool Member(const char* aName, TJson& aValue) const
		{
		TJson at, name, v;
		if (Kind() == '{')
			while (Next(at, name, v))
				if (name.Is(aName))
					{
					aValue = v;
					return true;
					}
		return false;
		}
	bool Is(const char* aText) const			// a string without anything special in it
		{
		if (Kind() != '"')
			return false;
		const char* q = p + 1;
		while (*aText && q < e - 1 && *q == *aText)
			{
			q++;
			aText++;
			}
		return !*aText && q == e - 1;
		}
	template <int N> bool Ends(const char (&aText)[N]) const			// a string ends like this (a loop that counts would be made a strlen(), which this program has not)
		{
		const int n = N - 1;
		if (Kind() != '"' || e - p - 2 < n)
			return false;
		for (int i = 0; i < n; i++)
			if (e[i - 1 - n] != aText[i])
				return false;
		return true;
		}
	bool True() const { return Kind() == 't' || Kind() == '1' || Is("1"); }
	bool False() const { return Kind() == 'f' || Kind() == '0' || Is("0"); }
	// a whole number, also one that is written as a string
	long long Number() const
		{
		const char* q = p;
		if (q < e && *q == '"')
			q++;
		const bool minus = q < e && *q == '-';
		if (minus)
			q++;
		long long v = 0;
		for (int i = 0; q < e && IsDigit((unsigned char)*q) && i < 18; q++, i++)
			v = v * 10 + (*q - '0');
		return minus ? -v : v;
		}
	// the characters of a string (or of a number), one after another; 0: the end
	unsigned int Char(const char*& q) const
		{
		if (!q)
			q = Kind() == '"' ? p + 1 : p;
		const char* const end = Kind() == '"' ? e - 1 : e;
		if (q >= end)
			return 0;
		if (*q != '\\')
			{
			const unsigned int c = TParser::Utf8(q, end);
			return c ? c : 0xFFFD;
			}
		if (++q >= end)
			return 0;
		const char c = *q++;
		switch (c)
			{
		case 'n': return '\n';
		case 'r': return '\r';
		case 't': return '\t';
		case 'b':
		case 'f': return ' ';
		case 'u':
			{
			unsigned int v = Hex(q, end);
			if (v >= 0xD800 && v < 0xDC00 && end - q >= 6 && q[0] == '\\' && q[1] == 'u')
				{
				const char* r = q + 2;
				const unsigned int low = Hex(r, end);
				if (low >= 0xDC00 && low < 0xE000)
					{
					q = r;
					return 0x10000 + ((v - 0xD800) << 10) + (low - 0xDC00);
					}
				}
			return v == 0 || (v >= 0xD800 && v < 0xE000) ? 0xFFFD : v;
			}
		default: return (unsigned char)c;
			}
		}
	// as it is, for addresses and identifiers: one that does not fit is none
	template <int N> void Raw(TText<N>& aTo) const
		{
		aTo.Clear();
		const char* q = 0;
		if (Kind() == '{' || Kind() == '[' || Kind() == 'n')
			return;
		while (const unsigned int c = Char(q))
			if (c > 32 && c != 127)
				aTo.Put(c);
		if (aTo.full)
			aTo.Clear();
		}
	// without the HTML in it
	template <int N> void Plain(TText<N>& aTo, bool aLines = false) const
		{
		aTo.Clear();
		TPlain<N> out(aTo, aLines);
		const char* q = 0;
		if (Kind() == '"')
			while (const unsigned int c = Char(q))
				{
				out.Put(c);
				if (aTo.full)
					break;
				}
		out.End();
		}

	const char* p;
	const char* e;
private:
	static void Blank(const char*& q, const char* e)
		{
		while (q < e && (*q == ' ' || *q == '\n' || *q == '\r' || *q == '\t'))
			q++;
		}
	static unsigned int Hex(const char*& q, const char* e)
		{
		unsigned int v = 0;
		for (int i = 0; i < 4 && q < e; i++, q++)
			{
			const char c = *q;
			const int d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
			if (d < 0)
				return 0;
			v = v << 4 | (unsigned int)d;
			}
		return v;
		}
	// behind the value at q; 0: it does not end
	static const char* Skip(const char* q, const char* e)
		{
		int deep = 0;
		do
			{
			if (q >= e)
				return 0;
			if (*q == '"')
				{
				for (q++; q < e && *q != '"'; q++)
					if (*q == '\\')
						q++;
				if (q >= e)
					return 0;
				q++;
				}
			else if (*q == '{' || *q == '[')
				{
				deep++;
				q++;
				}
			else if (*q == '}' || *q == ']')
				{
				if (!deep)
					return 0;
				deep--;
				q++;
				}
			else if (deep && (*q == ',' || *q == ':' || *q == ' ' || *q == '\n' || *q == '\r' || *q == '\t'))
				q++;
			else
				{
				const char* const from = q;
				while (q < e && *q != ',' && *q != '}' && *q != ']' && *q != ':' && *q != '"' && *q != '{' && *q != '[' && *q != ' ' && *q != '\n' && *q != '\r' && *q != '\t')
					q++;
				if (q == from)
					return 0;
				}
			}
		while (deep);
		return q;
		}
	};

enum TService { ENoService, EFreshRss, ENextcloud, ETinyTiny, ECloud, EServices };
enum TMark { ERead, EUnread, EStar, EUnstar, EMarks };
enum TSyncError { ESyncOk, EWrongPassword, EInterfaceOff, ENotSuchServer, EServerFault, ETooLong, ERefused };

struct TAccount
	{
	TAccount() : service(ENoService) {}
	int service;
	TText<300> server;
	TText<100> user, password;
	};

// one question to the server
struct TAsk
	{
	enum { EGet, EPost, EDelete };
	int method;
	bool json;				// what the body is, otherwise a form
	TText<900> url;
	TText<500> auth;		// of the header "Authorization"; may be empty
	TText<9000> body;
	void Clear()
		{
		method = EGet;
		json = false;
		url.Clear();
		auth.Clear();
		body.Clear();
		}
	};

class MSync
	{
public:
	// what was changed here and the server does not know yet: up to aMost of them, how many there are
	virtual int Marks(TMark aMark, TText<100>* aIds, int aMost) = 0;
	virtual void Marked(TMark aMark, const TText<100>* aIds, int aCount) = 0;			// it knows now
	virtual void Feed(const TText<100>& aId, const TText<500>& aUrl, const TText<200>& aTitle) = 0;
	virtual void FeedsEnd() = 0;														// these were all
	// aRead, aStar: 0 or 1, -1 = the server does not say
	virtual void Story(const TText<100>& aFeed, const TItem& aItem, int aRead, int aStar) = 0;
	};

class TSync
	{
public:
	enum TJob { ECheck, EPull, EAdd, ERemove, ETell };			// is this account right?; everything; follow a feed; no longer; only what was read and starred here
	enum { KMarks = 50, KMost = 200, KLeast = 25 };

	// what a server's name on the screen is
	static const char* Name(int aService)
		{
		static const char* const names[EServices] = { "", "FreshRSS", "Nextcloud News", "Tiny Tiny RSS", "Cloud Companion" };
		return names[aService >= 0 && aService < EServices ? aService : 0];
		}
	// the list of a Cloud Companion is changed there
	static bool Changes(int aService) { return aService != ECloud; }

	// aWhat: the address of the feed to follow, or the server's name for the one to leave
	void Begin(const TAccount& aAccount, TJob aJob, const char* aWhat = "")
		{
		account = aAccount;
		job = aJob;
		what.Clear();
		Put(what, aWhat);
		most = KMost;
		mark = 0;
		key.Clear();
		token.Clear();
		base.Clear();
		const char* s = account.server.s;
		int n = account.server.n;
		while (n && s[n - 1] == '/')
			n--;
		if (!Has(s, n, "://"))
			Put(base, "https://");
		for (int i = 0; i < n; i++)
			base.Put((unsigned char)s[i]);
		if (account.service == EFreshRss && !Ends("greader.php"))
			Put(base, "/api/greader.php");
		if (account.service == ENextcloud && !Has(base.s, base.n, "/apps/news/api/"))
			Put(base, "/index.php/apps/news/api/v1-3");
		if (account.service == ETinyTiny && !Ends("/api"))
			Put(base, "/api");
		if (account.service == ECloud && !Ends("/index.json"))
			Put(base, "/index.json");
		step = account.service == EFreshRss || account.service == ETinyTiny ? ELogin : AfterLogin();
		}
	// what to ask now; false: that was all
	bool Next(TAsk& aAsk, MSync& aHost)
		{
		aAsk.Clear();
		if (step == ESend)
			{
			for (count = 0; mark < EMarks; mark++)
				if ((count = aHost.Marks((TMark)mark, ids, KMarks)) > 0)
					break;
			if (mark == EMarks)
				step = job == ETell ? EDone : EFeeds;
			}
		if (step == EDone)
			return false;
		Put(aAsk.url, base.s);
		if (account.service == EFreshRss)
			Google(aAsk);
		else if (account.service == ENextcloud)
			News(aAsk);
		else if (account.service == ETinyTiny)
			Tiny(aAsk);
		return true;
		}
	// what the server said: aStatus is the number of HTTP
	TSyncError Answer(int aStatus, const char* aText, int aLength, MSync& aHost)
		{
		if (aStatus == 401 || aStatus == 403)
			return EWrongPassword;
		if (aStatus == 503 && account.service == EFreshRss)
			return EInterfaceOff;
		if (aStatus == 404 || (aStatus >= 300 && aStatus < 400))
			return step == EChange ? ERefused : ENotSuchServer;
		if (aStatus == 409 && step == EChange && job == EAdd)			// Nextcloud: followed already
			aStatus = 200;
		if (aStatus < 200 || aStatus >= 300)
			return step == EChange ? ERefused : EServerFault;
		if (account.service == EFreshRss && (step == ELogin || step == EToken))
			return Words(aText, aLength);
		TJson all(aText, aLength);
		if (account.service == ETinyTiny)
			{
			TJson status, content, error;
			if (!all.Member("status", status) || !all.Member("content", content))
				return ENotSuchServer;
			if (status.Number() != 0)
				{
				content.Member("error", error);
				return error.Is("LOGIN_ERROR") || error.Is("NOT_LOGGED_IN") ? EWrongPassword : error.Is("API_DISABLED") ? EInterfaceOff : EServerFault;
				}
			all = content;
			}
		TJson v;
		switch (step)
			{
		case ELogin:
			if (!all.Member("session_id", v))
				return ENotSuchServer;
			v.Raw(key);
			step = AfterLogin();
			return key.n ? ESyncOk : ENotSuchServer;
		case EChange:
			step = EDone;
			if (job == EAdd && account.service == EFreshRss && all.Member("numResults", v) && v.Number() == 0)
				return ERefused;
			if (job == EAdd && account.service == ETinyTiny && all.Member("status", v))
				{
				TJson code;
				if (v.Member("code", code) && code.Number() > 1)			// 0 followed already, 1 added
					return ERefused;
				}
			return ESyncOk;
		case ESend:
			aHost.Marked((TMark)mark, ids, count);
			return ESyncOk;
		case EFeeds:
			{
			const char* const name = account.service == EFreshRss ? "subscriptions" : "feeds";
			TJson list = all;
			if (account.service != ETinyTiny && !all.Member(name, list))
				return ENotSuchServer;
			if (list.Kind() != '[')
				return ENotSuchServer;
			if (job == ECheck)
				{
				step = EDone;
				return ESyncOk;
				}
			Feeds(list, aHost);
			aHost.FeedsEnd();
			if (account.service == ECloud)			// the stories are in the same answer
				{
				step = EDone;
				if (all.Member("posts", list))
					Stories(list, aHost);
				}
			else
				step = EStories;
			return ESyncOk;
			}
		case EStories:
		case EStarred:
			{
			TJson list = all;
			if ((account.service != ETinyTiny && !all.Member("items", list)) || list.Kind() != '[')
				return EServerFault;
			Stories(list, aHost);
			step = step == EStories && account.service != EFreshRss ? EStarred : EDone;
			return ESyncOk;
			}
		default:
			return EServerFault;
			}
		}
	// the answer was too long to be kept: the same with fewer stories. false: it does not get shorter
	bool Shorter()
		{
		if ((step != EStories && step != EStarred) || most <= KLeast)
			return false;
		most /= 2;
		return true;
		}
	// a list of starred stories is worth having, not worth failing for
	bool Optional() const { return step == EStarred; }

	template <int N> static void Put(TText<N>& aTo, const char* aText)
		{
		while (*aText)
			PutByte(aTo, *aText++);
		}
private:
	enum TStep { ELogin, EToken, EChange, ESend, EFeeds, EStories, EStarred, EDone };

	// TText counts characters of UTF-8 as one; what is UTF-8 already goes in byte for byte
	template <int N> static void PutByte(TText<N>& aTo, char c)
		{
		if (aTo.full || aTo.n + 1 >= N)
			{
			aTo.full = true;
			return;
			}
		aTo.s[aTo.n++] = c;
		aTo.s[aTo.n] = 0;
		}
	static bool Has(const char* s, int n, const char* aWhat) { return TPiece(s, s + n).Find(aWhat) != 0; }
	template <int N> bool Ends(const char (&aText)[N]) const
		{
		const int n = N - 1;
		if (base.n < n)
			return false;
		for (int i = 0; i < n; i++)
			if (base.s[base.n - n + i] != aText[i])
				return false;
		return true;
		}
	bool Tells() const { return job == EPull || job == ETell; }
	TStep AfterLogin() const
		{
		return job == ECheck ? EFeeds : account.service == EFreshRss ? EToken : job == EPull && account.service == ECloud ? EFeeds : Tells() ? ESend : EChange;
		}
	template <int N> static void Encoded(TText<N>& aTo, const char* s)
		{
		static const char hex[] = "0123456789ABCDEF";
		for (; *s; s++)
			{
			const unsigned char c = (unsigned char)*s;
			if (IsLetter(c) || IsDigit(c) || c == '-' || c == '_' || c == '.' || c == '~')
				PutByte(aTo, (char)c);
			else
				{
				PutByte(aTo, '%');
				PutByte(aTo, hex[c >> 4]);
				PutByte(aTo, hex[c & 15]);
				}
			}
		}
	static void Field(TAsk& aAsk, const char* aName, const char* aValue)
		{
		if (aAsk.body.n)
			PutByte(aAsk.body, '&');
		Put(aAsk.body, aName);
		PutByte(aAsk.body, '=');
		Encoded(aAsk.body, aValue);
		}
	static void Quoted(TText<9000>& aTo, const char* s)
		{
		static const char hex[] = "0123456789abcdef";
		PutByte(aTo, '"');
		for (; *s; s++)
			{
			const unsigned char c = (unsigned char)*s;
			if (c < 32)
				{
				Put(aTo, "\\u00");
				PutByte(aTo, hex[c >> 4]);
				PutByte(aTo, hex[c & 15]);
				continue;
				}
			if (c == '"' || c == '\\')
				PutByte(aTo, '\\');
			PutByte(aTo, (char)c);
			}
		PutByte(aTo, '"');
		}
	void Ids(TText<9000>& aTo) const			// numbers, with a comma between them
		{
		for (int i = 0; i < count; i++)
			{
			if (i)
				PutByte(aTo, ',');
			Put(aTo, ids[i].s);
			}
		}
	template <int N> static void Decimal(TText<N>& aTo, int v)
		{
		char t[12];
		int n = 0;
		do
			t[n++] = (char)('0' + v % 10);
		while ((v /= 10) != 0);
		while (n)
			PutByte(aTo, t[--n]);
		}

	// ---- FreshRSS -------------------------------------------------------------------------------------------------------------------------------------------------
	void Google(TAsk& aAsk)
		{
		if (step != ELogin)
			{
			Put(aAsk.auth, "GoogleLogin auth=");
			Put(aAsk.auth, key.s);
			}
		switch (step)
			{
		case ELogin:
			aAsk.method = TAsk::EPost;
			Put(aAsk.url, "/accounts/ClientLogin");
			Field(aAsk, "Email", account.user.s);
			Field(aAsk, "Passwd", account.password.s);
			break;
		case EToken:
			Put(aAsk.url, "/reader/api/0/token");
			break;
		case EChange:
			aAsk.method = TAsk::EPost;
			Put(aAsk.url, job == EAdd ? "/reader/api/0/subscription/quickadd" : "/reader/api/0/subscription/edit");
			if (job == EAdd)
				Field(aAsk, "quickadd", what.s);
			else
				{
				Field(aAsk, "ac", "unsubscribe");
				Field(aAsk, "s", what.s);
				}
			Field(aAsk, "T", token.s);
			break;
		case ESend:
			aAsk.method = TAsk::EPost;
			Put(aAsk.url, "/reader/api/0/edit-tag");
			for (int i = 0; i < count; i++)
				Field(aAsk, "i", ids[i].s);
			Field(aAsk, mark == ERead || mark == EStar ? "a" : "r", mark == ERead || mark == EUnread ? "user/-/state/com.google/read" : "user/-/state/com.google/starred");
			Field(aAsk, "T", token.s);
			break;
		case EFeeds:
			Put(aAsk.url, "/reader/api/0/subscription/list?output=json");
			break;
		default:
			Put(aAsk.url, "/reader/api/0/stream/contents/user/-/state/com.google/reading-list?output=json&n=");
			Decimal(aAsk.url, most);
			break;
			}
		}
	// the login's answer has a line "Auth=...", the token is the whole answer
	TSyncError Words(const char* aText, int aLength)
		{
		if (step == EToken)
			{
			for (int i = 0; i < aLength && aText[i] > ' '; i++)
				PutByte(token, aText[i]);
			step = Tells() ? ESend : EChange;
			return token.n && !token.full ? ESyncOk : ENotSuchServer;
			}
		for (int i = 0; i + 5 < aLength; i++)
			if ((!i || aText[i - 1] == '\n') && TPiece(aText + i, aText + aLength).Starts("Auth="))
				for (i += 5; i < aLength && (unsigned char)aText[i] > ' '; i++)
					PutByte(key, aText[i]);
		step = AfterLogin();
		return key.n && !key.full ? ESyncOk : ENotSuchServer;
		}

	// ---- Nextcloud News -------------------------------------------------------------------------------------------------------------------------------------------
	void News(TAsk& aAsk)
		{
		static const char k[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
		TText<202> both;
		Put(both, account.user.s);
		PutByte(both, ':');
		Put(both, account.password.s);
		Put(aAsk.auth, "Basic ");
		for (int i = 0; i < both.n; i += 3)
			{
			const unsigned int v = (unsigned int)(unsigned char)both.s[i] << 16 | (i + 1 < both.n ? (unsigned int)(unsigned char)both.s[i + 1] << 8 : 0)
				| (i + 2 < both.n ? (unsigned char)both.s[i + 2] : 0);
			PutByte(aAsk.auth, k[v >> 18]);
			PutByte(aAsk.auth, k[v >> 12 & 63]);
			PutByte(aAsk.auth, i + 1 < both.n ? k[v >> 6 & 63] : '=');
			PutByte(aAsk.auth, i + 2 < both.n ? k[v & 63] : '=');
			}
		static const char* const marks[EMarks] = { "/items/read/multiple", "/items/unread/multiple", "/items/star/multiple", "/items/unstar/multiple" };
		switch (step)
			{
		case EChange:
			Put(aAsk.url, "/feeds");
			if (job == EAdd)
				{
				aAsk.method = TAsk::EPost;
				aAsk.json = true;
				Put(aAsk.body, "{\"url\":");
				Quoted(aAsk.body, what.s);
				Put(aAsk.body, ",\"folderId\":null}");
				}
			else
				{
				aAsk.method = TAsk::EDelete;
				PutByte(aAsk.url, '/');
				Encoded(aAsk.url, what.s);
				}
			break;
		case ESend:
			aAsk.method = TAsk::EPost;
			aAsk.json = true;
			Put(aAsk.url, marks[mark]);
			Put(aAsk.body, "{\"itemIds\":[");
			Ids(aAsk.body);
			Put(aAsk.body, "]}");
			break;
		case EFeeds:
			Put(aAsk.url, "/feeds");
			break;
		default:					// 3: all, 2: the starred ones, which may be older
			Put(aAsk.url, step == EStories ? "/items?type=3&id=0&getRead=true&batchSize=" : "/items?type=2&id=0&getRead=true&batchSize=");
			Decimal(aAsk.url, most);
			break;
			}
		}

	// ---- Tiny Tiny RSS --------------------------------------------------------------------------------------------------------------------------------------------
	void Tiny(TAsk& aAsk)
		{
		aAsk.method = TAsk::EPost;
		aAsk.json = true;
		PutByte(aAsk.url, '/');
		TText<9000>& b = aAsk.body;
		Put(b, "{\"op\":");
		static const char* const ops[] = { "login", "", "", "updateArticle", "getFeeds", "getHeadlines", "getHeadlines" };
		Quoted(b, step == EChange ? (job == EAdd ? "subscribeToFeed" : "unsubscribeFeed") : ops[step]);
		if (key.n)
			{
			Put(b, ",\"sid\":");
			Quoted(b, key.s);
			}
		switch (step)
			{
		case ELogin:
			Put(b, ",\"user\":");
			Quoted(b, account.user.s);
			Put(b, ",\"password\":");
			Quoted(b, account.password.s);
			break;
		case EChange:
			Put(b, job == EAdd ? ",\"feed_url\":" : ",\"feed_id\":");
			Quoted(b, what.s);
			break;
		case ESend:					// field 0: starred, 2: unread
			Put(b, ",\"article_ids\":\"");
			Ids(b);
			Put(b, mark == ERead ? "\",\"mode\":0,\"field\":2" : mark == EUnread ? "\",\"mode\":1,\"field\":2" : mark == EStar ? "\",\"mode\":1,\"field\":0" : "\",\"mode\":0,\"field\":0");
			break;
		case EFeeds:				// -3: all but its own ones
			Put(b, ",\"cat_id\":-3");
			break;
		default:					// -4: all stories, -1: the starred ones
			Put(b, step == EStories ? ",\"feed_id\":-4,\"limit\":" : ",\"feed_id\":-1,\"limit\":");
			Decimal(b, most);
			Put(b, ",\"show_content\":true,\"view_mode\":\"all_articles\",\"order_by\":\"feed_dates\"");
			break;
			}
		PutByte(b, '}');
		}

	// ---- the lists ------------------------------------------------------------------------------------------------------------------------------------------------
	void Feeds(const TJson& aList, MSync& aHost)
		{
		TJson at, one;
		while (aList.Next(at, one))
			{
			TText<100> id;
			TText<500> url;
			TText<200> title;
			TJson in, name, v;
			while (one.Next(in, name, v))
				if (name.Is("id"))
					v.Raw(id);
				else if (name.Is("url") || name.Is("feed_url"))
					v.Raw(url);
				else if (name.Is("title"))
					v.Plain(title);
			if (account.service == ECloud)				// it names its feeds by their address: a short name for it
				Short(url, id);
			if (id.n && TParser::IsWeb(url.s, url.n))
				aHost.Feed(id, url, title);
			}
		}
	void Stories(const TJson& aList, MSync& aHost)
		{
		TJson at, one;
		while (aList.Next(at, one))
			{
			item.Clear();
			TText<100> feed;
			TText<500> url;
			int read = -1, star = -1;
			TJson html, in, name, v, w;
			while (one.Next(in, name, v))
				if (name.Is("id"))
					v.Raw(item.id);
				else if (name.Is("title"))
					v.Plain(item.title);
				else if (name.Is("link") || (name.Is("url") && account.service == ENextcloud))
					v.Raw(item.link);
				else if (name.Is("feedId") || name.Is("feed_id"))
					v.Raw(feed);
				else if (name.Is("feedURL"))
					{
					v.Raw(url);
					Short(url, feed);
					}
				else if (name.Is("origin"))
					{
					if (v.Member("streamId", w))
						w.Raw(feed);
					}
				else if (name.Is("canonical") || (name.Is("alternate") && !item.link.n))
					{
					TJson first, href;
					if (v.Next(first, w) && w.Member("href", href))
						href.Raw(item.link);
					}
				else if (name.Is("published") || name.Is("pubDate") || name.Is("updated"))
					item.time = v.Kind() == '"' && account.service == ECloud ? TParser::Time(v.p + 1, (int)(v.e - v.p) - 2) : v.Number();
				else if (name.Is("body") || name.Is("html"))
					html = v;
				else if (name.Is("content"))
					{
					if (v.Kind() == '{')
						v.Member("content", html);
					else
						html = v;
					}
				else if (name.Is("summary"))
					{
					if (v.Kind() == '{')
						{
						if (!html.p)
							v.Member("content", html);
						}
					else
						v.Plain(item.summary);
					}
				else if (name.Is("unread"))
					read = v.False();
				else if (name.Is("starred") || name.Is("marked"))
					star = v.True();
				else if (name.Is("categories") && account.service == EFreshRss)
					{
					read = star = 0;
					TJson c;
					while (v.Next(c, w))
						{
						read = read || w.Ends("/state/com.google/read");
						star = star || w.Ends("/state/com.google/starred");
						}
					}
			html.Plain(item.text, true);
			if (!item.summary.n)
				html.Plain(item.summary);
			if (!TParser::IsWeb(item.link.s, item.link.n))
				item.link.Clear();
			if (item.id.n && feed.n)
				aHost.Story(feed, item, read, star);
			}
		}
	static void Short(const TText<500>& aUrl, TText<100>& aTo)
		{
		static const char hex[] = "0123456789abcdef";
		unsigned long long h = 14695981039346656037ull;
		for (int i = 0; i < aUrl.n; i++)
			h = (h ^ (unsigned char)aUrl.s[i]) * 1099511628211ull;
		aTo.Clear();
		for (int i = 60; i >= 0; i -= 4)
			PutByte(aTo, hex[h >> i & 15]);
		}

	TAccount account;
	TJob job;
	TStep step;
	TText<500> what;
	TText<400> base;
	TText<300> key;				// of the login
	TText<100> token;
	int most, mark, count;
	TText<100> ids[KMarks];
	TItem item;
	};

}	// namespace EtFeed

#endif
