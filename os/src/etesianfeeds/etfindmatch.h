// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// etfindmatch.h -- words looked for in a line "title <tab> address <tab> about" of UTF-8. Plain C++, tested on the host (tests/findmatch_test.cpp).
// Every word has to stand at the beginning of a word of the line, without regard to capitals (Latin, Greek, Cyrillic); in scripts without spaces anywhere.
#ifndef ETFINDMATCH_H
#define ETFINDMATCH_H

namespace EtFeed
{

class TWords
	{
public:
	enum { KWords = 8, KLetters = 80 };
	int n;

	void Set(const char* p, int aLength)
		{
		const char* const e = p + aLength;
		n = 0;
		int used = 0;
		bool in = false;
		while (p < e)
			{
			const unsigned int c = Fold(Char(p, e));
			if (!Letter(c))
				{
				in = false;
				continue;
				}
			if (used == KLetters || (!in && n == KWords))
				break;
			if (!in)
				{
				from[n] = used;
				count[n++] = 0;
				}
			in = true;
			letters[used++] = c;
			count[n - 1]++;
			}
		}
	// -1: not all words are there; else the number of those that stand in the title
	int Match(const char* p, int aLength) const
		{
		const char* const e = p + aLength;
		unsigned int found = 0, title = 0;
		bool inTitle = true, before = false;
		while (p < e)
			{
			const char* next = p;
			const unsigned int raw = Char(next, e), c = Fold(raw);
			if (raw == '\t')
				inTitle = false;
			const bool letter = Letter(c);
			if (letter && (!before || c >= 0x2E80))
				for (int w = 0; w < n; w++)
					if (letters[from[w]] == c && !((inTitle ? title : found) & 1u << w) && Here(w, p, e))
						{
						found |= 1u << w;
						if (inTitle)
							title |= 1u << w;
						}
			before = letter;
			p = next;
			}
		if (!n || found != (1u << n) - 1)
			return -1;
		int k = 0;
		for (int w = 0; w < n; w++)
			k += title >> w & 1;
		return k;
		}

private:
	bool Here(int aWord, const char* p, const char* e) const
		{
		for (int i = 0; i < count[aWord]; i++)
			if (p >= e || Fold(Char(p, e)) != letters[from[aWord] + i])
				return false;
		return true;
		}
	// what is no UTF-8 is a sign, no letter
	static unsigned int Char(const char*& p, const char* e)
		{
		const unsigned int c = (unsigned char)*p++;
		if (c < 0x80)
			return c;
		const int more = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : c >= 0xC0 ? 1 : 0;
		if (!more || e - p < more)
			return 0x2022;
		unsigned int v = c & (0x3F >> more);
		for (int i = 0; i < more; i++)
			{
			if (((unsigned char)p[i] & 0xC0) != 0x80)
				return 0x2022;
			v = v << 6 | ((unsigned char)p[i] & 0x3F);
			}
		p += more;
		return v;
		}
	static bool Letter(unsigned int c)
		{
		return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (c >= 0xC0 && c < 0x2000 && c != 0xD7 && c != 0xF7) || (c >= 0x2C00 && c < 0x2E00) || (c >= 0x3040 && c < 0xFE00) || c >= 0x10000;
		}
	static unsigned int Fold(unsigned int c)
		{
		if (c < 0x80)
			return c >= 'A' && c <= 'Z' ? c + 32 : c;
		if ((c >= 0xC0 && c <= 0xDE && c != 0xD7) || (c >= 0x391 && c <= 0x3AB) || (c >= 0x410 && c <= 0x42F))
			return c + 32;
		if (c >= 0x400 && c <= 0x40F)
			return c + 80;
		if ((c >= 0x100 && c <= 0x137) || (c >= 0x14A && c <= 0x177) || (c >= 0x460 && c <= 0x4BF && !(c >= 0x482 && c <= 0x489)) || (c >= 0x1E00 && c <= 0x1EFF))
			return c | 1;
		if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17E))
			return c & 1 ? c + 1 : c;
		return c;
		}
	unsigned int letters[KLetters];
	int from[KWords], count[KWords];
	};

}	// namespace EtFeed

#endif
