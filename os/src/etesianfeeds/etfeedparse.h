// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etfeedparse.h -- reads a news feed: RSS 0.9x, 1.0 and 2.0, Atom. Plain C++ without a library, so that the same file is tested on the host (tests/feedparse_test.cpp).
// A feed is text from a stranger: nothing in it is trusted, every output has a fixed size, what is too long is cut at a character. Text comes out as UTF-8 without markup.
#ifndef ETFEEDPARSE_H
#define ETFEEDPARSE_H

namespace EtFeed
{

typedef long long TSeconds;			// since 1970, UTC; 0: not known

template <int N> class TText
	{
public:
	TText() { Clear(); }
	void Clear() { n = 0; s[0] = 0; full = false; }
	// one character as UTF-8; whole or not at all
	void Put(unsigned int c)
		{
		char b[4];
		int k = 0;
		if (c < 0x80)
			b[k++] = (char)c;
		else if (c < 0x800)
			{
			b[k++] = (char)(0xC0 | c >> 6);
			b[k++] = (char)(0x80 | (c & 63));
			}
		else if (c < 0x10000)
			{
			b[k++] = (char)(0xE0 | c >> 12);
			b[k++] = (char)(0x80 | (c >> 6 & 63));
			b[k++] = (char)(0x80 | (c & 63));
			}
		else
			{
			b[k++] = (char)(0xF0 | c >> 18);
			b[k++] = (char)(0x80 | (c >> 12 & 63));
			b[k++] = (char)(0x80 | (c >> 6 & 63));
			b[k++] = (char)(0x80 | (c & 63));
			}
		if (full || n + k >= N)
			{
			full = true;			// nothing after the first character that did not fit
			return;
			}
		for (int i = 0; i < k; i++)
			s[n++] = b[i];
		s[n] = 0;
		}
	void TrimEnd()
		{
		while (n > 0 && s[n - 1] == ' ')
			s[--n] = 0;
		}
	char s[N];
	int n;
	bool full;
	};

struct TItem
	{
	TText<240> title;
	TText<480> summary;		// one line, for the lists
	TText<8000> text;		// the longer of what the feed gives, a line for every paragraph
	TText<500> link;
	TText<300> id;			// the feed's own name for it, or the link
	TSeconds time;
	void Clear()
		{
		title.Clear();
		summary.Clear();
		text.Clear();
		link.Clear();
		id.Clear();
		time = 0;
		}
	};

class MItems
	{
public:
	virtual bool Item(const TItem& aItem) = 0;			// false: no more of them
	};

// what List() finds, one after another
class MFeeds
	{
public:
	virtual bool Feed(const TText<500>& aUrl, const TText<200>& aTitle) = 0;			// false: no more of them
	};

struct TName
	{
	const char* name;
	unsigned short code;
	};

inline bool IsSpace(unsigned int c) { return c == ' ' || (c >= 9 && c <= 13); }
inline bool IsLetter(unsigned int c) { return (c | 32) >= 'a' && (c | 32) <= 'z'; }
inline bool IsDigit(unsigned int c) { return c >= '0' && c <= '9'; }
inline unsigned int Low(unsigned int c) { return c >= 'A' && c <= 'Z' ? c + 32 : c; }

// a character of Windows' western set; the numbers 0x80 to 0x9F are its own
inline unsigned int Windows(unsigned int c)
	{
	static const unsigned short own[32] = { 0x20AC, 0xFFFD, 0x201A, 0x192, 0x201E, 0x2026, 0x2020, 0x2021, 0x2C6, 0x2030, 0x160, 0x2039, 0x152, 0xFFFD, 0x17D, 0xFFFD,
		0xFFFD, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x2DC, 0x2122, 0x161, 0x203A, 0x153, 0xFFFD, 0x17E, 0x178 };
	return c >= 0x80 && c < 0xA0 ? own[c - 0x80] : c;
	}

// a piece of the feed
struct TPiece
	{
	const char* p;
	const char* e;
	TPiece() : p(0), e(0) {}
	TPiece(const char* aP, const char* aE) : p(aP), e(aE) {}
	int Length() const { return (int)(e - p); }
	bool Is(const char* aName) const			// without regard to capitals
		{
		const char* q = p;
		for (; q < e && *aName; q++, aName++)
			if (Low((unsigned char)*q) != Low((unsigned char)*aName))
				return false;
		return q == e && !*aName;
		}
	bool Starts(const char* aName) const
		{
		const char* q = p;
		for (; q < e && *aName; q++, aName++)
			if (*q != *aName)
				return false;
		return !*aName;
		}
	const char* Find(const char* aWhat) const			// 0: not there
		{
		for (const char* q = p; q < e; q++)
			if (TPiece(q, e).Starts(aWhat))
				return q;
		return 0;
		}
	};

// "&name;" at p: its character and the end of it, or 0
inline unsigned int Entity(const char* p, const char* e, const char*& aNext)
	{
	static const TName names[] = {
		{ "amp", '&' }, { "lt", '<' }, { "gt", '>' }, { "quot", '"' }, { "apos", '\'' }, { "nbsp", ' ' }, { "hellip", 0x2026 }, { "mdash", 0x2014 }, { "ndash", 0x2013 },
		{ "lsquo", 0x2018 }, { "rsquo", 0x2019 }, { "sbquo", 0x201A }, { "ldquo", 0x201C }, { "rdquo", 0x201D }, { "bdquo", 0x201E }, { "laquo", 0xAB }, { "raquo", 0xBB },
		{ "lsaquo", 0x2039 }, { "rsaquo", 0x203A }, { "bull", 0x2022 }, { "middot", 0xB7 }, { "euro", 0x20AC }, { "pound", 0xA3 }, { "yen", 0xA5 }, { "cent", 0xA2 },
		{ "copy", 0xA9 }, { "reg", 0xAE }, { "trade", 0x2122 }, { "deg", 0xB0 }, { "plusmn", 0xB1 }, { "times", 0xD7 }, { "divide", 0xF7 }, { "frac12", 0xBD }, { "frac14", 0xBC },
		{ "sect", 0xA7 }, { "para", 0xB6 }, { "iexcl", 0xA1 }, { "iquest", 0xBF }, { "ordf", 0xAA }, { "ordm", 0xBA }, { "sup2", 0xB2 }, { "sup3", 0xB3 }, { "micro", 0xB5 },
		{ "Agrave", 0xC0 }, { "Aacute", 0xC1 }, { "Acirc", 0xC2 }, { "Atilde", 0xC3 }, { "Auml", 0xC4 }, { "Aring", 0xC5 }, { "AElig", 0xC6 }, { "Ccedil", 0xC7 },
		{ "Egrave", 0xC8 }, { "Eacute", 0xC9 }, { "Ecirc", 0xCA }, { "Euml", 0xCB }, { "Igrave", 0xCC }, { "Iacute", 0xCD }, { "Icirc", 0xCE }, { "Iuml", 0xCF },
		{ "Ntilde", 0xD1 }, { "Ograve", 0xD2 }, { "Oacute", 0xD3 }, { "Ocirc", 0xD4 }, { "Otilde", 0xD5 }, { "Ouml", 0xD6 }, { "Oslash", 0xD8 }, { "Ugrave", 0xD9 },
		{ "Uacute", 0xDA }, { "Ucirc", 0xDB }, { "Uuml", 0xDC }, { "szlig", 0xDF }, { "agrave", 0xE0 }, { "aacute", 0xE1 }, { "acirc", 0xE2 }, { "atilde", 0xE3 },
		{ "auml", 0xE4 }, { "aring", 0xE5 }, { "aelig", 0xE6 }, { "ccedil", 0xE7 }, { "egrave", 0xE8 }, { "eacute", 0xE9 }, { "ecirc", 0xEA }, { "euml", 0xEB },
		{ "igrave", 0xEC }, { "iacute", 0xED }, { "icirc", 0xEE }, { "iuml", 0xEF }, { "ntilde", 0xF1 }, { "ograve", 0xF2 }, { "oacute", 0xF3 }, { "ocirc", 0xF4 },
		{ "otilde", 0xF5 }, { "ouml", 0xF6 }, { "oslash", 0xF8 }, { "ugrave", 0xF9 }, { "uacute", 0xFA }, { "ucirc", 0xFB }, { "uuml", 0xFC }, { "yacute", 0xFD },
		{ "oelig", 0x153 }, { "OElig", 0x152 }, { "scaron", 0x161 }, { "Scaron", 0x160 } };
	const char* q = p + 1;
	if (q < e && *q == '#')
		{
		q++;
		const bool hex = q < e && (*q | 32) == 'x';
		if (hex)
			q++;
		unsigned int c = 0;
		const char* const from = q;
		for (; q < e && q - from < 8; q++)
			{
			const unsigned int d = (unsigned char)*q, l = d | 32;
			if (IsDigit(d))
				c = c * (hex ? 16 : 10) + (d - '0');
			else if (hex && l >= 'a' && l <= 'f')
				c = c * 16 + (l - 'a' + 10);
			else
				break;
			}
		if (q == from || q >= e || *q != ';' || c < 32 || c > 0x10FFFF || (c >= 0xD800 && c < 0xE000))
			return 0;
		// the numbers 128 to 159 are meant as Windows characters nearly always
		aNext = q + 1;
		return Windows(c);
		}
	for (; q < e && q - p < 10 && (IsLetter((unsigned char)*q) || IsDigit((unsigned char)*q)); q++)
		;
	if (q >= e || *q != ';')
		return 0;
	const TPiece name(p + 1, q);
	for (unsigned int i = 0; i < sizeof(names) / sizeof(names[0]); i++)
		if (name.Length() > 0 && name.Starts(names[i].name) && !names[i].name[name.Length()])
			{
			aNext = q + 1;
			return names[i].code;
			}
	return 0;
	}

// takes text with HTML in it, character by character; gives it without: one line, or one for every paragraph
template <int N> class TPlain
	{
public:
	TPlain(TText<N>& aTo, bool aLines = false) : to(aTo), tag(0), names(0), entities(0), space(false), skip(false), lines(aLines), line(false) {}
	void Put(unsigned int c)
		{
		if (tag)
			{
			InTag(c);
			return;
			}
		if (open)
			{
			// "<" starts a tag only with a letter, "/", "!" or "?" behind it
			open = false;
			if (IsLetter(c) || c == '/' || c == '!' || c == '?')
				{
				tag = 1;
				names = 0;
				quote = 0;
				InTag(c);
				return;
				}
			Out('<');
			}
		if (c == '<')
			{
			Flush();
			open = true;
			return;
			}
		if (skip)
			return;
		if (entities)
			{
			if (c == ';' || entities >= (int)sizeof(entity) - 1 || !(IsLetter(c) || IsDigit(c) || (c == '#' && entities == 1)))
				{
				if (c == ';')
					{
					entity[entities++] = ';';
					const char* next = 0;
					const unsigned int is = Entity(entity, entity + entities, next);
					if (is)
						{
						entities = 0;
						Out(is);
						return;
						}
					entities--;
					}
				Flush();
				}
			else
				{
				entity[entities++] = (char)c;
				return;
				}
			}
		if (c == '&')
			{
			entity[0] = '&';
			entities = 1;
			return;
			}
		Out(c);
		}
	void End()
		{
		if (open)
			Out('<');
		open = false;
		Flush();
		to.TrimEnd();
		}
private:
	void Flush()
		{
		for (int i = 0; i < entities; i++)
			Out((unsigned char)entity[i]);
		entities = 0;
		}
	void Out(unsigned int c)
		{
		if (skip)
			return;
		if (IsSpace(c) || c == 0xA0 || c == 0x2028 || c == 0x2029)
			{
			space = true;
			return;
			}
		if (c < 32 || c == 127 || (c >= 0x200B && c <= 0x200F) || c == 0xFEFF || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069))
			return;			// controls, and those that turn the direction of what follows
		if (to.n && (line || space))
			to.Put(line ? '\n' : ' ');
		space = line = false;
		to.Put(c);
		}
	void InTag(unsigned int c)
		{
		if (tag == 1)
			{
			if ((IsLetter(c) || IsDigit(c) || c == '/' || c == '!' || c == '-') && names < (int)sizeof(name) - 1)
				{
				name[names++] = (char)Low(c);
				if (names == 3 && name[0] == '!' && name[1] == '-' && name[2] == '-')
					{
					tag = 3;
					dashes = 0;
					}
				return;
				}
			tag = 2;
			}
		if (tag == 3)			// a comment
			{
			if (c == '>' && dashes >= 2)
				tag = 0;
			dashes = c == '-' ? dashes + 1 : 0;
			return;
			}
		if (quote)
			{
			if (c == quote)
				quote = 0;
			return;
			}
		if (c == '"' || c == '\'')
			{
			quote = c;
			return;
			}
		if (c != '>')
			return;
		tag = 0;
		name[names] = 0;
		const TPiece t(name, name + names);
		if (t.Is("script") || t.Is("style"))
			skip = true;
		else if (t.Is("/script") || t.Is("/style"))
			skip = false;
		else if (!(t.Is("a") || t.Is("/a") || t.Is("b") || t.Is("/b") || t.Is("i") || t.Is("/i") || t.Is("em") || t.Is("/em") || t.Is("strong") || t.Is("/strong") || t.Is("span") ||
			t.Is("/span") || t.Is("code") || t.Is("/code") || t.Is("sup") || t.Is("/sup") || t.Is("sub") || t.Is("/sub") || t.Is("u") || t.Is("/u")))
			{
			space = true;			// a paragraph, a line end, a picture: words do not run together
			line = line || (lines && !(t.Is("img") || t.Is("td") || t.Is("/td") || t.Is("th") || t.Is("/th")));
			}
		}
	TText<N>& to;
	int tag;				// 1: its name, 2: the rest of it, 3: a comment
	bool open = false;		// a "<", what comes next decides
	unsigned int quote = 0;
	int names, dashes = 0, entities;
	bool space, skip, lines, line;
	char name[12];
	char entity[12];
	};

class TArticle;
struct TJson;

class TParser
	{
	friend class TArticle;
	friend struct TJson;
public:
	// ETrue: this was a feed. Items come newest or oldest first, as the feed has them
	bool Parse(const char* aText, int aLength, MItems& aItems)
		{
		const char* p = aText;
		const char* const e = aText + aLength;
		title.Clear();
		oneByte = false;
		if (aLength >= 3 && (unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF)
			p += 3;
		bool feed = false, atom = false, inItem = false;
		item.Clear();
		while (p < e)
			{
			if (*p != '<')
				{
				p++;
				continue;
				}
			const TPiece rest(p, e);
			if (rest.Starts("<!--"))
				{
				const char* const x = TPiece(p + 4, e).Find("-->");
				if (!x)
					break;
				p = x + 3;
				continue;
				}
			if (rest.Starts("<![CDATA["))
				{
				const char* const x = TPiece(p + 9, e).Find("]]>");
				if (!x)
					break;
				p = x + 3;
				continue;
				}
			if (rest.Starts("<?"))
				{
				const char* const x = TPiece(p + 2, e).Find("?>");
				if (!x)
					break;
				if (rest.Starts("<?xml"))
					Encoding(TPiece(p, x));
				p = x + 2;
				continue;
				}
			TPiece name, attributes;
			bool empty = false;
			const char* const after = Tag(p, e, name, attributes, empty);
			if (!after)
				break;
			const bool close = name.p < name.e && *name.p == '/';
			if (close)
				name.p++;
			// "dc:date" and "content:encoded" are known; of other name spaces ("media:title", "itunes:summary") nothing is taken
			TPiece space, local(name);
			for (const char* q = name.p; q < name.e; q++)
				if (*q == ':')
					{
					space = TPiece(name.p, q);
					local = TPiece(q + 1, name.e);
					break;
					}
			const bool own = !space.p || space.Is("atom") || space.Is("rss") || space.Is("rdf") || space.Is("a10");
			if (own && !inItem && !close && (local.Is("rss") || local.Is("rdf")))
				feed = true;
			else if (own && !inItem && !close && local.Is("feed"))
				feed = atom = true;
			else if (own && feed && (local.Is("item") || (atom && local.Is("entry"))))
				{
				if (!close && !empty)
					{
					item.Clear();
					inItem = true;
					}
				else if (close && inItem)
					{
					inItem = false;
					if (!item.summary.n)
						for (const char* q = item.text.s; *q && !item.summary.full;)
							{
							const unsigned int c = Utf8(q, item.text.s + item.text.n);
							item.summary.Put(c == '\n' ? ' ' : c);
							}
					if (!item.id.n)
						Copy(item.id, item.link);
					if ((item.title.n || item.summary.n) && !aItems.Item(item))
						return true;
					}
				}
			else if (feed && !close && !empty)
				{
				const bool date = local.Is("pubdate") || local.Is("published") || local.Is("updated") || local.Is("date") || local.Is("modified") || local.Is("issued");
				const bool dc = space.p && space.Is("dc");
				if (own && local.Is("title"))
					{
					const char* const x = Element(after, e, name);
					if (inItem)
						{
						if (!item.title.n)
							Plain(TPiece(after, x), item.title);
						}
					else if (!title.n)
						Plain(TPiece(after, x), title);
					p = x;
					continue;
					}
				if (inItem && own && (local.Is("description") || local.Is("summary")))
					{
					const char* const x = Element(after, e, name);
					if (!item.summary.n)
						Plain(TPiece(after, x), item.summary);
					Longer(TPiece(after, x));
					p = x;
					continue;
					}
				if (inItem && ((space.p && space.Is("content") && local.Is("encoded")) || (own && local.Is("content"))))
					{
					const char* const x = Element(after, e, name);
					Longer(TPiece(after, x));
					p = x;
					continue;
					}
				if (inItem && own && (local.Is("guid") || local.Is("id")))
					{
					const char* const x = Element(after, e, name);
					Raw(TPiece(after, x), item.id);
					// a guid is a link when nothing says otherwise and there is no other
					TPiece v;
					if (!item.link.n && local.Is("guid") && !(Attribute(attributes, "isPermaLink", v) && v.Is("false")) && IsWeb(item.id.s, item.id.n))
						Copy(item.link, item.id);
					p = x;
					continue;
					}
				if (inItem && (own || dc) && date)
					{
					const char* const x = Element(after, e, name);
					TText<48> t;
					Raw(TPiece(after, x), t);
					const TSeconds at = Time(t.s, t.n);
					// the first publishing counts more than the last change
					if (at && (!item.time || local.Is("pubdate") || local.Is("published") || local.Is("issued")))
						item.time = at;
					p = x;
					continue;
					}
				if (inItem && own && local.Is("link") && !atom)
					{
					const char* const x = Element(after, e, name);
					TText<500> l;
					Raw(TPiece(after, x), l);
					if (IsWeb(l.s, l.n))
						Copy(item.link, l);
					p = x;
					continue;
					}
				}
			if (feed && inItem && own && !close && local.Is("link"))
				{
				// <link href="..." rel="alternate"/>
				TPiece href, rel;
				const bool other = Attribute(attributes, "rel", rel) && !rel.Is("alternate");
				if (!other && Attribute(attributes, "href", href) && !item.link.n)
					{
					TText<500> l;
					Raw(href, l);
					if (IsWeb(l.s, l.n))
						Copy(item.link, l);
					}
				}
			p = after;
			}
		return feed;
		}

	// a web page names its feed: <link rel="alternate" type="application/rss+xml" href="...">. aBase: the address of the page
	bool Discover(const char* aText, int aLength, const char* aBase, TText<500>& aFeed)
		{
		oneByte = false;
		const char* const e = aText + aLength;
		for (const char* p = aText; p < e;)
			{
			if (*p != '<')
				{
				p++;
				continue;
				}
			if (TPiece(p, e).Starts("<!--"))
				{
				const char* const x = TPiece(p + 4, e).Find("-->");
				if (!x)
					break;
				p = x + 3;
				continue;
				}
			TPiece name, attributes, rel, type, href;
			bool empty = false;
			const char* const after = Tag(p, e, name, attributes, empty);
			if (!after)
				break;
			p = after;
			if (!name.Is("link") || !Attribute(attributes, "rel", rel) || !rel.Is("alternate") || !Attribute(attributes, "type", type) ||
				!(type.Is("application/rss+xml") || type.Is("application/atom+xml")) || !Attribute(attributes, "href", href))
				continue;
			TText<500> to;
			Raw(href, to);
			if (Resolve(aBase, to, aFeed))
				return true;
			}
		return false;
		}
	// an address as a page writes it, seen from the page's own
	// a list of feeds as readers give it away (OPML): how many are in it, -1 when the text is no such list
	int List(const char* aText, int aLength, MFeeds& aFeeds)
		{
		oneByte = false;
		const char* const e = aText + aLength;
		bool list = false;
		int n = 0;
		for (const char* p = aText; p < e;)
			{
			if (*p != '<')
				{
				p++;
				continue;
				}
			if (TPiece(p, e).Starts("<!--"))
				{
				const char* const x = TPiece(p + 4, e).Find("-->");
				if (!x)
					break;
				p = x + 3;
				continue;
				}
			TPiece name, attributes, value;
			bool empty = false;
			const char* const after = Tag(p, e, name, attributes, empty);
			if (!after)
				break;
			p = after;
			if (name.Is("?xml"))
				Encoding(attributes);
			else if (name.Is("opml"))
				list = true;
			else if (!list && !name.Starts("!") && !name.Starts("?"))
				return -1;
			else if (name.Is("outline") && Attribute(attributes, "xmlUrl", value))
				{
				TText<500> url;
				TText<200> title;
				Raw(value, url);
				if (!IsWeb(url.s, url.n))
					continue;
				if (Attribute(attributes, "title", value) || Attribute(attributes, "text", value))
					Plain(value, title);
				n++;
				if (!aFeeds.Feed(url, title))
					break;
				}
			}
		return list ? n : -1;
		}
	static bool Resolve(const char* aBase, const TText<500>& aTo, TText<500>& aOut)
		{
		aOut.Clear();
		int scheme = 0, host = 0, path = 0;
		while (aBase[scheme] && aBase[scheme] != ':')
			scheme++;
		if (!aTo.n || TPiece(aBase + scheme, aBase + scheme + 3).Length() != 3 || !IsWeb(aBase, Len(aBase)))
			return false;
		host = scheme + 3;
		while (aBase[host] && aBase[host] != '/' && aBase[host] != '?' && aBase[host] != '#')
			host++;
		for (path = host; aBase[path] && aBase[path] != '?' && aBase[path] != '#'; path++)
			;
		while (path > host && aBase[path - 1] != '/')
			path--;
		int take = 0;
		if (IsWeb(aTo.s, aTo.n))
			;
		else if (aTo.s[0] == '/' && aTo.s[1] == '/')
			take = scheme + 1;
		else if (aTo.s[0] == '/')
			take = host;
		else
			{
			for (int i = 0; i < aTo.n && aTo.s[i] != '/' && aTo.s[i] != '?'; i++)
				if (aTo.s[i] == ':')
					return false;			// another kind of address
			take = path;
			}
		for (int i = 0; i < take; i++)
			aOut.Put((unsigned char)aBase[i]);
		if (take && take == path && path == host && aTo.s[0] != '/')
			aOut.Put('/');
		for (const char* q = aTo.s; *q;)
			aOut.Put(Utf8(q, aTo.s + aTo.n));
		if (aOut.full)
			aOut.Clear();
		return aOut.n > 0;
		}

	TText<120> title;			// of the feed

	// "Tue, 10 Jun 2003 04:00:00 +0200" or "2003-06-10T04:00:00.25+02:00"; 0: neither
	static TSeconds Time(const char* s, int n)
		{
		const char* const e = s + n;
		while (s < e && IsSpace((unsigned char)*s))
			s++;
		int year = 0, month = 0, day = 0, hour = 0, minute = 0, second = 0, zone = 0;
		if (e - s >= 10 && IsDigit((unsigned char)s[0]) && IsDigit((unsigned char)s[3]) && s[4] == '-')
			{
			year = Number(s, e, 4);
			if (!Skip(s, e, '-'))
				return 0;
			month = Number(s, e, 2);
			if (!Skip(s, e, '-'))
				return 0;
			day = Number(s, e, 2);
			if (s < e && ((*s | 32) == 't' || *s == ' '))
				{
				s++;
				hour = Number(s, e, 2);
				if (Skip(s, e, ':'))
					minute = Number(s, e, 2);
				if (Skip(s, e, ':'))
					second = Number(s, e, 2);
				if (s < e && (*s == '.' || *s == ','))
					for (s++; s < e && IsDigit((unsigned char)*s); s++)
						;
				zone = Zone(s, e);
				}
			}
		else
			{
			// the name of the day is not needed
			while (s < e && !IsDigit((unsigned char)*s))
				s++;
			day = Number(s, e, 2);
			while (s < e && (IsSpace((unsigned char)*s) || *s == '-' || *s == ','))
				s++;
			static const char months[] = "janfebmaraprmayjunjulaugsepoctnovdec";
			if (e - s < 3)
				return 0;
			for (int m = 0; m < 12; m++)
				if ((int)Low((unsigned char)s[0]) == months[3 * m] && (int)Low((unsigned char)s[1]) == months[3 * m + 1] && (int)Low((unsigned char)s[2]) == months[3 * m + 2])
					month = m + 1;
			while (s < e && IsLetter((unsigned char)*s))
				s++;
			while (s < e && (IsSpace((unsigned char)*s) || *s == '-' || *s == ','))
				s++;
			const char* const y = s;
			year = Number(s, e, 4);
			if (s - y == 2)
				year += year < 70 ? 2000 : 1900;
			while (s < e && IsSpace((unsigned char)*s))
				s++;
			hour = Number(s, e, 2);
			if (Skip(s, e, ':'))
				minute = Number(s, e, 2);
			if (Skip(s, e, ':'))
				second = Number(s, e, 2);
			zone = Zone(s, e);
			}
		if (year < 1970 || year > 2200 || month < 1 || month > 12 || day < 1 || day > 31 || hour > 24 || minute > 59 || second > 60)
			return 0;
		// days since 1970 (the year begins with March here)
		const int y = month <= 2 ? year - 1 : year, m = month <= 2 ? month + 9 : month - 3;
		const TSeconds days = (TSeconds)365 * y + y / 4 - y / 100 + y / 400 + (153 * m + 2) / 5 + day - 1 - 719468;
		return days * 86400 + hour * 3600 + minute * 60 + second - zone * 60;
		}

	static bool IsWeb(const char* s, int n)
		{
		TPiece t(s, s + n);
		return t.Starts("https://") || t.Starts("http://") || t.Starts("HTTP://") || t.Starts("HTTPS://");
		}

private:
	template <int A, int B> static void Copy(TText<A>& aTo, const TText<B>& aFrom)
		{
		aTo.Clear();
		for (int i = 0; i < aFrom.n && aTo.n + 1 < A; i++)
			aTo.s[aTo.n++] = aFrom.s[i];
		aTo.s[aTo.n] = 0;
		if (aTo.n < aFrom.n)
			aTo.Clear();			// half an address is none
		}
	static int Len(const char* s)
		{
		const volatile char* const v = s;		// (an ordinary loop would be made a strlen(), which this program has no library for)
		int n = 0;
		while (v[n])
			n++;
		return n;
		}
	static int Number(const char*& s, const char* e, int aMost)
		{
		int v = 0;
		for (; s < e && aMost-- > 0 && IsDigit((unsigned char)*s); s++)
			v = v * 10 + (*s - '0');
		return v;
		}
	static bool Skip(const char*& s, const char* e, char c)
		{
		if (s >= e || *s != c)
			return false;
		s++;
		return true;
		}
	static int Zone(const char* s, const char* e)			// minutes
		{
		while (s < e && IsSpace((unsigned char)*s))
			s++;
		if (s < e && (*s == '+' || *s == '-'))
			{
			const int sign = *s++ == '-' ? -1 : 1;
			const int h = Number(s, e, 2);
			Skip(s, e, ':');
			const int m = Number(s, e, 2);
			return h > 14 || m > 59 ? 0 : sign * (h * 60 + m);
			}
		static const struct { const char* name; int hours; } zones[] = { { "est", -5 }, { "edt", -4 }, { "cst", -6 }, { "cdt", -5 }, { "mst", -7 }, { "mdt", -6 }, { "pst", -8 }, { "pdt", -7 },
			{ "cet", 1 }, { "cest", 2 }, { "bst", 1 }, { "eet", 2 }, { "eest", 3 }, { "msk", 3 }, { "jst", 9 } };
		const char* q = s;
		while (q < e && IsLetter((unsigned char)*q))
			q++;
		for (unsigned int i = 0; i < sizeof(zones) / sizeof(zones[0]); i++)
			if (TPiece(s, q).Is(zones[i].name))
				return zones[i].hours * 60;
		return 0;
		}

	// the tag at p: its name (with "/" of a closing one), its attributes. The place behind it, 0: it does not end
	static const char* Tag(const char* p, const char* e, TPiece& aName, TPiece& aAttributes, bool& aEmpty)
		{
		const char* q = p + 1;
		aName.p = q;
		while (q < e && !IsSpace((unsigned char)*q) && *q != '>' && !(*q == '/' && q > aName.p))
			q++;
		aName.e = q;
		aAttributes.p = q;
		char quote = 0;
		for (; q < e; q++)
			{
			if (quote)
				{
				if (*q == quote)
					quote = 0;
				}
			else if (*q == '"' || *q == '\'')
				quote = *q;
			else if (*q == '>')
				break;
			}
		if (q >= e)
			return 0;
		aEmpty = q > aAttributes.p && q[-1] == '/';
		aAttributes.e = q;
		return q + 1;
		}
	static bool Attribute(const TPiece& aIn, const char* aName, TPiece& aValue)
		{
		const char* q = aIn.p;
		while (q < aIn.e)
			{
			while (q < aIn.e && (IsSpace((unsigned char)*q) || *q == '/'))
				q++;
			TPiece name(q, q);
			while (q < aIn.e && *q != '=' && !IsSpace((unsigned char)*q))
				q++;
			name.e = q;
			while (q < aIn.e && (IsSpace((unsigned char)*q) || *q == '='))
				q++;
			if (q >= aIn.e || (*q != '"' && *q != '\''))
				continue;
			const char quote = *q++;
			TPiece value(q, q);
			while (q < aIn.e && *q != quote)
				q++;
			value.e = q;
			if (q < aIn.e)
				q++;
			if (name.Is(aName))
				{
				aValue = value;
				return true;
				}
			}
		return false;
		}
	// where the element that began before p ends: at its closing tag, or at the end of the text
	static const char* Element(const char* p, const char* e, const TPiece& aName)
		{
		int depth = 0;
		while (p < e)
			{
			if (*p != '<')
				{
				p++;
				continue;
				}
			const TPiece rest(p, e);
			if (rest.Starts("<![CDATA["))
				{
				const char* const x = TPiece(p + 9, e).Find("]]>");
				if (!x)
					return e;
				p = x + 3;
				continue;
				}
			if (rest.Starts("<!--"))
				{
				const char* const x = TPiece(p + 4, e).Find("-->");
				if (!x)
					return e;
				p = x + 3;
				continue;
				}
			TPiece name, attributes;
			bool empty = false;
			const char* const after = Tag(p, e, name, attributes, empty);
			if (!after)
				return e;
			const bool close = name.p < name.e && *name.p == '/';
			if (close)
				name.p++;
			if (Same(name, aName))
				{
				if (close && depth-- == 0)
					return p;
				if (!close && !empty)
					depth++;
				}
			p = after;
			}
		return e;
		}
	static bool Same(const TPiece& a, const TPiece& b)
		{
		if (a.Length() != b.Length())
			return false;
		for (int i = 0; i < a.Length(); i++)
			if (a.p[i] != b.p[i])
				return false;
		return true;
		}

	void Encoding(const TPiece& aDeclaration)
		{
		TPiece v;
		if (Attribute(TPiece(aDeclaration.p + 5, aDeclaration.e), "encoding", v))
			oneByte = v.Is("iso-8859-1") || v.Is("windows-1252") || v.Is("iso-8859-15") || v.Is("latin1") || v.Is("us-ascii");
		}
	// the character at p; p goes behind it. What is no UTF-8 is a question mark in a rhombus
	unsigned int Next(const char*& p, const char* e) const
		{
		if (oneByte)
			return Windows((unsigned char)*p++);
		return Utf8(p, e);
		}
	static unsigned int Utf8(const char*& p, const char* e)
		{
		const unsigned int c = (unsigned char)*p++;
		if (c < 0x80)
			return c;
		const int more = c >= 0xF0 && c < 0xF5 ? 3 : c >= 0xE0 ? 2 : c >= 0xC2 ? 1 : 0;
		if (!more || c >= 0xF5 || e - p < more)
			return 0xFFFD;
		unsigned int v = c & (0x3F >> more);
		for (int i = 0; i < more; i++)
			{
			if (((unsigned char)p[i] & 0xC0) != 0x80)
				return 0xFFFD;
			v = v << 6 | ((unsigned char)p[i] & 0x3F);
			}
		if ((more == 2 && v < 0x800) || (more == 3 && (v < 0x10000 || v > 0x10FFFF)) || (v >= 0xD800 && v < 0xE000))
			return 0xFFFD;
		p += more;
		return v;
		}
	// text of an element: the entities and CDATA of the feed itself first; what is in it then may be HTML
	template <int N> void Plain(const TPiece& aRaw, TText<N>& aTo, bool aLines = false) const
		{
		aTo.Clear();
		TPlain<N> out(aTo, aLines);
		const char* p = aRaw.p;
		while (p < aRaw.e && !aTo.full)
			{
			if (*p == '<' && TPiece(p, aRaw.e).Starts("<![CDATA["))
				{
				const char* const x = TPiece(p + 9, aRaw.e).Find("]]>");
				const char* const end = x ? x : aRaw.e;
				for (p += 9; p < end && !aTo.full;)
					out.Put(Next(p, end));
				p = x ? x + 3 : aRaw.e;
				continue;
				}
			if (*p == '&')
				{
				const char* next = 0;
				const unsigned int c = Entity(p, aRaw.e, next);
				if (c)
					{
					out.Put(c);
					p = next;
					continue;
					}
				}
			out.Put(Next(p, aRaw.e));			// elements of XHTML are tags like those of HTML
			}
		out.End();
		}
	void Longer(const TPiece& aRaw)
		{
		Plain(aRaw, other, true);
		if (other.n > item.text.n)
			item.text = other;
		}
	// an address, a date, an identifier: without spaces around it
	template <int N> void Raw(const TPiece& aRaw, TText<N>& aTo) const
		{
		aTo.Clear();
		const char* p = aRaw.p;
		const char* e = aRaw.e;
		while (p < e && IsSpace((unsigned char)*p))
			p++;
		if (TPiece(p, e).Starts("<![CDATA["))
			{
			p += 9;
			const char* const x = TPiece(p, e).Find("]]>");
			if (x)
				e = x;
			while (p < e && IsSpace((unsigned char)*p))
				p++;
			}
		while (e > p && IsSpace((unsigned char)e[-1]))
			e--;
		while (p < e)
			{
			const char* next = 0;
			const unsigned int c = *p == '&' ? Entity(p, e, next) : 0;
			if (c)
				p = next;
			const unsigned int v = c ? c : Next(p, e);
			if (v >= 32 && v != 127)
				aTo.Put(v);
			}
		if (aTo.full)
			aTo.Clear();			// a cut address leads somewhere else
		}

	TItem item;
	TText<8000> other;
	bool oneByte;
	};

}	// namespace EtFeed

#endif
