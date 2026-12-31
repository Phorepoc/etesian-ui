// Copyright The Phorepoc Authors
// SPDX-License-Identifier: AGPL-3.0-only

// feedparse_test.cpp -- host test of etfeedparse.h: c++ -std=c++17 -I.. feedparse_test.cpp
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include "etfeedparse.h"

using namespace EtFeed;

static int bad = 0, checks = 0;

struct TGot
	{
	std::string title, summary, link, id, text;
	TSeconds time;
	};
class CGot : public MItems
	{
public:
	CGot(int aMost = 1000) : most(aMost) {}
	bool Item(const TItem& i)
		{
		all.push_back({ i.title.s, i.summary.s, i.link.s, i.id.s, i.text.s, i.time });
		return (int)all.size() < most;
		}
	std::vector<TGot> all;
	int most;
	};

static void Is(const char* aWhat, const std::string& aGot, const std::string& aWant)
	{
	checks++;
	if (aGot != aWant)
		{
		bad++;
		printf("WRONG %s\n   got  \"%s\"\n   want \"%s\"\n", aWhat, aGot.c_str(), aWant.c_str());
		}
	}
static void Is(const char* aWhat, long long aGot, long long aWant)
	{
	checks++;
	if (aGot != aWant)
		{
		bad++;
		printf("WRONG %s: got %lld, want %lld\n", aWhat, aGot, aWant);
		}
	}
static TSeconds At(const char* s) { return TParser::Time(s, (int)strlen(s)); }
// every feed is given in a block of its exact size, so that a read past the end is found by a checking build
static bool Read(const std::string& s, CGot& g, std::string* aTitle = 0)
	{
	std::vector<char> b(s.begin(), s.end());
	TParser* const p = new TParser;
	const bool r = p->Parse(b.empty() ? "" : &b[0], (int)b.size(), g);
	if (aTitle)
		*aTitle = p->title.s;
	delete p;
	return r;
	}

int main()
	{
	const std::string rss =
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!-- <item><title>no</title></item> -->\n<rss version=\"2.0\" xmlns:atom=\"http://www.w3.org/2005/Atom\" xmlns:media=\"x\">\n<channel>\n"
		"<title>Harbour &amp; News</title><link>https://example.org/</link><atom:link href=\"https://example.org/feed\" rel=\"self\"/>\n<image><title>Logo</title><url>x</url></image>\n"
		"<item>\n<title><![CDATA[Ships &amp; <b>storms</b>]]></title>\n<media:title>no</media:title><link>https://example.org/a?x=1&amp;y=2</link>\n"
		"<description>&lt;p&gt;First line.&lt;/p&gt;&lt;p&gt;Second&amp;nbsp;line &amp;hellip;&lt;/p&gt;&lt;script&gt;no()&lt;/script&gt;</description>\n"
		"<pubDate>Tue, 10 Jun 2003 04:00:00 GMT</pubDate><guid isPermaLink=\"false\">id-1</guid></item>\n"
		"<item><title>5 &lt; 6 and 7 &gt; 2</title><guid>https://example.org/b</guid><pubDate>10 Jun 03 06:00 +0200</pubDate></item>\n"
		"<item><description>No title here</description><link> https://example.org/c </link></item>\n"
		"<item><title/><link>https://example.org/empty</link></item>\n"
		"</channel></rss>";
	{
	CGot g;
	std::string t;
	Is("rss is a feed", Read(rss, g, &t), 1);
	Is("rss title", t, "Harbour & News");
	Is("rss items", (long long)g.all.size(), 3);
	if (g.all.size() == 3)
		{
		Is("title with markup", g.all[0].title, "Ships & storms");
		Is("summary", g.all[0].summary, "First line. Second line \xE2\x80\xA6");
		Is("text in paragraphs", g.all[0].text, "First line.\nSecond line \xE2\x80\xA6");
		Is("link", g.all[0].link, "https://example.org/a?x=1&y=2");
		Is("id", g.all[0].id, "id-1");
		Is("time", g.all[0].time, 1055217600);
		Is("less and greater", g.all[1].title, "5 < 6 and 7 > 2");
		Is("the guid is the link", g.all[1].link, "https://example.org/b");
		Is("time with a zone", g.all[1].time, 1055217600);
		Is("no title", g.all[2].title, "");
		Is("trimmed link", g.all[2].link, "https://example.org/c");
		Is("the link is the id", g.all[2].id, "https://example.org/c");
		}
	CGot one(1);
	Is("stop after one", Read(rss, one), 1);
	Is("one item", (long long)one.all.size(), 1);
	}
	{
	CGot g;
	std::string t;
	Is("atom is a feed", Read("\xEF\xBB\xBF<?xml version='1.0'?><feed xmlns='http://www.w3.org/2005/Atom'><title type='text'>A blog</title><link href='https://b.example/'/>"
		"<entry><title type='html'>Bold &amp;lt;tag&amp;gt; &lt;i&gt;name&lt;/i&gt;</title><link rel='enclosure' href='https://b.example/x.mp3'/><link rel='alternate' href='https://b.example/1'/>"
		"<id>tag:b.example,2020:1</id><updated>2020-02-29T23:30:00.5+01:00</updated><published>2020-02-28T00:00:00Z</published>"
		"<content type='xhtml'><div xmlns='http://www.w3.org/1999/xhtml'><p>One <b>two</b></p><p>three</p></div></content></entry>"
		"<entry><title>Second</title><link href='https://b.example/2'/><id>2</id><updated>2020-02-29T23:30:00+01:00</updated><summary>short</summary><content>long</content></entry></feed>", g, &t), 1);
	Is("atom title", t, "A blog");
	Is("atom entries", (long long)g.all.size(), 2);
	if (g.all.size() == 2)
		{
		Is("written tag", g.all[0].title, "Bold <tag> name");
		Is("the alternate link", g.all[0].link, "https://b.example/1");
		Is("published counts", g.all[0].time, 1582848000);
		Is("xhtml content", g.all[0].summary, "One two three");
		Is("updated", g.all[1].time, 1583015400);
		Is("summary before content", g.all[1].summary, "short");
		Is("the longer text", g.all[1].text, "short");
		Is("paragraphs of xhtml", g.all[0].text, "One two\nthree");
		}
	}
	{
	CGot g;
	Is("rdf is a feed", Read("<rdf:RDF xmlns:dc='x'><channel><title>Old</title></channel><item><title>R</title><link>http://r.example/1</link><dc:date>2005-01-02</dc:date>"
		"<content:encoded><![CDATA[<img alt=\"a > b\" src='x'>Text<br/>more]]></content:encoded></item></rdf:RDF>", g), 1);
	Is("rdf items", (long long)g.all.size(), 1);
	if (g.all.size() == 1)
		{
		Is("dc:date", g.all[0].time, 1104624000);
		Is("encoded content", g.all[0].summary, "Text more");
		}
	}
	{
	CGot g;
	Read("<?xml version=\"1.0\" encoding=\"ISO-8859-1\"?><rss><channel><item><title>Caf\xE9 \x96 \x80" "5 &#8217;&#x2019;&#150;&bogus; &amp &;</title></item></channel></rss>", g);
	Is("one byte characters", g.all.size() ? g.all[0].title : "", "Caf\xC3\xA9 \xE2\x80\x93 \xE2\x82\xAC" "5 \xE2\x80\x99\xE2\x80\x99\xE2\x80\x93&bogus; &amp &;");
	}
	{
	CGot g;
	Read("<rss><channel><item><title>a\xFF" "b\xC3 c\xE2\x80 \xED\xA0\x80 \xE2\x80\xAE" "d</title><link>javascript:alert(1)</link><guid>file:///c/x</guid></item></channel></rss>", g);
	Is("broken characters, no turning ones", g.all.size() ? g.all[0].title : "", "a\xEF\xBF\xBD" "b\xEF\xBF\xBD c\xEF\xBF\xBD\xEF\xBF\xBD \xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD d");
	Is("only web links", g.all.size() ? g.all[0].link : "?", "");
	}
	{
	// what is too long is cut at a character, a link that is too long is left out
	std::string umlauts, address = "https://example.org/";
	for (int i = 0; i < 400; i++)
		umlauts += "\xC3\xA4";
	address += std::string(600, 'x');
	CGot g;
	Read("<rss><channel><item><title>" + umlauts + "</title><link>" + address + "</link></item></channel></rss>", g);
	Is("cut at a character", g.all.size() ? (long long)g.all[0].title.size() : -1, 238);
	Is("no half address", g.all.size() ? g.all[0].link : "?", "");
	}
	{
	CGot g;
	Is("a web page is no feed", Read("<!DOCTYPE html><html><head><title>Not found</title></head><body><item>x</item></body></html>", g), 0);
	Is("nothing is no feed", Read("", g), 0);
	Is("no items of them", (long long)g.all.size(), 0);
	}
	{
	TParser* const p = new TParser;
	TText<500> f;
	const std::string page = "<!DOCTYPE html><html><head><!-- <link rel='alternate' type='application/rss+xml' href='/no'> --><link rel=\"stylesheet\" href=\"x.css\">"
		"<link rel=\"alternate\" type=\"application/json\" href=\"/j\"><LINK REL='alternate' TYPE='application/rss+xml' title='a > b' HREF='/feed?a=1&amp;b=2' /></head></html>";
	Is("a page names its feed", p->Discover(page.data(), (int)page.size(), "https://example.org/news/today.html?x", f), 1);
	Is("its address", f.s, "https://example.org/feed?a=1&b=2");
	Is("a page without one", p->Discover("<html><link rel='icon' href='/i'></html>", 40, "https://example.org", f), 0);
	delete p;
	static const struct { const char *base, *to, *want; } r[] = {
		{ "https://example.org", "feed.xml", "https://example.org/feed.xml" }, { "https://example.org/a/b.html", "feed.xml", "https://example.org/a/feed.xml" },
		{ "https://example.org/a/", "feed.xml", "https://example.org/a/feed.xml" }, { "http://example.org/a?q=/x/y", "//f.example/1", "http://f.example/1" },
		{ "https://example.org?x", "/f", "https://example.org/f" }, { "https://example.org/a", "http://other.example/", "http://other.example/" },
		{ "https://example.org/a", "javascript:alert(1)", "" }, { "https://example.org/a", "feed:https://x.example", "" }, { "file:///c/x", "f", "" }, { "", "f", "" } };
	for (const auto& x : r)
		{
		TText<500> to, out;
		for (const char* q = x.to; *q; q++)
			to.Put((unsigned char)*q);
		TParser::Resolve(x.base, to, out);
		Is(x.to, out.s, x.want);
		}
	}
	Is("date, year of two digits", At("Sat, 07 Sep 02 00:00:01 GMT"), 1031356801);
	Is("date, named zone", At("Wed, 02 Oct 2002 08:00:00 EST"), 1033563600);
	Is("date, minutes only", At("2 Oct 2002 13:00 Z"), 1033563600);
	Is("date, day alone", At("1970-01-02"), 86400);
	Is("date, end of a leap year", At("2024-12-31T23:59:59Z"), 1735689599);
	Is("no date", At("yesterday"), 0);
	Is("no month", At("2024-13-01"), 0);
	Is("nothing", At(""), 0);
	// lists of feeds
		{
		class CList : public MFeeds
			{
		public:
			bool Feed(const TText<500>& aUrl, const TText<200>& aTitle)
				{
				all += std::string(aUrl.s, aUrl.n) + "=" + std::string(aTitle.s, aTitle.n) + ";";
				return true;
				}
			std::string all;
			};
		TParser* const o = new TParser;
		CList l, none;
		const std::string opml = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!-- made by a reader --><opml version=\"2.0\"><head><title>Mine</title></head><body><outline text=\"News\">"
			"<outline type=\"rss\" text=\"A &amp; B\" xmlUrl=\"https://a.example/feed?x=1&amp;y=2\" htmlUrl=\"https://a.example\"/></outline>"
			"<outline title='Title &lt;3' text='Text' xmlurl='http://b.example/rss'></outline><outline text=\"no address\"/><outline text=\"x\" xmlUrl=\"file:///c/x\"/></body></opml>";
		Is("list, how many", o->List(opml.data(), (int)opml.size(), l), 2);
		Is("list", l.all.c_str(), "https://a.example/feed?x=1&y=2=A & B;http://b.example/rss=Title <3;");
		Is("a feed is no list", o->List(rss.data(), (int)rss.size(), none), -1);
		Is("nor is a page", o->List("<html><outline xmlUrl='http://x'/>", 35, none), -1);
		Is("nor nothing", o->List("", 0, none), -1);
		for (size_t n = 0; n < opml.size(); n++)
			o->List(opml.data(), (int)n, none);
		delete o;
		}
	// cut off anywhere, and with every byte changed: no crash, no endless loop
	for (size_t n = 0; n < rss.size(); n++)
		{
		CGot g;
		Read(rss.substr(0, n), g);
		static const char other[] = { '<', '>', '&', '"', '\0', '\xF4', ']' };
		for (char c : other)
			{
			std::string s(rss);
			s[n] = c;
			CGot h;
			Read(s, h);
			}
		}
	printf("%d checks, %d wrong\n", checks, bad);
	return bad ? 1 : 0;
	}
