// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// article_test.cpp -- host test of etarticle.h: c++ -std=c++17 -I.. article_test.cpp; with file names behind it: the articles out of these pages
#include <stdio.h>
#include <string.h>
#include <string>
#include "etarticle.h"

using namespace EtFeed;

static int bad = 0, checks = 0;
static TArticle* reader;

static void Is(const char* aWhat, const std::string& aGot, const std::string& aWant)
	{
	checks++;
	if (aGot != aWant)
		{
		bad++;
		printf("WRONG %s\n   got  \"%s\"\n   want \"%s\"\n", aWhat, aGot.c_str(), aWant.c_str());
		}
	}
static std::string Of(const std::string& aPage) { return reader->Read(aPage.c_str(), (int)aPage.size()) ? std::string(reader->text.s) : std::string("-"); }

static const std::string one = "The harbour has a new pier since Monday, and with it room for forty boats of all sizes.";
static const std::string two = "Visitors find a caf\xC3\xA9 and a lookout at its end; the way there is lit at night, says the town.";
static const std::string three = "Work on the second part begins in spring, when the ice is gone and the cranes can come back.";
static const std::string menu = "<ul class=\"m\"><li><a href=/a>Start</a></li><li><a href=/b>News from the town and the region around it</a></li><li><a href=/c>Contact</a></li></ul>";

static std::string P(const std::string& s) { return "<p>" + s + "</p>\n"; }

int main(int argc, char** argv)
	{
	reader = new TArticle;
	if (argc > 1)
		{
		for (int i = 1; i < argc; i++)
			{
			FILE* const f = fopen(argv[i], "rb");
			std::string s;
			char b[4096];
			for (size_t n; f && (n = fread(b, 1, sizeof(b), f)) > 0;)
				s.append(b, n);
			if (f)
				fclose(f);
			printf("==== %s: %d bytes\n%s\n", argv[i], (int)s.size(), Of(s).c_str());
			}
		return 0;
		}
	const std::string text = one + "\n" + two + "\n" + three;
	Is("plain", Of("<html><head><title>T</title></head><body>" + menu + "<div>" + P(one) + P(two) + P(three) + "</div>" + menu + "</body></html>"), text);
	Is("no ends of paragraphs", Of("<body>" + menu + "<div><p>" + one + "<p>" + two + "<p>" + three + "</div>" + menu), text);
	Is("in an article, others around", Of("<main><div>" + P(one + " A teaser.") + P(two + " A teaser.") + P(three + " A teaser.") + "</div></main><article><h1>Title</h1>" + P(one) + P(two) + P(three) +
		"</article>"), text);
	Is("the longest of several articles", Of("<article>" + P(one) + "</article><article>" + P(one) + P(two) + P(three) + "</article><article>" + P(two) + "</article>"), text);
	Is("main", Of("<div>" + P(one + " A teaser.") + P(two + " B teaser.") + P(three) + P(three) + "</div><main>" + P(one) + P(two) + P(three) + "</main>"), text);
	Is("script, style, comment, navigation", Of("<body><script>if (a < b) document.write('<p>" + one + "</p>');</script><style>p { x: y }</style><!-- <p>" + one + "</p> --><nav><nav>" + P(one) +
		"</nav>" + P(one) + "</nav><div>" + P(one) + "<aside>" + P(three) + "</aside>" + P(two) + P(three) + "</div><footer>" + P(one) + "</footer>"), text);
	Is("comments of readers", Of("<div>" + P(one) + P(two) + P(three) + "</div><div class=\"x comments-area\">" + P(one) + P(one) + "</div>" + std::string(2000, ' ')), text);
	Is("a box round all that is called menu", Of("<div class=\"menu-page\">" + P(one) + P(two) + P(three) + "</div>"), text);
	Is("heading, points, short line", Of("<div>" + P(one) + "<h2>The second part</h2><p>Not yet.</p><ul><li>a crane</li><li>a dredger</li></ul>" + P(two) + P(three) + "</div>"),
		one + "\nThe second part\nNot yet.\n\xE2\x80\xA2 a crane\n\xE2\x80\xA2 a dredger\n" + two + "\n" + three);
	Is("a list of links inside", Of("<article>" + P(one) + P(two) + "<h3>More about it</h3><ul><li><a href=1>The other pier</a></li></ul><h3>Outlook</h3>" + P(three) + "</article>"),
		one + "\n" + two + "\nMore about it\nOutlook\n" + three);
	Is("link in a sentence", Of(P(one.substr(0, 40) + "<a href=\"x\">" + one.substr(40, 10) + "</a>" + one.substr(50)) + P(two) + P(three)), text);
	Is("line ends", Of("<div>" + one + "<br><br>" + two + "<br/>" + three + "</div>"), text);
	Is("entities", Of(P(one + " A &amp; B &#8212; &quot;C&quot; &unknown; D") + P(two) + P(three)), one + " A & B \xE2\x80\x94 \"C\" &unknown; D\n" + two + "\n" + three);
	Is("western set", Of("<head><meta charset=\"iso-8859-1\"></head>" + P(one + " caf\xE9 \x93x\x94") + P(three) + P(three)), one + " caf\xC3\xA9 \xE2\x80\x9Cx\xE2\x80\x9D\n" + three + "\n" + three);
	Is("program text", Of(P(one) + "<pre><code>int main()\n    {\n    return 0;                  // nothing at all\n    }\n</code></pre>" + P(two) + P(three)),
		one + "\nint main()\n    {\n    return 0;                  // nothing at all\n    }\n" + two + "\n" + three);
	Is("nothing but a menu", Of("<body>" + menu + menu + "</body>"), "-");
	Is("a page made by a program", Of("<body><div id=root></div><script src=x></script><noscript>" + P(one) + P(two) + P(three) + "</noscript></body>"), "-");
	Is("nothing", Of(""), "-");
	Is("elements without an end", Of("<body><header>" + menu + "<svg><nav><div>" + P(one) + P(two) + P(three)), text);
	// long, deep and broken pages: an end, and never more than there is room for
	std::string s;
	for (int i = 0; i < 20000; i++)
		s += "<nav><article><div class=menu>";
	Is("elements without an end, many", Of(s), "-");
	s.clear();
	for (int i = 0; i < 5000; i++)
		s += P(one);
	const std::string got = Of(s);
	checks++;
	if (got.size() > TArticle::KLongest || got.size() < TArticle::KLongest - 200 || got.substr(got.size() - one.size()) != one)
		{
		bad++;
		printf("WRONG long page: %d\n", (int)got.size());
		}
	const std::string page = "<head><meta charset=utf-8></head><body>" + menu + "<article id='a'><h1>T</h1>" + P(one) + "<figure><img alt=\"x>y\"></figure><h2>H</h2>" + P(two) + "<pre>a\n b</pre>" + P(three) +
		"</article><!-- x --><div class=\"share x\">&amp;</div></body>";
	for (size_t n = 0; n < page.size(); n++)
		{
		Of(page.substr(0, n));
		static const char other[] = { '<', '>', '&', '"', '\0', '\xF4', '/' };
		for (char c : other)
			{
			std::string t(page);
			t[n] = c;
			Of(t);
			}
		}
	printf("%d checks, %d wrong\n", checks, bad);
	return bad ? 1 : 0;
	}
