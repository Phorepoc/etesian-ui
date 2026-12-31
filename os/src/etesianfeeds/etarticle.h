// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etarticle.h -- the text of an article out of the page it stands on. Plain C++ without a library, tested on the host (tests/article_test.cpp).
// A page is cut into blocks (paragraphs, headings, points of a list). A long block with few links in it is text, what stands around the text is menus, notes and advertisements.
// The run of blocks with the most text is the article; what the page itself calls <article> or <main> goes before.
#ifndef ETARTICLE_H
#define ETARTICLE_H

#include "etfeedparse.h"

namespace EtFeed
{

class TArticle
	{
public:
	enum { KMost = 160000, KLongest = 60000, KBlocks = 3000, KLeast = 200 };

	TText<KMost> text;			// a line for every paragraph

	// false: nothing on this page reads like an article
	bool Read(const char* aText, int aLength)
		{
		text.Clear();
		blocks = 0;
		articles = 0;
		inArticle = inMain = 0;
		linked = pre = false;
		for (unsigned int i = 0; i < sizeof(endless) / sizeof(endless[0]); i++)
			endless[i] = false;
		const char* const e = aText + aLength;
		Charset(aText, e);
		Begin(EOther);
		for (const char* p = aText; p < e && !text.full && blocks < KBlocks - 1;)
			{
			if (*p == '<' && p + 1 < e && (IsLetter((unsigned char)p[1]) || p[1] == '/' || p[1] == '!' || p[1] == '?'))
				{
				p = Markup(p, e, aLength);
				if (!p)
					break;
				continue;
				}
			unsigned int c = 0;
			const char* next = 0;
			if (*p == '&')
				c = Entity(p, e, next);
			if (c)
				p = next;
			else
				c = oneByte ? Windows((unsigned char)*p++) : TParser::Utf8(p, e);
			Put(c);
			}
		End();
		return Choose();
		}

private:
	enum TKind { EOther, EHeading, EPoint, EPara, EPre };
	struct TBlock
		{
		int from, to;			// in text
		int letters, links;		// characters, and those of them that belong to a link
		unsigned short article;	// the number of the <article> it stands in, 0: in none
		unsigned char kind;
		bool main, good, taken;
		};

	// ---- the page to blocks --------------------------------------------------------------------------------------------------------------------------------
	void Charset(const char* p, const char* e)
		{
		oneByte = false;
		if (e - p > 4096)
			e = p + 4096;
		const char* const c = TPiece(p, e).Find("charset=");
		if (!c)
			return;
		for (p = c + 8; p < e && (*p == '"' || *p == '\'' || *p == ' '); p++)
			;
		const char* q = p;
		while (q < e && (IsLetter((unsigned char)*q) || IsDigit((unsigned char)*q) || *q == '-' || *q == '_'))
			q++;
		const TPiece v(p, q);
		oneByte = v.Is("iso-8859-1") || v.Is("windows-1252") || v.Is("iso-8859-15") || v.Is("latin1");
		}
	void Begin(TKind aKind)
		{
		End();
		if (text.n && text.s[text.n - 1] != '\n')
			text.Put('\n');			// its place: Choose() moves the blocks together
		TBlock& b = block[blocks];
		b.from = b.to = text.n;
		b.letters = b.links = 0;
		b.article = (unsigned short)(inArticle > 0 ? articles : 0);
		b.main = inMain > 0;
		b.kind = (unsigned char)aKind;
		b.good = b.taken = false;
		space = false;
		running = true;
		}
	void End()
		{
		if (!running)
			return;
		running = false;
		TBlock& b = block[blocks];
		b.to = text.n;
		if (b.letters)
			blocks++;
		}
	void Put(unsigned int c)
		{
		TBlock& b = block[blocks];
		if (pre && (c == '\n' || c == ' ' || c == '\t'))
			{
			if (b.letters)
				text.Put(c == '\n' ? '\n' : ' ');
			return;
			}
		if (IsSpace(c) || c == 0xA0 || c == 0x2028 || c == 0x2029)
			{
			space = true;
			return;
			}
		if (c < 32 || c == 127 || c == 0xAD || (c >= 0x200B && c <= 0x200F) || c == 0xFEFF || (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069))
			return;
		if (!b.letters && b.kind == EPoint)
			{
			text.Put(0x2022);
			text.Put(' ');
			}
		else if (space && b.letters)
			text.Put(' ');
		space = false;
		text.Put(c);
		b.letters++;
		if (linked)
			b.links++;
		}
	// "<" at p: what it is, and the end of it. 0: the page ends in the middle of it
	const char* Markup(const char* p, const char* e, int aLength)
		{
		if (TPiece(p, e).Starts("<!--"))
			{
			const char* const x = TPiece(p + 4, e).Find("-->");
			return x ? x + 3 : 0;
			}
		if (p[1] == '!' || p[1] == '?')
			{
			while (p < e && *p != '>')
				p++;
			return p < e ? p + 1 : 0;
			}
		const bool ends = p[1] == '/';
		TPiece name, attributes;
		bool empty = false;
		const char* after = 0;
		if (ends)
			{
			const char* q = p + 2;
			while (q < e && (IsLetter((unsigned char)*q) || IsDigit((unsigned char)*q)))
				q++;
			name = TPiece(p + 2, q);
			while (q < e && *q != '>')
				q++;
			after = q < e ? q + 1 : 0;
			}
		else
			after = TParser::Tag(p, e, name, attributes, empty);
		if (!after)
			return 0;
		static const char* const raw[] = { "script", "style", "noscript", "template", "svg", "textarea", "iframe", "head", "math", 0 };
		static const char* const away[] = { "nav", "aside", "footer", "figure", "header", "select", "button", "dialog", "video", "audio", "object", 0 };
		static const char* const boxes[] = { "div", "section", "ul", "ol", "table", "form", 0 };
		static const char* const inside[] = { "b", "i", "em", "strong", "span", "code", "sup", "sub", "u", "abbr", "small", "mark", "time", "cite", "q", "kbd", "label", "font", "ins", "del",
			"s", "tt", "var", "wbr", "bdi", "bdo", "big", "dfn", "samp", "img", "picture", "source", 0 };
		if (ends)
			{
			if (name.Is("a"))
				linked = false;
			else if (In(name, inside) < 0)
				{
				if (name.Is("article") && inArticle > 0)
					inArticle--;
				if (name.Is("main") && inMain > 0)
					inMain--;
				if (name.Is("pre"))
					pre = false;
				Begin(EOther);
				}
			return after;
			}
		if (name.Is("a"))
			{
			linked = !empty;
			return after;
			}
		if (In(name, inside) >= 0)
			return after;
		if (!empty)
			{
			TPiece v;
			int k = In(name, raw);
			if (k >= 0)
				return Over(after, e, name, false, endless[k]);
			k = In(name, away);
			const bool hidden = Attribute(attributes, "hidden") || (TParser::Attribute(attributes, "aria-hidden", v) && v.Is("true"));
			if (k >= 0 || hidden)
				{
				bool none = false;
				const char* const x = Over(after, e, name, true, k >= 0 ? endless[16 + k] : none);
				if (x != after)
					{
					Begin(EOther);
					return x;
					}
				}
			k = In(name, boxes);
			if (k >= 0 && (Around(attributes, "class") || Around(attributes, "id")))
				{
				const char* const x = Over(after, e, name, true, endless[32 + k]);
				// a box round half the page is the page, whatever it is called
				if (x != after && (x - after) < aLength / 3)
					{
					Begin(EOther);
					return x;
					}
				}
			}
		if (name.Is("article"))
			{
			if (!inArticle++ && articles < 500)
				articles++;
			}
		if (name.Is("main"))
			inMain++;
		const bool heading = name.Length() == 2 && Low((unsigned char)name.p[0]) == 'h' && name.p[1] >= '1' && name.p[1] <= '6';
		if (name.Is("br") || name.Is("hr"))
			Begin(!running ? EOther : block[blocks].kind == EPoint ? EPara : (TKind)block[blocks].kind);
		else
			Begin(heading ? EHeading : name.Is("li") ? EPoint : name.Is("p") || name.Is("blockquote") || name.Is("dd") ? EPara : name.Is("pre") ? EPre : EOther);
		if (heading && name.p[1] == '1')
			block[blocks].from = -1;			// the title: the reader shows it already
		if (name.Is("pre"))
			pre = !empty;
		return after;
		}
	static int In(const TPiece& aName, const char* const* aList)
		{
		for (int i = 0; aList[i]; i++)
			if (aName.Is(aList[i]))
				return i;
		return -1;
		}
	static bool Attribute(const TPiece& aIn, const char* aName)
		{
		TPiece v;
		return TParser::Attribute(aIn, aName, v);
		}
	// a class or name that says: this is not the article
	static bool Around(const TPiece& aIn, const char* aName)
		{
		static const char* const words[] = { "comment", "related", "sidebar", "newsletter", "cookie", "share", "sharing", "social", "promo", "advert", "breadcrumb", "recommend", "footer",
			"subscribe", "disqus", "toc", "menu", 0 };
		TPiece v;
		if (!TParser::Attribute(aIn, aName, v))
			return false;
		for (const char* p = v.p; p < v.e;)
			{
			while (p < v.e && IsSpace((unsigned char)*p))
				p++;
			const char* q = p;
			while (q < v.e && !IsSpace((unsigned char)*q))
				q++;
			for (int i = 0; words[i]; i++)
				{
				const char* a = p;
				const char* w = words[i];
				while (a < q && *w && Low((unsigned char)*a) == (unsigned char)*w)
					{
					a++;
					w++;
					}
				if (!*w)
					return true;
				}
			p = q;
			}
		return false;
		}
	// behind the end of this element; aFrom when it has none. aDeep: elements of the same name inside it are counted. aNever: there is no end, no need to look again
	static const char* Over(const char* aFrom, const char* e, const TPiece& aName, bool aDeep, bool& aNever)
		{
		if (aNever)
			return aFrom;
		int depth = 1;
		const int n = aName.Length();
		for (const char* p = aFrom; p < e; p++)
			{
			if (*p != '<')
				continue;
			const bool ends = p + 1 < e && p[1] == '/';
			const char* const q = p + (ends ? 2 : 1);
			if ((!ends && !aDeep) || e - q <= n)
				continue;
			int i = 0;
			while (i < n && Low((unsigned char)q[i]) == Low((unsigned char)aName.p[i]))
				i++;
			if (i < n || IsLetter((unsigned char)q[n]) || IsDigit((unsigned char)q[n]) || q[n] == '-')
				continue;
			depth += ends ? -1 : 1;
			if (depth)
				continue;
			for (p = q; p < e && *p != '>'; p++)
				;
			return p < e ? p + 1 : e;
			}
		aNever = true;
		return aFrom;
		}

	// ---- the blocks to an article --------------------------------------------------------------------------------------------------------------------------
	bool Choose()
		{
		for (int i = 0; i < blocks; i++)
			{
			TBlock& b = block[i];
			const int least = b.kind == EPara || b.kind == EPre ? 40 : 60;
			b.good = b.from >= 0 && b.kind != EHeading && b.letters >= least && b.links * 3 < b.letters;
			}
		// what the page calls its article: the one with the most text
		int of = 0, most = 0;
		for (int a = 1; a <= articles; a++)
			{
			int sum = 0;
			for (int i = 0; i < blocks; i++)
				if (block[i].article == a && block[i].good)
					sum += block[i].letters;
			if (sum > most)
				{
				most = sum;
				of = a;
				}
			}
		if (most < KLeast)
			of = 0;
		int inMainPart = 0;
		for (int i = 0; i < blocks; i++)
			if (block[i].main && block[i].good)
				inMainPart += block[i].letters;
		const bool main = !of && inMainPart >= KLeast;
		// the run with the most text. Inside of an article more may stand between two pieces of it
		const int gap = of || main ? 12 : 5;
		int best = 0, from = 0, to = -1;
		for (int i = 0; i < blocks;)
			{
			if (!Counts(i, of, main) || !block[i].good)
				{
				i++;
				continue;
				}
			int last = i, sum = 0;
			for (int k = i; k < blocks && k - last <= gap; k++)
				if (Counts(k, of, main) && block[k].good)
					{
					sum += block[k].letters;
					last = k;
					}
			if (sum > best)
				{
				best = sum;
				from = i;
				to = last;
				}
			i = last + 1;
			}
		if (best < KLeast)
			{
			text.Clear();
			return false;
			}
		// short pieces between the long ones: headings, points, a line of a talk
		if (from > 0 && Counts(from - 1, of, main) && block[from - 1].kind == EHeading && block[from - 1].from >= 0)
			from--;
		int out = 0;
		for (int i = from; i <= to; i++)
			{
			const TBlock& b = block[i];
			if (!Counts(i, of, main) || b.from < 0 || !(b.good || b.kind == EHeading || (b.kind != EOther && b.links * 2 < b.letters)))
				continue;
			if (b.kind == EHeading && i < to && block[i + 1].kind == EHeading)
				continue;			// nothing under it but the next one
			int end = b.to;
			while (end > b.from && IsSpace((unsigned char)text.s[end - 1]))
				end--;
			if (out + end - b.from + 2 > KLongest)
				break;
			if (out)
				text.s[out++] = '\n';
			for (int k = b.from; k < end; k++)			// never to the right
				text.s[out++] = text.s[k];
			}
		text.n = out;
		text.s[out] = 0;
		return true;
		}
	bool Counts(int aI, int aArticle, bool aMain) const { return aArticle ? block[aI].article == aArticle : !aMain || block[aI].main; }

	TBlock block[KBlocks];
	int blocks, articles, inArticle, inMain;
	bool running = false, space, linked, pre, oneByte;
	bool endless[48];			// elements of this name without an end: seen once
	};

}	// namespace EtFeed

#endif
