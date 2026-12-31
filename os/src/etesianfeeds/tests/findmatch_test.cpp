// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// findmatch_test.cpp -- host test of etfindmatch.h: c++ -std=c++17 -I.. findmatch_test.cpp
#include <stdio.h>
#include <string>
#include "etfindmatch.h"

using namespace EtFeed;

static int bad = 0, checks = 0;

static void Is(const char* aWords, const std::string& aLine, int aWant)
	{
	TWords w;
	w.Set(aWords, (int)std::string(aWords).size());
	const int got = w.Match(aLine.c_str(), (int)aLine.size());
	checks++;
	if (got != aWant)
		{
		bad++;
		printf("WRONG \"%s\" in \"%s\": %d, not %d\n", aWords, aLine.c_str(), got, aWant);
		}
	}

int main()
	{
	const std::string line = "Harbour News\thttps://www.harbour.example/rss.xml\tBoats, \xC3\x96sterreich and caf\xC3\xA9s";
	Is("harbour", line, 1);
	Is("HARBOUR news", line, 2);
	Is("harb", line, 1);
	Is("arbour", line, -1);
	Is("news boats", line, 1);
	Is("boats", line, 0);
	Is("example", line, 0);
	Is("news weather", line, -1);
	Is("\xC3\xB6sterreich", line, 0);
	Is("CAF\xC3\x89", line, 0);
	Is("", line, -1);
	Is(" , . ", line, -1);
	Is("rss", line, 0);
	Is("\xD0\x9D\xD0\x9E\xD0\x92", "\xD0\xBD\xD0\xBE\xD0\xB2\xD0\xBE\xD1\x81\xD1\x82\xD0\xB8\thttp://x\t", 1);			// НОВ in новости
	Is("\xE6\x96\xB0\xE8\x81\x9E", "\xE6\x9C\x9D\xE6\x97\xA5\xE6\x96\xB0\xE8\x81\x9E\thttp://x\t", 1);				// 新聞 in 朝日新聞
	Is("a b c d e f g h i j", "a b c d e f g h\tx\ty", 8);			// more words than there is room for: the first eight
	Is("aa", "a aa\tx\t", 1);
	Is("x", "\xC3", -1);
	Is("x", "\xF0\x9F x", 1);
	Is(std::string(500, 'a').c_str(), std::string(600, 'a'), 1);
	printf("%d checks, %d wrong\n", checks, bad);
	return bad ? 1 : 0;
	}
